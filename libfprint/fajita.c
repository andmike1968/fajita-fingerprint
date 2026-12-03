/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include "fpi-device.h"
#include "fajita-fw-version.h"
#include "fajita-probe.h"

#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/time.h>

#define VERSION_RECORD "/run/fprint-fajita.version"

typedef struct { FpDevice parent; } FpiDeviceFajita;
typedef FpDeviceClass FpiDeviceFajitaClass;
GType fpi_device_fajita_get_type (void);
G_DEFINE_TYPE (FpiDeviceFajita, fpi_device_fajita, FP_TYPE_DEVICE)

static char *bridge_request (const char *cmd, int timeout_s, GError **error);

/* Probe: the sensor is available if the gk-fp bridge (root, outside the fprintd sandbox) answers. */
static void
fajita_probe (FpDevice *device)
{
  GError *error = NULL;
  g_autofree char *reply = bridge_request ("ping", 5, &error);
  if (reply && !strcmp (reply, "PONG"))
    {
      fpi_device_probe_complete (device, "oneplus-fajita-goodix", NULL, NULL);
      return;
    }
  fpi_device_probe_complete (device, NULL, NULL,
                             g_error_new (G_IO_ERROR, G_IO_ERROR_NOT_FOUND,
                                          "gk-fp bridge not available: %s", error ? error->message : (reply ? reply : "?")));
  g_clear_error (&error);
}

#ifdef FAJITA_OPTICAL_DIAGNOSTIC
#include "fajita-optical-test.h"

gboolean
fpi_device_fajita_run_optical_test (FpDevice *device, GError **error)
{
  g_autoptr(GSubprocess) child = NULL;
  struct stat helper;
  if (!G_TYPE_CHECK_INSTANCE_TYPE (device, fpi_device_fajita_get_type ()) ||
      g_strcmp0 (fp_device_get_device_id (device), "oneplus-fajita-goodix") ||
      geteuid () != 0 || lstat ("/fajita-optical-dispatch", &helper) ||
      !S_ISREG (helper.st_mode) || helper.st_uid != 0 || (helper.st_mode & 022))
    {
      g_set_error_literal (error, G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED,
                           "The optical diagnostic requires the verified device and test ramdisk");
      return FALSE;
    }
  child = g_subprocess_new (G_SUBPROCESS_FLAGS_NONE, error,
                            "/bin/busybox", "timeout", "-k", "2", "46",
                            "/fajita-optical-dispatch", NULL);
  return child && g_subprocess_wait_check (child, NULL, error);
}
#endif

#define BRIDGE_SOCKET "/run/gk-fp.sock"

/* Open connection to the bridge: closing it cancels the verification (the bridge powers off sensor and circle). */
static volatile int bridge_fd = -1;

