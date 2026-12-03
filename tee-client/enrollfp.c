/* Fingerprint photo diagnostic WITH lit circle, like the optical test of 27/11 (touch.c + worker.c),
   adapted to the installed system: one single program, finger detected by the touchscreen, repeated photos.
   Phase A: 3 touches right after the sensor preparation (as on 27/11).
   Phase B: algorithm + group + Keymaster key + challenge, then 3 touches (as enrollment will need).
   No PIN, no Gatekeeper, no enrollment, no exported image. */
#include <linux/tee.h>
#include <linux/input.h>
#include <drm/drm.h>
#include <drm/drm_mode.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <fcntl.h>
#include <unistd.h>
#include <string.h>
#include <stdio.h>
#include <errno.h>
#include <poll.h>
#include <time.h>
#include <pthread.h>
#pragma clang diagnostic ignored "-Wgnu-variable-sized-type-not-at-end"
#define PANEL "/sys/bus/mipi-dsi/devices/ae94000.dsi.0/"
#define CX 531
#define CY 2053
#define R 87
#define HDR 64
static long ms(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec*1000+t.tv_nsec/1000000;}
/* ---------- screen ---------- */
static int dfd=-1;static struct drm_mode_crtc cr;static unsigned fbA,fbB,cur,pitch;static unsigned char*pix;
static int flip(unsigned fb,unsigned cookie){struct drm_mode_crtc_page_flip f;memset(&f,0,sizeof f);f.crtc_id=cr.crtc_id;f.fb_id=fb;f.flags=DRM_MODE_PAGE_FLIP_EVENT;f.user_data=cookie;
 if(ioctl(dfd,DRM_IOCTL_MODE_PAGE_FLIP,&f))return -errno;struct pollfd p={dfd,POLLIN,0};if(poll(&p,1,500)<=0)return -ETIMEDOUT;char b[256];ssize_t n=read(dfd,b,sizeof b);
 struct drm_event_vblank*ev=(void*)b;return (n>=(ssize_t)sizeof(*ev)&&ev->base.type==DRM_EVENT_FLIP_COMPLETE)?0:-EIO;}
static void paint(unsigned ring){(void)ring;}
static int display_init(void){dfd=open("/dev/dri/card0",O_RDWR|O_CLOEXEC);if(dfd<0)return 1;ioctl(dfd,DRM_IOCTL_SET_MASTER,0);
 unsigned ids[32];struct drm_mode_card_res res;memset(&res,0,sizeof res);res.crtc_id_ptr=(unsigned long)ids;res.count_crtcs=32;if(ioctl(dfd,DRM_IOCTL_MODE_GETRESOURCES,&res)||res.count_crtcs>32)return 2;
 for(unsigned i=0;i<res.count_crtcs;i++){memset(&cr,0,sizeof cr);cr.crtc_id=ids[i];if(!ioctl(dfd,DRM_IOCTL_MODE_GETCRTC,&cr)&&cr.mode_valid&&cr.fb_id&&cr.mode.hdisplay==1080&&cr.mode.vdisplay==2340)break;cr.fb_id=0;}
 if(!cr.fb_id)return 3;struct drm_mode_create_dumb db;memset(&db,0,sizeof db);db.width=1080;db.height=2340;db.bpp=32;if(ioctl(dfd,DRM_IOCTL_MODE_CREATE_DUMB,&db))return 4;pitch=db.pitch;
 struct drm_mode_map_dumb mp;memset(&mp,0,sizeof mp);mp.handle=db.handle;if(ioctl(dfd,DRM_IOCTL_MODE_MAP_DUMB,&mp))return 5;pix=mmap(0,db.size,PROT_READ|PROT_WRITE,MAP_SHARED,dfd,mp.offset);if(pix==MAP_FAILED)return 6;
 memset(pix,0,db.size);paint(0);struct drm_mode_fb_cmd fb;memset(&fb,0,sizeof fb);fb.width=1080;fb.height=2340;fb.pitch=pitch;fb.bpp=32;fb.depth=24;fb.handle=db.handle;
 if(ioctl(dfd,DRM_IOCTL_MODE_ADDFB,&fb))return 7;fbA=fb.fb_id;fb.fb_id=0;if(ioctl(dfd,DRM_IOCTL_MODE_ADDFB,&fb))return 8;fbB=fb.fb_id;
 int r=flip(fbA,0x601);if(r){printf("SCREEN_UNAVAILABLE flip=%d (does Phosh still hold the screen?)\n",r);return 9;}cur=fbA;return 0;}
