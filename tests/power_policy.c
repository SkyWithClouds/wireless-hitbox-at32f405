#include "power_policy.h"
#undef NDEBUG
#include <assert.h>
int main(void)
{
    for(unsigned state=0;state<8;++state){
        bool main_present=state&1, unplugged=state&2, console_mode=state&4;
        assert(j1_can_attach(main_present,unplugged)==(state==1 || state==5));
        assert(j2_can_power(main_present,unplugged,console_mode)==(state==5));
    }
    return 0;
}
