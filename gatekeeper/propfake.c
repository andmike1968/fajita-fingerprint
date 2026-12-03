/* Only for lab clients: the property service is missing, so "registry ready" = true. */
#include <unistd.h>
_Bool wfp(void*a,void*b,long long ms) __asm__("_ZN7android4base15WaitForPropertyERKNSt3__112basic_stringIcNS1_11char_traitsIcEENS1_9allocatorIcEEEES9_NS1_6chrono8durationIxNS1_5ratioILl1ELl1000EEEEE");
_Bool wfp(void*a,void*b,long long ms){(void)a;(void)b;(void)ms;write(2,"PROPFAKE wait\n",14);return 1;}
