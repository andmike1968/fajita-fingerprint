/* gkpin create|change|verify <uid> - fingerprint PIN of a Linux user, talking directly to Gatekeeper.
   PINs from stdin (one per line), never printed. Current handle /run/gk-pin/h.bin, new /run/gk-pin/hnew.bin. */
#include "kmcommon.h"
#include <sys/prctl.h>
#include <sys/random.h>
static int rl(char*b,size_t cap){size_t i=0;char c;while(read(0,&c,1)==1&&c!='\n'&&c!='\r'){if(i+1<cap)b[i++]=c;}b[i]=0;return (int)i;}
static int valid(const char*p,int n){if(n<4||n>16)return 0;for(int i=0;i<n;i++)if(p[i]<'0'||p[i]>'9')return 0;return 1;}
static unsigned char req[1024],rsp[2048];
static int readh(unsigned char*h){int f=open("/run/gk-pin/h.bin",O_RDONLY);int n=f<0?-1:(int)read(f,h,256);if(f>=0)close(f);return n;}
static int writeh(const unsigned char*h,int n){int f=open("/run/gk-pin/hnew.bin",O_WRONLY|O_CREAT|O_TRUNC,0600);int ok=f>=0&&write(f,h,n)==n;if(f>=0){fsync(f);close(f);}return ok;}
static int enroll(uint32_t uid,const unsigned char*h,int hl,const char*cur,int nc,const char*nw,int nn,unsigned char*out,int*ol){
 uint32_t*H=(uint32_t*)req,*R=(uint32_t*)rsp;memset(req,0,sizeof req);H[0]=0x1001;H[1]=uid;unsigned o=32;
 if(hl>0){H[2]=o;H[3]=hl;memcpy(req+o,h,hl);o+=hl;}if(nc>0){H[4]=o;H[5]=nc;memcpy(req+o,cur,nc);o+=nc;}H[6]=o;H[7]=nn;memcpy(req+o,nw,nn);o+=nn;
 int s=km(req,o,rsp,sizeof rsp);memset(req,0,sizeof req);
 if(s||!R[2]||R[2]>256||R[1]+R[2]>sizeof rsp){printf("GK_ENROLL status=%d words=%u %u\n",s,R[1],R[2]);return s?s:-1;}
 *ol=R[2];memcpy(out,rsp+R[1],R[2]);memset(rsp,0,sizeof rsp);return 0;}
static int verify(uint32_t uid,const unsigned char*h,int hl,const char*p,int n,uint32_t*w1){
 uint32_t*H=(uint32_t*)req,*R=(uint32_t*)rsp;uint64_t ch=0;getrandom(&ch,8,0);if(!ch)ch=1;
 memset(req,0,sizeof req);H[0]=0x1002;H[1]=uid;memcpy(req+8,&ch,8);H[4]=32;H[5]=hl;memcpy(req+32,h,hl);H[6]=32+hl;H[7]=n;memcpy(req+32+hl,p,n);
 int s=km(req,32+hl+n,rsp,sizeof rsp);memset(req,0,sizeof req);*w1=R[1];
 if(s){memset(rsp,0,sizeof rsp);return s;}
 int ok=R[2]>=69&&R[1]+69<=sizeof rsp&&memcmp(rsp+R[1]+1,&ch,8)==0;memset(rsp,0,sizeof rsp);return ok?0:-997;}
int main(int argc,char**argv){prctl(PR_SET_DUMPABLE,0);if(argc<3){puts("ERROR arguments");return 2;}
 const char*op=argv[1];uint32_t uid=(uint32_t)strtoul(argv[2],0,10);
 if(km_open()){puts("GK_NOT_FOUND");return 11;}gk_hello();
 char a[32]={0},b[32]={0},c[32]={0};int na,nb,nc,rc=1,hl=0,nl=0;uint32_t w=0;unsigned char h[256],hn[256];
 if(!strcmp(op,"verify")){
  if((hl=readh(h))<=0){puts("HANDLE_UNAVAILABLE");rc=5;goto fine;}na=rl(a,sizeof a);
  if(!valid(a,na)){puts("PIN_INVALID");rc=3;goto fine;}
  int v=verify(uid,h,hl,a,na,&w);if(v==0){puts("PIN_OK");rc=0;goto fine;}printf("PIN_REJECTED code=%d word1=%u\n",v,w);rc=1;goto fine;}
 if(!strcmp(op,"create")){
  na=rl(a,sizeof a);nb=rl(b,sizeof b);
  if(!valid(a,na)){rc=3;puts("PIN_INVALID");goto fine;}
  if(na!=nb||memcmp(a,b,na)){rc=3;puts("PIN_MISMATCH");goto fine;}
  int e=enroll(uid,0,0,0,0,a,na,hn,&nl);if(e){printf("PIN_NOT_CREATED code=%d\n",e);goto fine;}
 }else if(!strcmp(op,"change")){
  if((hl=readh(h))<=0){puts("HANDLE_UNAVAILABLE");rc=5;goto fine;}
  na=rl(a,sizeof a);nb=rl(b,sizeof b);nc=rl(c,sizeof c);
  if(!valid(a,na)||!valid(b,nb)){rc=3;puts("PIN_INVALID");goto fine;}
  if(nb!=nc||memcmp(b,c,nb)){rc=3;puts("PIN_MISMATCH");goto fine;}
  int v=verify(uid,h,hl,a,na,&w);if(v){printf("PIN_REJECTED code=%d word1=%u\n",v,w);goto fine;}
  int e=enroll(uid,h,hl,a,na,b,nb,hn,&nl);if(e){printf("PIN_REJECTED code=%d\n",e);goto fine;}
 }else{puts("ERROR operation");rc=2;goto fine;}
 {char*np=!strcmp(op,"create")?a:b;int nn=!strcmp(op,"create")?na:nb;
  if(verify(uid,hn,nl,np,nn,&w)){puts("PIN_NEW_NOT_VERIFIED");rc=7;goto fine;}}
 if(!writeh(hn,nl)){puts("ERROR write");rc=6;goto fine;}
 puts(!strcmp(op,"create")?"PIN_CREATED":"PIN_CHANGED");rc=0;
fine:memset(a,0,sizeof a);memset(b,0,sizeof b);memset(c,0,sizeof c);memset(h,0,sizeof h);memset(hn,0,sizeof hn);km_close();return rc;}
