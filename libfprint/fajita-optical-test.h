/* SPDX-License-Identifier: LGPL-2.1-or-later */
#pragma once

#include "fp-device.h"

/* Private diagnostic: succeeds only on a completed read request, not an image. */
gboolean fpi_device_fajita_run_optical_test (FpDevice *device, GError **error);
