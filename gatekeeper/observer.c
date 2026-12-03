/* Observe this one readiness query; delegate to stock libcutils unchanged. No setters. */
extern void *dlopen(const char *,int); extern void *dlsym(void*,const char*);
static long sc(long nr,long a,long b,long c){register long x0 asm("x0")=a,x1 asm("x1")=b,x2 asm("x2")=c,x8 asm("x8")=nr;asm volatile("svc 0":"+r"(x0):"r"(x1),"r"(x2),"r"(x8):"memory","cc");return x0;}
static int eq(const char*a,const char*b){while(*a&&*a==*b){a++;b++;}return *a==*b;}
int property_get(const char*k,char*v,const char*d){static int(*real)(const char*,char*,const char*);if(!real){void*h=dlopen("libcutils.so",2);if(h)real=dlsym(h,"property_get");if(!real||real==property_get){sc(94,88,0,0);__builtin_trap();}}int n=real(k,v,d);if(eq(k,"vendor.sys.listeners.registered")){if(n==0)sc(64,2,(long)"OBS_EMPTY\n",10);else sc(64,2,(long)"OBS_NONEMPTY\n",13);}return n;}
