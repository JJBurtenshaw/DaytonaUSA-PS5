/* M2PKT001 wire format, little-endian fixed fields, no native structs on disk. */
#ifndef REAL_FRAME_WIRE_H
#define REAL_FRAME_WIRE_H
#include <stdint.h>
#include <stddef.h>
#include <string.h>
typedef struct { uint32_t frame,nv,nb; uint64_t instructions,size,fnv; } RealPin;
typedef struct { const uint8_t *screen,*quad,*vertices,*batches,*tex,*luma,*xlat,*tilepix,*tiledata; uint32_t nv,nb; } RealView;
static uint32_t real_u32(const uint8_t *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static uint64_t real_u64(const uint8_t *p){return (uint64_t)real_u32(p)|((uint64_t)real_u32(p+4)<<32);}
static uint64_t real_fnv(const uint8_t *p,size_t n){uint64_t h=UINT64_C(14695981039346656037);for(size_t i=0;i<n;i++)h=(h^p[i])*UINT64_C(1099511628211);return h;}
static inline int real_parse_impl_extent(const uint8_t *p,size_t n,const RealPin *pin,RealView *v,int check_hash,uint32_t width){
 if(width!=496u && width!=662u)return 2;
 const uint32_t margin=(width-496u)/2u;
 const size_t fixed=6562016u;
 if(!p||!pin||!v||n<fixed||n>128u*1024u*1024u||n!=pin->size||memcmp(p,"M2PKT001",8))return 1;
 uint32_t nv=real_u32(p+20),nb=real_u32(p+24);
 if(real_u32(p+8)!=width||real_u32(p+12)!=384||real_u32(p+16)!=1||real_u32(p+28)||nv!=pin->nv||nb!=pin->nb||nv%3||real_u64(p+32)!=pin->frame||real_u64(p+40)!=pin->instructions)return 2;
 if((uint64_t)fixed+64ull*nv+24ull*nb!=n)return 3;
 const float fw=(float)width;
 const float screen[4]={fw,384,0,0},quad[24]={0,0,0,0,fw,0,1,0,0,384,0,1,fw,0,1,0,fw,384,1,1,0,384,0,1};
 if(memcmp(p+48,screen,sizeof screen)||memcmp(p+64,quad,sizeof quad))return 4;
 for(uint32_t i=0;i<nv;i++){const uint8_t *a=p+160+(size_t)i*64;for(unsigned j=0;j<10;j++)if((real_u32(a+4*j)&0x7f800000u)==0x7f800000u)return 5;uint32_t d=real_u32(a+8);if(!d||d>=0x3f800000u)return 5;}
 size_t off=160+(size_t)nv*64;uint32_t at=0;
 for(uint32_t i=0;i<nb;i++){const uint8_t *a=p+off+(size_t)i*24;uint32_t first=real_u32(a),count=real_u32(a+4),x=real_u32(a+8),y=real_u32(a+12),w=real_u32(a+16),h=real_u32(a+20);if(first!=at||!count||count%3||count>nv-at||x>=width||y>=384||!w||!h||w>width-x||h>384-y)return 6;at+=count;}
 if(at!=nv)return 6;
 v->nv=nv;v->nb=nb;v->screen=p+48;v->quad=p+64;v->vertices=p+160;v->batches=p+off;off+=(size_t)nb*24;
 v->tex=p+off;off+=4194304;v->luma=p+off;off+=131072;v->xlat=p+off;off+=98304;v->tilepix=p+off;off+=2097152;v->tiledata=p+off;off+=41024;
 if(off!=n||real_u32(v->tiledata)!=margin||real_u32(v->tiledata+4)>2||real_u32(v->tiledata+8)!=1)return 7;
 if(check_hash && real_fnv(p,n)!=pin->fnv)return 8;
 return 0;
}
static inline int real_parse_impl(const uint8_t *p,size_t n,const RealPin *pin,RealView *v,int check_hash){return real_parse_impl_extent(p,n,pin,v,check_hash,496u);}
static inline int real_parse_live_extent(const uint8_t *p,size_t n,const RealPin *pin,RealView *v,uint32_t width){return real_parse_impl_extent(p,n,pin,v,0,width);}
static inline int real_parse_extent(const uint8_t *p,size_t n,const RealPin *pin,RealView *v,uint32_t width){return real_parse_impl_extent(p,n,pin,v,1,width);}
/* Disk/replay input must always be authenticated. Live-only callers own the
 * freshly serialized bytes, and the producer computes the full FNV once.
 * Both paths retain every structural check above. */
static inline int real_parse(const uint8_t *p,size_t n,const RealPin *pin,RealView *v){return real_parse_impl(p,n,pin,v,1);}
static inline int real_parse_live(const uint8_t *p,size_t n,const RealPin *pin,RealView *v){return real_parse_impl(p,n,pin,v,0);}
#endif
