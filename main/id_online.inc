// SPDX-License-Identifier: GPL-3.0-or-later
// Included by plus_online.inc. Keep socket buffers off the UI stack.
#include "id_pages.h"
#include "id_stream.h"
extern IdLink *irl_id;
typedef struct {
    // Both iD L receivers use the same memory handoff and flash rollback.
    union { IdLink link; PcLink plus; };
    IdPages pages;
    IdStream io;
    int result;
    char ps_pair,mode;
} IdRoom;

static void id_run(void *arg)
{
    IdRoom *room=arg;
    for(int i=0;i<128;i++){
        room->result=is_step(&room->io,&room->link);
        if(!id_pages_ok(room->link.e)){room->result=-1;break;}
        if(room->result!=ID_MORE)break;
    }
}
// Room storage is freed before plus_menu draws the error card. Keep the
// short label in the UI task and expose only protocol progress, never data.
static const char *id_problem(const IdRoom *room,const char *reason)
{
    static char msg[21];
    snprintf(msg,sizeof msg,"SYNC %.6s %u/%u",reason,
             (unsigned)room->link.turn%1000u,room->io.serial%1000u);
    return msg;
}
static const char *id_exchange(esp_transport_handle_t ws,void *context,const char *pin)
{
    IdRoom *room=context;
    IdLink *p=&room->link;
    IdStream *io=&room->io;
    memset(io,0,sizeof *io);
    room->result=ID_WAIT;
    bool paired=false,asked=false,code=false,released=true;
    char pair=room->ps_pair;
    int64_t until=esp_timer_get_time()+12000000;
    unsigned progress=0;
#ifdef ESP_PLATFORM
    int64_t began=0;
#endif
    for(;;){
        if(esp_timer_get_time()>=until)return "TIMEOUT";
        if(dc_net_cancel()){
            char x='X';dc_net_send(ws,&x,1);return "CANCELLED";
        }
        if(room->result!=ID_WAIT){
            plus_dispatch(id_run,room);
            plus_sync();
            int n=room->result;
            if(n==ID_MORE || n==ID_WAIT)continue;
            // A P's may end a transfer early (e.g. no stamp card).
            // Keep the checkpoint, never synthesize a successful response.
            if(n<1 && (pair=='S' || pair=='N') && id_pages_ok(p->e) &&
               (io->stage==IS_OK || (io->stage==IS_PUT && io->serial)))
                return "CHECK ITEM OR CARD";
            if(n<1)return id_pages_ok(p->e)?id_problem(room,p->turn<4?"IR":p->turn<14?"SETUP":"LOCAL"):"FLASH LOW RAM";
            if(io->binary){
                if(esp_transport_ws_send_raw(ws,WS_TRANSPORT_OPCODES_FIN|DC_BINARY,
                    (char *)io->buf,n,2000)!=n)return "LINK FAILED";
            }else if(!dc_net_send(ws,p->msg,n))return "LINK FAILED";
            if(io->serial>=progress+4 && !p->closed){
                char label[18];
                snprintf(label,sizeof label,"PACKETS %u",4+io->serial);
                dc_net_card(label,"LINKING","C  CANCEL");
                progress=io->serial;
            }
            continue;
        }
        if(!(s_keys&2))released=true;
        if(paired && !asked && !p->started && released && (s_keys&2)){
#ifdef ESP_PLATFORM
            began=esp_timer_get_time();
#endif
            char b='B';
            if(!dc_net_send(ws,&b,1))return "LINK FAILED";
            asked=true;
            if(pair)dc_net_card("CONFIRMED","WAIT PEER","C  CANCEL");
        }
        char *in=(char *)io->buf;
        bool binary=false;
        int n=dc_net_frame(ws,in,ID_BIN,&binary);
        if(n<0)return "DISCONNECTED";
        if(!n)continue;
        if(binary!=(n>=8 && (uint8_t)in[0]==ID_MAGIC))return id_problem(room,"FRAME");
        if(binary && (!p->started || p->turn<4))return id_problem(room,"EARLY");
        if(n==7 && *in=='C' && !pin[0] && !code && !paired){
            for(int i=1;i<=6;i++)if(in[i]<'0'||in[i]>'9')return "BAD CODE";
            code=true;dc_net_card("ROOM CODE",in+1,"WAITING   C BACK");
            until=esp_timer_get_time()+93000000;
        }else if(n==1 && (*in=='R' || *in=='P') && !paired && (code||pin[0])){
            if(*in=='P'){
                if(!strchr("UBLM",room->mode))return "BAD ROOM";
                pair=(room->mode=='U' || room->mode=='L')?'U':'B';
            }else if(pair=='U' || pair=='B')return "BAD ROOM";
            paired=true;
            if(pair){
                released=!(s_keys&2);
                const char *label=pair=='S'?"EXCHANGE - GIVE":pair=='N'?"EXCHANGE - RECEIVE":
                    pair=='U'?"P'S + iD L PLAY":pair=='B'?"P'S + iD L PROPOSE":
                    pair=='A'?"PROPOSE":pair=='Q'?"GOODBYE":pin[0]?"VISIT - GO":"VISIT - WELCOME";
                dc_net_card(label,(pair=='A' || pair=='B')?"B MARRY?":"B START","C  CANCEL");
            }else dc_net_card("CONNECTED","B START","C  CANCEL");
            until=esp_timer_get_time()+34000000;
        }else{
            if(n==1 && *in=='E')return id_problem(room,"SERVER");
            if(n==1 && *in=='X')return "ROOM CLOSED";
            if(!paired)return "LINK FAILED";
            if(n==1 && *in=='K'){
                if(!p->closed || io->stage!=IS_DONE || !id_pages_ok(p->e))return id_problem(room,"COMMIT");
#ifdef ESP_PLATFORM
                ESP_LOGI(TAG,"R91 link %u messages, %u ms",4+io->serial,
                    (unsigned)((esp_timer_get_time()-began)/1000));
#endif
                return NULL;
            }
            if(!p->started){
                if(pair && (!asked || n!=1 || *in!=(pin[0]?'w':'s')))return "NOT CONFIRMED";
#ifdef ESP_PLATFORM
                if(!began)began=esp_timer_get_time();
#endif
                dc_net_card("ONLINE","LINKING","C  CANCEL");
                until=esp_timer_get_time()+152000000;
            }
            room->result=is_begin(io,p,in,n);
            if(room->result==-1)return id_problem(room,"INPUT");
        }
    }
}
#ifdef TN_PS_TASK
#include "ps_online.inc"
#endif
#ifdef TN_4U_TASK
#include "u4_online.inc"
#endif
static const char *id_connect(char mode,const char *pin)
{
    wifi_creds_load();
    wifi_txt_import();
    if(!s_wifi_ssid[0])return "SET WI-FI FIRST";
    if(!s_snap || s_snap_req || s_save_hold || !s_pg_on)return "SAVE BUFFER BUSY";
    portal_prepare();
    const bool plus=pc_carrier(mode);
    size_t bytes=sizeof(IdRoom);
#ifdef TN_4U_TASK
    const bool four=s_emu->dev.nfc_pn512;
    if(four)bytes=sizeof(U4Room);
#endif
#ifdef TN_PS_TASK
    const bool play=id_kind==M_PS && (mode=='W' || (mode>='2' && mode<='4'));
    if(play)bytes=sizeof(PsRoom);
#endif
    void *room=heap_caps_malloc(bytes,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if(!room)return "LOW MEMORY";
    colour_reserve();
    Emu *e=s_emu;
    PlusSnapshot *backup=(PlusSnapshot *)(void *)s_snap;
    memcpy(&backup->original,e,sizeof(*e));
    memcpy(backup->gram,e->lcd.gram,sizeof backup->gram);
    for(int i=0;i<OVL_SLOTS;i++)memcpy(backup->sectors[i],e->ovl.mem[i],OVL_SIZE);
    IdPages *pages;
    const bool *started;
    RoomExchange exchange;
    uint32_t flag=0;
#ifdef TN_PS_TASK
    if(id_kind==M_PS)flag=0xdb3;
#endif
#ifdef TN_4U_TASK
    if(four){
        U4Room *r=room;
        r->mode=mode;
        memset(&r->link,0,offsetof(U4Link,data));
        pages=&r->pages;started=&r->link.started;exchange=u4_exchange;
    }else
#endif
#ifdef TN_PS_TASK
    if(play){
        PsRoom *ps=room;
        memset(&ps->link,0,sizeof ps->link);
        ps->link.e=e;
        pages=&ps->pages;started=&ps->link.started;exchange=ps_exchange;
    }else
#endif
    {
        IdRoom *id=room;
        pages=&id->pages;
        if(plus){
            pc_reset(&id->plus,e,mode);
            started=&id->plus.started;exchange=plus_exchange;
        }else{
            id->mode=mode;
            id->ps_pair=flag?mode:0;
            id_reset(&id->link,e);
            started=&id->link.started;exchange=id_exchange;
        }
    }
    const char *error="WI-FI FAILED";
    dc_release_keys();
    dc_net_card("ONLINE","WI-FI","CONNECTING");
    if(colour_station(&error)==ESP_OK){
        tc_io_write_hook=NULL;tc_flash_hook=NULL;
        tc_lcd_row_hook=NULL;tc_lcd_done_hook=NULL;
        id_pages_begin(pages,e);
#ifdef TN_4U_TASK
        if(four){
            error=colour_room(mode,pin,room,exchange,started);
            tc_dep_end(!error);
            if(!error)tn4u_dress_follow(((U4Room *)room)->mode=='r' && ((U4Room *)room)->activity==3);
        }else
#endif
        {
        tc_ir_setup(flag,plus?0:id_ctx);tc_ir_quiet=1;
#ifdef TN_PS_TASK
        if(play)irl_ps=&((PsRoom *)room)->link;
        else
#endif
        if(plus){
            e->dev.ir_gpio=true;e->dev.ir_gpio_rx_bit=3;
            irl_plus=&((IdRoom *)room)->plus;
        }else irl_id=&((IdRoom *)room)->link;
        error=colour_room(mode,pin,plus?(void *)irl_plus:room,exchange,started);
#ifdef TN_PS_TASK
        irl_ps=NULL;
#endif
        irl_id=NULL;
        tc_ir_off();
        if(plus){
            irl_plus=NULL;
            e->dev.ir_gpio=backup->original.dev.ir_gpio;
            e->dev.ir_gpio_rx_bit=backup->original.dev.ir_gpio_rx_bit;
        }
        }
        id_pages_end(!error);
        tc_io_write_hook=tone_hook;tc_flash_hook=flash_hook;
        tc_lcd_row_hook=lcd_row_hook;tc_lcd_done_hook=lcd_done_hook;
    }else if(!error)error="WI-FI FAILED";
    wifi_off();
    if(error){
        memcpy(e,&backup->original,sizeof(*e));
        memcpy(e->lcd.gram,backup->gram,sizeof backup->gram);
        for(int i=0;i<OVL_SLOTS;i++)memcpy(e->ovl.mem[i],backup->sectors[i],OVL_SIZE);
    }
    heap_caps_free(room);
    colour_restore();
    return error;
}
