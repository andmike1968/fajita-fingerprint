/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* Metadata-only candidate detection; never opens a /dev endpoint. */
#define _XOPEN_SOURCE 700
#include <ctype.h>
#include <dirent.h>
#include <limits.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "fajita-probe.h"

static bool
join_path (char *out, const char *base, const char *name)
{
  int n = snprintf (out, PATH_MAX, "%s/%s", base, name);
  return n >= 0 && n < PATH_MAX;
}

static bool
compatible (const char *base, const char *name, const char *expected)
{
  char path[PATH_MAX], buf[4096];
  if (!join_path (path, base, name))
    return false;
  FILE *file = fopen (path, "rb");
  if (!file)
    return false;
  size_t n = fread (buf, 1, sizeof (buf), file);
  bool complete = feof (file) && !ferror (file);
  fclose (file);
  if (!complete)
    return false;
  for (size_t off = 0; off < n; )
    {
      char *end = memchr (buf + off, '\0', n - off);
      if (!end)
        return false;
      if (!strcmp (buf + off, expected))
        return true;
      off = (size_t) (end - buf) + 1;
    }
  return false;
}

static bool
bound_to (const char *base, const char *expected)
{
  char path[PATH_MAX], resolved[PATH_MAX];
  return join_path (path, base, "driver") && realpath (path, resolved) &&
    !strcmp (strrchr (resolved, '/') + 1, expected);
}

static bool
is_public_tee (const char *name)
{
  if (strncmp (name, "tee", 3) || !name[3])
    return false;
  for (const char *p = name + 3; *p; p++)
    if (!isdigit ((unsigned char) *p))
      return false;
  return true;
}

static bool
qsee_parent (const char *physical, const char *device_tree)
{
  char path[PATH_MAX];
  size_t n = strlen (device_tree);
  if (strncmp (physical, device_tree, n) || physical[n] != '/')
    return false;
  strcpy (path, physical);
  while (strlen (path) > n)
    {
      *strrchr (path, '/') = '\0';
      if (bound_to (path, "qcom_qseecom_tee"))
        return true;
    }
  return false;
}

const char *
fajita_discovery (const char *sysroot, char *endpoint)
{
  char platform[PATH_MAX], devices[PATH_MAX], tee_class[PATH_MAX];
  char candidate[NAME_MAX + 1] = "";
  endpoint[0] = '\0';
  if (!compatible (sysroot, "firmware/devicetree/base/compatible", "oneplus,fajita"))
    return "not_fajita";
  if (!join_path (platform, sysroot, "bus/platform/devices/gf-electric") ||
      !compatible (platform, "of_node/compatible", "test,fajita-gf-electric") ||
      !bound_to (platform, "gf-window"))
    return "goodix_platform_missing";
  if (!join_path (devices, sysroot, "devices") || !join_path (tee_class, sysroot, "class/tee"))
    return "qsee_transport_missing";
  DIR *dir = opendir (tee_class);
  if (!dir)
    return "qsee_transport_missing";
  unsigned count = 0;
  struct dirent *entry;
  while ((entry = readdir (dir)))
    {
      char path[PATH_MAX], physical[PATH_MAX];
      if (is_public_tee (entry->d_name) && join_path (path, tee_class, entry->d_name) &&
          realpath (path, physical) && qsee_parent (physical, devices))
        {
          if (++count == 2)
            break;
          snprintf (candidate, sizeof (candidate), "%s", entry->d_name);
        }
    }
  closedir (dir);
  if (count == 1)
    strcpy (endpoint, candidate);
  return count == 1 ? "candidate_metadata_present" :
    count == 2 ? "qsee_transport_ambiguous" : "qsee_transport_missing";
}

#ifdef FAJITA_DISCOVERY_TEST_MAIN
int
main (int argc, char **argv)
{
  char root[PATH_MAX], endpoint[NAME_MAX + 1];
  if (argc != 2 || !realpath (argv[1], root))
    return 2;
  puts (fajita_discovery (root, endpoint));
  return 0;
}
#endif
