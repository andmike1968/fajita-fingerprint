/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include "fajita-challenge-cycle.h"
#include <assert.h>
typedef struct { int start_rc, finish_rc, nonzero, phase; } Mock;
static int begin(void *p,uint64_t *out){Mock *m=p;assert(m->phase++==0);*out=m->nonzero;return m->start_rc;}
static int finish(void *p){Mock *m=p;assert(m->phase++==1);return m->finish_rc;}
int main(void){for(int i=0;i<8;i++){Mock m={i&1,i&2,i&4,0};assert(fajita_challenge_cycle(&m,begin,finish)==(m.finish_rc?FAJITA_CYCLE_CLOSE_FAILED:!m.start_rc&&m.nonzero?FAJITA_CYCLE_OK:FAJITA_CYCLE_START_FAILED));assert(m.phase==2);}Mock m={0};assert(fajita_challenge_cycle(&m,begin,0)==FAJITA_CYCLE_INVALID);assert(!m.phase);return 0;}
