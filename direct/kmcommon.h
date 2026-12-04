/* Direct session with keymaster64 (Keymaster + Gatekeeper inside QSEE), no Android userspace.
   Protocol (API 4.0 flat Gatekeeper, HMAC sharing with a single party) from Henry Hiles,
   libfprint goodixqsee driver, GPL-2.0: https://gitlab.freedesktop.org/Henry-Hiles/libfprint */
#include <linux/tee.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <fcntl.h>
#include <unistd.h>
#include <string.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
static int kfd=-1,kid,ksess;static unsigned char*kva;
static int km(const void*req,unsigned len,void*rsp,unsigned rl){struct{struct tee_ioctl_invoke_arg a;struct tee_ioctl_param p[2];}v;memset(&v,0,sizeof v);
 memset(kva,0,4096);memcpy(kva,req,len);v.a.session=ksess;v.a.num_params=2;
 v.p[0].attr=TEE_IOCTL_PARAM_ATTR_TYPE_MEMREF_INPUT;v.p[0].b=len;v.p[0].c=kid;
 v.p[1].attr=TEE_IOCTL_PARAM_ATTR_TYPE_MEMREF_OUTPUT;v.p[1].a=2048;v.p[1].b=rl;v.p[1].c=kid;
 struct tee_ioctl_buf_data b={(uintptr_t)&v,sizeof v};if(ioctl(kfd,TEE_IOC_INVOKE,&b))return -99999;
 memcpy(rsp,kva+2048,rl);memset(kva,0,4096);int32_t s;memcpy(&s,rsp,4);return s;}
static int km_open(void){kfd=open("/dev/tee0",O_RDWR|O_CLOEXEC);if(kfd<0)return -1;
 struct tee_ioctl_shm_alloc_data d={.size=4096};int f=ioctl(kfd,TEE_IOC_SHM_ALLOC,&d);if(f<0)return -2;kid=d.id;kva=mmap(0,4096,PROT_READ|PROT_WRITE,MAP_SHARED,f,0);if(kva==MAP_FAILED)return -3;
 strcpy((char*)kva,"keymaster64");struct{struct tee_ioctl_open_session_arg a;struct tee_ioctl_param p[1];}o;memset(&o,0,sizeof o);o.a.num_params=1;
 o.p[0].attr=TEE_IOCTL_PARAM_ATTR_TYPE_MEMREF_INPUT;o.p[0].b=12;o.p[0].c=kid;struct tee_ioctl_buf_data ob={(uintptr_t)&o,sizeof o};
 if(ioctl(kfd,TEE_IOC_OPEN_SESSION,&ob)||o.a.ret)return -4;ksess=o.a.session;return 0;}
static void km_close(void){struct tee_ioctl_close_session_arg c={.session=ksess};ioctl(kfd,TEE_IOC_CLOSE_SESSION,&c);close(kfd);kfd=-1;}
static void gk_hello(void){uint32_t q[8]={0};unsigned char r[64];q[0]=0x200;km(q,4,r,64);q[0]=0x207;q[1]=4;q[2]=5;q[3]=4;q[4]=5;km(q,24,r,64);}
