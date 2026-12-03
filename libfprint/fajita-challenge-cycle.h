/* SPDX-License-Identifier: LGPL-2.1-or-later */
#pragma once
#include <stdint.h>
/* For an already opened diagnostic session. No enrollment or credentials.
 * Finish even on an ambiguous start: the request may have reached the TA. */
typedef enum { FAJITA_CYCLE_INVALID, FAJITA_CYCLE_START_FAILED,
               FAJITA_CYCLE_CLOSE_FAILED, FAJITA_CYCLE_OK } FajitaCycleResult;
static inline FajitaCycleResult
fajita_challenge_cycle (void *session, int (*begin)(void *, uint64_t *),
                        int (*finish)(void *))
{
  uint64_t challenge = 0;
  if (!session || !begin || !finish)
    return FAJITA_CYCLE_INVALID;
  int started = begin (session, &challenge) == 0 && challenge != 0;
  if (finish (session) != 0)
    return FAJITA_CYCLE_CLOSE_FAILED;
  return started ? FAJITA_CYCLE_OK : FAJITA_CYCLE_START_FAILED;
}
