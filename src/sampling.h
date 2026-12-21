#pragma once
#include "core.h"
namespace sampling {
inline uint32_t hash(uint32_t h){h^=h>>16;h*=0x7feb352du;h^=h>>15;h*=0x846ca68bu;h^=h>>16;return h;}
inline uint32_t reverse(uint32_t x){x=((x&0x55555555u)<<1)|((x>>1)&0x55555555u);x=((x&0x33333333u)<<2)|((x>>2)&0x33333333u);x=((x&0x0f0f0f0fu)<<4)|((x>>4)&0x0f0f0f0fu);x=((x&0x00ff00ffu)<<8)|((x>>8)&0x00ff00ffu);return (x<<16)|(x>>16);}
inline V pixel(uint32_t index,uint32_t seed,uint32_t sample){uint32_t gray=sample^(sample>>1),y=0,direction=0x80000000u;
    for(uint32_t bits=gray;bits;bits>>=1){if(bits&1)y^=direction;direction^=direction>>1;}
    uint32_t scramble=hash(index*104729u+seed);uint32_t x=reverse(gray)^scramble;y^=hash(scramble+0x9e3779b9u);
    return {double(x>>8)/16777216.,double(y>>8)/16777216.,0};}
}
