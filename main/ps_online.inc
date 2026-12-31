// SPDX-License-Identifier: GPL-3.0-or-later
// Included from id_online.inc. The same checkpoint, PSRAM handoff, TLS
// connection and flash journal are used by P's and the iD series.
extern PsLink *irl_ps;
typedef struct { PsLink link; IdPages pages; int result; } PsRoom;
static void ps_run_online(void *arg)
{
    PsRoom *room=arg;
    for(int i=0;i<128;i++){
        room->result=ps_step(&room->link);
        if(!id_pages_ok(room->link.e)){room->result=-1;break;}
        if(room->result!=PS_RUN)break;
    }
}
static const char *ps_exchange(esp_transport_handle_t ws,void *context,const char *pin)
{
    PsRoom *room=context;
    PsLink *p=&room->link;
    char code[7]={0};
    bool guest=pin[0],asked=false,released=false;
    unsigned joined=0,total=0,seat=0,progress=0;
    int64_t until=esp_timer_get_time()+12000000;
    room->result=PS_WAIT;
    for(;;){
        if(esp_timer_get_time()>=until)return "TIMEOUT";
        if(dc_net_cancel()){
            char x='X';dc_net_send(ws,&x,1);return "CANCELLED";
        }
        if(room->result!=PS_WAIT){
            if(room->result==PS_RUN){
                plus_dispatch(ps_run_online,room);
                plus_sync();
            }
            int n=room->result;
            if(n==-1){
                static char detail[21];
                if(!id_pages_ok(p->e))return "FLASH LOW RAM";
                snprintf(detail,sizeof detail,"SYNC PS %u/%u",p->stage%100,p->requests%1000);
                return detail;
            }
            if(n>0){
                if(n==1){
                    if(!dc_net_send(ws,(char *)p->msg,1))return "LINK FAILED";
                    dc_net_card("P'S ONLINE","SYNC","C  CANCEL");
                }else if(esp_transport_ws_send_raw(ws,WS_TRANSPORT_OPCODES_FIN|DC_BINARY,
                                (char *)p->msg,n,3000)!=n)return "LINK FAILED";
                room->result=PS_RUN;
            }
            if(!p->closed && p->requests>=progress+5){
                char label[20];
                snprintf(label,sizeof label,"PACKETS %u",p->requests%1000);
                dc_net_card(label,"LINKING","C  CANCEL");
                progress=p->requests;
            }
            continue;
        }
        if(!(s_keys&2))released=true;
        if(!guest && released && total && joined==total && !asked && !p->started && (s_keys&2)){
            char b='B';asked=true;
            if(!dc_net_send(ws,&b,1))return "LINK FAILED";
        }
        bool binary=false;
        char *b=(char *)p->msg;
        int n=dc_net_frame(ws,b,PS_MSG,&binary);
        if(n<0)return "DISCONNECTED";
        if(!n)continue;
        if(binary){
            room->result=ps_input(p,n);
            if(room->result==-1)return p->stage==PS_IDENT?"CHECK PET IDS":"SYNC PS DATA";
            continue;
        }
        if(n==1 && *b=='X')return "ROOM CLOSED";
        if(n==1 && *b=='E')return "SYNC PS SERVER";
        if(n==7 && *b=='C' && !guest && !*code && !joined){
            for(int i=1;i<=6;i++)if(b[i]<'0' || b[i]>'9')return "BAD CODE";
            memcpy(code,b+1,6);
        }else if(n==4 && *b=='L' && !p->started && (guest || *code)){
            unsigned who=b[1]-'0',count=b[2]-'0',cap=b[3]-'0';
            if(cap<2 || cap>4 || count>cap || count<=joined || who>=count ||
               (guest!=(who!=0)) || (total && (who!=seat || total!=cap)) ||
               (!guest && ps_armed(p->e)!='0'+(int)cap))return "BAD ROOM";
            seat=who;total=cap;joined=count;
            char label[20];
            snprintf(label,sizeof label,"P'S ONLINE  %c/%c",'0'+(int)count,'0'+(int)cap);
            if(count==cap){
                released=!(s_keys&2);
                dc_net_card(label,guest?"WAIT HOST":"B START","C  CANCEL");
                until=esp_timer_get_time()+48000000;
            }else{
                dc_net_card(label,guest?"WAITING":code,guest?"C  CANCEL":"ROOM CODE   C BACK");
                until=esp_timer_get_time()+123000000;
            }
        }else if(n==3 && *b=='S' && !p->started && total && joined==total &&
                 b[1]=='0'+(int)seat && b[2]=='0'+(int)total){
            room->result=ps_start(p,seat,total);
            dc_net_card("P'S ONLINE","LINKING","C  CANCEL");
            until=esp_timer_get_time()+183000000;
        }else if(n==1 && *b=='K' && p->closed && p->stage==PS_CLOSED && id_pages_ok(p->e)){
            return NULL;
        }else return "SYNC PS ROOM";
    }
}
