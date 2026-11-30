#pragma once
#include "Pet.h"
#include <stddef.h>
#include <stdint.h>
namespace pocketpal {
// Fixed little-endian format; never persist C++ struct padding or ABI.
constexpr size_t V2_SAVE_SIZE=28;
constexpr size_t SAVE_SIZE=56;
inline void write32(uint8_t* p,uint32_t v){for(unsigned i=0;i<4;i++)p[i]=uint8_t(v>>(i*8));}
inline uint32_t read32(const uint8_t* p){return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);}
inline uint32_t saveCRC(const uint8_t* p,size_t n){
    uint32_t c=0xffffffffu;
    while(n--){c^=*p++;for(unsigned i=0;i<8;i++)c=(c>>1)^((c&1)?0xedb88320u:0u);}
    return ~c;
}
inline void encodeSave(const Pet& p,uint32_t seq,uint8_t (&b)[SAVE_SIZE]){
    for(size_t i=0;i<SAVE_SIZE;i++)b[i]=0;
    write32(b,0x33505053u);write32(b+4,seq);
    b[8]=p.happiness;b[9]=p.energy;b[10]=p.fullness;b[11]=p.bond;
    write32(b+12,p.xp);write32(b+16,p.coins);write32(b+20,p.ageMinutes);
    for(unsigned i=0;i<4;i++){b[24+i*2]=uint8_t(p.traits[i]);b[25+i*2]=uint8_t(p.traits[i]>>8);}
    for(unsigned i=0;i<17;i++)b[32+i]=uint8_t(p.name[i]);
    uint16_t zone=uint16_t(int(p.utcOffset)+720);b[49]=uint8_t(zone);b[50]=uint8_t(zone>>8);b[51]=p.zoneSet?1:0;
    write32(b+52,saveCRC(b,52));
}
inline bool decodeSave(const uint8_t* b,size_t n,Pet& p,uint32_t& seq){
    const bool v2=n==V2_SAVE_SIZE&&read32(b)==0x32505053u&&read32(b+24)==saveCRC(b,24);
    const bool v3=n==SAVE_SIZE&&read32(b)==0x33505053u&&read32(b+52)==saveCRC(b,52);
    if(!v2&&!v3)return false;
    Pet candidate;
    candidate.happiness=b[8];candidate.energy=b[9];candidate.fullness=b[10];candidate.bond=b[11];
    candidate.xp=read32(b+12);candidate.coins=read32(b+16);candidate.ageMinutes=read32(b+20);
    if(v3){
        for(unsigned i=0;i<4;i++)candidate.traits[i]=uint16_t(b[24+i*2])|(uint16_t(b[25+i*2])<<8);
        for(unsigned i=0;i<17;i++)candidate.name[i]=char(b[32+i]);
        unsigned zone=unsigned(b[49])|(unsigned(b[50])<<8);if(zone>1560||b[51]>1)return false;
        candidate.utcOffset=int16_t(int(zone)-720);candidate.zoneSet=b[51]!=0;
    }
    if(!candidate.valid())return false;
    p=candidate;seq=read32(b+4);return true;
}
inline bool newerSave(uint32_t a,uint32_t b){uint32_t delta=a-b;return delta!=0&&delta<0x80000000u;}
inline bool samePet(const Pet& a,const Pet& b){
    return a.happiness==b.happiness&&a.energy==b.energy&&a.fullness==b.fullness&&a.bond==b.bond&&a.xp==b.xp&&a.coins==b.coins&&a.ageMinutes==b.ageMinutes&&a.utcOffset==b.utcOffset&&a.zoneSet==b.zoneSet&&std::strcmp(a.name,b.name)==0&&std::memcmp(a.traits,b.traits,sizeof(a.traits))==0;
}
}
