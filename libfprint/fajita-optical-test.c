/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include "fprint.h"
#include "fajita-optical-test.h"
#include <stdio.h>

int
main (int argc, char **argv)
{
  g_autoptr(FpContext) context = NULL;
  g_autoptr(GError) error = NULL;
  g_autoptr(GFile) file = NULL;
  GPtrArray *devices;
  FpDevice *candidate = NULL;

  if (argc != 1)
    return 2;
  (void) argv;
  context = fp_context_new ();
  devices = fp_context_get_devices (context);
  for (guint i = 0; i < devices->len; i++)
    {
      FpDevice *device = g_ptr_array_index (devices, i);
      if (g_strcmp0 (fp_device_get_driver (device), "fajita") != 0)
        continue;
      if (candidate)
        {
          puts ("FAJITA_OPTICAL_DRIVER=ambiguous");
          return 3;
        }
      candidate = device;
    }
  if (!candidate)
    {
      puts ("FAJITA_OPTICAL_DRIVER=no_device");
      return 3;
    }
  if (!fpi_device_fajita_run_optical_test (candidate, &error))
    {
      g_printerr ("Fajita optical diagnostic: %s\n", error->message);
      puts ("FAJITA_OPTICAL_DRIVER=failed");
      return 4;
    }
  puts ("FAJITA_OPTICAL_DRIVER=read_request_ok");
  return 0;
}
