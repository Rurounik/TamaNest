#ifndef TN_CLASSIC_MOTION_H
#define TN_CLASSIC_MOTION_H
#include "classic_motion_filter.h"
#ifndef CLASSIC_HOST_TEST
#include "driver/i2c_master.h"
#endif
/* Dedicated signal adapter, only for the CRC-verified Tamaotch ROM.
 * The ROM compares K0.3 against a baseline in a ~0.55ms loop at 08f7..08fd.
 * Deliver one real detected motion as a pair of pin transitions, not a RAM patch.
 * No changes to interpreter or save layout. */
typedef struct {uint8_t phase;uint64_t expires;} cl_tama_edge;
/* One physical case tap => one K0.3 contact in guest time; no RAM writes. */
typedef struct {uint64_t until;} cl_case_contact;
static inline void cl_case_cancel(cl_case_contact *p){p->until=0;}
static inline bool cl_case_arm(cl_case_contact *p,const ep_cpu *c){if(p->until>c->s.ticks)return false;p->until=c->s.ticks+ep_profile_wall_ticks(80000,c->osc3);return true;}
static inline unsigned cl_case_level(const cl_case_contact *p,const ep_cpu *c){return p->until>c->s.ticks?8:0;}

static inline bool cl_tama_gate(const ep_state *s){return (s->ram[0x120]|(s->ram[0x121]<<4))==0x0e && s->ram[0x1a0]==8;}
static inline void cl_tama_cancel(cl_tama_edge *e,ep_cpu *c,unsigned keys){e->phase=0;ep_keys(c,keys&7);}
static inline void cl_tama_arm(cl_tama_edge *e,const ep_cpu *c){if(!e->phase&&cl_tama_gate(&c->s)){e->phase=1;e->expires=c->s.ticks+ep_profile_wall_ticks(180000,c->osc3);}}
static inline bool cl_tama_step_edge(cl_tama_edge *e,ep_cpu *c,unsigned keys){
    if(!e->phase)return false;
    if(keys||!cl_tama_gate(&c->s)||c->s.ticks>=e->expires){cl_tama_cancel(e,c,keys);return false;}
    if(c->s.pc==0x08f8 && c->s.x==0xf40 && c->s.y==0x149){
        if(e->phase==1){ep_keys(c,8);e->phase=2;}
        else{ep_keys(c,0);e->phase=0;return true;}
    }return false;
}
typedef struct {i2c_master_dev_handle_t dev; cl_motion_filter filter;int64_t next_poll,blocked_until;bool enabled,available;unsigned errors,events,samples,step_failures,reopens;int64_t step_retry,step_check;bool prev;int16_t last[3];} cl_motion;
static bool cl_motion_write(cl_motion *m,uint8_t reg,uint8_t val){uint8_t p[2]={reg,val};return i2c_master_transmit(m->dev,p,2,8)==ESP_OK;}
static bool cl_motion_read(cl_motion *m,uint8_t reg,uint8_t *out,size_t len){return i2c_master_transmit_receive(m->dev,&reg,1,out,len,8)==ESP_OK;}
static void cl_motion_suspend(cl_motion *m){if(m->dev&&m->enabled){if(cl_motion_write(m,8,0))m->enabled=false;else m->errors++;}cl_mf_reset(&m->filter);m->prev=false;}
static void cl_motion_reset(cl_motion *m){cl_mf_reset(&m->filter);m->prev=false;m->blocked_until=esp_timer_get_time()+100000;}
static void cl_motion_close(cl_motion *m){if(!m->dev)return;cl_motion_suspend(m);if(m->enabled){cl_motion_write(m,8,0);m->enabled=false;}i2c_master_bus_rm_device(m->dev);m->dev=NULL;m->available=false;ESP_LOGI(TAG,"[CLASSIC_IMU] closed events=%u samples=%u errors=%u",m->events,m->samples,m->errors);}
static void cl_motion_open(cl_motion *m){
    i2c_master_bus_handle_t bus=bsp_i2c_get_handle();if(!bus){ESP_LOGI(TAG,"[CLASSIC_IMU] no board I2C bus");return;}
    for(unsigned addr=0x6a;addr<=0x6b;addr++){
        if(i2c_master_probe(bus,addr,8)!=ESP_OK)continue;
        i2c_device_config_t cfg={.dev_addr_length=I2C_ADDR_BIT_LEN_7,.device_address=addr,.scl_speed_hz=400000};
        if(i2c_master_bus_add_device(bus,&cfg,&m->dev)!=ESP_OK){m->dev=NULL;continue;}
        uint8_t id=0,ctrl1=0,ctrl2=0;
        if(cl_motion_read(m,0,&id,1)&&id==5&&cl_motion_write(m,8,0)&&cl_motion_write(m,2,0x40)&&cl_motion_write(m,3,0x16)&&cl_motion_read(m,2,&ctrl1,1)&&cl_motion_read(m,3,&ctrl2,1)&&(ctrl1&0x40)&&(ctrl2&0x7f)==0x16){
            m->available=true;ESP_LOGI(TAG,"[CLASSIC_IMU] QMI8658 at 0x%02x CTRL1=%02x CTRL2=%02x",addr,ctrl1,ctrl2);return;
        }
        ESP_LOGI(TAG,"[CLASSIC_IMU] addr=0x%02x ID=%02x CTRL1=%02x CTRL2=%02x init failed",addr,id,ctrl1,ctrl2);
        i2c_master_bus_rm_device(m->dev);m->dev=NULL;
    }
    ESP_LOGI(TAG,"[CLASSIC_IMU] not detected; manual sensor chord available");
}
/* power permits warm-up before the listening state; gate permits delivery only
 * while the ROM listens. In R2b keep sampling during button suppression, so
 * a later real movement does not have to wait for filter reinitialization. */
