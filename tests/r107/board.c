// SPDX-License-Identifier: GPL-3.0-or-later
// Host contract tests: the bus and time are synthetic. No current model.
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "pins.h"
#include "battery_axp2101.h"
#define EXT_RAM_BSS_ATTR
#define ESP_OK 0
#define LOW_BAT_PCT 5
#define TL_AUTOTEST 0
#define pdMS_TO_TICKS(ms) (ms)
#define PANEL_WAKE_MS 80
typedef int gpio_num_t;
enum {GPIO_MODE_DISABLE,GPIO_PULLUP_ONLY,GPIO_PULLDOWN_ONLY,GPIO_MODE_INPUT,GPIO_PULLUP_ENABLE};
static int pulls[49], sel[49], active[49];
static int gpio_sleep_sel_dis(int pin){active[pin]++;return 0;}
static int gpio_sleep_sel_en(int pin){sel[pin]++;return 0;}
static int gpio_sleep_set_pull_mode(int pin,int mode){pulls[pin]=mode;return 0;}
static int gpio_sleep_set_direction(int pin,int mode){assert(mode==0);return 0;}
static int64_t now=1000000;
static int64_t esp_timer_get_time(void){return now;}
static void vTaskDelay(int ticks){now+=ticks*1000;}
static bool usb, charging, armed, fail_alarm, fail_sleep, late_key, fail_bus;
static unsigned s_minute_audio, s_nap_n, s_nap_ms;
static bool s_mix_audio=true,s_t18,s_dmc_active,expect_pen;
enum { COLOR_RTC_OFF, COLOR_RTC_PS, COLOR_RTC_4U, COLOR_RTC_4UP, COLOR_RTC_ID, COLOR_RTC_IDM, COLOR_RTC_IDL_JP, COLOR_RTC_IDL_V50, COLOR_RTC_IDL_EN, COLOR_RTC_IDL_15, COLOR_RTC_IDL_SP, COLOR_RTC_PLUS, COLOR_RTC_HEXA };
static int s_color_rtc;
static bool s_pet_asleep=true,s_awake_released=true,s_pm_awake=true;
static bool s_low_exit,s_bat_chg,s_power_req,s_pm_on[3]={0,0,true};
static bool s_panel_asleep,s_panel_waking,s_t18_wake_primed,s_sd_ok=true;
static int s_spk_dev=1,s_audio_task_h=1,s_bat_pct=85,s_pm_ui=2;
static int s_keys,key,at_wake,replies=2,sleeps,fail_cmd,fail_count,commands[256];
static int64_t s_panel_t,delta;
#if CONFIG_TAMANEST_BOARD_LCD154
static const int s_key_gpio[]={0,5,4},s_key_idle[]={1,1,1};
#else
static const int s_key_gpio[]={0,16,18},s_key_idle[]={1,0,1};
#endif
static int gpio_get_level(int pin){
    for(int i=0;i<3;i++)if(pin==s_key_gpio[i])return s_key_idle[i]^((key>>i)&1);
    return !charging;
}
static int panel_cmd(int c){commands[c]++;if(fail_cmd==c && fail_count>0){--fail_count;return -1;}return 0;}
static bool usb_serial_jtag_is_connected(void){return usb;}
static uint8_t key_orient(uint8_t v){return v;}
static void xTaskNotifyGive(int t){assert(t==1 && s_minute_audio==1);if(replies)s_minute_audio=replies;}
static void pm_hold(int p,bool on){s_pm_on[p]=on;}
enum {ESP_SLEEP_WAKEUP_TIMER=1};
static int esp_sleep_enable_gpio_wakeup(void){return 0;}
static int esp_sleep_enable_timer_wakeup(uint64_t us){
    if(fail_alarm)return -1;
    assert(!armed);armed=true;delta=us;if(late_key)key=2;return 0;
}
static int esp_light_sleep_start(void){
    assert(armed && !usb && !key && !s_pm_on[2] && s_minute_audio==2);
    ++sleeps;if(fail_sleep)return -1;
    key=at_wake;now+=key?33000:delta;return 0;
}
static int esp_sleep_get_wakeup_cause(void){return ESP_SLEEP_WAKEUP_TIMER;}
static void esp_sleep_disable_wakeup_source(int cause){assert(armed);armed=false;}
typedef int i2c_master_bus_handle_t;
typedef uint8_t *i2c_master_dev_handle_t;
typedef struct {int dev_addr_length,device_address,scl_speed_hz;} i2c_device_config_t;
#define I2C_ADDR_BIT_LEN_7 0
static uint8_t regs[128][256],present[128];
static int writes[128],handles,fail_write;
static int bsp_i2c_get_handle(void){return 1;}
static int i2c_master_probe(int bus,int addr,int to){return present[addr]?0:-1;}
static int i2c_master_bus_add_device(int bus,const i2c_device_config_t *cfg,i2c_master_dev_handle_t *d){++handles;*d=regs[cfg->device_address];return 0;}
static int i2c_master_bus_rm_device(uint8_t *d){--handles;return 0;}
static int i2c_master_transmit_receive(uint8_t *d,const uint8_t *p,int n,uint8_t *v,int sz,int to){
    assert(sz==1 && n==1);if(fail_bus)return -1;*v=d[*p];return 0;
}
static int i2c_master_transmit(uint8_t *d,uint8_t *p,int n,int to){
    assert(n==2);++writes[(int)(((uintptr_t)d-(uintptr_t)regs)/256)];d[p[0]]=p[1];
    if(fail_write){fail_write--;return -1;}return 0;
}
#if CONFIG_TAMANEST_BOARD_LCD154
typedef struct {uint64_t pin_bit_mask;int mode,pull_up_en;} gpio_config_t;
typedef struct {int unit_id,ulp_mode,bitwidth,atten,chan;} AdcCfg;
typedef AdcCfg adc_oneshot_unit_init_cfg_t,adc_oneshot_chan_cfg_t,adc_cali_curve_fitting_config_t;
typedef int adc_oneshot_unit_handle_t,adc_cali_handle_t;
enum {ADC_UNIT_1,ADC_ULP_MODE_DISABLE,ADC_BITWIDTH_DEFAULT,ADC_ATTEN_DB_12,ADC_CHANNEL_0};
static int units,setup_fail,reads_fail,calibrations;
static int gpio_config(gpio_config_t *io){assert(io->pin_bit_mask==(1ull<<3));return 0;}
static int adc_oneshot_new_unit(AdcCfg *c,int *a){assert(!units);*a=1;units++;return 0;}
static int adc_oneshot_config_channel(int a,int k,AdcCfg *c){return setup_fail;}
static int adc_cali_create_scheme_curve_fitting(AdcCfg *c,int *h){calibrations++;*h=1;return 0;}
static int adc_oneshot_read(int a,int k,int *v){*v=1300;return reads_fail;}
static int adc_cali_raw_to_voltage(int c,int v,int *mv){*mv=v;return 0;}
static int adc_oneshot_del_unit(int a){assert(units==1);--units;return 0;}
static void rtc_save_time(void){}
static void bsp_power_latch(bool on){assert(0);}
#endif
#include "battery.inc"
#include "nest_power.h"
#include "nest_panel.h"
#include "wake.inc"
#include "nest_sleep_board.h"
static FILE *logfile(const char *p,const char *mode){
    if(!strcmp(p,"/sdcard/R119NAP.CSV")){
        assert(!CONFIG_TAMANEST_BOARD_LCD154 && s_mix_audio && !armed && !s_minute_audio);
        return fopen("trace.csv",mode);
    }
    assert(!strcmp(p,s_dmc_active ? (expect_pen ? "/sdcard/R119PENC.CSV" : "/sdcard/R119DMC.CSV") : s_t18?"/sdcard/R119T18.CSV":s_color_rtc==COLOR_RTC_ID ? "/sdcard/R119ID.CSV" :
                  s_color_rtc==COLOR_RTC_IDM ? "/sdcard/R119IDM.CSV" :
                  s_color_rtc==COLOR_RTC_IDL_15 ? "/sdcard/R11915.CSV" :
                  s_color_rtc==COLOR_RTC_IDL_SP ? "/sdcard/R119SP.CSV" :
                  s_color_rtc==COLOR_RTC_PLUS ? "/sdcard/R119PLUS.CSV" :
                  s_color_rtc==COLOR_RTC_HEXA ? "/sdcard/R119HEXA.CSV" :
                  s_color_rtc>=COLOR_RTC_IDL_JP ? "/sdcard/R119IDL.CSV" :
                  s_color_rtc==COLOR_RTC_4UP?"/sdcard/R1194UP.CSV":
           s_color_rtc==COLOR_RTC_4U?"/sdcard/R1194U.CSV":s_color_rtc==COLOR_RTC_PS?"/sdcard/R119PS.CSV":"/sdcard/R119MIX.CSV") && !armed);
    return fopen("sample.csv",mode);
}
#define fopen logfile
#include "mix_power.h"
#undef fopen
static void clean(void){
    assert(!armed && !s_minute_audio && s_pm_on[2] && !handles);
    if (present[0x18])assert(regs[0x18][0x0d]==0xfa);
#if CONFIG_TAMANEST_BOARD_LCD154
    assert(!units);
#else
    assert(!s_restore_pwm && regs[0x34][0x81]==0x9f);
#endif
}
#define NAP() nest_sleep_until(now+UINT64_C(39592000000))
int main(void){
    nest_pins_ok=nest_sleep_pins();assert(nest_pins_ok);
    assert(active[BSP_LCD_TOUCH_RST] && pulls[BSP_POWER_AMP_IO]==GPIO_PULLDOWN_ONLY);
    assert(pulls[BSP_SD_CLK]==GPIO_PULLDOWN_ONLY && pulls[BSP_SD_D0]==GPIO_PULLUP_ONLY);
    assert(pulls[BSP_SD_CMD]==GPIO_PULLUP_ONLY && pulls[BSP_I2S_MCLK]==GPIO_PULLDOWN_ONLY);
    for(int i=0;i<3;i++)assert(!active[s_key_gpio[i]]&&!sel[s_key_gpio[i]]);
#if CONFIG_TAMANEST_BOARD_LCD154
    assert(!sel[BSP_POWER_LATCH]&&!sel[BSP_LCD_BACKLIGHT]&&pulls[BSP_SD_D3]==GPIO_PULLUP_ONLY);
    assert(!battery_usb_power() && !units && !calibrations);
    setup_fail=1;assert(!battery_mv()&&!units);setup_fail=0;
    reads_fail=1;assert(!battery_mv()&&!units);reads_fail=0;
    for(int i=0;i<1000;i++)assert(battery_mv()==3900 && !units);
    assert(calibrations==1);charging=true;assert(battery_usb_power());charging=false;
#else
    assert(active[BSP_LCD_CS]&&active[BSP_LCD_RST]);
    assert(pulls[BSP_LCD_DATA0]==GPIO_PULLDOWN_ONLY && pulls[BSP_LCD_DATA3]==GPIO_PULLDOWN_ONLY);
    s_dev=regs[0x34];uint8_t *r=regs[0x34];r[0]=8;r[3]=0x4a;
    r[0x81]=0x9b;assert(battery_nap_begin());battery_nap_end();assert(!writes[0x34]);
    r[0x81]=0x9f;r[3]=0;assert(battery_nap_begin());battery_nap_end();assert(!writes[0x34]);
    r[3]=0x4a;assert(battery_nap_begin() && r[0x81]==0x9b);
    r[0x81]^=1;battery_nap_end();assert(r[0x81]==0x9e);r[0x81]=0x9f;

    r[0]=0x28;assert(battery_usb_power());r[0]=8;
#endif
    nest_idle_chips();assert(!nest_mic_idle&&!nest_imu_idle&&!handles);
    present[0x40]=present[0x6b]=present[0x6a]=1;
    regs[0x40][0x3d]=0x72;regs[0x6a][0]=5;regs[0x6a][2]=0x40;
    nest_idle_chips();assert(!writes[0x40]&&!writes[0x6b]&&nest_imu_idle&&regs[0x6a][2]==0x41);
    regs[0x40][0x3e]=0x10;regs[0x6b][0]=5;
    nest_idle_chips();assert(nest_mic_idle&&nest_imu_idle&&writes[0x40]==9&&regs[0x40][6]==7);
    assert(writes[0x6b]==2 && writes[0x6a]==2 && !handles);
    assert(!NAP());fail_cmd=0x10;fail_count=2;panel_sleep();assert(!s_panel_sleep_ok&&!NAP());
    panel_wake_now();assert(!s_panel_asleep && commands[0x29]==1);
    fail_count=1;panel_sleep();assert(s_panel_sleep_ok && commands[0x10]==4);
#if !CONFIG_TAMANEST_BOARD_LCD154
    fail_bus=true;assert(!NAP());fail_bus=false;clean();
    fail_write=1;assert(!NAP());clean();
#endif
    uint8_t *dac=regs[0x18];
    present[0x18]=1;dac[0xfd]=0x83;dac[0x0d]=0xfa;
    NestDacNap probe={0};nest_dac_begin(&probe);nest_dac_end(&probe);
    assert(!writes[0x18] && !handles && nest_dac_skip==1);
    dac[0xfe]=0x11;
    for (int i=0;i<256;i++) {
        dac[0x0d]=i;probe=(NestDacNap){0};
        int before=writes[0x18];nest_dac_begin(&probe);
        assert(dac[0x0d]==(i==0xfa?0xf8:i));
        nest_dac_end(&probe);
        assert(dac[0x0d]==i && !handles && writes[0x18]-before==(i==0xfa?2:0));
    }
    dac[0x0d]=0xfa;
    probe=(NestDacNap){0};fail_write=1;
    nest_dac_begin(&probe);assert(probe.restore && nest_dac_fault==1);
    fail_write=1;nest_dac_end(&probe);
    assert(!probe.restore && dac[0x0d]==0xfa && !handles);
    mix_power_begin();
#if !CONFIG_TAMANEST_BOARD_LCD154
    int pct;
    r[0xa4]=89;r[0x34]=0x0f;r[0x35]=0x9d;
    assert(battery_nap_sample(&pct)==3997 && pct==89);
    r[0]=0x28;assert(!battery_nap_sample(&pct) && pct==-2);r[0]=8;
    fail_bus=true;assert(!battery_nap_sample(&pct) && pct==-1);fail_bus=false;
    r[0xa4]=255;assert(!battery_nap_sample(&pct) && pct==-1);r[0xa4]=89;
#endif
    usb=true;assert(!NAP());usb=false;
    s_bat_chg=true;assert(!NAP());s_bat_chg=false;
    s_bat_pct=5;assert(!NAP());s_bat_pct=85;
    s_power_req=true;assert(!NAP());s_power_req=false;
    s_low_exit=true;assert(!NAP());s_low_exit=false;
    s_panel_waking=true;assert(!NAP());s_panel_waking=false;
    key=1;assert(!NAP());key=0;
    replies=3;assert(!NAP());clean();replies=0;assert(!NAP());clean();replies=2;
    assert(!nest_sleep_until(now+199999));clean();
    fail_alarm=true;assert(!NAP());fail_alarm=false;clean();
    late_key=true;assert(!NAP());key=0;late_key=false;clean();
    assert(!sleeps);
    fail_sleep=true;assert(!NAP());fail_sleep=false;clean();mix_power_note(false,0);
#if !CONFIG_TAMANEST_BOARD_LCD154
    assert(!mix_trace_n);
#endif
    assert(NAP()&&nest_timer_wake&&!nest_wake_key&&s_nap_ms==39592000);clean();
    mix_power_note(true,s_nap_ms);
    for(int i=0;i<3;i++){
        at_wake=1<<i;assert(NAP()&&!nest_timer_wake);clean();
        assert(nest_input(now)==at_wake && !nest_input(now+50001));key=0;
        mix_power_note(true,33);
    }
    assert(nest_dac_vmid>=4 && !nest_dac_fault && !nest_dac_skip);
    assert(s_nap_n==4 && mix_power.keys==3 && mix_power.timers==1 && mix_power.rejected==1);
    assert(commands[0x29]==1);panel_wake_now();assert(commands[0x29]==2&&!s_panel_asleep);
    remove("sample.csv");s_low_exit=true;mix_power_finish();s_low_exit=false;
    assert(!fopen("sample.csv","r"));mix_power_finish();mix_power_finish();
    FILE *f=fopen("sample.csv","r");char buf[512];assert(f&&fgets(buf,sizeof buf,f)&&strstr(buf,"sleep_ms")&&strstr(buf,"dac_vmid"));
    for(int i=0;i<2;i++)assert(fgets(buf,sizeof buf,f)&&strstr(buf,",39592099,4,39592000,3,1,1,"));
    assert(!fgets(buf,sizeof buf,f));fclose(f);
#if !CONFIG_TAMANEST_BOARD_LCD154
    assert(mix_trace_n==4);
    f=fopen("trace.csv","r");
    assert(f&&fgets(buf,sizeof buf,f)&&strstr(buf,"plan_ms"));
    assert(fgets(buf,sizeof buf,f)&&strstr(buf,",1,39592000,39592000,0,89,89,3997,3997"));
    for(int i=0;i<3;i++){
        assert(fgets(buf,sizeof buf,f)&&strstr(buf,",39592000,33,"));
        assert(mix_trace[i+1].wake==(1u<<i));
    }
    fclose(f);
    key=at_wake=0;panel_sleep();mix_power_begin();
    assert(nest_sleep_until(now+12000000)&&!mix_trace_n);
    for(int i=0;i<130;i++){r[0xa4]=i%100;assert(NAP());}
    assert(mix_trace_n==130 && mix_trace[0].pct0==28 && mix_trace[1].pct1==29);
    mix_power_note(true,39592000);remove("trace.csv");mix_power_finish();
    f=fopen("trace.csv","r");assert(f&&fgets(buf,sizeof buf,f));
    assert(fgets(buf,sizeof buf,f)&&strstr(buf,",3,39592000,39592000,0,2,2,"));
    for(int i=0;i<127;i++)assert(fgets(buf,sizeof buf,f));
    assert(strstr(buf,",130,39592000,39592000,0,29,29,")&&!fgets(buf,sizeof buf,f));fclose(f);
    remove("trace.csv");
#endif
    s_t18=true;s_mix_audio=false;panel_sleep();at_wake=0;mix_power_begin();
    assert(NAP());clean();mix_power_note(true,1000);assert(nest_dac_vmid==1);
    remove("sample.csv");mix_power_finish();
    f=fopen("sample.csv","r");assert(f&&fgets(buf,sizeof buf,f)&&fgets(buf,sizeof buf,f));fclose(f);
    s_t18=false;for(s_color_rtc=COLOR_RTC_PS;s_color_rtc<=COLOR_RTC_HEXA;s_color_rtc++){panel_sleep();at_wake=0;mix_power_begin();
    assert(NAP());clean();mix_power_note(true,1000);assert(nest_dac_vmid==1);
    remove("sample.csv");mix_power_finish();
    f=fopen("sample.csv","r");assert(f&&fgets(buf,sizeof buf,f)&&fgets(buf,sizeof buf,f));fclose(f);
    }
    s_color_rtc=COLOR_RTC_OFF;s_dmc_active=true;
    for(int pen=0;pen<2;++pen){
        dc_power_pen=expect_pen=pen;
        panel_sleep();at_wake=0;mix_power_begin();
        assert(NAP());clean();mix_power_note(true,1000);assert(nest_dac_vmid==1);
        remove("sample.csv");mix_power_finish();
        f=fopen("sample.csv","r");assert(f&&fgets(buf,sizeof buf,f)&&fgets(buf,sizeof buf,f));fclose(f);
    }
    assert(!fopen("trace.csv","r"));
    puts(CONFIG_TAMANEST_BOARD_LCD154?"R119 LCD host checks passed":"R119 AMOLED host checks passed");
}