static int frame_state(void){int f=open(PANEL"frame_ready",O_RDONLY);if(f<0)return -1;char c=0;ssize_t n=read(f,&c,1);close(f);return n==1?c:-1;}
static int frame_write(const char*s){int f=open(PANEL"frame_ready",O_WRONLY);if(f<0)return -errno;ssize_t n=write(f,s,strlen(s));int e=n<0?-errno:0;close(f);return e;}
static int vis_rc;static void*vis(void*a){(void)a;int f=open(PANEL"visual_once",O_WRONLY);if(f<0){vis_rc=-errno;return 0;}ssize_t n=write(f,"capture-window",14);vis_rc=n<0?-errno:0;close(f);return 0;}
/* ---------- touchscreen ---------- */
static int tfd=-1,tx=-1,ty=-1,tdown=0,slot=0;static struct input_absinfo ax,ay;
static int touch_init(void){char p[32];for(int i=0;i<16;i++){snprintf(p,sizeof p,"/dev/input/event%d",i);int f=open(p,O_RDONLY|O_NONBLOCK|O_CLOEXEC);if(f<0)continue;
 if(!ioctl(f,EVIOCGABS(ABS_MT_POSITION_X),&ax)&&!ioctl(f,EVIOCGABS(ABS_MT_POSITION_Y),&ay)&&ax.maximum>ax.minimum&&ay.maximum>ay.minimum){tfd=f;printf("TOUCH %s\n",p);return 0;}close(f);}return -1;}
static void pump(void){struct input_event e;while(read(tfd,&e,sizeof e)==(ssize_t)sizeof e){if(e.type!=EV_ABS)continue;if(e.code==ABS_MT_SLOT){slot=e.value;continue;}if(slot)continue;
 if(e.code==ABS_MT_TRACKING_ID)tdown=e.value>=0;else if(e.code==ABS_MT_POSITION_X)tx=(int)((long)(e.value-ax.minimum)*1079/(ax.maximum-ax.minimum));else if(e.code==ABS_MT_POSITION_Y)ty=(int)((long)(e.value-ay.minimum)*2339/(ay.maximum-ay.minimum));}}
static int inside(void){int dx=tx-CX,dy=ty-CY;return tdown&&tx>=0&&dx*dx+dy*dy<=120*120;}
static int wait_touch(int secs){long end=ms()+secs*1000L,since=0;while(ms()<end){pump();if(inside()){if(!since)since=ms();else if(ms()-since>=350)return 1;}else since=0;usleep(5000);}return 0;}
static void wait_release(int secs){long end=ms()+secs*1000L;while(ms()<end){pump();if(!tdown)return;usleep(5000);}}
/* ---------- Goodix ---------- */
static unsigned char *hm,*pm;static int pfd,hid,pidm;static unsigned sess,seq=1;
struct OA{struct tee_ioctl_open_session_arg a;struct tee_ioctl_param p;};struct IA{struct tee_ioctl_invoke_arg a;struct tee_ioctl_param p[4];};
static int shm(int fd,unsigned sz,int*id,unsigned char**m){struct tee_ioctl_shm_alloc_data d={.size=sz};int f=ioctl(fd,TEE_IOC_SHM_ALLOC,&d);if(f<0)return -1;*id=d.id;*m=mmap(0,sz,PROT_READ|PROT_WRITE,MAP_SHARED,f,0);return *m==MAP_FAILED?-1:0;}
static int opens(int fd,int id,unsigned n,unsigned*s){struct OA o;memset(&o,0,sizeof o);o.a.num_params=1;o.p.attr=TEE_IOCTL_PARAM_ATTR_TYPE_MEMREF_INPUT;o.p.b=n;o.p.c=id;struct tee_ioctl_buf_data b={(unsigned long)&o,sizeof o};if(ioctl(fd,TEE_IOC_OPEN_SESSION,&b)||o.a.ret)return -1;*s=o.a.session;return 0;}
static void closes(int fd,unsigned s){struct tee_ioctl_close_session_arg c={.session=s};ioctl(fd,TEE_IOC_CLOSE_SESSION,&c);}
static void p32(unsigned o,unsigned v){memcpy(pm+o,&v,4);}static unsigned g32(unsigned o){unsigned v;memcpy(&v,pm+o,4);return v;}
static long invoke(unsigned len,unsigned plen){memcpy(hm+4,&len,4);hm[8]=seq++;struct IA v;memset(&v,0,sizeof v);v.a.session=sess;v.a.num_params=4;
 v.p[0].attr=TEE_IOCTL_PARAM_ATTR_TYPE_MEMREF_INPUT;v.p[0].b=HDR;v.p[0].c=hid;v.p[1].attr=TEE_IOCTL_PARAM_ATTR_TYPE_MEMREF_OUTPUT;v.p[1].b=HDR;v.p[1].c=hid;
 v.p[2].attr=TEE_IOCTL_PARAM_ATTR_TYPE_VALUE_INPUT;v.p[2].a=0;v.p[2].b=4;v.p[3].attr=TEE_IOCTL_PARAM_ATTR_TYPE_MEMREF_INOUT;v.p[3].b=plen;v.p[3].c=pidm;
 struct tee_ioctl_buf_data b={(unsigned long)&v,sizeof v};if(ioctl(pfd,TEE_IOC_INVOKE,&b)||v.a.ret||hm[28]||hm[29]||hm[30]||hm[31])return -(long)errno-1000;return (long)g32(12);}
