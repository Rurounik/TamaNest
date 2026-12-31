// SPDX-License-Identifier: GPL-3.0-or-later
/* Run from the project root with personal cartridges and snapshots parked
 * on the native battle wait screen. The two guests never share game RAM.
 * cc -std=gnu17 -O2 -Imain -Icomponents/dmc -c tests/digivice_link.c main/mix_air.c
 * c++ -std=c++20 -O2 -Icomponents/dmc/compat -Icomponents/dmc digivice_link.o mix_air.o components/dmc/{dmc,digivice,gpce4,st7735,isa/unsp_amalgam}.cpp -o linktest
 * ./linktest left.bin left.sav right.bin right.sav left [bios-directory]
 * Replace only ESP-NOW delivery. Exercise discovery, IDs, retries, priority,
 * contact checksums and the original guest responses. */
#include "dmc_link.h"
#include "digivice_smooth.h"
#include "mix_air.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do { if(!(x)){fprintf(stderr,"%u ms, side %d, line %d: %s\n",ms,owner,__LINE__,#x);exit(1);} } while(0)
typedef struct {
    DcGuest guest;
    DcWire wire;
    MixAir air;
    uint8_t storage[2*MIX_CONTACT_CAP];
    unsigned open_at,close_at,opens,frames,pulses;
    bool live,closing,pressed;
} Station;
static Station stations[2];
static _Alignas(16) uint8_t workspace[2][65536];
static unsigned ms,turns;
static int owner;
static bool drop,disconnected,late,late_right;
static const uint8_t mac[2][6]={{2,0,0,0,0,1},{2,0,0,0,0,2}};