static bool cl_motion_poll(cl_motion *m,int64_t now,bool buttons,bool power,bool gate,bool tama){
    if(!m->available){
        if(!power||now<m->step_retry)return false;
        m->step_retry=now+500000;cl_motion_open(m);
        if(!m->available)return false;
        m->reopens++;m->step_failures=0;if(tama)m->step_check=0;
    }
    if(buttons){m->blocked_until=now+100000;if(tama)m->filter.pulse_end=0;else cl_mf_reset(&m->filter);m->prev=false;}
    if(!power){if(m->enabled)cl_motion_suspend(m);return false;}
    if(!m->enabled){if(!cl_motion_write(m,8,1)){m->errors++;if(++m->step_failures>=3){cl_motion_close(m);m->step_retry=now+250000;}return false;}m->enabled=true;m->blocked_until=now+60000;m->next_poll=now+10000;}
    if(tama&&m->enabled&&now>=m->step_check){
        m->step_check=now+1000000;uint8_t c1=0,c2=0,c7=0;
        if(!cl_motion_read(m,2,&c1,1)||!cl_motion_read(m,3,&c2,1)||!cl_motion_read(m,8,&c7,1)){
            m->errors++;if(++m->step_failures>=3){cl_motion_close(m);m->step_retry=now+250000;}return false;
        }
        if((c1&0x41)!=0x40||(c2&0x7f)!=0x16||!(c7&1)){cl_motion_close(m);m->step_retry=now+100000;return false;}
    }
    if(!tama&&now<m->blocked_until)return false;
    if(now>=m->next_poll){m->next_poll=now+(tama?8000:10000);uint8_t b[6];
        if(!cl_motion_read(m,0x35,b,sizeof b)){m->errors++;cl_mf_reset(&m->filter);m->prev=false;if(++m->step_failures>=3){cl_motion_close(m);m->step_retry=now+250000;}return false;}
        for(int k=0;k<3;k++){
            m->last[k]=(int16_t)((uint16_t)b[2*k]|((uint16_t)b[2*k+1]<<8));
        }
        m->samples++;m->step_failures=0;
        bool allowed=!buttons&&now>=m->blocked_until;
        bool pulse=cl_mf_sample_profile(&m->filter,now,m->last,allowed,tama);
        if(!gate){m->filter.pulse_end=0;pulse=false;}
        if(pulse&&!m->prev)m->events++;
        m->prev=pulse;
    }
    return gate&&!buttons&&now>=m->blocked_until&&now<m->filter.pulse_end;
}
/* D-Tector task is the sole I2C owner of this session. A transient failure
 * never permanently disables the step sensor. Check actual enable registers
 * periodically, including while the guest LCD is off. */
static bool cl_motion_step_sample(cl_motion *m,int64_t now){
    if(!m->available){
        if(now<m->step_retry)return false;
        m->step_retry=now+500000;cl_motion_open(m);
        if(!m->available)return false;
        m->reopens++;m->step_failures=0;m->step_check=0;
    }
    if(!m->enabled){if(!cl_motion_write(m,8,1))goto failed;m->enabled=true;m->next_poll=now+60000;m->step_check=now+1000000;return false;}
    if(now<m->next_poll)return false;
    m->next_poll=now+10000;
    if(now>=m->step_check){
        uint8_t c1=0,c2=0,c7=0;m->step_check=now+1000000;
        if(!cl_motion_read(m,2,&c1,1)||!cl_motion_read(m,3,&c2,1)||!cl_motion_read(m,8,&c7,1))goto failed;
        if((c1&0x41)!=0x40||(c2&0x7f)!=0x16||!(c7&1)){
            ESP_LOGW(TAG,"[DTECTOR_IMU] sensor configuration lost; restoring");
            cl_motion_close(m);m->step_retry=now+100000;return false;
        }
    }
    uint8_t b[6];if(!cl_motion_read(m,0x35,b,sizeof b))goto failed;
    for(int k=0;k<3;k++)m->last[k]=(int16_t)((uint16_t)b[2*k]|((uint16_t)b[2*k+1]<<8));
    m->samples++;m->step_failures=0;return true;
failed:
    m->errors++;
    if(++m->step_failures>=3){ESP_LOGW(TAG,"[DTECTOR_IMU] I2C recovery after 3 consecutive failures");cl_motion_close(m);m->step_retry=now+250000;}
    return false;
}
/* Dedicated case-tap profile for Angel/Morino/Umino: sample at 100 Hz,
 * modest impulse threshold, reject static tilt, physical buttons and menus.
 * A rising event is latched for the guest CPU, not for the LCD frame. */
static bool cl_motion_case_poll(cl_motion *m,int64_t now,bool buttons){
    if(buttons){m->blocked_until=now+100000;m->prev=false;}
    if(!cl_motion_step_sample(m,now)){
        if(!m->available||m->step_failures){cl_mf_reset(&m->filter);m->prev=false;}
        return false;
    }
    bool pulse=cl_mf_sample_profile(&m->filter,now,m->last,!buttons&&now>=m->blocked_until,true);
    if(pulse&&!m->prev)m->events++;
    m->prev=pulse;return pulse;
}
#endif
