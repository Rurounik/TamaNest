// SPDX-License-Identifier: GPL-3.0-or-later
// Keep the socket on the UI side. Only advance a parked guest on its own
// stack. Both endpoints must finish the last record before committing.
#include "u4_link.h"
typedef struct {
    U4Link link;
    IdPages pages;
    char input[U4_CHUNK+1];
    char mode;
    uint8_t activity;
    bool switch_to_rx;
    unsigned elapsed;
    int result;
} U4Room;

static void u4_run(void *arg)
{
    U4Room *r=arg;
    U4Link *u=&r->link;
    if(r->switch_to_rx){
        int rv=u4_listen(s_emu,&r->elapsed,tn4u_online_idle);
        if(!id_pages_ok(s_emu))rv=U4_ERROR;
        if(rv!=U4_DONE){r->result=rv;return;}
        r->switch_to_rx=false;
    }
    if(!u->started && !u4_start(u,s_emu,r->mode,r->activity)){
        r->result=U4_ERROR;return;
    }
    r->result=u4_step(u);
    if(!id_pages_ok(u->e))r->result=U4_ERROR;
}

static const char *u4_exchange(esp_transport_handle_t ws,void *context,const char *pin)
{
    U4Room *r=context;
    U4Link *u=&r->link;
    const bool resume=u4_returning(r->mode);
    r->switch_to_rx=false;r->elapsed=0;
    bool code=false,joined=resume,paired=resume,confirm=resume,released=false;
    char issued[7]={0};
    int64_t until=esp_timer_get_time()+12000000;
    if(resume){
        r->activity=4;
        until=u4_dress.until;
        dc_net_card(u4_title(r->mode),"WAIT PEER","C  CANCEL");
    }
    unsigned got=0,size=0;
    char *in=r->input;
    r->result=U4_READ;
    for(;;){
        if(esp_timer_get_time()>=until)return "TIMEOUT";
        if(dc_net_cancel()){
            char x='X';dc_net_send(ws,&x,1);return "CANCELLED";
        }
        if(r->result==U4_MORE){
            plus_dispatch(u4_run,r);plus_sync();
            if(r->result==U4_ERROR && r->switch_to_rx)return "RECEIVE AT HOME";
            if(r->result==U4_ERROR)return id_pages_ok(s_emu)?"NFC SYNC ERROR":"FLASH LOW RAM";
            if(r->result==U4_WRITE){
                for(unsigned i=0;i<u->size;i+=U4_CHUNK){
                    int n=(int)(u->size-i);
                    if(n>U4_CHUNK)n=U4_CHUNK;
                    if(esp_transport_ws_send_raw(ws,WS_TRANSPORT_OPCODES_FIN|DC_BINARY,
                       (char *)u->data+i,n,3000)!=n)return "LINK FAILED";
                }
                u->size=0;
                r->result=U4_MORE;
            }else if(r->result==U4_DONE){
                char a='A';
                if(!dc_net_send(ws,&a,1))return "LINK FAILED";
            }
            continue;
        }
        if(!(s_keys&2))released=true;
        if(paired && released && !confirm && (s_keys&2)){
            char b='B';
            if(!dc_net_send(ws,&b,1))return "LINK FAILED";
            confirm=true;
            dc_net_card("CONFIRMED","WAIT PEER","C  CANCEL");
        }
        bool binary=false;
        int n=dc_net_frame(ws,in,U4_CHUNK,&binary);
        if(n<0)return "DISCONNECTED";
        if(!n)continue;
        if(binary){
            if(!u->started || r->result!=U4_READ)return "BAD ORDER";
            if(!got){
                if(n<100 || u4_length((uint8_t *)in)>U4_MAX-4)return "BAD SIZE";
                size=u4_length((uint8_t *)in)+4;
            }
            if((unsigned)n!=(size-got>U4_CHUNK?U4_CHUNK:size-got))return "BAD CHUNK";
            memcpy(u->data+got,in,n);got+=n;
            if(got==size){
                if(!u4_accept(u,size))return "BAD RECORD";
                got=0;r->result=U4_MORE;
            }
        }else if(n==7 && *in=='C' && !pin[0] && !code && !joined){
            for(int i=1;i<7;i++)if(in[i]<'0'||in[i]>'9')return "BAD CODE";
            memcpy(issued,in+1,7);
            code=true;dc_net_card("ROOM CODE",in+1,"WAITING   C BACK");
            until=esp_timer_get_time()+183000000;
        }else if(n==1 && *in=='P' && !joined && (pin[0] || code)){
            char offer[2]={'P',r->mode};
            if(!dc_net_send(ws,offer,2))return "LINK FAILED";
            joined=true;
            until=esp_timer_get_time()+33000000;
            dc_net_card("4U ONLINE","PAIRED","CHECKING ACTIVITY");
        }else if(n==3 && *in=='R' && !paired && joined){
            char a=in[1],b=in[2];
            if(pin[0] && a==r->mode && b=='r' && strchr("gdxp",a)){
                r->mode='r';
                r->switch_to_rx=true;
            }
            if((pin[0]?b:a)!=r->mode)return "BAD ROLE";
            if(u4_role(a)!=1){char swap=a;a=b;b=swap;}
            const char *kinds="gdsxap";
            const char *kind=a?strchr(kinds,a):NULL;
            if(!kind || b!="rrlrmr"[kind-kinds])return "BAD PAIR";
            r->activity=2+(kind-kinds);
            paired=true;released=!(s_keys&2);
            dc_net_card(u4_title(a),a=='a'?"B MARRY?":a=='x'?
                (r->mode=='r'?"B RECEIVE?":"B SEND?"):"B START","C  CANCEL");
            until=esp_timer_get_time()+62000000;
        }else if((n==1 || n==33) && *in=='K'){
            if(!u->closed || r->result!=U4_DONE || !id_pages_ok(s_emu))return "EARLY END";
            if(n==33 && (r->activity!=3 ||
               !u4_remember(r->mode,code?issued:pin,in+1,esp_timer_get_time())))return "BAD TICKET";
            return NULL;
        }else if(n==1 && *in=='M')return "CHECK ACTIVITIES";
        else if(n==1 && *in=='N')return "CHOOSE ACTIVITY";
        else if(n==1 && *in=='Y')return "USE SEND + RECEIVE";
        else if(n==1 && *in=='X')return "ROOM CLOSED";
        else if(n==1 && *in=='E')return "SERVER ERROR";
        else if(n==1 && confirm && !u->started && *in==(u4_role(r->mode)>0?'S':'W')){
            dc_net_card("4U ONLINE",r->switch_to_rx?"RECEIVING":"LINKING","C  CANCEL");
            until=esp_timer_get_time()+145000000;
            r->result=U4_MORE;
        }else return "NOT CONFIRMED";
    }
}
