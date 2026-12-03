// Gatekeeper: verify(uid 0, challenge, handle, PIN) -> 69 B authorization. PIN read without echo, never printed.
#include <android/hardware/gatekeeper/1.0/IGatekeeper.h>
#include <termios.h>
#include <unistd.h>
#include <fcntl.h>
#include <cstdio>
#include <cstring>
#include <cstdlib>
using namespace android::hardware::gatekeeper::V1_0;
using android::hardware::hidl_vec;
static int readpin(char*buf,size_t cap){termios o{},n{};bool t=tcgetattr(0,&o)==0;if(t)tcflush(0,TCIFLUSH);fputs("Fingerprint PIN: ",stdout);fflush(stdout);if(t){n=o;n.c_lflag&=~ECHO;tcsetattr(0,TCSANOW,&n);}size_t i=0;char c;while(read(0,&c,1)==1&&c!='\n'&&c!='\r'){if(i+1<cap)buf[i++]=c;}buf[i]=0;if(t)tcsetattr(0,TCSANOW,&o);puts("");return (int)i;}
static uint32_t gkuid(){int f=open("/scratch/gk-uid",O_RDONLY);char b[16]={};if(f>=0){if(read(f,b,15)<0){}close(f);}return (uint32_t)strtoul(b,0,10);}
extern "C" int gk_token(unsigned long long ch,unsigned char*hat){
 auto gk=IGatekeeper::tryGetService("default",false);if(!gk){puts("GK_NOT_FOUND");return -1;}
 hidl_vec<uint8_t> handle;{int f=open("/scratch/h.bin",O_RDONLY);unsigned char b[256];int n=f<0?-1:read(f,b,sizeof b);if(f>=0)close(f);if(n<=0){puts("HANDLE_UNAVAILABLE");return -2;}handle.resize(n);memcpy(handle.data(),b,n);}
 char pin[32]={};int np=readpin(pin,sizeof pin);bool ok=np>=4&&np<=16;for(int i=0;i<np;i++)if(pin[i]<'0'||pin[i]>'9')ok=false;
 if(!ok){memset(pin,0,sizeof pin);puts("PIN_INVALID: no request sent to Gatekeeper");return -3;}
 hidl_vec<uint8_t> p;p.setToExternal((uint8_t*)pin,np);int vcode=-999;uint32_t tmo=0;hidl_vec<uint8_t> tok;
 auto t=gk->verify(gkuid(),ch,handle,p,[&](const GatekeeperResponse&r){vcode=(int)r.code;tmo=r.timeout;tok=r.data;});memset(pin,0,sizeof pin);
 bool echo=tok.size()==69&&memcmp(tok.data()+1,&ch,8)==0;
 printf("GK_VERIFY transport_ok=%d code=%d timeout_ms=%u token_len=%zu challenge_echo=%d\n",(int)t.isOk(),vcode,tmo,tok.size(),(int)echo);
 if(!t.isOk()||vcode!=0||!echo)return -4;memcpy(hat,tok.data(),69);return 0;}
