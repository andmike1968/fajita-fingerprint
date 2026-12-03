/* SPDX-License-Identifier: LGPL-2.1-or-later */
#pragma once

/* endpoint must provide NAME_MAX + 1 bytes. */
const char *fajita_discovery (const char *sysroot, char *endpoint);
const char *fajita_version_check (int fd, unsigned expected_major,
                                 unsigned expected_minor);
