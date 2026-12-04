/* At boot: keymaster64 HMAC key agreement with itself as the only party (configure, get params, compute). */
#include "kmcommon.h"
int main(void){int e=km_open();if(e){printf("KM_OPEN_FAILED %d\n",e);return 1;}
 uint32_t q[64];static unsigned char r[1024];int s;
 memset(q,0,sizeof q);q[0]=0x116;q[1]=12;q[2]=3;q[3]=0x300002c1;q[6]=0x300002c2;q[9]=0x300002ce;s=km(q,48,r,1024);printf("KM_CONFIGURE %d\n",s);
 memset(q,0,sizeof q);q[0]=0x20e;s=km(q,4,r,1024);printf("KM_GET_PARAMS %d\n",s);if(s){km_close();return 2;}
 unsigned char par[64];memcpy(par,r+4,64);memset(q,0,sizeof q);q[0]=0x20f;q[1]=12;q[2]=1;memcpy(&q[3],par,64);s=km(q,76,r,1024);printf("KM_COMPUTE %d\n",s);
 km_close();if(s)return 3;puts("KM_AGREEMENT_OK");return 0;}
