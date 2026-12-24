#pragma once
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>

namespace StarterRanks
{
// Retail SYS-DATA is big endian. These rows are from the original Arcade
// starter (SHA-256 d38076bf...9e498ed2). Compare the time as raw bits.
using Save=std::array<uint8_t,43344>;
struct Record { uint32_t index,stage,score,seconds,rank; };
inline constexpr Record inherited[]={
    {1, 60090, 141496, 0x423b4115, 1},
    {4, 60040, 152330, 0x431ddc60, 0},
    {6, 61040, 281226, 0x443a71a1, 1},
    {7, 50100, 193329, 0x45bb8000, 3},
    {11, 11040, 427531, 0x4437a5d2, 0},
    {14, 10040, 144425, 0x4337ee84, 1},
    {15, 10080, 30561, 0x430b61df, 1},
    {17, 51040, 337036, 0x448ea8e7, 0},
    {20, 90040, 134104, 0x435128a5, 2},
    {24, 31040, 313908, 0x43b0f4f4, 0},
    {25, 31080, 75610, 0x4378730c, 1},
    {26, 50040, 185915, 0x43946025, 0},
    {27, 30040, 117688, 0x4369c764, 2},
    {28, 50080, 48072, 0x42988c99, 1},
    {39, 91040, 367268, 0x4468d472, 0},
    {40, 91080, 74778, 0x43889bc5, 2},
    {43, 80040, 155481, 0x43377de1, 2},
    {48, 71040, 301305, 0x43f84a47, 0},
    {49, 81040, 392897, 0x449ce129, 0},
    {50, 81080, 48414, 0x43916e03, 3},
    {51, 70040, 216518, 0x43528ffe, 0},
    {55, 21040, 332864, 0x4410f6e4, 0},
    {60, 60060, 87600, 0x4282cbc7, 2},
    {67, 20040, 177860, 0x43b839e1, 2},
    {68, 20080, 106671, 0x42fa1813, 0},
    {69, 40100, 709792, 0x45bb8000, 0},
    {71, 40040, 580667, 0x447c547e, 1},
    {73, 40080, 101004, 0x434efa8f, 0},
    {75, 60050, 101564, 0x4272cabb, 0},
};
inline constexpr unsigned table=2452, stride=64;
inline uint32_t word(const Save &s,unsigned i)
{
    return uint32_t(s[i])<<24 | uint32_t(s[i+1])<<16 | uint32_t(s[i+2])<<8 | s[i+3];
}
inline unsigned clearInherited(Save &s,const Save &starter)
{
    unsigned changed=0;
    for (const auto &r:inherited)
    {
        const unsigned row=table+r.index*stride;
        if (word(starter,row)!=r.stage || word(starter,row+12)!=0 ||
            word(starter,row+16)!=0x45bb8000 || word(starter,row+20)!=5 ||
            word(s,row)!=r.stage || word(s,row+12)!=r.score ||
            word(s,row+16)!=r.seconds || word(s,row+20)!=r.rank) continue;
        for (unsigned i=12;i<24;++i)s[row+i]=starter[row+i];
        ++changed;
    }
    return changed;
}
inline bool load(const std::filesystem::path &file,Save &data)
{
    std::ifstream in(file,std::ios::binary|std::ios::ate);
    if (!in || in.tellg()!=std::streamoff(data.size()))return false;
    in.seekg(0);
    return bool(in.read(reinterpret_cast<char*>(data.data()),data.size()));
}
// Only called when an iOS update finds an existing user save, before
// the game opens it. Preserve a backup and replace atomically on iOS.
inline bool migrate(const std::filesystem::path &file,const std::filesystem::path &bundle)
{
    namespace fs=std::filesystem;
    Save original,starter;
    if (!load(file,original) || !load(bundle,starter))return true;
    auto updated=original;
    if (!clearInherited(updated,starter))return true;
    auto backup=file;backup+=".before-starter-cleanup";
    auto temp=file;temp+=".starter-cleanup.tmp";
    std::error_code ec;
    if (!fs::exists(backup,ec))
    {
        if (ec || !fs::copy_file(file,backup,fs::copy_options::none,ec))return false;
    }
    // Retry an interrupted migration only if the saved copy is unchanged.
    Save check;
    if (!load(backup,check) || check!=original)return true;
    std::ofstream out(temp,std::ios::binary|std::ios::trunc);
    out.write(reinterpret_cast<const char*>(updated.data()),updated.size());
    out.close();
    if (!out || !load(temp,check) || check!=updated || !load(file,check) || check!=original)
    {
        fs::remove(temp,ec);
        return false;
    }
    fs::rename(temp,file,ec);
    return !ec;
}
}
