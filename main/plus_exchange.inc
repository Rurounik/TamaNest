// SPDX-License-Identifier: GPL-3.0-or-later
// One room per native connection. Either player can press B. In a mixed
// room Plus Color or Hexagontchi calls the iD family, regardless of host.
static const char *plus_exchange(esp_transport_handle_t ws,void *context,const char *pin)
{
    PcLink *p=context;
    char in[PC_WIRE+1],out[PC_WIRE+1];
    bool paired=false,asked=false,code=false,released=false;
    int64_t until=esp_timer_get_time()+12000000;
    for(;;){
        if(esp_timer_get_time()>=until)return "TIMEOUT";
        if(dc_net_cancel()){
            out[0]='X';dc_net_send(ws,out,1);return "CANCELLED";
        }
        if(p->running){
            int send=plus_advance(p,out);
            if(send==PC_MORE)continue;
            if(send<1)return "SYNC ERROR";
            if(!dc_net_send(ws,out,send))return "LINK FAILED";
            continue;
        }
        if(!(s_keys&2))released=true;
        if(paired && released && !asked && !p->started && (s_keys&2)){
            out[0]='B';
            if(!dc_net_send(ws,out,1))return "LINK FAILED";
            asked=true;
        }
        int n=dc_net_read(ws,in,PC_WIRE);
        if(n<0)return "DISCONNECTED";
        if(!n)continue;
        if(n==7 && *in=='C' && !pin[0] && !code && !paired){
            for(int i=1;i<=6;i++)if(in[i]<'0'||in[i]>'9')return "BAD CODE";
            code=true;
            dc_net_card("ROOM CODE",in+1,"WAITING   C BACK");
            until=esp_timer_get_time()+93000000;
        }else if(n==1 && *in=='R' && !paired && (code||pin[0])){
            paired=true;released=!(s_keys&2);
            dc_net_card("CONNECTED","B START","C  CANCEL");
            until=esp_timer_get_time()+34000000;
        }else{
            if(n==1 && *in=='E')return "SYNC ERROR";
            if(n==1 && *in=='X')return "ROOM CLOSED";
            if(!paired)return "LINK FAILED";
            if(n==1 && *in=='K')return p->closed?NULL:"SYNC ERROR";
            if(!p->started){
                dc_net_card("ONLINE","LINKING","C  CANCEL");
                until=esp_timer_get_time()+32000000;
            }
            if(pc_begin(p,in,n)==-1)return "SYNC ERROR";
        }
    }
}