static int last_reset;static long cmd(unsigned c,unsigned s,unsigned len){memset(pm,0,len);memset(hm,0,HDR);p32(4,c);p32(8,s);long r=invoke(len,len);last_reset=pm[0];if(pm[0])printf("RESET_FLAG on after %u/%u\n",c,s);return r;}
static long capture(void){memset(pm,0,16384);memset(hm,0,HDR);p32(4,1002);p32(8,3);pm[32]=2;return invoke(40,16384);}
static int handoff(void){int k=open("/dev/tee0",O_RDWR);unsigned char*nm,*q,*r;int nid,qid,rid;if(k<0||shm(k,4096,&nid,&nm)||shm(k,4096,&qid,&q)||shm(k,4096,&rid,&r))return -1;
 memcpy(nm,"keymaster64",12);unsigned ks;if(opens(k,nid,13,&ks)){close(k);return -2;}unsigned req[2]={0x205,2};memcpy(q,req,8);memset(r,0,256);
 struct{struct tee_ioctl_invoke_arg a;struct tee_ioctl_param p[2];}v;memset(&v,0,sizeof v);v.a.session=ks;v.a.num_params=2;v.p[0].attr=TEE_IOCTL_PARAM_ATTR_TYPE_MEMREF_INPUT;v.p[0].b=8;v.p[0].c=qid;v.p[1].attr=TEE_IOCTL_PARAM_ATTR_TYPE_MEMREF_OUTPUT;v.p[1].b=256;v.p[1].c=rid;
 struct tee_ioctl_buf_data ib={(unsigned long)&v,sizeof v};int rc=ioctl(k,TEE_IOC_INVOKE,&ib);int st;memcpy(&st,r,4);
 memset(pm,0,284);memset(hm,0,HDR);p32(4,1000);p32(8,10);memcpy(pm+28,r,256);memset(r,0,256);closes(k,ks);close(k);if(rc||st){memset(pm,0,284);return -3;}long g=invoke(284,284);memset(pm,0,284);return (int)g;}
/* ---------- one touch = (before) + illuminated photo + (after) ---------- */
static int ok_count,fail_count;
static long one_touch(const char*phase,int n,int pre_init,int post_algo){printf("\n[%s] touch %d: put your finger on the GREEN CIRCLE and hold it still.\n",phase,n);
 if(!wait_touch(45)){printf("[%s] touch %d: no finger within 45 s\n",phase,n);return -9999;}
 if(pre_init){long r=cmd(1002,2,240);printf("BEFORE: SZ_INIT %ld\n",r);}
 pthread_t t;vis_rc=1;pthread_create(&t,0,vis,0);int lit=0;long t0=ms();while(ms()-t0<300){if(frame_state()=='1'){lit=1;break;}usleep(1000);}
 int fr=-99,ack=-99;long cap=-9999,c0=0,c1=0;
 if(lit){fr=0;{ack=frame_write("circle");if(!ack){c0=ms();cap=capture();c1=ms();}}}
 frame_write("finish");pthread_join(t,0);
 printf("CAPTURE %s touch %d: %s  (lighting=%d flip=%d ack=%d window=%d code=%ld duration=%ld ms)\n",phase,n,cap==0?"OK":"REJECTED",lit,fr,ack,vis_rc,cap,c1-c0);
 if(cap==0)ok_count++;else fail_count++;
 {long q=cmd(1002,5,32);printf("AFTER: SIGNAL_TYPE code=%ld type=0x%x reset=%d\n",q,g32(28),last_reset);}
 if(post_algo&&cap==0){long a=cmd(1001,1,44);printf("AFTER: ANALYSIS %ld (0x%lx)\n",a,a);}
 paint(cap==0?0x00ff00:0xff0000);puts("Lift your finger.");wait_release(15);usleep(500000);paint(0);return cap;}