/* One request to the gk-fp bridge: sends one line, reads one reply line. Blocking: runs in a thread. */
static char *
bridge_request (const char *cmd, int timeout_s, GError **error)
{
  struct sockaddr_un sa = { .sun_family = AF_UNIX };
  struct timeval tv = { .tv_sec = timeout_s };
  char buf[128];
  gsize used = 0;
  int fd = socket (AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
  if (fd < 0)
    goto fail;
  g_strlcpy (sa.sun_path, BRIDGE_SOCKET, sizeof sa.sun_path);
  setsockopt (fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
  bridge_fd = fd;
  if (connect (fd, (struct sockaddr *) &sa, sizeof sa) ||
      write (fd, cmd, strlen (cmd)) != (ssize_t) strlen (cmd) || write (fd, "\n", 1) != 1)
    goto fail;
  while (used < sizeof buf - 1)
    {
      ssize_t n = read (fd, buf + used, sizeof buf - 1 - used);
      if (n > 0)
        used += n;
      else if (n == 0 || errno != EINTR)
        break;
      if (memchr (buf, '\n', used))
        break;
    }
  bridge_fd = -1;
  close (fd);
  buf[used] = 0;
  g_strchomp (buf);
  if (!used)
    {
      g_set_error_literal (error, G_IO_ERROR, G_IO_ERROR_TIMED_OUT, "No reply from the gk-fp bridge");
      return NULL;
    }
  return g_strdup (buf);
fail:
  g_set_error (error, G_IO_ERROR, g_io_error_from_errno (errno), "Ponte gk-fp: %s", g_strerror (errno));
  bridge_fd = -1;
  if (fd >= 0)
    close (fd);
  return NULL;
}

static void
bridge_thread (GTask *task, gpointer source, gpointer data, GCancellable *c)
{
  GError *error = NULL;
  char *reply = bridge_request (data, 150, &error);
  if (reply)
    g_task_return_pointer (task, reply, g_free);
  else
    g_task_return_error (task, error);
}

static guint32
print_fid (FpPrint *print)
{
  g_autoptr(GVariant) data = NULL;
  guint32 fid = 0;
  if (print)
    g_object_get (print, "fpi-data", &data, NULL);
  if (data && g_variant_is_of_type (data, G_VARIANT_TYPE ("(u)")))
    g_variant_get (data, "(u)", &fid);
  return fid;
}

static void
verify_done (GObject *src, GAsyncResult *res, gpointer user_data)
{
  FpDevice *device = FP_DEVICE (src);
  GError *error = NULL;
  g_autofree char *reply = g_task_propagate_pointer (G_TASK (res), &error);
  FpPrint *stored = NULL;
  guint32 fid;

  if (g_cancellable_is_cancelled (fpi_device_get_cancellable (device)))
    {
      g_clear_error (&error);
      fpi_device_verify_complete (device, g_error_new_literal (G_IO_ERROR, G_IO_ERROR_CANCELLED, "Verifica annullata"));
      return;
    }
  if (!reply)
    {
      fpi_device_verify_complete (device, fpi_device_error_new_msg (FP_DEVICE_ERROR_GENERAL, "%s", error->message));
      g_error_free (error);
      return;
    }
  g_debug ("gk-fp verify: %s", reply);
  fpi_device_get_verify_data (device, &stored);
  if (g_str_has_prefix (reply, "OK "))
    {
      fid = (guint32) g_ascii_strtoull (reply + 3, NULL, 10);
      fpi_device_verify_report (device,
                                fid && fid == print_fid (stored) ? FPI_MATCH_SUCCESS : FPI_MATCH_FAIL,
                                NULL, NULL);
    }
  else if (!strcmp (reply, "NOMATCH"))
    fpi_device_verify_report (device, FPI_MATCH_FAIL, NULL, NULL);
  else if (!strcmp (reply, "NOFINGER"))
    fpi_device_verify_report (device, FPI_MATCH_ERROR, NULL, fpi_device_retry_new (FP_DEVICE_RETRY_CENTER_FINGER));
  else if (!strcmp (reply, "BUSY"))
    {
      fpi_device_verify_complete (device, fpi_device_error_new (FP_DEVICE_ERROR_BUSY));
      return;
    }
  else
    {
      fpi_device_verify_complete (device, fpi_device_error_new_msg (FP_DEVICE_ERROR_GENERAL, "Ponte gk-fp: %s", reply));
      return;
    }
  fpi_device_verify_complete (device, NULL);
}

static void
fajita_verify (FpDevice *device)
{
  g_autoptr(GTask) task = g_task_new (device, NULL, verify_done, NULL);
  g_task_set_task_data (task, (gpointer) "verify", NULL);
  g_task_run_in_thread (task, bridge_thread);
}

/* Identify: the chip matches the finger against all its templates and returns the id;
 * here we look up the fprintd print with the same id (several fingers, several people). */
static void
identify_done (GObject *src, GAsyncResult *res, gpointer user_data)
{
  FpDevice *device = FP_DEVICE (src);
  GError *error = NULL;
  g_autofree char *reply = g_task_propagate_pointer (G_TASK (res), &error);
  GPtrArray *prints = NULL;
  FpPrint *match = NULL;
  guint32 fid;
  guint i;

  if (g_cancellable_is_cancelled (fpi_device_get_cancellable (device)))
    {
      g_clear_error (&error);
      fpi_device_identify_complete (device, g_error_new_literal (G_IO_ERROR, G_IO_ERROR_CANCELLED, "Identificazione annullata"));
      return;
    }
  if (!reply)
    {
      fpi_device_identify_complete (device, fpi_device_error_new_msg (FP_DEVICE_ERROR_GENERAL, "%s", error->message));
      g_error_free (error);
      return;
    }
  g_debug ("gk-fp identify: %s", reply);
  if (g_str_has_prefix (reply, "OK "))
    {
      fid = (guint32) g_ascii_strtoull (reply + 3, NULL, 10);
      fpi_device_get_identify_data (device, &prints);
      for (i = 0; fid && prints && i < prints->len; i++)
        if (print_fid (g_ptr_array_index (prints, i)) == fid)
          {
            match = g_ptr_array_index (prints, i);
            break;
          }
      fpi_device_identify_report (device, match, NULL, NULL);
    }
  else if (!strcmp (reply, "NOMATCH"))
    fpi_device_identify_report (device, NULL, NULL, NULL);
  else if (!strcmp (reply, "NOFINGER"))
    fpi_device_identify_report (device, NULL, NULL, fpi_device_retry_new (FP_DEVICE_RETRY_CENTER_FINGER));
  else if (!strcmp (reply, "BUSY"))
    {
      fpi_device_identify_complete (device, fpi_device_error_new (FP_DEVICE_ERROR_BUSY));
      return;
    }
  else
    {
      fpi_device_identify_complete (device, fpi_device_error_new_msg (FP_DEVICE_ERROR_GENERAL, "Ponte gk-fp: %s", reply));
      return;
    }
  fpi_device_identify_complete (device, NULL);
}

static void
fajita_identify (FpDevice *device)
{
  g_autoptr(GTask) task = g_task_new (device, NULL, identify_done, NULL);
  g_task_set_task_data (task, (gpointer) "verify", NULL);
  g_task_run_in_thread (task, bridge_thread);
}

/* "Linking" enrollment: binds the fprintd print to a template already enrolled in the chip
 * (id returned by the bridge, by a touch or by fingerprint-manage). No PIN here. */
static void
enroll_done (GObject *src, GAsyncResult *res, gpointer user_data)
{
  FpDevice *device = FP_DEVICE (src);
  GError *error = NULL;
  g_autofree char *reply = g_task_propagate_pointer (G_TASK (res), &error);
  FpPrint *print = NULL;
  guint32 fid;

  if (g_cancellable_is_cancelled (fpi_device_get_cancellable (device)))
    {
      g_clear_error (&error);
      fpi_device_enroll_complete (device, NULL, g_error_new_literal (G_IO_ERROR, G_IO_ERROR_CANCELLED, "Registrazione annullata"));
      return;
    }
  if (!reply)
    {
      fpi_device_enroll_complete (device, NULL, fpi_device_error_new_msg (FP_DEVICE_ERROR_GENERAL, "%s", error->message));
      g_error_free (error);
      return;
    }
  g_debug ("gk-fp enroll: %s", reply);
  if (!g_str_has_prefix (reply, "OK ") || !(fid = (guint32) g_ascii_strtoull (reply + 3, NULL, 10)))
    {
      if (!strcmp (reply, "BUSY"))
        fpi_device_enroll_complete (device, NULL, fpi_device_error_new (FP_DEVICE_ERROR_BUSY));
      else if (!strcmp (reply, "NOMATCH") || !strcmp (reply, "NOFINGER"))
        fpi_device_enroll_complete (device, NULL,
                                    fpi_device_error_new_msg (FP_DEVICE_ERROR_GENERAL,
                                                              "Finger not recognized by the sensor: enroll it in the chip first (%s)", reply));
      else
        fpi_device_enroll_complete (device, NULL, fpi_device_error_new_msg (FP_DEVICE_ERROR_GENERAL, "Ponte gk-fp: %s", reply));
      return;
    }
  fpi_device_get_enroll_data (device, &print);
  fpi_print_set_type (print, FPI_PRINT_RAW);
  fpi_print_set_device_stored (print, TRUE);
  g_object_set (print, "fpi-data", g_variant_new ("(u)", fid), NULL);
  fpi_device_enroll_progress (device, 1, print, NULL);
  fpi_device_enroll_complete (device, g_object_ref (print), NULL);
}

static void
fajita_enroll (FpDevice *device)
{
  g_autoptr(GTask) task = g_task_new (device, NULL, enroll_done, NULL);
  g_task_set_task_data (task, (gpointer) "enroll", NULL);
  g_task_run_in_thread (task, bridge_thread);
}

static void
fajita_open (FpDevice *device)
{
  GError *error = NULL;
  g_autofree char *reply = bridge_request ("ping", 5, &error);
  if (!reply || strcmp (reply, "PONG"))
    {
      fpi_device_open_complete (device, fpi_device_error_new_msg (FP_DEVICE_ERROR_NOT_OPEN,
                                "gk-fp bridge not available: %s", error ? error->message : reply));
      g_clear_error (&error);
      return;
    }
  fpi_device_open_complete (device, NULL);
}

static void
fajita_cancel (FpDevice *device)
{
  int fd = bridge_fd;
  if (fd >= 0)
    shutdown (fd, SHUT_RDWR);
}

static void
fajita_close (FpDevice *device)
{
  fpi_device_close_complete (device, NULL);
}

static void
fpi_device_fajita_init (FpiDeviceFajita *self)
{
  (void) self;
}

static void
fpi_device_fajita_class_init (FpiDeviceFajitaClass *klass)
{
  klass->id = "fajita";
  klass->full_name = "OnePlus 6T Goodix (in-display)";
  klass->type = FP_DEVICE_TYPE_PLATFORM;
  klass->probe = fajita_probe;
  klass->open = fajita_open;
  klass->close = fajita_close;
  klass->verify = fajita_verify;
  klass->identify = fajita_identify;
  klass->enroll = fajita_enroll;
  klass->cancel = fajita_cancel;
  klass->scan_type = FP_SCAN_TYPE_PRESS;
  klass->nr_enroll_stages = 1;
  klass->temp_hot_seconds = -1;

  fpi_device_class_auto_initialize_features (klass);
}
