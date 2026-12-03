// Checks the fingerprint PIN ONCE with Gatekeeper (challenge 0). Prints only the result, never the PIN.
#include "gktoken.cc"
int main(){setvbuf(stdout,0,_IONBF,0);unsigned char hat[69];int r=gk_token(0,hat);memset(hat,0,sizeof hat);puts(r==0?"PIN_OK":"PIN_REJECTED");return r==0?0:1;}
