#pragma once
#include <stdint.h>
namespace pocketpal {
enum class WeatherKind:uint8_t{Clear,Cloud,Fog,Rain,Snow,Storm,Unknown};
inline WeatherKind weatherKind(int code){if(code==0)return WeatherKind::Clear;if(code>=1&&code<=3)return WeatherKind::Cloud;if(code==45||code==48)return WeatherKind::Fog;if((code>=51&&code<=67)||code==80||code==81||code==82)return WeatherKind::Rain;if((code>=71&&code<=77)||code==85||code==86)return WeatherKind::Snow;if(code>=95&&code<=99)return WeatherKind::Storm;return WeatherKind::Unknown;}
struct WeatherData{int16_t temp=0;uint8_t code=255,rain=255;bool day=true;uint32_t fetched=0,generation=0;bool fresh(uint32_t now)const{return fetched&&now>=fetched&&now-fetched<=3600&&weatherKind(code)!=WeatherKind::Unknown;}};
}
