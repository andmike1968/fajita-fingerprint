/* Fake answers to ONLY the SELinux checks of hwservicemanager (lab, kernel without SELinux). */
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <stdio.h>
static void note(const char*w){char b[96];int n=snprintf(b,sizeof b,"SEFAKE %s\n",w);write(2,b,n);}
int getcon(char**c){*c=strdup("u:r:hwservicemanager:s0");note("getcon");return 0;}
int getpidcon(int pid,char**c){(void)pid;*c=strdup("u:r:su:s0");return 0;}
void freecon(char*c){free(c);}
int selinux_status_open(int f){(void)f;note("status_open");return 0;}
int selinux_check_access(const char*s,const char*t,const char*cl,const char*p,void*a){(void)s;(void)a;char b[200];int n=snprintf(b,sizeof b,"SEFAKE allow %s %s %s\n",cl?cl:"",p?p:"",t?t:"");write(2,b,n);return 0;}
void fake_srs(void*sp,_Bool on) __asm__("_ZN7android8hardware16setRequestingSidERKNS_2spINS_4hidl4base4V1_05IBaseEEEb");
void fake_srs(void*sp,_Bool on){(void)sp;(void)on;note("setRequestingSid skipped");}
/* The kernel without SELinux rejects (-EOPNOTSUPP) calls to a registry that asks for the caller's ticket.
   We make only the "registry with ticket" request fail: the library falls back to the classic registry. */
#include <dlfcn.h>
#include <errno.h>
int ioctl(int fd,int req,...){
  __builtin_va_list ap; __builtin_va_start(ap,req); void*arg=__builtin_va_arg(ap,void*); __builtin_va_end(ap);
  if((unsigned)req==0x4018620du){note("CONTEXT_MGR_EXT refused -> legacy");errno=EINVAL;return -1;}
  static int(*real)(int,int,...); if(!real) real=(int(*)(int,int,...))dlsym(RTLD_NEXT,"ioctl");
  return real(fd,req,arg);}
