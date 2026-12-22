#include "arcade_country_caption.h"
#include <user/paths.h>
#include <algorithm>
#include <chrono>
#include <cstring>
#include <fstream>
#include <vector>

namespace
{
using Clock=std::chrono::steady_clock;
std::atomic<bool> packed{false}, visible{false};
struct Cell { unsigned x, y, first, ink; };
// BC3 block-aligned crops of the original mat_worldmap_en_001, in
// the game's index order. The unused rows of _002 keep stage labels intact.
constexpr Cell cells[9]={
    {316,400,112,114},{184,368,80,82},{0,368,72,75},{0,432,120,124},
    {0,400,88,91},{360,368,104,105},{168,400,108,111},{240,304,40,41},{0,304,16,16}
};
constexpr bool validCells()
{
    for(int i=0;i<9;++i){
        auto a=cells[i];
        if((a.x|a.y|a.first)%4 || a.y<288 || a.y+32>512 ||
           a.first>a.ink || a.ink>=256 || a.x+256-a.first>512) return false;
        for(int j=0;j<i;++j){
            auto b=cells[j];
            if(a.y<b.y+32 && b.y<a.y+32 && a.x<b.x+256-b.first && b.x<a.x+256-a.first) return false;
        }
    }
    return true;
}
static_assert(validCells());
bool bc3(const std::uint8_t *d, std::size_t size, unsigned width)
{
    if(!d || size!=128+512*width || std::memcmp(d,"DDS ",4) || std::memcmp(d+84,"DXT5",4))return false;
    std::uint32_t w,h;
    std::memcpy(&w,d+16,4);
    std::memcpy(&h,d+12,4);
    return w==width && h==512;
}
struct Header
{
    unsigned current=9;
    int direction=0;
    float slide=0;
    Clock::time_point began{};
    bool flagPending=false;
};
thread_local Header header;
}

void ArcadeCountryCaption::Prepare(std::uint8_t *dds, std::size_t size)
{
    if(!bc3(dds,size,512))return;
    std::vector<std::uint8_t> atlas(128+512*256);
    std::ifstream f(GetGamePath()/"ArcadeCountryNames.dds",std::ios::binary);
    if(!f.read(reinterpret_cast<char *>(atlas.data()),atlas.size()) ||
       !bc3(atlas.data(),atlas.size(),256))return;
    for(unsigned row=0;row<9;++row){
        auto c=cells[row];
        for(unsigned b=0;b<8;++b)
            std::memcpy(dds+128+((c.y/4+b)*512+c.x)*4,
                atlas.data()+128+((row*8+b)*256+c.first)*4,(256-c.first)*4);
    }
    packed=true;
}

void ArcadeCountryCaption::SetVisible(bool value)
{
    visible=value;
    if(!value){header={};marker.store({});}
}

bool ArcadeCountryCaption::Visible()
{
    return visible.load();
}

bool ArcadeCountryCaption::Layout(bool flag,Quad &q)
{
    if(!packed)return false;
    auto &h=header;
    // The globe has a separate flag draw with the same cast path. Only
    // consume the mission flag submitted immediately after the name.
    if(flag){
        if(!h.flagPending)return false;
        h.flagPending=false;
        constexpr int grid[9]={2,0,4,7,3,1,5,6,8};
        int tile=grid[h.current];
        q={294+h.slide,136,62,40,float(1+142*(tile%3)),float(1+95*(tile/3)),140,93};
        const auto pin=marker.load(std::memory_order_relaxed);
        if(pin.country==h.current)q.pin=pin;
        return true;
    }
    auto index=country.load();
    if(index>=9)return false;
    auto now=Clock::now();
    if(index!=h.current){
        h.direction=h.current==9?0:direction.load();
        h.current=index;
        h.began=now;
    }
    float left=std::max(0.f,1.f-std::chrono::duration<float>(now-h.began).count()/.145f);
    h.slide=12.f*h.direction*left*left*(3.f-2.f*left);
    h.flagPending=true;
    const auto c=cells[index];
    float w=float(256-c.ink);
    q={364+h.slide,144,w,27,float(c.x+c.ink-c.first),float(c.y),w,27};
    return true;
}
