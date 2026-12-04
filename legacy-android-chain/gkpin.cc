// Creates the fingerprint PIN (uid 0) and verifies it immediately, ONCE each, no retry.
// The PIN is read from the terminal without echo; never printed. Prints only results and lengths.
#include <android/hardware/gatekeeper/1.0/IGatekeeper.h>
#include <termios.h>
#include <unistd.h>
#include <fcntl.h>
#include <cstdio>
#include <cstring>
#include <sys/prctl.h>
#include <sys/random.h>
using namespace android::hardware::gatekeeper::V1_0;
using android::hardware::hidl_vec;
static int readpin(const char*prompt,char*buf,size_t cap){fputs(prompt,stdout);fflush(stdout);termios o{},n{};bool t=tcgetattr(0,&o)==0;if(t){n=o;n.c_lflag&=~ECHO;tcsetattr(0,TCSANOW,&n);}size_t i=0;char c;while(read(0,&c,1)==1&&c!='\n'&&c!='\r'){if(i+1<cap)buf[i++]=c;}buf[i]=0;if(t)tcsetattr(0,TCSANOW,&o);puts("");return (int)i;}
static bool valid(const char*p,int n){if(n<4||n>16)return false;for(int i=0;i<n;i++)if(p[i]<'0'||p[i]>'9')return false;return true;}
int main(){prctl(PR_SET_DUMPABLE,0);const uint32_t uid=0;
 auto gk=IGatekeeper::tryGetService("default",false);if(!gk){puts("ERROR: Gatekeeper not found in the service registry");return 11;}
 char a[32]={},b[32]={};int na=readpin("New PIN (4 to 16 digits): ",a,sizeof a);int nb=readpin("Repeat the PIN: ",b,sizeof b);
 if(!valid(a,na)||na!=nb||memcmp(a,b,na)){memset(a,0,sizeof a);memset(b,0,sizeof b);puts("PIN invalid or the two entries differ: nothing done.");return 12;}
 memset(b,0,sizeof b);
 hidl_vec<uint8_t> blank,pin;pin.setToExternal((uint8_t*)a,na);
 int ecode=-999;hidl_vec<uint8_t> handle;
 auto t1=gk->enroll(uid,blank,blank,pin,[&](const GatekeeperResponse&r){ecode=(int)r.code;handle=r.data;});
 printf("ENROLL transport_ok=%d code=%d handle_len=%zu\n",(int)t1.isOk(),ecode,handle.size());
 if(!t1.isOk()||ecode!=0||handle.size()==0){memset(a,0,sizeof a);return 13;}
 int f=open("/scratch/pin-handle-uid0.bin",O_WRONLY|O_CREAT|O_TRUNC,0600);if(f<0||write(f,handle.data(),handle.size())!=(ssize_t)handle.size()){puts("WARNING: handle not saved");}if(f>=0){fsync(f);close(f);}
 uint64_t ch=0;getrandom(&ch,sizeof ch,0);if(!ch)ch=1;
 int vcode=-999;hidl_vec<uint8_t> tok;
 auto t2=gk->verify(uid,ch,handle,pin,[&](const GatekeeperResponse&r){vcode=(int)r.code;tok=r.data;});
 memset(a,0,sizeof a);
 bool echo=tok.size()>=9&&memcmp(tok.data()+1,&ch,8)==0;bool mac=false;if(tok.size()>=69)for(size_t i=37;i<69;i++)if(tok[i])mac=true;
 printf("VERIFY transport_ok=%d code=%d token_len=%zu challenge_echo=%d hmac_nonzero=%d\n",(int)t2.isOk(),vcode,tok.size(),(int)echo,(int)mac);
 return (t2.isOk()&&vcode==0&&tok.size()==69&&echo&&mac)?0:14;}
