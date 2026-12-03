/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* Decoder for a completed Goodix firmware-version reply; no device I/O. */
#include "fajita-fw-version.h"

static int
nonzero4 (const unsigned char *bytes)
{
  return bytes[0] | bytes[1] | bytes[2] | bytes[3];
}

int
fajita_decode_fw_version (const unsigned char *header, size_t header_size,
                          const unsigned char *payload, size_t payload_size,
                          char output[FAJITA_FW_VERSION_CAPACITY])
{
  /* Sizes and field offsets from the archived, successful version request. */
  enum { header_length = 64, payload_length = 632, version_offset = 220 };
  size_t length = 0;
  if (!output)
    return -1;
  output[0] = '\0';
  if (!header || !payload || header_size != header_length || payload_size != payload_length ||
      nonzero4 (header + 28) || nonzero4 (payload + 12))
    return -1;
  while (length < FAJITA_FW_VERSION_CAPACITY && payload[version_offset + length])
    length++;
  return fajita_copy_fw_version (payload + version_offset, length, output);
}

int
fajita_copy_fw_version (const unsigned char *version, size_t length,
                        char output[FAJITA_FW_VERSION_CAPACITY])
{
  unsigned dots = 0, digits = 0;
  if (!output)
    return -1;
  output[0] = '\0';
  if (!version || !length || length >= FAJITA_FW_VERSION_CAPACITY)
    return -1;
  for (size_t i = 0; i < length; i++)
    {
      unsigned char ch = version[i];
      if (ch >= '0' && ch <= '9')
        digits++;
      else if (ch == '.' && digits && dots < 3)
        {
          dots++;
          digits = 0;
        }
      else
        return -1;
    }
  if (!digits || dots != 3)
    return -1;
  for (size_t i = 0; i < length; i++)
    output[i] = (char) version[i];
  output[length] = '\0';
  return 0;
}

int
fajita_decode_fw_record (const unsigned char *record, size_t size,
                         int helper_exit_code,
                         char output[FAJITA_FW_VERSION_CAPACITY])
{
  static const unsigned char prefix[] = "GF_FW=";
  const size_t prefix_size = sizeof (prefix) - 1;
  if (!output)
    return -1;
  output[0] = '\0';
  /* The caller must have received EOF and confirmed a normal exit. */
  if (helper_exit_code != 0 || !record || size <= prefix_size + 1 ||
      size > prefix_size + FAJITA_FW_VERSION_CAPACITY || record[size - 1] != '\n')
    return -1;
  for (size_t i = 0; i < prefix_size; i++)
    if (record[i] != prefix[i])
      return -1;
  return fajita_copy_fw_version (record + prefix_size, size - prefix_size - 1, output);
}
