/* SPDX-License-Identifier: GPL-3.0-or-later
 * One HTTPS keep-alive connection per seat. The terminal response is tiny:
 * up to four 16-byte native messages in hex and a role, or a single status.
 * Never log the capability, code, payloads or credentials. */
#include "esp_http_client.h"
#include "esp_tls.h"
#include <stdio.h>
#define DC_VAULT_HOST "iimyaheqigbmwlrvdela.supabase.co"
typedef struct {
    esp_http_client_handle_t client;
    char response[130],request[66],token[33],error[21];
    int used,length;
    bool sent,excess,cert,cancel,start;
#ifdef ESP_PLATFORM
    TaskHandle_t task;
    uint32_t job;
#endif
} DcHttp;
static char dc_net_detail[21];
static void dc_net_diagnose(char dst[21],esp_err_t e,esp_err_t tls,int code,int flags,int status)
{
    if(flags)snprintf(dst,21,"CERT %04X",(unsigned)flags&65535u);
    else if(tls==ESP_ERR_ESP_TLS_CANNOT_RESOLVE_HOSTNAME)strcpy(dst,"DNS FAILED");
    else if(tls==ESP_ERR_ESP_TLS_FAILED_CONNECT_TO_HOST)strcpy(dst,"TCP CONNECT");
    else if(tls==ESP_ERR_ESP_TLS_CONNECTION_TIMEOUT || e==ESP_ERR_TIMEOUT)strcpy(dst,"NET TIMEOUT");
    else if(e==ESP_ERR_NO_MEM || tls==ESP_ERR_NO_MEM)strcpy(dst,"NET LOW MEMORY");
    else if(code)snprintf(dst,21,"TLS %04X",(unsigned)(code<0?0u-(unsigned)code:(unsigned)code)&65535u);
    else if(tls>0)snprintf(dst,21,"NET %04X",(unsigned)tls&65535u);
    else if(status>0 && status!=200)snprintf(dst,21,"HTTP %d",status);
    else snprintf(dst,21,"LINK %04X",(unsigned)e&65535u);
    ESP_LOGW(TAG,"[R84] %s e=%x tls=%x code=%d flags=%x status=%d",dst,(unsigned)e,
             (unsigned)tls,code,(unsigned)flags,status);
}
static esp_err_t dc_http_event(esp_http_client_event_t *evt)
{
    DcHttp *h=(DcHttp *)evt->user_data;
    if(evt->event_id==HTTP_EVENT_HEADERS_SENT)h->sent=true;
    if(evt->event_id==HTTP_EVENT_ON_DATA){
        int n=evt->data_len;
        if(n<0 || n>129-h->used)h->excess=true;
        else if(n){
            memcpy(h->response+h->used,evt->data,n);
            h->used+=n;
        }
    }
    return ESP_OK;
}
static void dc_http_close(DcHttp *h)
{
    if(h->client)esp_http_client_cleanup(h->client);
    h->client=NULL;
}
static void dc_http_perform(DcHttp *h)
{
    h->used=0;h->excess=false;h->sent=false;h->error[0]=0;h->cert=false;
    if(!h->client){
        const esp_http_client_config_t c={
            .url="https://" DC_VAULT_HOST "/functions/v1/tn84-room",
            .method=HTTP_METHOD_POST,.event_handler=dc_http_event,.user_data=h,
            .addr_type=HTTP_ADDR_TYPE_INET,.crt_bundle_attach=esp_crt_bundle_attach,
            .tls_version=ESP_HTTP_CLIENT_TLS_VER_TLS_1_2,
            .disable_auto_redirect=true,.max_authorization_retries=-1,
            .timeout_ms=15000,.buffer_size=1536,.buffer_size_tx=768,
            .keep_alive_enable=true,.user_agent="TamaNest/84"
        };
        h->client=esp_http_client_init(&c);
        if(!h->client){strcpy(h->error,"HTTP LOW MEMORY");return;}
        if(esp_http_client_set_header(h->client,"Content-Type","text/plain")!=ESP_OK ||
           esp_http_client_set_header(h->client,"Accept-Encoding","identity")!=ESP_OK){
            strcpy(h->error,"HTTP HEADERS");dc_http_close(h);return;
        }
    }
    esp_http_client_set_timeout_ms(h->client,h->token[0]?4800:15000);
    esp_err_t e=esp_http_client_set_post_field(h->client,h->request,h->length);
    if(e==ESP_OK)e=esp_http_client_perform(h->client);
    const int status=esp_http_client_get_status_code(h->client);
    if(e!=ESP_OK || status!=200){
        int code=0,flags=0;
        esp_err_t tls=esp_http_client_get_and_clear_last_tls_error(h->client,&code,&flags);
        h->cert=flags!=0;
        dc_net_diagnose(h->error,e,tls,code,flags,status);
        dc_http_close(h);
        return;
    }
    h->response[h->used]=0;
    if(h->excess || !h->used || strlen(h->response)!=(size_t)h->used)
        strcpy(h->error,"BAD RESPONSE");
}
#ifdef ESP_PLATFORM
/* Keep TLS off the 8 KiB launcher stack. UI remains the single owner of the
 * paused core, display and keys. A job finishes before its buffers are reused. */
