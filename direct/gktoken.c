/* gk_token() without Android services: verifies the PIN directly with Gatekeeper in keymaster64 and
   returns the 69-byte hardware auth token for the Goodix enroll challenge. Protocol from Henry Hiles (GPL-2.0). */
#include <linux/tee.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <fcntl.h>
#include <unistd.h>
#include <string.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <termios.h>
#include <errno.h>
static int readpin(char*buf,size_t cap){struct termios o,n;int t=tcgetattr(0,&o)==0;if(t)tcflush(0,TCIFLUSH);fputs("Fingerprint PIN: ",stdout);fflush(stdout);if(t){n=o;n.c_lflag&=~ECHO;tcsetattr(0,TCSANOW,&n);}size_t i=0;char c;while(read(0,&c,1)==1&&c!='\n'&&c!='\r'){if(i+1<cap)buf[i++]=c;}buf[i]=0;if(t)tcsetattr(0,TCSANOW,&o);puts("");return (int)i;}
static uint32_t gkuid(void){int f=open("/run/gk-pin/gk-uid",O_RDONLY);char b[16]={0};if(f>=0){if(read(f,b,15)<0){}close(f);}return (uint32_t)strtoul(b,0,10);}
static int kfd=-1,kid,ksess;static unsigned char*kva;
static int km(const void*req,unsigned len,void*rsp,unsigned rl){struct{struct tee_ioctl_invoke_arg a;struct tee_ioctl_param p[2];}v;memset(&v,0,sizeof v);
 memset(kva,0,4096);memcpy(kva,req,len);v.a.session=ksess;v.a.num_params=2;
 v.p[0].attr=TEE_IOCTL_PARAM_ATTR_TYPE_MEMREF_INPUT;v.p[0].b=len;v.p[0].c=kid;
 v.p[1].attr=TEE_IOCTL_PARAM_ATTR_TYPE_MEMREF_OUTPUT;v.p[1].a=2048;v.p[1].b=rl;v.p[1].c=kid;
 struct tee_ioctl_buf_data b={(uintptr_t)&v,sizeof v};if(ioctl(kfd,TEE_IOC_INVOKE,&b))return -99999;
 memcpy(rsp,kva+2048,rl);int32_t s;memcpy(&s,rsp,4);return s;}
static int km_open(void){kfd=open("/dev/tee0",O_RDWR|O_CLOEXEC);if(kfd<0)return -1;
 struct tee_ioctl_shm_alloc_data d={.size=4096};int f=ioctl(kfd,TEE_IOC_SHM_ALLOC,&d);if(f<0)return -2;kid=d.id;kva=mmap(0,4096,PROT_READ|PROT_WRITE,MAP_SHARED,f,0);if(kva==MAP_FAILED)return -3;
 strcpy((char*)kva,"keymaster64");struct{struct tee_ioctl_open_session_arg a;struct tee_ioctl_param p[1];}o;memset(&o,0,sizeof o);o.a.num_params=1;
 o.p[0].attr=TEE_IOCTL_PARAM_ATTR_TYPE_MEMREF_INPUT;o.p[0].b=12;o.p[0].c=kid;struct tee_ioctl_buf_data ob={(uintptr_t)&o,sizeof o};
 if(ioctl(kfd,TEE_IOC_OPEN_SESSION,&ob)||o.a.ret)return -4;ksess=o.a.session;return 0;}
static void km_close(void){struct tee_ioctl_close_session_arg c={.session=ksess};ioctl(kfd,TEE_IOC_CLOSE_SESSION,&c);close(kfd);kfd=-1;}
int gk_token(unsigned long long ch,unsigned char*hat){
 unsigned char handle[256];int f=open("/run/gk-pin/h.bin",O_RDONLY);int hl=f<0?-1:read(f,handle,sizeof handle);if(f>=0)close(f);
 if(hl<=0){puts("HANDLE_UNAVAILABLE");return -2;}
 int e=km_open();if(e){printf("GK_DIRECT_OPEN_FAILED %d\n",e);return -1;}
 char pin[32]={0};int np=readpin(pin,sizeof pin);int ok=np>=4&&np<=16;for(int i=0;i<np;i++)if(pin[i]<'0'||pin[i]>'9')ok=0;
 if(!ok){memset(pin,0,sizeof pin);km_close();puts("PIN_INVALID: no request sent to Gatekeeper");return -3;}
 static unsigned char req[512],r[2048];uint32_t*H=(uint32_t*)req,*R=(uint32_t*)r;
 memset(req,0,sizeof req);H[0]=0x200;km(req,4,r,64);H[0]=0x207;H[1]=4;H[2]=5;H[3]=4;H[4]=5;km(req,24,r,64);
 memset(req,0,sizeof req);H[0]=0x1002;H[1]=gkuid();memcpy(req+8,&ch,8);H[4]=32;H[5]=hl;memcpy(req+32,handle,hl);H[6]=32+hl;H[7]=np;memcpy(req+32+hl,pin,np);
 int s=km(req,32+hl+np,r,sizeof r);memset(pin,0,sizeof pin);memset(req,0,sizeof req);
 unsigned tl=(s==0)?R[2]:0;int echo=s==0&&tl>=69&&R[1]+69<=sizeof r&&memcmp(r+R[1]+1,&ch,8)==0;
 printf("GK_DIRECT_VERIFY status=%d token_len=%u challenge_echo=%d handle_len=%d\n",s,tl,echo,hl);
 if(echo)memcpy(hat,r+R[1],69);memset(r,0,sizeof r);km_close();return echo?0:-4;}
