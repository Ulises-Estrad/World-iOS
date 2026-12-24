#include "starter_ranks.h"
#include <cassert>

int main()
{
    using namespace StarterRanks;
    Save device{},starter{};
    auto put=[](Save &save,unsigned i,uint32_t value){
        for(int k=3;k>=0;--k){ save[i+k]=uint8_t(value);value>>=8; }
    };
    for(const auto &r:inherited){
        unsigned p=table+stride*r.index;
        put(device,p,r.stage);put(starter,p,r.stage);
        put(device,p+12,r.score);put(device,p+16,r.seconds);put(device,p+20,r.rank);
        put(starter,p+16,0x45bb8000);put(starter,p+20,5);
    }
    auto clean=device;
    assert(clearInherited(clean,starter)==29 && clean==starter);
    assert(!clearInherited(clean,starter));
    // A changed score, exact time or rank means this is no longer a test record.
    for(int i=0;i<4;++i){
        unsigned p=table+stride*inherited[i].index;
        unsigned offset=i?8+i*4:0;
        device[p+offset+3]^=1;
        for(int j=0;j<24;++j)starter[p+j]=device[p+j];
    }
    device[0]=17;
    device[table+stride*inherited[4].index+5]=23;
    auto expected=starter;
    expected[0]=17;
    expected[table+stride*inherited[4].index+5]=23;
    assert(clearInherited(device,clean)==25 && device==expected);
}
