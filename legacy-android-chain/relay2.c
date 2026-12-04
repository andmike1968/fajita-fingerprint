/* Like relay.c of 27/11 (the only real signal from qseecomd on fd 23), but the result stays valid for later reads. */
#include <string.h>
#include <unistd.h>
#include <dlfcn.h>
int property_get(const char*k,char*v,const char*d){static int(*real)(const char*,char*,const char*);static int ready=-1;
 if(!strcmp(k,"vendor.sys.listeners.registered")){if(ready<0){unsigned e=0;ready=(read(23,&e,4)==4&&e==0x52445931);write(2,ready?"RELAY_READY_TRUE\n":"RELAY_NOT_READY\n",ready?17:16);}
  if(ready){strcpy(v,"true");return 4;}v[0]=0;return 0;}
 if(!real)real=(int(*)(const char*,char*,const char*))dlsym(RTLD_NEXT,"property_get");
 if(real)return real(k,v,d); if(d){strcpy(v,d);return strlen(v);} v[0]=0; return 0;}
