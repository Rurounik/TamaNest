// SPDX-License-Identifier: GPL-3.0-or-later
// Minimal IDF event adapter, with the real menu and session under test.
#pragma once
enum {ESP_ERR_TIMEOUT=1,ESP_ERR_NO_MEM=2,ESP_ERR_ESP_TLS_CANNOT_RESOLVE_HOSTNAME=0x8001,
      ESP_ERR_ESP_TLS_FAILED_CONNECT_TO_HOST=0x8004,ESP_ERR_ESP_TLS_CONNECTION_TIMEOUT=0x8006,
      HTTP_EVENT_HEADERS_SENT=1,HTTP_EVENT_ON_DATA=2,HTTP_METHOD_POST=3,
      ESP_HTTP_CLIENT_TLS_VER_TLS_1_2=1,HTTP_ADDR_TYPE_INET=2,ESP_TLS_AF_INET=1};
typedef struct {void *user_data;int event_id,data_len;const char *data;} esp_http_client_event_t;
typedef struct {
    const char *url,*user_agent;
    int method,crt_bundle_attach,addr_type,tls_version,timeout_ms,buffer_size,buffer_size_tx,max_authorization_retries;
    bool disable_auto_redirect,keep_alive_enable;
    void *user_data;
    esp_err_t (*event_handler)(esp_http_client_event_t *);
} esp_http_client_config_t;
typedef esp_http_client_config_t *esp_http_client_handle_t;
static esp_http_client_config_t conf;
static char msg[66];
static int http_calls,http_flag,http_part=1,live_clients,ws_connects;
static bool http_enabled;
static const char **responses,**expected;
#define ESP_LOGW(...) ((void)0)
static void esp_transport_ssl_set_addr_family(void *h,int family){assert(h && family==ESP_TLS_AF_INET);}
static int esp_transport_ws_get_upgrade_request_status(void *h){assert(h);return 0;}
static void *esp_transport_get_error_handle(void *h){return h;}
static int esp_tls_get_and_clear_last_error(void *h,int *code,int *flags){
    assert(h);*code=-1234;*flags=http_flag;return 0;
}
static int esp_http_client_get_and_clear_last_tls_error(void *h,int *code,int *flags){
    return esp_tls_get_and_clear_last_error(h,code,flags);
}
static esp_http_client_handle_t esp_http_client_init(const esp_http_client_config_t *c){
    if(!http_enabled)return NULL;
    assert(!live_clients && c->tls_version==ESP_HTTP_CLIENT_TLS_VER_TLS_1_2 && c->disable_auto_redirect);
    assert(c->crt_bundle_attach && c->addr_type==HTTP_ADDR_TYPE_INET && c->method==HTTP_METHOD_POST);
    assert(c->keep_alive_enable && !strcmp(c->url,"https://iimyaheqigbmwlrvdela.supabase.co/functions/v1/tn84-room"));
    conf=*c;
    live_clients++;
    return &conf;
}
static void esp_http_client_cleanup(void *h){assert(h && live_clients==1);live_clients--;}
static int esp_http_client_set_header(void *h,const char *key,const char *val){
    assert(h && key && val);return 0;
}
static void esp_http_client_set_timeout_ms(void *h,int t){assert(h && t>0);}
static int esp_http_client_set_post_field(void *h,const char *s,int n){
    assert(h && n>0 && n<66);memcpy(msg,s,n);msg[n]=0;return 0;
}
static int esp_http_client_get_status_code(void *h){assert(h);return 200;}
static int esp_http_client_perform(void *h){
    assert(h && responses && *responses && expected && *expected);
    if(strcmp(msg,*expected))fprintf(stderr,"unexpected command %s wanted %s\n",msg,*expected);
    assert(!strcmp(msg,*expected++));
    const char *r=*responses++;
    http_calls++;
    if(!strcmp(r,"TLS"))return -1;
    esp_http_client_event_t evt={.user_data=conf.user_data,.event_id=HTTP_EVENT_HEADERS_SENT};
    conf.event_handler(&evt);
    if(!strcmp(r,"DROP"))return -1;
    evt.event_id=HTTP_EVENT_ON_DATA;
    while(*r){
        int n=(int)strlen(r);
        if(n>http_part)n=http_part;
        evt.data=r;evt.data_len=n;
        conf.event_handler(&evt);r+=n;
    }
    return 0;
}
