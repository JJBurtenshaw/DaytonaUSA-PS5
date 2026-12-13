#pragma once
#include <stdint.h>
typedef struct {uint32_t x,y,w,h;} D06Rect;
/* mode 0 is the exact historical arcade rectangle, mode 1 square pixels, mode 2 fill. */
static inline int d06_rect(uint32_t width,uint32_t height,unsigned mode,D06Rect* out){
 if(!out||!width||!height||width>INT32_MAX||height>INT32_MAX||mode>2)return 0;
 uint32_t w=width,h=height;
 if(mode!=2){uint32_t a=mode==0?4u:496u,b=mode==0?3u:384u;if((uint64_t)w*b>(uint64_t)h*a)w=(uint32_t)((uint64_t)h*a/b);else h=(uint32_t)((uint64_t)w*b/a);}
 if(!w||!h)return 0;
 D06Rect r={(width-w)/2u,(height-h)/2u,w,h};*out=r;return 1;
}
