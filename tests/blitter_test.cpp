#include "SpriteBlitter.h"
#include <cassert>
#include <cstring>
#include <initializer_list>
using namespace pocketpal;
int main(){
    SpriteBlitter b;uint8_t actual[1024],expected[1024];
    for(unsigned f=0;f<SPRITE_COUNT;f++)for(int x:{-17,0,39,104,127})for(int y:{-13,0,7,14,31,48,63})for(bool flip:{false,true}){
        for(unsigned i=0;i<1024;i++)actual[i]=expected[i]=uint8_t((i*73+f*19)^0xa5);
        b.draw(actual,uint8_t(f),x,y,flip);
        const char* s=SPRITES[f];
        for(int r=0;r<40;r++)for(int c=0;c<40;c++){
            const int sx=flip?39-c:c,px=x+c,py=y+r;
            if(px<0||px>=128||py<0||py>=64||!spritePixel(s,r*40+sx))continue;
            uint8_t bit=uint8_t(1u<<(py&7));uint8_t& v=expected[(py>>3)*128+px];
            if(spriteLit(s,sx,r))v|=bit;else v&=uint8_t(~bit);
        }
        assert(std::memcmp(actual,expected,1024)==0);
    }
}
