// gkpinmgr create|change|verify <uid> - fingerprint PIN for a Linux user (uid = Gatekeeper number).
// PINs from stdin, one per line, never printed. Current handle /scratch/h.bin, new /scratch/hnew.bin.
#include <android/hardware/gatekeeper/1.0/IGatekeeper.h>
#include <unistd.h>
#include <fcntl.h>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <sys/prctl.h>
#include <sys/random.h>
using namespace android::hardware::gatekeeper::V1_0;
using android::hardware::hidl_vec;
static int rl(char*b,size_t cap){size_t i=0;char c;while(read(0,&c,1)==1&&c!='\n'&&c!='\r'){if(i+1<cap)b[i++]=c;}b[i]=0;return (int)i;}
static bool valid(const char*p,int n){if(n<4||n>16)return false;for(int i=0;i<n;i++)if(p[i]<'0'||p[i]>'9')return false;return true;}
static hidl_vec<uint8_t> ext(char*p,int n){hidl_vec<uint8_t> v;v.setToExternal((uint8_t*)p,n);return v;}
static bool readh(hidl_vec<uint8_t>&h){int f=open("/scratch/h.bin",O_RDONLY);unsigned char b[256];int n=f<0?-1:(int)read(f,b,sizeof b);if(f>=0)close(f);if(n<=0)return false;h.resize(n);memcpy(h.data(),b,n);return true;}
static bool writeh(const hidl_vec<uint8_t>&h){int f=open("/scratch/hnew.bin",O_WRONLY|O_CREAT|O_TRUNC,0600);bool ok=f>=0&&write(f,h.data(),h.size())==(ssize_t)h.size();if(f>=0){fsync(f);close(f);}return ok;}
static int ver(const android::sp<IGatekeeper>&gk,uint32_t uid,const hidl_vec<uint8_t>&h,char*p,int n,uint32_t*tmo){
 uint64_t ch=0;getrandom(&ch,8,0);if(!ch)ch=1;int code=-999;hidl_vec<uint8_t> tok;*tmo=0;
 auto t=gk->verify(uid,ch,h,ext(p,n),[&](const GatekeeperResponse&r){code=(int)r.code;*tmo=r.timeout;tok=r.data;});
 if(!t.isOk())return -998;if(code==0&&!(tok.size()==69&&memcmp(tok.data()+1,&ch,8)==0))return -997;return code;}
int main(int argc,char**argv){prctl(PR_SET_DUMPABLE,0);if(argc<3){puts("ERROR arguments");return 2;}
 const char*op=argv[1];uint32_t uid=(uint32_t)strtoul(argv[2],0,10);
 auto gk=IGatekeeper::tryGetService("default",false);if(!gk){puts("GK_NOT_FOUND");return 11;}
 char a[32]={},b[32]={},c[32]={};int na,nb,nc;uint32_t tmo=0;int rc=1;hidl_vec<uint8_t> blank,h,hn;
 if(!strcmp(op,"verify")){
  if(!readh(h)){puts("HANDLE_UNAVAILABLE");return 5;}na=rl(a,sizeof a);
  if(!valid(a,na)){memset(a,0,sizeof a);puts("PIN_INVALID");return 3;}
  int v=ver(gk,uid,h,a,na,&tmo);memset(a,0,sizeof a);
  if(v==0){puts("PIN_OK");return 0;}printf("PIN_REJECTED code=%d wait_ms=%u\n",v,tmo);return 1;}
 if(!strcmp(op,"create")){
  na=rl(a,sizeof a);nb=rl(b,sizeof b);
  if(!valid(a,na)){rc=3;puts("PIN_INVALID");goto fine;}
  if(na!=nb||memcmp(a,b,na)){rc=3;puts("PIN_MISMATCH");goto fine;}
  {int code=-999;auto t=gk->enroll(uid,blank,blank,ext(a,na),[&](const GatekeeperResponse&r){code=(int)r.code;hn=r.data;});
   if(!t.isOk()||code!=0||!hn.size()){printf("PIN_NOT_CREATED code=%d\n",code);goto fine;}}
 }else if(!strcmp(op,"change")){
  if(!readh(h)){puts("HANDLE_UNAVAILABLE");return 5;}
  na=rl(a,sizeof a);nb=rl(b,sizeof b);nc=rl(c,sizeof c);
  if(!valid(a,na)||!valid(b,nb)){rc=3;puts("PIN_INVALID");goto fine;}
  if(nb!=nc||memcmp(b,c,nb)){rc=3;puts("PIN_MISMATCH");goto fine;}
  {int code=-999;auto t=gk->enroll(uid,h,ext(a,na),ext(b,nb),[&](const GatekeeperResponse&r){code=(int)r.code;tmo=r.timeout;hn=r.data;});
   if(!t.isOk()||code!=0||!hn.size()){printf("PIN_REJECTED code=%d wait_ms=%u\n",code,tmo);goto fine;}}
 }else{puts("ERROR operation");return 2;}
 {char*np=!strcmp(op,"create")?a:b;int nn=!strcmp(op,"create")?na:nb;
  if(ver(gk,uid,hn,np,nn,&tmo)!=0){puts("PIN_NEW_NOT_VERIFIED");rc=7;goto fine;}}
 if(!writeh(hn)){puts("ERROR write");rc=6;goto fine;}
 puts(!strcmp(op,"create")?"PIN_CREATED":"PIN_CHANGED");rc=0;
fine:memset(a,0,sizeof a);memset(b,0,sizeof b);memset(c,0,sizeof c);return rc;}
