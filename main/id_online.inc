// SPDX-License-Identifier: GPL-3.0-or-later
// Included by plus_online.inc. Keep socket buffers off the UI stack.
#include "id_pages.h"
extern IdLink *irl_id;
typedef struct { IdLink link; IdPages pages; int result; } IdRoom;

static void id_run(void *arg)
{
    IdRoom *room=arg;
    for(int i=0;i<24;i++){
        room->result=id_step(&room->link);
        if(!id_pages_ok(room->link.e)){room->result=-1;break;}
        if(room->result!=ID_MORE)break;
    }
}
static const char *id_exchange(esp_transport_handle_t ws,void *context,const char *pin)
{
    IdRoom *room=context;
    IdLink *p=&room->link;
    bool paired=false,asked=false,code=false;
    int64_t until=esp_timer_get_time()+12000000;
    unsigned progress=0;
    for(;;){
        if(esp_timer_get_time()>=until)return "TIMEOUT";
        if(dc_net_cancel()){
            char x='X';dc_net_send(ws,&x,1);return "CANCELLED";
        }
        if(p->running){
            plus_dispatch(id_run,room);
            plus_sync();
            int n=room->result;
            if(n==ID_MORE)continue;
            if(n<1)return id_pages_ok(p->e)?"SYNC ERROR":"FLASH LOW RAM";
            if(!dc_net_send(ws,p->msg,n))return "LINK FAILED";
            if(p->turn>=progress+16){
                char label[18];
                snprintf(label,sizeof label,"PACKETS %u",(unsigned)p->turn);
                dc_net_card(label,"LINKING","C  CANCEL");
                progress=p->turn;
            }
            continue;
        }
        if(paired && !asked && !p->started && (s_keys&2)){
            char b='B';
            if(!dc_net_send(ws,&b,1))return "LINK FAILED";
            asked=true;
        }
        char *in=p->msg;
        int n=dc_net_read(ws,in,ID_WIRE);
        if(n<0)return "DISCONNECTED";
        if(!n)continue;
        if(n==7 && *in=='C' && !pin[0] && !code && !paired){
            for(int i=1;i<=6;i++)if(in[i]<'0'||in[i]>'9')return "BAD CODE";
            code=true;dc_net_card("ROOM CODE",in+1,"WAITING   C BACK");
            until=esp_timer_get_time()+93000000;
        }else if(n==1 && *in=='R' && !paired && (code||pin[0])){
            paired=true;
            dc_net_card("CONNECTED","B START","C  CANCEL");
            until=esp_timer_get_time()+34000000;
        }else{
            if(n==1 && *in=='E')return "SYNC ERROR";
            if(n==1 && *in=='X')return "ROOM CLOSED";
            if(!paired)return "LINK FAILED";
            if(n==1 && *in=='K')return p->closed && id_pages_ok(p->e)?NULL:"SYNC ERROR";
            if(!p->started){
                dc_net_card("ONLINE","LINKING","C  CANCEL");
                until=esp_timer_get_time()+152000000;
            }
            if(id_begin(p,in,n)==-1)return "SYNC ERROR";
        }
    }
}
static const char *id_connect(char mode,const char *pin)
{
    wifi_creds_load();
    wifi_txt_import();
    if(!s_wifi_ssid[0])return "SET WI-FI FIRST";
    if(!s_snap || s_snap_req || s_save_hold || !s_pg_on)return "SAVE BUFFER BUSY";
    portal_prepare();
    IdRoom *room=heap_caps_malloc(sizeof(*room),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if(!room)return "LOW MEMORY";
#if CONFIG_TAMANEST_BOARD_LCD154
    plus_lcd_reserve();
#endif
    Emu *e=s_emu;
    PlusSnapshot *backup=(PlusSnapshot *)(void *)s_snap;
    memcpy(&backup->original,e,sizeof(*e));
    memcpy(backup->gram,e->lcd.gram,sizeof backup->gram);
    for(int i=0;i<OVL_SLOTS;i++)memcpy(backup->sectors[i],e->ovl.mem[i],OVL_SIZE);
    id_reset(&room->link,e);
    const char *error="WI-FI FAILED";
    dc_release_keys();
    dc_net_card("ONLINE","WI-FI","CONNECTING");
    if(colour_station(&error)==ESP_OK){
        tc_io_write_hook=NULL;tc_flash_hook=NULL;
        tc_lcd_row_hook=NULL;tc_lcd_done_hook=NULL;
        id_pages_begin(&room->pages,e);
        tc_ir_setup(0,id_ctx);tc_ir_quiet=1;
        irl_id=&room->link;
        error=dc_net_room(mode,pin,room,id_exchange);
        plus_sync();
#if CONFIG_TAMANEST_BOARD_LCD154
        if(error==plus_lcd_tls_ram && !room->link.started){
            vTaskDelay(pdMS_TO_TICKS(150));
            if(dc_net_cancel())error="CANCELLED";
            else{
                error=dc_net_room(mode,pin,room,id_exchange);
                plus_sync();
            }
        }
#endif
        irl_id=NULL;
        tc_ir_off();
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
#if CONFIG_TAMANEST_BOARD_LCD154
    plus_lcd_restore();
#endif
    return error;
}