NestNowView digimon_now_poll(uint8_t service,bool open,bool ready,bool aborting,int64_t now)
{
    Station *s=&stations[owner];
    MixAir *a=&s->air;
    CHECK(now==1000LL*ms);
    if(!open){
        if(s->live && !s->closing){s->closing=true;s->close_at=ms+180;}
        if(aborting || ms>=s->close_at)s->live=false;
        return (NestNowView){.closing=s->live};
    }
    if(!ready)return (NestNowView){0};
    if(!s->live){
        mix_air_init_contact(a,s->storage,1+owner+ms*3,service);
        s->open_at=ms+(late && owner!=late_right?8250:95);
        s->opens++;
        s->live=true;s->closing=false;
    }
    CHECK(a->service==service);
    return (NestNowView){.tx=&a->tx,.rx=&a->rx,.paired=a->linked,
                         .priority=a->local>a->remote,.seen_ms=a->seen_at};
}
static void deliver(int i)
{
    Station *s=&stations[i],*other=&stations[1-i];
    if(!s->live || ms<s->open_at)return;
    uint8_t dst[6],packet[MIX_MTU];
    unsigned n=mix_air_output(&s->air,dst,packet,ms);
    if(!n || !other->live || ms<other->open_at || disconnected)return;
    CHECK(dst[0]==255 || !memcmp(dst,mac[1-i],6));
    if(drop && n>MIX_HEADER && s->frames++%2==0)return;
    mix_air_input(&other->air,mac[i],packet,n,ms);
    if(drop && n>MIX_HEADER)mix_air_input(&other->air,mac[i],packet,n,ms);
}
static DcGuest load(const char *path,const char *save,const char *bios)
{
    FILE *f=fopen(path,"rb");
    uint32_t h=2166136261u;
    CHECK(f);
    for(int i=0;i<65536;i++){
        int c=fgetc(f);CHECK(c>=0);
        h=(h^(uint32_t)c)*16777619u;
    }
    fclose(f);
    DcGuest guest={0};
    if(dv_model(h)){
        const char *reason=NULL;
        guest.dv=dv_open_fast(path,h,&reason,workspace[owner],sizeof workspace[owner]);
        CHECK(dv_fast_memory(guest.dv));
        CHECK(guest.dv && dv_load(guest.dv,save));
    }else{
        char mask[1024];
        int n=snprintf(mask,sizeof mask,"%s/internal_rom_%s.bin",bios,dmc_is_penc(h)?"231024A":"221017A");
        CHECK(n>0 && n<(int)sizeof mask);
        CHECK(dmc_open(&guest.dmc,path,mask,h,malloc,free)==DMC_OK);
        CHECK(dmc_resume(guest.dmc,save)==DMC_OK);
    }
    return guest;
}
static DmcPins pins(DcGuest g,bool attached)
{
    return g.dv?dv_link_pins(g.dv,attached):dmc_pins(g.dmc);
}
static void simulate(Station *s,bool press,bool cancel)
{
    DcGuest g=s->guest;
    DcWire *w=&s->wire;
    uint8_t confirm=g.dv?DV_OK:2,back=g.dv?DV_BACK:4;
    uint8_t keys=dc_wire_keys(w,cancel?back:press?confirm:0,ms*1000LL,confirm,back);
    if((keys&confirm) && !s->pressed)s->pulses++;
    s->pressed=(keys&confirm)!=0;
    if(g.dv){
        CHECK(dv_work(g.dv,1000,keys,NULL)<DV_OFF);
        dv_audio(g.dv,32,NULL);
    }else CHECK(dmc_step(g.dmc,1000,keys));
    unsigned sent=w->sent;
    bool linked=w->service!=0;
    DmcPins port=pins(g,linked);
    if(g.dv && !linked && port.service)dv_radio_memory(g.dv,true);
    dc_wire_poll(w,g,port,ms>=40,ms*1000LL);
    if(g.dv && linked && !w->service)dv_radio_memory(g.dv,false);
    CHECK(!w->failed && !w->rejected);
    if(w->sent>sent){
        CHECK(w->packet[4]==turns && w->packet[5]==0);
        turns++;
    }
}
static void check_rejection(DcGuest g)
{
    DmcPins p=pins(g,false);
    CHECK(p.ready && p.service);
    if(!g.dv)return;
    uint8_t data[DMC_PACKET]={0x44,0x47,0x43,0x4c};
    CHECK(!dv_contact_write(g.dv,p.service,data)); // missing checksum
    data[14]=0x87;data[15]=0x93;
    CHECK(!dv_contact_write(g.dv,DMC_PORT_PEN,data)); // wrong discovery group
    if(p.service!=DMC_PORT_COLOR)CHECK(!dv_contact_write(g.dv,p.service,data));
    data[4]=4;data[14]+=4;
    CHECK(!dv_contact_write(g.dv,p.service,data)); // unsupported turn
    CHECK(pins(g,false).ready);
}
int main(int argc,char **argv)
{
    if(argc!=6 && argc!=7){
        fprintf(stderr,"usage: %s rom1 sav1 rom2 sav2 left|right|both|late|late-right|loss|cancel|isolate|disconnect|pause [bios-dir]\n",argv[0]);
        return 2;
    }
    const char *mode=argv[5],*bios=argc==7?argv[6]:"bios";
    bool left=!strcmp(mode,"left"),right=!strcmp(mode,"right"),both=!strcmp(mode,"both");
    bool cancel=!strcmp(mode,"cancel"),isolate=!strcmp(mode,"isolate"),disconnect=!strcmp(mode,"disconnect");
    bool pause=!strcmp(mode,"pause"),interrupted=false;
    late=!strcmp(mode,"late");
    // The second radio becomes available 6.5 s after the first press.
    left|=late;
    if(!strcmp(mode,"late-right"))late=late_right=right=true;
    drop=!strcmp(mode,"loss");
    CHECK(left || right || both || drop || cancel || isolate || disconnect || pause);
    for(owner=0;owner<2;owner++){
        DcGuest g=load(argv[1+owner*2],argv[2+owner*2],bios);
        stations[owner].guest=g;check_rejection(g);
    }
    uint8_t service=pins(stations[0].guest,false).service;
    CHECK((service!=pins(stations[1].guest,false).service)==isolate);
    if(pause)CHECK(stations[0].guest.dv);
    for(ms=0;ms<13000;ms++){
        if(disconnect && ms>=800)disconnected=true;
        deliver(0);deliver(1);
        for(owner=0;owner<2;owner++){
            Station *s=&stations[owner];
            if(pause && owner==0 && !interrupted && s->wire.driving){
                // A Quick Menu interrupts TX. Drop the radio and resume
                // without a saved radio owner. No partial packet can escape.
                dc_wire_close(&s->wire,ms*1000LL,true);
                s->wire=(DcWire){.held=s->wire.held};
                disconnected=interrupted=true;
            }
            bool start=both || (owner?right:left || drop || isolate || pause);
            simulate(&stations[owner],start && ms>=1750 && ms<1870,
                     (cancel || isolate || disconnect || pause) && ms>=3000 && ms<3160);
        }
        if(ms>=3650 && !stations[0].wire.service && !stations[1].wire.service)break;
    }
    CHECK(interrupted==pause);
    bool skip=cancel || isolate || disconnect || pause;
    CHECK(turns==(skip?0:4));
    CHECK(stations[0].pulses+stations[1].pulses==((skip && !pause)?0:1));
    if(!skip)CHECK(stations[right || both].pulses==1);
    for(owner=0;owner<2;owner++){
        Station *s=&stations[owner];
        CHECK(!s->live && !s->wire.service && s->closing);
        CHECK(s->opens==1 || ((disconnect || (pause && owner)) && s->opens==2));
        CHECK(s->wire.received==(skip?0:2) && s->wire.sent==(skip?0:2));
        if(!skip)CHECK(mix_air_drained(&s->air));
        if(drop)CHECK(s->air.retries && s->air.duplicates);
        if(isolate)CHECK(!s->air.linked);
        if(s->guest.dv)dv_close(s->guest.dv);else dmc_close(s->guest.dmc);
    }
    printf("ok %c %s %u turns\n",service,mode,turns);
    return 0;
}
