/* SPDX-License-Identifier: GPL-3.0-or-later */
/* NFC-DEP passive target / LLCP 1.1 SNEP, limited to one connection-oriented PUT in each direction.
 * Derived from the documented protocol and CiRIP's 4U+ observations; no guest-memory shortcuts. */
#include "tn4u_peer.h"
#include <string.h>
static uint32_t be32(const uint8_t*p){return ((uint32_t)p[0]<<24)|((uint32_t)p[1]<<16)|((uint32_t)p[2]<<8)|p[3];}
static void put32(uint8_t*p,size_t n){p[0]=(uint8_t)(n>>24);p[1]=(uint8_t)(n>>16);p[2]=(uint8_t)(n>>8);p[3]=(uint8_t)n;}
/* Native SNEP receiver understands one NDEF record; reject chunked/multi-record messages. */
bool tn4u_ndef_valid(const uint8_t*p,size_t n){
 if(!p||n<4||n>TN4U_MAX_FRAME||(p[0]&0xe0)!=0xc0||(p[0]&7)!=2)return false;
 bool sr=p[0]&0x10,il=p[0]&8;size_t off=2,tl=p[1],pl;
 if(n-off<(sr?1u:4u))return false;
 pl=sr?p[off]:be32(p+off);off+=sr?1u:4u;
 size_t id=0;if(il){if(off>=n)return false;id=p[off++];}
 if(!tl||tl>n-off)return false;
 off+=tl;
 if(id>n-off)return false;
 off+=id;
 return off<=122u&&pl&&pl==n-off;
}
void tn4u_peer_init(tn4u_peer*p,uint8_t*rx,size_t cap){*p=(tn4u_peer){.rx=rx,.rx_cap=cap};}
bool tn4u_peer_stage(tn4u_peer*p,const uint8_t*d,size_t n){uint8_t*rx=p->rx;size_t cap=p->rx_cap;tn4u_peer_init(p,rx,cap);if(!rx||!tn4u_ndef_valid(d,n))return false;p->tx=d;p->tx_len=n;p->armed=true;p->direction=1;return true;}
void tn4u_peer_reset_link(tn4u_peer*p){p->selected=p->activated=false;p->llcp_pos=p->llcp_len=0;p->state=0;p->ns=p->nr=0;p->continued=false;}
static size_t emit(uint8_t*out,size_t cap,const uint8_t*p,size_t n){if(cap<n)return 0;memcpy(out,p,n);return n;}
static size_t dep_next(tn4u_peer*p,unsigned pni,uint8_t*out,size_t cap){size_t n=p->llcp_len-p->llcp_pos;if(n>58)n=58;if(!n||cap<n+4)return 0;out[0]=(uint8_t)(n+4);out[1]=0xd5;out[2]=7;out[3]=(uint8_t)(pni|(p->llcp_pos+n<p->llcp_len?0x10:0));memcpy(out+4,p->llcp+p->llcp_pos,n);p->llcp_pos+=n;return n+4;}
static size_t reply(tn4u_peer*p,unsigned pni,uint8_t*out,size_t cap,const uint8_t*d,size_t n){if(n>sizeof p->llcp)return 0;if(d!=p->llcp)memcpy(p->llcp,d,n);p->llcp_pos=0;p->llcp_len=n;return dep_next(p,pni,out,cap);}
static size_t symm(tn4u_peer*p,unsigned pni,uint8_t*out,size_t cap){const uint8_t s[]={0,0};return reply(p,pni,out,cap,s,2);}
static size_t put(tn4u_peer*p,unsigned pni,uint8_t*out,size_t cap){
 bool first=p->tx_pos==0;size_t lim=first?122:128,n=p->tx_len-p->tx_pos;if(n>lim)n=lim;
 if(!n)return symm(p,pni,out,cap);
 uint8_t *d=p->llcp;size_t off=3;d[0]=0x13;d[1]=0x20;d[2]=(uint8_t)((p->ns<<4)|p->nr);p->ns=(p->ns+1)&15;
 if(first){d[off++]=0x10;d[off++]=2;put32(d+off,p->tx_len);off+=4;}
 memcpy(d+off,p->tx+p->tx_pos,n);p->tx_pos+=n;return reply(p,pni,out,cap,d,off+n);
}
static size_t rr(tn4u_peer*p,unsigned pni,uint8_t*out,size_t cap,bool client){uint8_t d[]={client?0x13:0x83,client?0x60:0x44,(uint8_t)p->nr};return reply(p,pni,out,cap,d,3);}
static size_t snep_response(tn4u_peer*p,unsigned pni,uint8_t*out,size_t cap,uint8_t code){uint8_t d[]={0x83,0x04,(uint8_t)((p->ns<<4)|p->nr),0x10,code,0,0,0,0};p->ns=(p->ns+1)&15;return reply(p,pni,out,cap,d,sizeof d);}
size_t tn4u_peer_exchange(tn4u_peer*p,const uint8_t*in,size_t n,uint8_t*out,size_t cap){
 if(!p||!p->armed||p->failed||p->done||!in||!n||!out||cap<64)return 0;
 if(n==1&&in[0]==0x26){
  if((p->direction==1&&p->tx_pos&&!p->ack)||(p->direction==2&&p->rx_len&&!p->done)){p->failed=true;return 0;}
  tn4u_peer_reset_link(p);const uint8_t atqa[]={0x44,0};return emit(out,cap,atqa,2);
 }
 static const uint8_t uid1[]={0x88,2,0x54,0x4e,0x90},uid2[]={0x34,1,2,3,0x34};
 if((in[0]==0x93||in[0]==0x95)&&n>=2){const uint8_t *uid=in[0]==0x93?uid1:uid2;if(n==2&&in[1]==0x20)return emit(out,cap,uid,5);if(n==7&&in[1]==0x70&&!memcmp(in+2,uid,5)){p->selected=in[0]==0x95;out[0]=p->selected?0x40:4;return 1;}return 0;}
 if(!p->selected||n<4||in[0]!=n||in[1]!=0xd4)return 0;
 if(in[2]==0&&n>=17){
  if(p->direction==3)return 0;
  const uint8_t atr[]={31,0xd5,1,2,0x54,0x4e,0x34,0,1,2,3,4,5,0,0,0,0x0e,0x32,0x46,0x66,0x6d,1,1,0x11,3,2,0,0x13,4,1,0x96};
  p->activated=true;return emit(out,cap,atr,sizeof atr);
 }
 if(!p->activated||in[2]!=6)return 0;
 unsigned pni=in[3]&3,kind=in[3]&0xf0;
 if(kind==0x40&&p->llcp_pos<p->llcp_len)return dep_next(p,pni,out,cap);
 if(kind||n<6||p->llcp_pos<p->llcp_len){p->failed=true;return 0;}
 const uint8_t*d=in+4;size_t z=n-4;unsigned ds=d[0]>>2,ss=d[1]&63,type=((d[0]&3)<<2)|(d[1]>>6);
 if(p->direction==1){ /* phone is SNEP client, toy is server */
  if(type==0&&p->state==0){const uint8_t c[]={0x11,0x20,2,2,0,0,5,1,1};p->state=1;return reply(p,pni,out,cap,c,sizeof c);}
  if(type==6&&ds==32&&ss==4&&p->state==1){p->state=2;return put(p,pni,out,cap);}
  if(type==12&&ds==32&&ss==4&&z>=9&&p->state==2){
   if((d[3]>>4)!=1||be32(d+5)!=0){p->failed=true;return 0;}p->nr=(unsigned)((d[2]>>4)+1)&15;
   if(d[4]==0x80&&p->tx_pos<p->tx_len){p->continued=true;return put(p,pni,out,cap);}
   if(d[4]==0x81&&p->tx_pos==p->tx_len){p->ack=true;p->direction=2;return rr(p,pni,out,cap,true);}
   p->failed=true;return 0;
  }
  if(type==13&&ds==32&&ss==4&&p->continued&&p->tx_pos<p->tx_len)return put(p,pni,out,cap);
  return symm(p,pni,out,cap);
 }
 if(p->direction==2){ /* toy starts a fresh RF session as SNEP client */
  if(type==4&&ds==4&&ss==32&&p->state==0){const uint8_t c[]={0x81,0x84,2,2,0,0,5,1,1};p->state=1;return reply(p,pni,out,cap,c,sizeof c);}
  if(type==12&&ds==4&&ss==32&&z>=3&&p->state==1){
   size_t off=3;if(!p->rx_need){if(z<9||(d[3]>>4)!=1||d[4]!=2){p->failed=true;return 0;}p->rx_need=be32(d+5);off=9;if(!p->rx_need||p->rx_need>p->rx_cap){p->failed=true;return 0;}}
   size_t k=z-off;if(k>p->rx_need-p->rx_len){p->failed=true;return 0;}memcpy(p->rx+p->rx_len,d+off,k);p->rx_len+=k;p->nr=(unsigned)((d[2]>>4)+1)&15;
   if(p->rx_len==p->rx_need){if(!tn4u_ndef_valid(p->rx,p->rx_len)){p->failed=true;return 0;}p->state=2;return snep_response(p,pni,out,cap,0x81);}
   if(!p->continued){p->continued=true;return snep_response(p,pni,out,cap,0x80);}
   return rr(p,pni,out,cap,false);
  }
  if(type==13&&p->state==2)return snep_response(p,pni,out,cap,0x81);
  if(type==5&&ds==4&&ss==32&&p->state==2&&p->rx_len==p->rx_need){const uint8_t dm[]={0x81,0xc4,0};p->done=true;p->direction=3;return reply(p,pni,out,cap,dm,3);}
 }
 return symm(p,pni,out,cap);
}
