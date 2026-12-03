/* Only for the Keymaster test: postmarketOS has no property service.
   - listeners.registered = true: the Qualcomm services are already up and verified by the gk-chain chain in this boot.
   - Android version and security patch: read from the phone's original build.prop files. */
#include <string.h>
#include <stdio.h>
#include <dlfcn.h>
static int fromfile(const char*f,const char*k,char*v){FILE*p=fopen(f,"r");if(!p)return -1;char l[256];size_t n=strlen(k);int r=-1;while(fgets(l,sizeof l,p)){if(!strncmp(l,k,n)&&l[n]=='='){char*s=l+n+1;s[strcspn(s,"\r\n")]=0;strncpy(v,s,91);v[91]=0;r=strlen(v);break;}}fclose(p);return r;}
int property_get(const char*k,char*v,const char*d){int r;
 if(!strcmp(k,"vendor.sys.listeners.registered")){strcpy(v,"true");return 4;}
 if(!strcmp(k,"ro.build.version.release")&&(r=fromfile("/system/build.prop",k,v))>0){fprintf(stderr,"KMPROP %s=%s\n",k,v);return r;}
 if(!strcmp(k,"ro.vendor.build.security_patch")&&(r=fromfile("/vendor/build.prop",k,v))>0){fprintf(stderr,"KMPROP %s=%s\n",k,v);return r;}
 static int(*real)(const char*,char*,const char*);if(!real)real=(int(*)(const char*,char*,const char*))dlsym(RTLD_NEXT,"property_get");
 if(real)return real(k,v,d);if(d){strcpy(v,d);return strlen(v);}v[0]=0;return 0;}
_Bool wfp(void*a,void*b,long long ms) __asm__("_ZN7android4base15WaitForPropertyERKNSt3__112basic_stringIcNS1_11char_traitsIcEENS1_9allocatorIcEEEES9_NS1_6chrono8durationIxNS1_5ratioILl1ELl1000EEEEE");
_Bool wfp(void*a,void*b,long long ms){(void)a;(void)b;(void)ms;return 1;}
_Bool wfpc(void*a,long long ms) __asm__("_ZN7android4base23WaitForPropertyCreationERKNSt3__112basic_stringIcNS1_11char_traitsIcEENS1_9allocatorIcEEEENS1_6chrono8durationIxNS1_5ratioILl1ELl1000EEEEE");
_Bool wfpc(void*a,long long ms){(void)a;(void)ms;return 1;}
