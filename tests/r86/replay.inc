// SPDX-License-Identifier: GPL-3.0-or-later
// Simulate only the native GPIO peripheral in the live test. Byte patterns
// were captured with fresh, dummy-name test pets in the private S3 run.
static const char *const traces[4][5]={
    { // CC
        "F000625148d009d02286c6c6c6c010b000000000000000010",
        "F001a54e28d009d02286c6c6c6c010b000000000000000010",
        "F0023934f8d01b102326c6c6c6c010b00000000000000002f",
        "F0027daa58d049d02286c6c6c6c010b020000000000000016",
        "F002c1ed88d05b102326c6c6c6c010b020000000000000035",
    },
    { // HH
        "F00060452ad009c440b6c6c6c6c010b2a000000000000007e",
        "F001a4b93ad009c440b6c6c6c6c010b2a000000000000007e",
        "F00239225ad01bf44186c6c6c6c010b2a00000000000000af",
        "F0027ec18ad049c440b6c6c6c6c010b02000000000000005a",
        "F002c371fad05bf44186c6c6c6c010b02000000000000008b",
    },
    { // TC
        "F000604528d009c440b6c6c6c6c010b2a000000000000005e",
        "F001a46de8d009c440b6c6c6c6c010b2a000000000000005e",
        "F002398128d01a6020c6c6c6c6c010b0000000000000000fe",
        "F0027e1938d049c440b6c6c6c6c010b02000000000000003a",
        "F002c2a838d05a6020c6c6c6c6c010b020000000000000004",
    },
    { // CT
        "F000637e18d00b102326c6c6c6c010b00000000000000002e",
        "F001146ef8d00b102326c6c6c6c010b00000000000000002e",
        "F001a7d468d01bf44186c6c6c6c010b2a000000000000008f",
        "F001ed2358d02b102326c6c6c6c010b000000000000000030",
        "F002311a08d03bf44186c6c6c6c010b2a0000000000000091",
    },
};
static const char pair_modes[4][3]={"CC","HH","TC","CT"};
enum {M_PLUS=1, M_PS=5, SCR_W=480, SCR_H=480};
static bool s_emu_parked=true,s_emu_task_alive=true,s_date_plus=true,plus_offer=true;
static bool plus_reanchor,s_present_on=true,s_presenting,s_vlcd_direct,s_hexa;
static bool s_ready_new,s_ready_big,s_r02_frame_valid,s_lcd_off_shown,s_clock_redraw;
static bool s_bars_redraw,s_show_all,s_bat_redraw,s_shotbar_on,s_touch_game;
static int s_pm_ui,s_r02_frame_madctl,s_r02_frame_inv;
static uint8_t s_btn_mask;
static int64_t s_ready_t;
static TaskHandle_t s_emu_task_h;
static SemaphoreHandle_t s_ready_mtx,s_present_req;
static uint16_t (*s_gram)[128],(*s_ready)[128];
static void pm_hold(int lock,bool on){}
static void touch_enable(bool on){}
static void bezel_draw(void){}
static void tone_reset(void){}
static void panel_fill_black(int x,int y,int w,int h){}
static void irl_strip_release(bool off){}
static bool radio=true;
static bool is_ps_seat(void){
    return scenario>=15 && (scenario<=20 || mode=='U' || mode=='B');
}
static void irl_game_end(void){radio=false;}
bool irl_plus_stopped(void){return !radio;}
static bool irl_plus_idle(bool armed){return armed && radio;}
static void irl_game_start(unsigned x,unsigned y,int type,TaskHandle_t task){
    assert(!radio && type==(s_date_plus?M_PLUS:is_ps_seat()?M_PS:3) && task==s_emu_task_h);radio=true;
}
uint8_t tc_ir_touched;
void tc_ir_setup(uint32_t flag,uint32_t ptr){assert(!radio);if(is_ps_seat())assert(flag==0xdb3 && !ptr);else assert(!flag);}
void tc_ir_off(void){}
void (*tc_flash_hook)(Emu *,int,uint32_t);
void (*tc_lcd_done_hook)(Emu *,int,int,int,int);
void (*tc_lcd_row_hook)(Emu *,int,int,int);
void (*tc_io_write_hook)(Emu *);
#define tone_hook NULL
#define flash_hook NULL
#define lcd_row_hook NULL
#define lcd_done_hook NULL
typedef struct {bool touch,down;int64_t a,warm;} PlusInput;
static bool emu_call_here(void (*fn)(void *),void *arg){fn(arg);return true;}
PcLink *irl_plus;
static unsigned record;
static uint32_t us_of(const char *frame){
    uint32_t n=0;
    for(int i=1;i<=8;i++)n=16*n+pc_hex(frame[i]);
    return n;
}
void periph_rtc_ms(Emu *e){}
void periph_buttons(Emu *e,uint8_t k){e->btn_mask=k;}
#include "../r88/uart.inc"
#include "../r92/live.inc"
#include "ps_peer.h"
bool tc_run(Emu *e,uint64_t until){
    if(irl_ps)return ps_fake_uart(e,until);
    if(irl_id)return uart_tick(e,until);
    PcLink *p=irl_plus;
    assert(!radio && e==s_emu && p->e==e);
    e->cycles=until;
    if(record==5){e->ioram[0x274]=0;return false;}
    const char *frame=traces[scenario-5][record];
    unsigned start=us_of(frame);
    bool tx=p->first==(record<2 || record==3);
    if(tx){
        if(pc_now(p)/20<start)return false;
        uint64_t t=p->origin+20*start;
        pc_mark(p,1,t);
        t+=9592*20;pc_mark(p,0,t);t+=2427*20;
        for(int i=0;i<160;i++){
            int b=16*pc_hex(frame[9+2*(i/8)])+pc_hex(frame[10+2*(i/8)]);
            pc_mark(p,1,t);t+=457*20;pc_mark(p,0,t);
            t+=20*((b>>(i%8))&1?1331:731);
        }
        pc_mark(p,1,t);t+=1188*20;pc_mark(p,0,t);
        e->cycles=t;
    }else{
        if(p->rx==PC_EDGES || pc_now(p)<p->edge[PC_EDGES-1])return false;
        // Reconstruct the received frame independently from the RX edges.
        assert(p->edge[0]/20==start+5000);
        char data[PC_WIRE+1];
        snprintf(data,sizeof data,"F%08x",start);
        for(int i=0;i<20;i++){
            uint8_t b=0;
            for(int j=0;j<8;j++){
                int k=2+16*i+2*j;
                if((p->edge[k+2]-p->edge[k])/20>1500)b|=1<<j;
            }
            snprintf(data+9+i*2,3,"%02x",b);
        }
        assert(!strcmp(data,frame));
        printf("TN PLUS RX %u %s\n",record,data);
        pc_low(p,until);
        if(record==4)e->ioram[0x274]=0;
    }
    record++;
    return false;
}
#define SAVE_POOL_BYTES (OVL_SIZE*OVL_SLOTS)
#define SAVE_GRAM_BYTES (128*128*2)
static uint8_t *s_snap;
static bool s_snap_req,s_save_hold;
static uint8_t *s_date;
_Static_assert(PSA_ERROR_INSUFFICIENT_MEMORY==-141,"PSA memory status");
#include "../r99/live.inc"
// Verify nonblocking controller reset. A held finger must not open HOST.
#define BSP_LCD_TOUCH_RST 0
#define gpio_set_level(pin,level) assert((level)==1)
#define touch_ready(on) assert(on)
#include "plus_online.inc"
#undef touch_ready
#undef gpio_set_level
#undef BSP_LCD_TOUCH_RST
static void parked(void *arg){
    for(;;){plus_service();vTaskDelay(1);}
}
static void test_room_ui(void){
    bool host=role=='H';
    if(s_date_plus){
        mode=pair_modes[scenario-5][host==((scenario&1)!=0)?0:1];
        s_hexa=mode!='C';
    }
    s_dmc_active=false;
    s_emu=s_emu_buf;
    s_emu->dev.ir_gpio=s_date_plus;
    s_emu->ioram[0x274]=0x84;
    s_emu->cmu.mclk_hz=20000000;
    s_emu->a0ram[0x2de2]=mode=='H';
    if(scenario==15){
        s_emu->a0ram[0xe63]=0x13;
        s_emu->a0ram[0xe64]=host?3:4;
        s_emu->a0ram[0xe65]=host?3:0;
        s_emu->a0ram[0xe66]=host?1:0;
        s_emu->a0ram[0xdb3]=host?0:2;
        s_emu->ioram[0xb15]=!host;
        s_emu->ioram[0x277]=host?12:4;
        s_emu->cmu.mclk_hz=18432000;
        s_emu->pc=host?0x02517f1e:0x0250bdb2;
        assert(ps_wait_mode(s_emu)==mode);
    }else if(scenario>=25){
        s_emu->dev.nfc_pn512=true;
    }else if(!s_date_plus){
        s_emu->ioram[0x277]=0x0c;
        s_emu->cmu.mclk_hz=18432000;
        assert(id_armed(s_emu));
        if(is_ps_seat()){
            uint32_t stack[9]={4,0,0x02500a40};
            s_emu->pc=0x02500fc6;s_emu->sp=0x4e00;
            s_emu->a0ram[0xe62]=1;
            s_emu->a0ram[0xe63]=mode=='A'?0x15:mode=='O'||mode=='Q'?0x16:0x14;
            stack[6]=mode=='A'?0x024fe710:mode=='S'?0x024fe5be:mode=='N'?0x024fe55e:0x024fe618;
            stack[8]=mode=='Q'?0x024ffd0c:0x024ffa34;
            if(scenario>=21){
                s_emu->a0ram[0xe62]=2;
                s_emu->a0ram[0xe63]=mode=='U'?2:3;
                stack[6]=mode=='U'?0x024fe618:0x024fe710;
                stack[8]=mode=='U'?0x024ff444:0;
            }
            memcpy(s_emu->a0ram+s_emu->sp,stack,sizeof stack);
            assert(ps_online_mode(s_emu)==mode);
        }
    }
    s_ready=heap_caps_calloc(1,32768,MALLOC_CAP_SPIRAM);
    s_emu->lcd.gram=s_gram=heap_caps_calloc(1,32768,MALLOC_CAP_SPIRAM);
    assert(s_gram && s_ready);
    for(int i=0;i<OVL_SLOTS;i++){
        s_emu->ovl.mem[i]=heap_caps_calloc(1,OVL_SIZE,MALLOC_CAP_SPIRAM);
        assert(s_emu->ovl.mem[i]);
    }
    s_ready_mtx=xSemaphoreCreateMutex();
    s_present_req=xSemaphoreCreateBinary();
    assert(xTaskCreatePinnedToCore(parked,"guest",16384,NULL,7,&s_emu_task_h,1)==pdPASS);
    s_snap=heap_caps_malloc(sizeof(Emu)+SAVE_POOL_BYTES+SAVE_GRAM_BYTES,MALLOC_CAP_SPIRAM);
    assert(s_snap && esp_ptr_internal(s_emu));
    s_date=s_emu->dstram+0x16f;
    s_emu->fw_ptr=s_emu->a0ram+8;
    internal_before=heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
    // Exercise a tap from STAND BY on both sides of the P's + iD L link.
    PlusInput input={0};
    if(scenario>=25){
        s_keys=0;
        assert(!plus_poll(&input,esp_timer_get_time(),true));
        assert(!plus_poll(&input,esp_timer_get_time()+250000,true));
        assert(!step && !plus_reanchor && s_present_on);
        screen_ready=true;
        assert(plus_poll(&input,esp_timer_get_time()+500000,true));
        assert(four_complete && !s_btn_mask && s_ready_new && !id_pages);
    }else if(scenario>=21){
        s_keys=0;
        assert(!plus_poll(&input,1000000,true));
        assert(!plus_poll(&input,1121000,true));
        screen_ready=true;
        assert(plus_poll(&input,1200000,true));
        assert(input.touch && input.down);
    }else{
        s_keys=1;
        assert(!plus_poll(&input,1000000,true));
        assert(plus_poll(&input,1800000,true));
    }
    assert(plus_reanchor && s_present_on && !s_vlcd_direct && radio && !irl_plus);
    assert(s_emu==s_emu_buf && s_emu->lcd.gram==s_gram);
    assert(s_date==s_emu->dstram+0x16f && s_emu->fw_ptr==s_emu->a0ram+8);
    if(s_date_plus)assert(s_ready_new && record==5 && !pc_armed(s_emu) && !s_btn_mask);
    else if(scenario>=25)assert(!irl_id && !irl_ps);
    else if(scenario==15){
        assert(s_ready_new && !irl_ps && !irl_id && !id_pages && !tc_pg_wptr && !tc_big_erase);
        assert(ps_verified==(host?78:63) && !s_btn_mask);
        printf("TN GROUP %u\n",ps_verified);
    }else {
        assert(s_ready_new && !irl_id && !id_pages && !tc_pg_wptr && !tc_big_erase);
        assert(sent88==turns88()/2 && received88==sent88 && !s_btn_mask);
        printf("TN UART %u %u\n",sent88,received88);
    }
    printf("TN PASS %c %c\n",role,mode);
}

static void test_plus(void){test_room_ui();}
static void test_id(void){
    const char *pairs[]={"II","VI","LL","FF","GR","MM",NULL,"SN","NS","AA","OO","QQ","UL","LU","BM","MB"};
    s_date_plus=false;
    id_offer=mode=pairs[scenario-9][role!='H'];
    id_kind=is_ps_seat()?M_PS:3;
    test_room_ui();
}
