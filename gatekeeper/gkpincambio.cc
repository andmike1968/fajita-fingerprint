// TEST on test user uid 1 (does NOT touch the real PIN, uid 0). Fixed test PINs, not secrets.
// 1) create PIN A  2) verify A  3) change A->B with the old PIN  4) verify B  5) verify A (must fail)
// Prints the secure identity (SID) before and after the change: if equal, the fingerprints stay valid.
#include <android/hardware/gatekeeper/1.0/IGatekeeper.h>
#include <cstdio>
#include <cstring>
#include <sys/random.h>
using namespace android::hardware::gatekeeper::V1_0;
using android::hardware::hidl_vec;
static hidl_vec<uint8_t> v(const char*s){hidl_vec<uint8_t> x;x.resize(strlen(s));memcpy(x.data(),s,strlen(s));return x;}
static int ver(const android::sp<IGatekeeper>&gk,uint32_t uid,const hidl_vec<uint8_t>&h,const char*p,unsigned long long*sid,const char*nome){
 uint64_t ch=0;getrandom(&ch,8,0);int code=-999;uint32_t tmo=0;hidl_vec<uint8_t> tok;
 auto t=gk->verify(uid,ch,h,v(p),[&](const GatekeeperResponse&r){code=(int)r.code;tmo=r.timeout;tok=r.data;});
 if(sid){*sid=0;if(tok.size()==69)memcpy(sid,tok.data()+9,8);}
 printf("%s transport_ok=%d code=%d timeout_ms=%u token_len=%zu\n",nome,(int)t.isOk(),code,tmo,tok.size());return code;}
int main(){const uint32_t uid=1;auto gk=IGatekeeper::tryGetService("default",false);if(!gk){puts("GK_NOT_FOUND");return 11;}
 hidl_vec<uint8_t> blank,h1,h2;int c=-999;
 gk->enroll(uid,blank,blank,v("13579"),[&](const GatekeeperResponse&r){c=(int)r.code;h1=r.data;});printf("CREATE_A code=%d handle_len=%zu\n",c,h1.size());if(c||!h1.size())return 12;
 unsigned long long s1=0,s2=0;if(ver(gk,uid,h1,"13579",&s1,"VERIFY_A"))return 13;
 c=-999;gk->enroll(uid,h1,v("13579"),v("24680"),[&](const GatekeeperResponse&r){c=(int)r.code;h2=r.data;});printf("CHANGE_A_B code=%d handle_len=%zu\n",c,h2.size());if(c||!h2.size())return 14;
 if(ver(gk,uid,h2,"24680",&s2,"VERIFY_B"))return 15;
 int va=ver(gk,uid,h2,"13579",nullptr,"VERIFY_A_AFTER");
 printf("SID_SAME=%d SID_NONZERO=%d A_REJECTED=%d\n",(int)(s1==s2),(int)(s1!=0),(int)(va!=0));
 c=-999;gk->deleteUser(uid,[&](const GatekeeperResponse&r){c=(int)r.code;});printf("CLEANUP_UID1 code=%d\n",c);
 return (s1==s2&&s1&&va)?0:16;}
