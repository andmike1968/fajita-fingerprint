/* SPDX-License-Identifier: LGPL-2.1-or-later */
#pragma once
#include <stddef.h>

#define FAJITA_FW_VERSION_CAPACITY 64

/* Returns 0 on success; clears output on malformed data. */
int fajita_copy_fw_version (const unsigned char *version, size_t length,
                            char output[FAJITA_FW_VERSION_CAPACITY]);
/* Returns 0 on success; clears output on malformed replies. */
int fajita_decode_fw_version (const unsigned char *header, size_t header_size,
                              const unsigned char *payload, size_t payload_size,
                              char output[FAJITA_FW_VERSION_CAPACITY]);
/* Parse the entire helper output after EOF and a normal process exit. */
int fajita_decode_fw_record (const unsigned char *record, size_t size,
                             int helper_exit_code,
                             char output[FAJITA_FW_VERSION_CAPACITY]);
