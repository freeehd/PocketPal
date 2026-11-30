#include "SaveCodec.h"
#include <cassert>
#include <cstring>
using namespace pocketpal;
int main(){
    Pet p;std::strcpy(p.name,"Snow");p.zoneSet=true;p.utcOffset=300;p.act(Action::Pet);p.act(Action::Play);p.xp=123;p.coins=987;p.ageMinutes=123456;
    uint8_t a[SAVE_SIZE],b[SAVE_SIZE];encodeSave(p,42,a);
    Pet out;uint32_t seq=0;assert(decodeSave(a,sizeof(a),out,seq));assert(seq==42&&samePet(p,out));
    assert(!decodeSave(a,SAVE_SIZE-1,out,seq));
    uint8_t old[V2_SAVE_SIZE]={};write32(old,0x32505053u);write32(old+4,9);old[8]=65;old[9]=80;old[10]=75;old[11]=9;write32(old+12,20);write32(old+20,55);write32(old+24,saveCRC(old,24));assert(decodeSave(old,sizeof(old),out,seq)&&seq==9&&out.bond==9&&out.xp==20&&out.ageMinutes==55&&!std::strcmp(out.name,"Mochi"));
    for(size_t i=0;i<SAVE_SIZE;i++){std::memcpy(b,a,sizeof(b));b[i]^=1;assert(!decodeSave(b,sizeof(b),out,seq));}
    p.happiness=101;encodeSave(p,43,b);assert(!decodeSave(b,sizeof(b),out,seq));
    assert(newerSave(43,42));assert(!newerSave(42,43));assert(!newerSave(42,42));
    assert(newerSave(0,UINT32_MAX));assert(!newerSave(UINT32_MAX,0));
    // Corrupted newer slot leaves the original valid snapshot decodable.
    assert(decodeSave(a,sizeof(a),out,seq)&&seq==42&&out.bond==1);
    const uint8_t check[]={'1','2','3','4','5','6','7','8','9'};assert(saveCRC(check,sizeof(check))==0xcbf43926u);
}
