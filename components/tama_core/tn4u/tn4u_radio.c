/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "tn4u_radio.h"
#include <string.h>
void tn4u_radio_init(tn4u_radio*r,uint8_t*reply){*r=(tn4u_radio){.reply=reply};}
void tn4u_radio_reset_link(tn4u_radio*r){r->level=r->selected=r->iso=r->pps=r->block=r->awaiting_ack=r->last_n=0;r->reply_pos=r->reply_size=0;r->finishing_full_read=false;tn4u_card_activation_reset(&r->card);}
void tn4u_radio_clear(tn4u_radio*r){uint8_t*buf=r->reply;tn4u_radio_init(r,buf);}
bool tn4u_radio_stage(tn4u_radio*r,const uint8_t*p,size_t n){tn4u_radio_clear(r);r->armed=r->reply&&tn4u_card_open(&r->card,p,n);return r->armed;}
static size_t emit(uint8_t*out,size_t cap,const uint8_t*p,size_t n){if(cap<n)return 0;memcpy(out,p,n);return n;}
static size_t chunk(tn4u_radio*r,uint8_t*out,size_t cap){
 size_t n=r->reply_size-r->reply_pos;if(n>60)n=60;if(cap<n+2||!n)return 0;
 uint8_t more=(r->reply_pos+n<r->reply_size);out[0]=(uint8_t)(0x0a|r->block|(more?0x10:0));out[1]=0;
 memcpy(out+2,r->reply+r->reply_pos,n);r->reply_pos+=n;r->awaiting_ack=more;if(!more&&r->finishing_full_read){r->full_read=true;r->finishing_full_read=false;}memcpy(r->last,out,n+2);r->last_n=(uint8_t)(n+2);return n+2;
}
size_t tn4u_radio_exchange(tn4u_radio*r,const uint8_t*p,size_t n,uint8_t*out,size_t cap){
 if(!r||!r->armed||!p||!n||!out||cap<62)return 0;
 uint8_t a=p[0];
 if(n==1&&(a==0x26||a==0x52)){tn4u_radio_reset_link(r);const uint8_t atqa[]={0x44,0};return emit(out,cap,atqa,2);}
 if((a==0x93||a==0x95)&&n>=2){
  unsigned level=a==0x93?1:2;if(level==2&&r->level!=1)return 0;
  uint8_t uid[5];if(level==1){uid[0]=0x88;memcpy(uid+1,r->card.uid,3);}else memcpy(uid,r->card.uid+3,4);
  uid[4]=uid[0]^uid[1]^uid[2]^uid[3];
  if(n==2&&p[1]==0x20)return emit(out,cap,uid,5);
  if(n==7&&p[1]==0x70&&!memcmp(p+2,uid,5)){r->level=(uint8_t)level;r->selected=level==2;out[0]=level==1?4:0x20;return 1;}return 0;
 }
 if(!r->selected)return 0;
 if(a==0xe0&&n==2&&p[1]==0x50){static const uint8_t ats[]={12,0x75,0x77,0x81,0x02,'T','N','P','S','0','6','4'};r->iso=1;r->pps=0;return emit(out,cap,ats,sizeof ats);}
 if(!r->iso)return 0;
 if(a==0xd0&&n==3&&p[1]==0x11&&p[2]==0x0a){r->pps=1;out[0]=a;return 1;}
 if(!r->pps)return 0;
 if((a==0xc2&&n==1)||(a==0xca&&n==2&&p[1]==0)){size_t z=emit(out,cap,p,n);tn4u_radio_reset_link(r);return z;}
 if(n==2&&(a==0xaa||a==0xab)&&p[1]==0&&r->awaiting_ack){
  if((a&1)==r->block)return emit(out,cap,r->last,r->last_n);
  r->block=a&1;return chunk(r,out,cap);
 }
 if(n<3||(a!=0x0a&&a!=0x0b)||p[1]||r->awaiting_ack)return 0;
 r->block=a&1;r->reply_pos=0;r->reply_size=tn4u_card_apdu(&r->card,p+2,n-2,r->reply,TN4U_APDU_REPLY_CAP);
 /* Telemetry only: card bytes sent is NOT confirmation by the guest UI. */
 if(n==14&&p[2]==0x90&&p[3]==0xad&&p[5]==3&&r->reply_size>2&&r->reply[r->reply_size-2]==0x90&&r->reply[r->reply_size-1]==0){
  size_t off=((size_t)p[9]<<16)|((size_t)p[10]<<8)|p[11];size_t len=r->reply_size-2;
  if(off==0)r->full_read_end=len;else if(off==r->full_read_end)r->full_read_end+=len;
  if(r->full_read_end==r->card.file3_len)r->finishing_full_read=true;
 }
 return chunk(r,out,cap);
}
bool tn4u_hold_update(tn4u_hold*h,uint64_t now,bool down,bool permitted){
 if(!down){*h=(tn4u_hold){0};return false;}
 if(!h->down){h->down=true;h->start_us=now;h->consumed=!permitted;}
 if(!permitted)h->consumed=true;
 if(!h->consumed&&now-h->start_us>=2000000u){h->consumed=true;return true;}return false;
}
