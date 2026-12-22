/* SPDX-License-Identifier: GPL-3.0-or-later
 * Local M!X soak. Boots the supplied image with ordinary keys, no RAM edits.
 * Independent invocations ensure the two runs share no guest or flash state. */
#define main mix_local_main
#include "mix_local.c"
#undef main
#include "mix_pet.h"
#include "mix_minute.h"

static uint64_t gns,next_ms=1000000;
static int64_t owed,wall,last,hold;
static NestMinute q;
static unsigned naps,late,windows,lit_count,lit_replay,stages,audio_on;
static int64_t slept,max_debt,target;
static uint32_t base;
static bool previous_lit;
static int previous_stage;
static unsigned last_min;
static uint32_t param(unsigned off,unsigned bytes){
    return mix_read_param(&guest,mix_pet,off,bytes);
}
static void watch(bool replay)
{
    bool lit=guest.lcd.disp_on && guest.lcd.sleep_out;
    int stage=param(0x52,1);
    unsigned hz=periph_tone_hz(&guest);
    if(lit!=previous_lit || stage!=previous_stage){
        printf("edge %llu %u %d %u\n",(unsigned long long)(gns/1000),lit,stage,param(0x1c,4));
        if(lit && !previous_lit){lit_count++;lit_replay+=replay;}
        if(stage!=previous_stage)stages++;
        previous_stage=stage;
        previous_lit=lit;
        hold=wall+350000;
    }
    if(hz && !last_tone)audio_on++;
    if(hz!=last_tone){
        printf("tone %llu %u\n",(unsigned long long)(gns/1000),hz);
        last_tone=hz;
    }
    if(lit || hz)hold=wall+350000;
    // Read well after the second IRQ. The guest updates age independently.
    if(gns>=(last_min+1)*60000000000ULL+10000000){
        last_min++;
        assert(periph_rtc_get(&guest)-base==last_min*60);
        printf("minute %u %u %u %u %u %u %u %u %u\n",last_min,periph_rtc_get(&guest)-base,
               param(0x1c,4),param(0x52,1),param(5,1),param(0x11,1),param(0x0c,1),
               guest.a0ram[mix_pet->seconds],guest.a0ram[mix_pet->sleep]);
    }
}
static void step(void)
{
    Emu *e=&guest;
    owed+=(wall-last)*1000;
    last=wall;
    while(owed>0 || q.left){
        bool quiet=q.left && mix_sleep_quiet(e);
        int64_t budget=owed+(quiet?q.left:0);
        if(budget<=0)break;
        uint32_t hz=e->cmu.mclk_hz?e->cmu.mclk_hz:e->dev.osc3_hz;
        uint64_t cyc=(uint64_t)budget*hz/1000000000ULL;
        if(!cyc)break;
        uint64_t halt=quiet?mix_sleep_slice(e,gns,hz,cyc):0;
        if(halt){
            // Split a long idle stretch at the observation point too.
            // Both runs sample the same fully serviced RTC interrupt.
            uint64_t mark=(last_min+1)*60000000000ULL+10000000;
            uint64_t cap=(mark-gns)*hz/1000000000ULL+1;
            cyc=cap<halt?cap:halt;
        }else{
            if(cyc>20000)cyc=20000;
            if(cyc>hz/200+1)cyc=hz/200+1;
        }
        uint64_t c=e->cycles;
        assert(!tc_run(e,c+cyc) && e->cycles>c);
        int64_t ns=(e->cycles-c)*1000000000ULL/hz;
        gns+=ns;
        if(q.left)owed=mix_sleep_charge(&q,quiet,owed,ns);
        else owed-=ns;
        while(gns>=next_ms){periph_rtc_ms(e);next_ms+=1000000;}
        watch(q.left!=0);
    }
    if(!q.left && target){
        late+=wall>target;
        windows+=q.events;
        target=0;
    }

    assert((int64_t)gns+owed+q.left==wall*1000);
}
int main(int argc,char **argv)
{
    assert(argc==4);
    FILE *f=fopen(argv[1],"rb");
    assert(f && fread(rom,1,sizeof rom,f)==sizeof rom && fgetc(f)==EOF);
    fclose(f);
    tc_profile_mix(&guest.dev);
    begin();
    mix_pet=mix_identify(&guest);
    assert(mix_pet);
    run_ms(9500,0);press(1);press(2);press(2);
    for(int i=0;i<10;i++)press(1);
    for(int i=2;i<32;i++)press(2);
    run_ms(76000,0);
    assert(mix_at_home(&guest,mix_pet));
    previous_lit=true;
    previous_stage=param(0x52,1);
    base=periph_rtc_get(&guest);
    // Start and finish the comparison at the same 50 ms phase: a read
    // exactly on an IRQ can observe the clock before its handler runs.
    wall=50000;
    step();
    int64_t end=wall+(int64_t)atoi(argv[2])*1000000;
    bool scheduled=atoi(argv[3]);
    while(wall<end){
        if(scheduled && !q.left && !previous_lit && wall>=hold){
            NestNapPlan p=mix_sleep_plan(&guest,mix_pet,wall,last,owed,gns,NEST_START_COST);
            hold=wall+100000;
            if(p.wake_us && p.target_us<end-1000000){
                int64_t dt=p.wake_us-wall;
                assert(dt>=NEST_MIN_SLEEP_US && dt<=NEST_NAP_US);
                wall+=dt;
                last+=dt;
                slept+=dt;
                naps++;
                target=p.target_us;
                hold=target+350000;
                nest_minute_begin(&q,dt,wall,1000);
                if(q.left>max_debt)max_debt=q.left;
                step();
                continue;
            }
        }
        wall+=1000-wall%1000;
        step();
    }
    assert(!guest.stopped);
    assert(!guest.flash_lost_writes);
    assert(!q.left);
    assert(periph_rtc_get(&guest)-base==end/1000000);
    assert(!scheduled || naps);
    printf("end %u %u %u %u %u %u %u\n",periph_rtc_get(&guest)-base,param(0x1c,4),
           param(0x52,1),param(5,1),param(0x11,1),param(0x0c,1),guest.a0ram[mix_pet->seconds]);
    fprintf(stderr,"clock=%u naps=%u simulated_sleep_ms=%lld lit=%u audio=%u stage_changes=%u replay_lit=%u windows=%u late=%u max_left_ms=%lld\n",
            periph_rtc_get(&guest)-base,naps,(long long)(slept/1000),lit_count,audio_on,stages,lit_replay,windows,late,(long long)(max_debt/1000000));
}
