#pragma once
// Read-only party snapshot for widescreen side panels.
// SM savedata layout: PokePartySave at 0x1400, six 0x104-byte PK7 slots,
// party count at 0x1A18. The reader never writes the save.
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>

namespace MoonParty {
struct Member {
    std::string Name;
    uint16_t Species=0;
    uint8_t Level=0;
    uint16_t HP=0,MaxHP=0;
    uint32_t Status=0;
    uint8_t Gender=0;
    bool Valid=false;
};
struct Snapshot {
    std::array<Member,6> Members{};
    unsigned Count=0;
};
namespace Detail {
static constexpr uint8_t BlockPosition[32][4]={
    {0,1,2,3},{0,1,3,2},{0,2,1,3},{0,3,1,2},{0,2,3,1},{0,3,2,1},
    {1,0,2,3},{1,0,3,2},{2,0,1,3},{3,0,1,2},{2,0,3,1},{3,0,2,1},
    {1,2,0,3},{1,3,0,2},{2,1,0,3},{3,1,0,2},{2,3,0,1},{3,2,0,1},
    {1,2,3,0},{1,3,2,0},{2,1,3,0},{3,1,2,0},{2,3,1,0},{3,2,1,0},
    {0,1,2,3},{0,1,3,2},{0,2,1,3},{0,3,1,2},{0,2,3,1},{0,3,2,1},
    {1,0,2,3},{1,0,3,2},
};
static inline uint32_t Read32(const uint8_t* p){return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);}
static inline uint16_t Read16(const uint8_t* p){return uint16_t(p[0]|(p[1]<<8));}
static inline void Crypt(uint8_t* data,unsigned start,unsigned end,uint32_t seed){
    for(unsigned i=start;i+1<end;i+=2){
        seed=0x41C64E6D*seed+0x6073;
        const uint16_t xor16=uint16_t(seed>>16);
        data[i]^=uint8_t(xor16);
        data[i+1]^=uint8_t(xor16>>8);
    }
}
static inline void Unshuffle(uint8_t* data,uint32_t seed){
    const unsigned sv=(seed>>13)&31;
    std::array<std::array<uint8_t,56>,4> blocks{};
    for(unsigned i=0;i<4;++i)
        std::memcpy(blocks[i].data(),data+8+i*56,56);
    std::array<unsigned,4> perm{0,1,2,3},slot{0,1,2,3};
    for(unsigned i=0;i<3;++i){
        const unsigned desired=BlockPosition[sv][i];
        const unsigned j=slot[desired];
        if(j==i)continue;
        std::swap(blocks[i],blocks[j]);
        const unsigned at=perm[i];
        perm[j]=at;
        slot[at]=j;
    }
    for(unsigned i=0;i<4;++i)
        std::memcpy(data+8+i*56,blocks[i].data(),56);
}
static inline std::string Utf16(const uint8_t* p,unsigned chars){
    std::string out;
    for(unsigned i=0;i<chars;++i){
        const uint16_t c=Read16(p+i*2);
        if(!c)break;
        if(c<0x20)continue;
        if(c<0x80)out.push_back(char(c));
        else if(c<0x800){
            out.push_back(char(0xC0|(c>>6)));
            out.push_back(char(0x80|(c&0x3F)));
        }else{
            out.push_back(char(0xE0|(c>>12)));
            out.push_back(char(0x80|((c>>6)&0x3F)));
            out.push_back(char(0x80|(c&0x3F)));
        }
    }
    return out;
}
} // namespace Detail
inline Member ParseDecodedSlot(const uint8_t* data){
    Member m;
    if(!data)return m;
    m.Species=Detail::Read16(data+0x08);
    m.Level=data[0xEC];
    m.HP=Detail::Read16(data+0xF0);
    m.MaxHP=Detail::Read16(data+0xF2);
    m.Status=Detail::Read32(data+0xE8);
    m.Gender=uint8_t((data[0x1D]>>1)&3);
    m.Name=Detail::Utf16(data+0x40,13);
    m.Valid=m.Species!=0&&m.Species<=807&&m.MaxHP>0&&m.Level>0;
    if(m.Name.empty())m.Name="Slot";
    return m;
}
inline Snapshot Read(const char* root){
    Snapshot snapshot;
    if(!root)return snapshot;
    std::filesystem::path path=std::filesystem::path(root)/"savedata/0004000000175E00/main";
    std::error_code error;
    const auto size=std::filesystem::file_size(path,error);
    if(error||size<0x1A19)return snapshot;
    std::ifstream file(path,std::ios::binary);
    if(!file)return snapshot;
    std::array<uint8_t,0x104> slot{};
    file.seekg(0x1A18);char count=0;if(!file.get(count))return snapshot;
    snapshot.Count=std::min<unsigned>(6,uint8_t(count));
    for(unsigned i=0;i<snapshot.Count;++i){
        file.seekg(0x1400+i*0x104);
        if(!file.read(reinterpret_cast<char*>(slot.data()),slot.size()))break;
        const uint32_t ec=Detail::Read32(slot.data());
        Detail::Crypt(slot.data(),8,0xE8,ec);
        Detail::Crypt(slot.data(),0xE8,0x104,ec);
        Detail::Unshuffle(slot.data(),ec);
        snapshot.Members[i]=ParseDecodedSlot(slot.data());
    }
    return snapshot;
}
inline const Snapshot& Cached(const char* root){
    static Snapshot snapshot;
    static std::filesystem::file_time_type modified{};
    static std::chrono::steady_clock::time_point checked{};
    const auto now=std::chrono::steady_clock::now();
    if(now-checked<std::chrono::seconds(2))return snapshot;
    checked=now;
    std::error_code error;
    const std::filesystem::path path=std::filesystem::path(root?root:"")/"savedata/0004000000175E00/main";
    const auto stamp=std::filesystem::last_write_time(path,error);
    if(error||stamp!=modified){modified=stamp;snapshot=Read(root);}
    return snapshot;
}
inline const char* StatusText(uint32_t status){
    if(status&64)return "FNT";
    if(status&32)return "TOX";
    if(status&16)return "PAR";
    if(status&8)return "FRZ";
    if(status&4)return "BRN";
    if(status&2)return "PSN";
    if(status&1)return "SLP";
    return "";
}
} // namespace MoonParty