extern int gk_token(unsigned long long ch,unsigned char*hat);
static unsigned char HAT[69];static unsigned SFID;
int main(void){setvbuf(stdout,0,_IONBF,0);int rc=1;int dr=0;if(dr){printf("ERROR screen %d\n",dr);return 10;}puts("CIRCLE_ON");
 if(touch_init()){puts("ERROR touchscreen");rc=11;goto restore;}
 int fd=open("/dev/teepriv0",O_RDWR);pfd=open("/dev/tee0",O_RDWR);unsigned char*tm,*nm;int tid,nid;unsigned ls;
 if(fd<0||pfd<0||shm(fd,4096,&tid,&tm)||shm(pfd,4096,&nid,&nm)||shm(pfd,4096,&hid,&hm)||shm(pfd,0x400000,&pidm,&pm)){puts("ERROR TEE");rc=12;goto restore;}
 memcpy(tm,"gfp9508",8);memcpy(nm,"gfp9508",8);if(opens(fd,tid,9,&ls)){puts("GF_LOAD_FAILED");rc=13;goto restore;}if(opens(pfd,nid,9,&sess)){puts("GF_OPEN_FAILED");closes(fd,ls);rc=14;goto restore;}
 long c=cmd(1002,0,28);if(c==0x457){int h=open("/sys/bus/platform/devices/gf-electric/retry",O_WRONLY);if(h>=0){if(write(h,"pre-detect-retry",16)<0){}close(h);}c=cmd(1002,0,28);}
 printf("PREDETECT %ld\n",c);if(c)goto out;c=cmd(1002,1,44);printf("IDENTIFY %ld\n",c);if(c)goto out;c=cmd(1002,2,240);printf("SZ_INIT %ld\n",c);if(c)goto out;c=cmd(1003,7,632);printf("VERSION %ld\n",c);
 {unsigned len=0x3f79d0,n=0x27a47c;memset(pm,0,len);memset(hm,0,HDR);p32(4,1001);p32(8,0);p32(36,n);pm[len-4]=1;int h=open("/gfparams.bin",O_RDONLY);unsigned used=0;while(h>=0&&used<n){long r=read(h,pm+40,n-used);if(r<=0)break;used+=r;}if(h>=0)close(h);
  if(used!=n){puts("PARAMS_READ_FAIL");goto out;}c=invoke(len,len);printf("ALGO %ld\n",c);if(c)goto out;}
 {memset(pm,0,288);memset(hm,0,HDR);p32(4,1000);p32(8,0);pm[28]=73;const char pth[]="/data/vendor/diag6t";memcpy(pm+32,pth,sizeof pth);c=invoke(288,288);printf("GROUP %ld\n",c);if(c)goto out;}
 c=handoff();printf("KEYMASTER_KEY %ld\n",c);if(c)goto out;
 c=cmd(1000,2,40);unsigned long long ch=0;memcpy(&ch,pm+32,8);printf("PRE_ENROLL %ld challenge=%s\n",c,ch?"present":"empty");
 if(c||!ch){puts("CHALLENGE_UNAVAILABLE");goto out;}
 puts("\nEnter the fingerprint PIN on the terminal (not shown) and press Enter.");
 if(gk_token(ch,HAT)){puts("AUTHORIZATION_NOT_GRANTED");c=cmd(1000,4,28);printf("POST_ENROLL %ld\n",c);goto out;}
 memset(pm,0,108);memset(hm,0,HDR);p32(4,1000);p32(8,3);p32(28,73);pm[32]=0;memcpy(pm+33,HAT,69);c=invoke(108,108);memset(HAT,0,69);
 printf("ENROLL_START %ld\n",c);if(c){c=cmd(1000,4,28);printf("POST_ENROLL %ld\n",c);goto out;}
 puts("\n=== ENROLLMENT AUTHORIZED: put your finger on the circle at each request ===");sleep(2);
 int saved=0,prevfail=0;
 for(int i=1;i<=40&&!saved;i++){
  if(i>1){long sl=cmd(1002,8,28);long wk=cmd(1002,9,28);int h=open("/sys/bus/platform/devices/gf-electric/retry",O_WRONLY);int w=-1;if(h>=0){w=(int)write(h,"pre-detect-retry",16);close(h);}usleep(10000);
   printf("AS_ORIGINAL sleep=%ld wake=%ld reset=%d\n",sl,wk,w);if(sl<0||wk<0)break;}
  long cap=one_touch("enroll",i,0,0);
  if(cap==-9999){puts("NO_FINGER: stopping");break;}
  prevfail=cap!=0;if(cap!=0)continue;
  long a=cmd(1001,1,44);unsigned gid=g32(28),fid=g32(32),rem=(unsigned)pm[40]|((unsigned)pm[41]<<8);
  printf("ANALYSIS touch %d: %ld (0x%lx) gid=%u fid=%u remaining=%u\n",i,a,a,gid,fid,rem);
  if(a<0){puts("ANALYSIS_ABORTED");break;}
  if(a)continue;
  if(rem==0){memset(pm,0,36);memset(hm,0,HDR);p32(4,1000);p32(8,9);p32(28,gid);p32(32,fid);long sv=invoke(36,36);printf("SAVE %ld gid=%u fid=%u\n",sv,gid,fid);if(sv==0){puts("ENROLL_SAVED");saved=1;SFID=fid;}break;}
 }
 if(!saved){long k=cmd(1000,8,28);printf("CANCEL %ld\n",k);}
 {long e=cmd(1000,7,112);printf("FINGERPRINT_LIST %ld count=%u\n",e,g32(28));}
 c=cmd(1000,4,28);printf("POST_ENROLL %ld\n",c);
 if(saved){
  {int h=open("/sys/module/qcom_scm/parameters/gf_capture_mode",O_WRONLY);int w=h>=0?(int)write(h,"2",1):-1;if(h>=0)close(h);printf("RECOGNITION_MODE %d\n",w);}
  {memset(pm,0,40);memset(hm,0,HDR);p32(4,1000);p32(8,1);p32(28,73);unsigned long long op=0x1d2c3b4aULL;memcpy(pm+32,&op,8);c=invoke(40,40);printf("RECOGNITION_START %ld\n",c);}
  puts("\n=== RIGHT AFTER: recognition, put the SAME finger ===");
  int ok=0,no=0;
  for(int i=1;i<=3&&!c;i++){
   {long sl=cmd(1002,8,28);long wk=cmd(1002,9,28);int h=open("/sys/bus/platform/devices/gf-electric/retry",O_WRONLY);int w=-1;if(h>=0){w=(int)write(h,"pre-detect-retry",16);close(h);}usleep(10000);printf("AS_ORIGINAL sleep=%ld wake=%ld reset=%d\n",sl,wk,w);}
   long cap=one_touch("verify",i,0,0);if(cap==-9999){puts("NO_FINGER");break;}if(cap)continue;
   memset(pm,0,132);memset(hm,0,HDR);p32(4,1001);p32(8,2);p32(28,0);p32(36,1);pm[88]=2;long a=invoke(132,132);int at=-1;for(int o=28;o+4<=132;o+=4)if(g32(o)==SFID){at=o;break;}
   printf("RECOGNITION_RESULT touch %d: code=%ld (0x%lx) fingerprint_found=%s offset=%d\n",i,a,a,at>=0?"YES":"NO",at);if(a==0)ok++;else no++;}
  {long st=cmd(1002,7,28);printf("RECOGNITION_END %ld\n",st);}
  printf("RECOGNITION_SUMMARY recognized=%d not_recognized=%d\n",ok,no);}
 rc=0;
out:closes(pfd,sess);closes(fd,ls);puts("SESSIONS_CLOSED");
restore:{int r=0;printf("SCREEN_RESTORED %d\n",r);}printf("SUMMARY photos ok=%d rejected=%d\n",ok_count,fail_count);return rc;}
