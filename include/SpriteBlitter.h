#pragma once
#include "SpriteArt.h"
#include <cstring>
namespace pocketpal {
// U8g2 R0 full framebuffer: 128 columns per 8-pixel page, low bit at top.
class SpriteBlitter {
    uint8_t mask[5][40],ink[5][40];
    int cached=-1;
    void cache(uint8_t frame){
        if(cached==frame)return;
        cached=frame;std::memset(mask,0,sizeof(mask));std::memset(ink,0,sizeof(ink));
        const char* art=SPRITES[frame%SPRITE_COUNT];
        for(int y=0;y<40;y++)for(int x=0;x<40;x++){
            if(!spritePixel(art,y*40+x))continue;
            const uint8_t bit=uint8_t(1u<<(y&7));mask[y>>3][x]|=bit;
            if(spriteLit(art,x,y))ink[y>>3][x]|=bit;
        }
    }
    static void merge(uint8_t* buf,int page,int x,uint8_t coverage,uint8_t pixels){
        if(page<0||page>=8||x<0||x>=128||!coverage)return;
        uint8_t& b=buf[page*128+x];b=uint8_t((b&~coverage)|(pixels&coverage));
    }
public:
    void draw(uint8_t* buf,uint8_t frame,int x,int y,bool flip){
        cache(frame);
        int page=y/8,shift=y%8;if(shift<0){shift+=8;--page;}
        for(int row=0;row<5;row++)for(int col=0;col<40;col++){
            const int src=flip?39-col:col;
            const uint16_t a=uint16_t(mask[row][src])<<shift,b=uint16_t(ink[row][src])<<shift;
            merge(buf,page+row,x+col,uint8_t(a),uint8_t(b));
            if(shift)merge(buf,page+row+1,x+col,uint8_t(a>>8),uint8_t(b>>8));
        }
    }
};
}
