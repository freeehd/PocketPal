#pragma once
#include "Pet.h"
#include <stddef.h>
#include <stdint.h>
namespace pocketpal {
// Fixed little-endian format; never persist C++ struct padding or ABI.
constexpr size_t SAVE_SIZE=28;
inline void write32(uint8_t* p,uint32_t v){for(unsigned i=0;i<4;i++)p[i]=uint8_t(v>>(i*8));}
inline uint32_t read32(const uint8_t* p){return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);}
inline uint32_t saveCRC(const uint8_t* p,size_t n){
    uint32_t c=0xffffffffu;
    while(n--){c^=*p++;for(unsigned i=0;i<8;i++)c=(c>>1)^((c&1)?0xedb88320u:0u);}
    return ~c;
}
inline void encodeSave(const Pet& p,uint32_t seq,uint8_t (&b)[SAVE_SIZE]){
    write32(b,0x32505053u);write32(b+4,seq);
    b[8]=p.happiness;b[9]=p.energy;b[10]=p.fullness;b[11]=p.bond;
    write32(b+12,p.xp);write32(b+16,p.coins);write32(b+20,p.ageMinutes);
    write32(b+24,saveCRC(b,24));
}
inline bool decodeSave(const uint8_t* b,size_t n,Pet& p,uint32_t& seq){
    if(n!=SAVE_SIZE||read32(b)!=0x32505053u||read32(b+24)!=saveCRC(b,24))return false;
    Pet candidate;
    candidate.happiness=b[8];candidate.energy=b[9];candidate.fullness=b[10];candidate.bond=b[11];
    candidate.xp=read32(b+12);candidate.coins=read32(b+16);candidate.ageMinutes=read32(b+20);
    if(!candidate.valid())return false;
    p=candidate;seq=read32(b+4);return true;
}
inline bool newerSave(uint32_t a,uint32_t b){uint32_t delta=a-b;return delta!=0&&delta<0x80000000u;}
inline bool samePet(const Pet& a,const Pet& b){
    return a.happiness==b.happiness&&a.energy==b.energy&&a.fullness==b.fullness&&a.bond==b.bond&&a.xp==b.xp&&a.coins==b.coins&&a.ageMinutes==b.ageMinutes;
}
}
