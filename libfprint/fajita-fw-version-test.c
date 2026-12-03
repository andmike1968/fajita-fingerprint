/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include "fajita-fw-version.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

int main (void)
{
  unsigned char h[64] = {0}, p[632] = {0};
  char out[FAJITA_FW_VERSION_CAPACITY];
  const char expected[] = "02.01.02.00033";
  memcpy (p + 220, expected, sizeof (expected));
  assert (!fajita_decode_fw_version (h, sizeof h, p, sizeof p, out));
  assert (!strcmp (expected, out));

  for (size_t n = 0; n < sizeof p; n++)
    assert (fajita_decode_fw_version (h, sizeof h, p, n, out) && !out[0]);
  for (size_t n = 0; n < sizeof h; n++)
    assert (fajita_decode_fw_version (h, n, p, sizeof p, out) && !out[0]);

  h[28] = 1;
  assert (fajita_decode_fw_version (h, sizeof h, p, sizeof p, out) && !out[0]);
  h[28] = 0;
  p[15] = 1;
  assert (fajita_decode_fw_version (h, sizeof h, p, sizeof p, out) && !out[0]);
  p[15] = 0;
  const char *invalid[] = { "", "1.2.3", "1..3.4", ".1.2.3", "1.2.3.", "1.2.3.4.5", "1.2.3.4\n" };
  for (size_t i = 0; i < sizeof invalid / sizeof *invalid; ++i)
    {
      strcpy ((char *) p + 220, invalid[i]);
      assert (fajita_decode_fw_version (h, sizeof h, p, sizeof p, out) && !out[0]);
    }
  memset (p + 220, '1', FAJITA_FW_VERSION_CAPACITY);
  p[221] = p[223] = p[225] = '.';
  assert (fajita_decode_fw_version (h, sizeof h, p, sizeof p, out) && !out[0]);
  puts ("FAJITA_FW_DECODER_TESTS_OK: valid, 696 truncations, 2 errors, 8 malformed versions");
  const unsigned char record[] = "GF_FW=02.01.02.00033\n";
  assert (!fajita_decode_fw_record (record, sizeof record - 1, 0, out));
  assert (!strcmp (expected, out));
  assert (fajita_decode_fw_record (record, sizeof record - 1, 1, out) && !out[0]);
  assert (fajita_decode_fw_record (record, sizeof record - 1, -1, out) && !out[0]);
  const char *bad_records[] = {"GF_FW=1.2.3.4", "GF_FW=1.2.3.4\nGF_FW=1.2.3.4\n",
    "RAW=1.2.3.4\n", "GF_FW=1.2.3.4\r\n", "GF_FW=\n"};
  for (size_t i = 0; i < sizeof bad_records / sizeof *bad_records; i++)
    assert (fajita_decode_fw_record ((const unsigned char *) bad_records[i],
                                     strlen (bad_records[i]), 0, out) && !out[0]);
  puts ("FAJITA_FW_HANDOFF_TESTS_OK: 8 cases");
  return 0;
}
