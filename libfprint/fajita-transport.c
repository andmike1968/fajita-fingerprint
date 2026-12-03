/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* Diagnostic probe: TEE_IOC_VERSION is the only ioctl, with no sessions. */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <fcntl.h>
#include <limits.h>
#include <linux/tee.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include <unistd.h>

#ifndef TEE_IMPL_ID_QSEECOM
#define TEE_IMPL_ID_QSEECOM 5 /* SDM845 experimental kernel UAPI */
#endif

#include "fajita-probe.h"

const char *
fajita_version_check (int fd, unsigned expected_major, unsigned expected_minor)
{
  struct stat st;
  struct tee_ioctl_version_data version = {0};
  if (fstat (fd, &st) || !S_ISCHR (st.st_mode) ||
      major (st.st_rdev) != expected_major || minor (st.st_rdev) != expected_minor)
    return "device_identity_mismatch";
  if (ioctl (fd, TEE_IOC_VERSION, &version) != 0)
    return "version_unavailable";
  if (version.gen_caps & TEE_GEN_CAP_PRIVILEGED)
    return "privileged_endpoint_rejected";
  if (version.impl_id != TEE_IMPL_ID_QSEECOM)
    return "unexpected_transport";
  return "qsee_version_ok";
}

#ifdef FAJITA_TRANSPORT_TEST_MAIN
int
main (void)
{
  char endpoint[NAME_MAX + 1], path[PATH_MAX], extra;
  unsigned ma, mi;
  const char *state = fajita_discovery ("/sys", endpoint);
  if (!endpoint[0])
    goto done;
  snprintf (path, sizeof (path), "/sys/class/tee/%s/dev", endpoint);
  FILE *identity = fopen (path, "r");
  if (!identity)
    {
      state = "device_identity_unavailable";
      goto done;
    }
  int parsed = fscanf (identity, "%u:%u %c", &ma, &mi, &extra);
  fclose (identity);
  if (parsed != 2)
    {
      state = "device_identity_unavailable";
      goto done;
    }
  snprintf (path, sizeof (path), "/dev/%s", endpoint);
  int fd = open (path, O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK);
  if (fd < 0)
    {
      state = "device_open_failed";
      goto done;
    }
  state = fajita_version_check (fd, ma, mi);
  close (fd);
done:
  printf ("GOODIX_TRANSPORT=%s\n", state);
  return strcmp (state, "qsee_version_ok") ? 1 : 0;
}
#endif
