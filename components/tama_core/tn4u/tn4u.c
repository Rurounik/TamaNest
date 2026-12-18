/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "tn4u.h"
#include <string.h>
static uint16_t be16(const uint8_t*p){return (uint16_t)((p[0]<<8)|p[1]);}
static uint32_t be32(const uint8_t*p){return ((uint32_t)p[0]<<24)|((uint32_t)p[1]<<16)|((uint32_t)p[2]<<8)|p[3];}
static uint16_t sum(const uint8_t*p,size_t n){uint32_t v=0;while(n--)v+=*p++;return (uint16_t)v;}
static bool checksum(const uint8_t*p,size_t n){return n>=2&&sum(p,n-2)==be16(p+n-2);}
void tn4u_stream_init(tn4u_stream*s,uint8_t*b,size_t cap){*s=(tn4u_stream){.buf=b,.cap=cap};}
bool tn4u_header(uint8_t h[5],uint8_t op,size_t n){if(!h||op<1||op>8||n>TN4U_MAX_FRAME)return false;h[0]=op;for(unsigned i=0;i<4;i++)h[i+1]=(uint8_t)(n>>(i*8));return true;}
bool tn4u_stream_feed(tn4u_stream*s,const uint8_t*p,size_t n,tn4u_frame_cb cb,void*ctx){
 if(!s||s->failed||!cb||(!p&&n))return false;
 while(n){
  if(s->head<5){s->hdr[s->head++]=*p++;--n;if(s->head<5)continue;
   uint32_t z=0;for(unsigned i=0;i<4;i++)z|=(uint32_t)s->hdr[i+1]<<(8*i);
   if(s->hdr[0]<1||s->hdr[0]>8||z>TN4U_MAX_FRAME||z>s->cap||(z&&!s->buf))goto bad;
   s->want=z;s->used=0;
  }
  size_t take=s->want-s->used;if(take>n)take=n;
  if(take){memcpy(s->buf+s->used,p,take);s->used+=take;p+=take;n-=take;}
  if(s->used==s->want){if(!cb(ctx,s->hdr[0],s->buf,s->want))goto bad;s->head=0;s->used=s->want=0;}
 }
 return true;
 bad:s->failed=true;return false;
}
static bool record(const uint8_t*p,size_t n,bool character){
 if(n<0x60||memcmp(p,"TAMAGO",6)||be32(p+0x48)!=n||!checksum(p,n))return false;
 if(memcmp(p+0x34,"t4u_",4)&&memcmp(p+0x34,"idn_",4))return false;
 unsigned t=p[0x4e],c=p[0x4f],s=p[0x51];
 if(character)return t==0x94&&c==2&&s==3&&n<=0x47fe;
 if(t==0x94)return c==2&&(s==1||s==2);
 if(t!=0x81)return false;
 return (c==1&&(s==1||s==2))||c==2||c==3||c==4||c==7||c==8;
}
bool tn4u_card_open(tn4u_card*c,const uint8_t*p,size_t n){
 if(!c)return false;
 *c=(tn4u_card){0};
 if(!p||n<71+0x82||n>TN4U_MAX_CARD||memcmp(p,"TC01",4)||p[4]!=2)return false;
 const uint8_t*f2=p+11,*f3=p+71;size_t z=n-71;
 if(be16(f2)!=0x80||sum(f2,0x38)!=be16(f2+0x38)||f2[58]||f2[59])return false;
 for(unsigned i=4;i<56;i++)if(f2[i]!=0xff)return false;
 if(be32(f3)!=z||f3[4]!=0||f3[5]!=0x65||f3[7]!=0||be16(f3+10)!=0x80||be16(f3+0x22)||!checksum(f3,z))return false;
 unsigned chars=be16(f3+0x28),files=0;
 for(unsigned i=0;i<10;i++)files+=be16(f3+0x2e + 2*i);
 if(chars>2||chars+files==0||chars+files>255||be32(f3+0x24)!=chars*0x4800u)return false;
 size_t off=0x80,end=z-2;
 for(unsigned i=0;i<chars;i++){
  if(end-off<0x4800u)return false;
  size_t len=be16(f3+off);if(len>0x47fe||!record(f3+off+2,len,true))return false;
  for(size_t j=off+2+len;j<off+0x4800u;j++)if(f3[j]!=0xff)return false;
  off+=0x4800u;
 }
 for(unsigned i=0;i<files;i++){
  if(end-off<2)return false;
  size_t len=be16(f3+off);off+=2;if(len>end-off||!record(f3+off,len,false))return false;off+=len;
 }
 if(off!=end)return false;
 *c=(tn4u_card){.uid=p+4,.file2=f2,.file3=f3,.file3_len=z};return true;
}
void tn4u_card_activation_reset(tn4u_card*c){if(c)c->authenticated=false;}
static size_t sw(uint8_t*out,size_t cap,uint16_t code){if(!out||cap<2)return 0;out[0]=code>>8;out[1]=(uint8_t)code;return 2;}
size_t tn4u_card_apdu(tn4u_card*c,const uint8_t*p,size_t n,uint8_t*out,size_t cap){
 if(!c||!c->file3||!p||!out)return 0;
 if(n<4)return sw(out,cap,0x6700);
 if(p[0]!=0x90)return sw(out,cap,0x6e00);
 if(p[1]==0x1b){
  c->authenticated=false;
  if(n!=14||p[2]||p[3]||p[4]!=8||p[13]!=4)return sw(out,cap,0x6700);
  if(cap<6)return 0;
  /* Virtual emu4u-compatible card response, not a guest success indication. */
  const uint8_t a[]={0x0a,0x0b,0x0c,0x0d,0x90,0};memcpy(out,a,6);c->authenticated=true;return 6;
 }
 if(p[1]!=0xad&&p[1]!=0x8d)return sw(out,cap,0x6d00);
 if(!c->authenticated)return sw(out,cap,0x6982);
 if(p[2]|| (p[3]!=2&&p[3]!=3))return sw(out,cap,0x6a82);
 if(p[1]==0x8d)return sw(out,cap,0x6985); /* no persistent registration in R04 */
 if(n!=12||p[4]||p[5]||p[6]!=3)return sw(out,cap,0x6700);
 size_t off=((size_t)p[7]<<16)|((size_t)p[8]<<8)|p[9],len=be16(p+10);
 const uint8_t*f=p[3]==2?c->file2:c->file3;size_t size=p[3]==2?60:c->file3_len;
 if(!len||len>0x7ffe||off>size||len>size-off)return sw(out,cap,0x6a80);
 if(cap<len+2)return 0;
 memcpy(out,f+off,len);sw(out+len,cap-len,0x9000);return len+2;
}