static void dc_http_worker(void *arg)
{
    DcHttp *h=(DcHttp*)arg;
    for(;;){
        ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
        if(__atomic_load_n(&h->job,__ATOMIC_ACQUIRE)==2)break;
        dc_http_perform(h);
        __atomic_store_n(&h->job,0,__ATOMIC_RELEASE);
    }
    dc_http_close(h);
    __atomic_store_n(&h->job,0,__ATOMIC_RELEASE);
    vTaskDelete(NULL);
}
#endif
static void dc_http_keys(DcHttp *h)
{
    if(dc_net_cancel())h->cancel=true;
    if(s_keys&2)h->start=true;
}
static void dc_http_job(DcHttp *h,bool stop)
{
#ifdef ESP_PLATFORM
    __atomic_store_n(&h->job,stop?2:1,__ATOMIC_RELEASE);
    xTaskNotifyGive(h->task);
    while(__atomic_load_n(&h->job,__ATOMIC_ACQUIRE)){
        if(!stop)dc_http_keys(h);
        vTaskDelay(pdMS_TO_TICKS(10)?pdMS_TO_TICKS(10):1);
    }
#else
    if(stop)dc_http_close(h);else dc_http_perform(h);
#endif
}
static const char *dc_http_post(DcHttp *h,const char *cmd,int n)
{
    int off=h->token[0]?32:0;
    if(n<1 || n>33)return "BAD REQUEST";
    if(off)memcpy(h->request,h->token,32);
    memcpy(h->request+off,cmd,n);
    h->length=off+n;
    h->request[h->length]=0;
    dc_http_job(h,false);
    /* Only retry an authenticated command. A lost create/join response
     * must never open a second room or take a second seat. */
    if(*h->error && !h->client && !h->cert && off && !h->cancel && *cmd!='X'){
        vTaskDelay(pdMS_TO_TICKS(150));
        dc_http_job(h,false);
    }
    if(*h->error){strcpy(dc_net_detail,h->error);return dc_net_detail;}
    if(h->used==1)switch(h->response[0]){
        case 'L':return "TRY LATER";
        case 'N':return "CODE OR MODE";
        case 'T':return "ROOM BUSY";
        case 'X':return "ROOM CLOSED";
        case 'E':return "ROOM REJECTED";
    }
    return NULL;
}
static const char *dc_http_session(DcHttp *h,DcBattle *b,const char *pin)
{
    const bool join=pin[0]!=0;
    char cmd[34]={join?'J':'H',(char)b->mode};
    if(join)memcpy(cmd+2,pin,6);
    const char *err=dc_http_post(h,cmd,join?8:2);
    if(err)return err;
    const int prefix=join?1:7;
    char *data=h->response;
    if(h->used!=prefix+32 || data[0]!=(join?'R':'C') ||
       strspn(data+prefix,"0123456789abcdef")!=32)return "BAD SESSION";
    memcpy(h->token,data+prefix,32);
    data[prefix]=0;
    bool paired=join;
    if(!join){
        if(strspn(data+1,"0123456789")!=6)return "BAD CODE";
        dc_net_card("ROOM CODE",data+1,"WAITING   C BACK");
    }else dc_net_card("CONNECTED","B START","C  CANCEL");
    h->start=false;
    int64_t until=esp_timer_get_time()+(join?32000000:90000000);
    int send=0;
    while(!b->done){
        int64_t next=esp_timer_get_time()+(send?0:b->started?80000:paired?260000:850000);
        while(!h->cancel && esp_timer_get_time()<next){
            dc_http_keys(h);
            if(h->start && paired && !b->started)break;
            vTaskDelay(pdMS_TO_TICKS(10)?pdMS_TO_TICKS(10):1);
        }
        if(h->cancel)return "CANCELLED";
        if(esp_timer_get_time()>=until)return "TIMEOUT";
        if(!send){cmd[0]=(paired && !b->started && h->start)?'B':'?';send=1;}
        h->start=false;
        err=dc_http_post(h,cmd,send);
        if(err)return err;
        send=0;
        if(*data=='K' && h->used==1){
            if(dc_net_step(b,data,1,cmd)!=0 || !b->done)return "EARLY ACK";
            break;
        }
        if(h->cancel)return "CANCELLED";
        if(*data=='.' && h->used==1 && !paired)continue;
        if(*data=='R' && h->used==1 && !b->started){
            if(!paired){
                paired=true;h->start=false;until=esp_timer_get_time()+32000000;
                dc_net_card("CONNECTED","B START","C  CANCEL");
            }
            continue;
        }
        if((*data!='S' && *data!='W') || (h->used-1)%32)return "BAD REPLY";
        if(!b->started){
            paired=true;
            dc_net_card("ONLINE","BATTLE","SYNCING");
            until=esp_timer_get_time()+18500000;
            send=dc_net_step(b,data,1,cmd);
            if(send<0)return "SYNC START";
        }
        int records=(h->used-1)/32;
        if((*data=='S')!=b->first || records>4 ||
           (send==33 ? records!=0 : (records!=b->turn && records!=b->turn+1)))return "TURN ERROR";
        if(records==b->turn+1){
            const char *p=data+32*b->turn;
            char wire[33];
            wire[0]='F';memcpy(wire+1,p+1,32);
            send=dc_net_step(b,wire,33,cmd);
            if(send<0)return "SYNC ERROR";
        }
    }
    return NULL;
}
static const char *dc_net_https(DcBattle *b,const char *pin,bool *fallback)
{
    DcHttp h={0};
    *fallback=false;
#ifdef ESP_PLATFORM
    if(xTaskCreatePinnedToCore(dc_http_worker,"dc_https",12288,&h,5,&h.task,0)!=pdPASS){
        *fallback=true;
        return "HTTPS NO STACK";
    }
#endif
    dc_net_card("ONLINE","VAULT",pin[0]?"JOINING ROOM":"OPENING ROOM");
    const char *error=dc_http_session(&h,b,pin);
    if(error && h.token[0] && h.client && *h.response!='X'){
        char keep[21];
        memcpy(keep,dc_net_detail,sizeof keep);
        dc_http_post(&h,"X",1);
        memcpy(dc_net_detail,keep,sizeof keep);
    }
    *fallback=error && !h.token[0] && !h.sent && !h.cert && !h.cancel && *h.error;
    dc_http_job(&h,true);
    if(h.cancel && error)error="CANCELLED";
    memset(&h,0,sizeof h);
    return error;
}
