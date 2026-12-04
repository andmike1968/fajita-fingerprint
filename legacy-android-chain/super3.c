/* Local protocol prototype: no device operations or property publication. */
#define _GNU_SOURCE
#include <sys/socket.h>
#include <sys/wait.h>
#include <sys/prctl.h>
#include <sys/syscall.h>
#include <linux/tee.h>
#include <sys/ioctl.h>
#include <grp.h>
#include <unistd.h>
#include <errno.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <fcntl.h>
#include <stdlib.h>
struct packet {uint32_t id,seq,op;};
static int reg(long fd,unsigned id,unsigned size){struct tee_ioctl_shm_alloc_data m={.size=size};unsigned long buf[32]={};struct tee_ioctl_open_session_arg *r=(void*)buf;struct tee_ioctl_buf_data b={.buf_ptr=(unsigned long)buf,.buf_len=sizeof(*r)+2*sizeof(*r->params)};if(ioctl(fd,TEE_IOC_SHM_ALLOC,&m)<0)return -1;r->num_params=2;r->params[0].attr=TEE_IOCTL_PARAM_ATTR_TYPE_VALUE_INPUT;r->params[0].a=id;r->params[1].attr=TEE_IOCTL_PARAM_ATTR_TYPE_MEMREF_INOUT;r->params[1].b=m.size;r->params[1].c=m.id;return ioctl(fd,TEE_IOC_OPEN_SESSION,&b)||r->ret;}

#include <poll.h>
#include <signal.h>
static int get(int f,void*b,unsigned n){struct pollfd p={f,POLLIN,0};return poll(&p,1,8000)==1&&recv(f,b,n,MSG_TRUNC)==n;}
#define BL "/apex/com.android.runtime/lib64/bionic/libc.so"
#define LIBS_GK "/gk:/vendor/lib64:/system/lib64:/apex/com.android.runtime/lib64:/apex/com.android.runtime/lib64/bionic"
#define LIBS_SYS "/system/lib64:/vendor/lib64:/apex/com.android.runtime/lib64:/apex/com.android.runtime/lib64/bionic"
static pid_t spawn(const char*L,const char*prog,const char*pre,const char*libs,const char*log,int c23){pid_t c=fork();if(c)return c;prctl(PR_SET_PDEATHSIG,SIGKILL);if(c23>=0&&dup2(c23,23)<0)_exit(60);int f=open(log,O_WRONLY|O_CREAT|O_APPEND,0644);if(f<0)_exit(61);dup2(f,1);dup2(f,2);if(c23>=0){syscall(SYS_close_range,3,22,0);syscall(SYS_close_range,24,~0U,0);}else syscall(SYS_close_range,3,~0U,0);setenv("LD_PRELOAD",pre,1);setenv("LD_LIBRARY_PATH",libs,1);execl(L,L,prog,(char*)0);_exit(62);}
static int alive(pid_t p){int st;if(p<=0)return 0;pid_t w=waitpid(p,&st,WNOHANG);if(w==0)return 1;if(w==p)printf("EXIT_PID=%d %s=%d\n",p,WIFEXITED(st)?"CODE":"SIGNAL",WIFEXITED(st)?WEXITSTATUS(st):WTERMSIG(st));return 0;}
int main(int argc,char**argv){setvbuf(stdout,0,_IONBF,0);if(argc!=3)return 1;int a[2],b[2],signalchan[2],st,ok=0;unsigned cmd[2]={0x101,2},v[6],id=0;pid_t h=-1,g=-1;if(socketpair(AF_UNIX,SOCK_SEQPACKET,0,signalchan)||socketpair(AF_UNIX,SOCK_SEQPACKET,0,a)||socketpair(AF_UNIX,SOCK_SEQPACKET,0,b))return 2;pid_t p=fork();if(p<0)return 3;if(!p){if(prctl(PR_SET_PDEATHSIG,SIGKILL)||dup2(a[1],20)<0||dup2(b[1],21)<0||dup2(signalchan[1],22)<0||syscall(SYS_close_range,3,19,0)||syscall(SYS_close_range,23,~0U,0))_exit(4);execv(argv[1],argv+1);_exit(5);}close(a[1]);close(b[1]);close(signalchan[1]);int t=open("/dev/teepriv0",O_RDWR|O_CLOEXEC);if(t<0||reg(t,8192,25600)||reg(t,12288,20480))goto end;puts("LINUX_REGISTERED_PAIR");if(!get(a[0],&id,4)||id!=8192||!get(b[0],&id,4)||id!=12288)goto end;puts("DAEMON_UID1000_BOTH_CONNECTED");if(send(a[0],cmd,sizeof(cmd),MSG_NOSIGNAL)!=sizeof(cmd)||!get(a[0],v,sizeof(v)))goto end;if(v[0]!=257||v[1]!=2||v[2]||v[3]!=32768||v[4]!=64)goto end;puts("ORIGINAL_RPMB_GEOMETRY_MATCH");unsigned rd=0x202,match=0;if(send(b[0],&rd,4,MSG_NOSIGNAL)!=4||!get(b[0],&match,4))goto end;printf("SSD_CHECK=%u (1=equal to the substitute copy, expected different with the real partition)\n",match);unsigned event=0;if(!get(signalchan[0],&event,4)||event!=0x52445931||kill(p,0))goto end;puts("DAEMON_SIGNAL_AND_BOTH_CHECKS_MATCH");
h=spawn(argv[1],"/system/bin/hwservicemanager","/gk/sefake.so:"BL,LIBS_SYS,"/scratch/hsm.log",-1);sleep(2);if(!alive(h)){puts("HSM_DIED");goto end;}puts("HSM_ALIVE");
int ch[2];if(socketpair(AF_UNIX,SOCK_SEQPACKET,0,ch))goto end;g=spawn(argv[1],"/vendor/bin/hw/android.hardware.gatekeeper@1.0-service-qti","/gk/relay2.so:/gk/propfake.so:"BL,LIBS_GK,"/scratch/gk.log",ch[1]);close(ch[1]);if(send(ch[0],&event,4,MSG_NOSIGNAL)!=4)goto end;puts("GK_SERVICE_STARTED");
int rc=-1;for(int i=0;i<10&&rc!=0;i++){sleep(1);if(!alive(g)){puts("GK_SERVICE_EXITED");g=-1;break;}pid_t c=spawn(argv[1],"/gk/ping","/gk/propfake.so:"BL,LIBS_SYS,"/scratch/ping.log",-1);rc=-2;for(int j=0;j<60;j++){if(waitpid(c,&st,WNOHANG)==c){rc=WIFEXITED(st)?WEXITSTATUS(st):128+WTERMSIG(st);c=-1;break;}usleep(100000);}if(c>0){kill(c,SIGKILL);waitpid(c,&st,0);}printf("PING_TRY=%d RC=%d\n",i,rc);}
if(rc==0){puts("GATEKEEPER_REGISTERED_AND_PING_OK");puts("CHAIN_RUNNING");for(;;){sleep(5);if(!alive(g)){puts("GK_SERVICE_EXITED");g=-1;break;}if(!alive(h)){puts("HSM_EXITED");h=-1;break;}if(!alive(p)){puts("DAEMON_EXITED");p=-1;break;}}}
end:if(p<0)p=0;if(g>0){kill(g,SIGKILL);waitpid(g,&st,0);}if(h>0){kill(h,SIGKILL);waitpid(h,&st,0);}kill(p,SIGKILL);waitpid(p,&st,0);return !ok;}
