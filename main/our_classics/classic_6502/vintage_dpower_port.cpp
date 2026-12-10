/* D-Power EU101 adapter. Original VPetGO core, no electrical link or ROM patches. */
#include "dpower_port.h"
#include "DPowerCore.h"
#include "classic_dpower_input.h"
static DPowerCore dp;
static bool active;
static uint8_t old_keys;
/* Observe the actual EU101 reader routines, not a fabricated menu state.
 * Direction 09 enables CD2 input; 0D returns it to output. Keep phase across
 * calls into the common LCD/audio code in bank 0. All state is host-only. */
static unsigned card_phase;
static uint8_t card_sp;
static void card_observe(){
    if(!active||dp.s.bank!=1||dp.s.dir[1]!=9){card_phase=DP_CARD_IDLE;return;}
    const uint16_t pc=dp.s.pc;
    if((pc>=0xa872&&pc<0xa8e4)||((pc>=0xd15a&&pc<0xd1b6)||(pc>=0xd1bd&&pc<0xd1cc))||(pc>=0xb426&&pc<0xb49d)){card_phase=DP_CARD_WAIT;card_sp=dp.s.sp;}
    else if((pc>=0xa8f3&&pc<0xa944)||(pc>=0xd1da&&pc<0xd22e)||(pc>=0xb49d&&pc<0xb4e3)){card_phase=DP_CARD_MEASURE;card_sp=dp.s.sp;}
    else if((pc>=0xa8e4&&pc<0xa8f3)||(pc>=0xa944&&pc<0xa9a8)||(pc>=0xd1b6&&pc<0xd1bd)||(pc>=0xd1cc&&pc<0xd1da)||(pc>=0xd22e&&pc<0xd2a2)||(pc>=0xb4e3&&pc<0xb552))card_phase=DP_CARD_IDLE;
    else if(card_phase!=DP_CARD_IDLE){
        /* A direct routine can return between 1-ms host slices (training).
         * A shallower guest stack proves that its call has ended. */
        const uint8_t depth=(uint8_t)(dp.s.sp-card_sp);
        if(depth&&depth<128)card_phase=DP_CARD_IDLE;
    }
}
extern "C" {
bool vintage_dp_init(const uint8_t *rom,size_t size){
    if(!rom||size!=DPowerCore::ROM_SIZE||rom[0x7ffc]!=0||rom[0x7ffd]!=8)return false;
    dp=DPowerCore{};dp.init(rom);old_keys=0;card_phase=DP_CARD_IDLE;active=true;return true;
}
void vintage_dp_release(void){active=false;old_keys=0;card_phase=DP_CARD_IDLE;dp=DPowerCore{};}
bool vintage_dp_run_us(uint32_t us){if(!active||us>20000)return false;dp.advance<true>(us);card_observe();return !dp.s.illegal;}
void vintage_dp_keys(uint8_t keys){
    if(!active)return;
    static const uint8_t masks[]={DP_LEFT,DP_DOWN,DP_RIGHT,DP_UP,DP_CARD,DP_STEP};
    static const uint8_t ports[]={2,2,2,2,1,1};
    static const uint8_t pins[]={1,4,2,16,4,2};
    for(unsigned i=0;i<6;i++)if((keys^old_keys)&masks[i])dp.input(ports[i],pins[i],(keys&masks[i])!=0);
    old_keys=keys;
}
void vintage_dp_display(uint8_t *pix){for(unsigned y=0;y<16;y++)for(unsigned x=0;x<32;x++)pix[y*32+x]=active&&dp.pixel(x,y)?3:0;}
unsigned vintage_dp_card_phase(void){return card_phase;}
bool vintage_dp_lcd_on(void){return active&&dp.s.clk&&(dp.s.lcd&2);}
// Same EU101 home predicate verified in the VPetGO Digivices bank.
bool vintage_dp_home(void){return active&&dp.s.bank==1&&dp.s.ram[0]==2&&dp.s.ram[1]==0&&dp.s.ram[2]==0;}
/* CD1 is an input and the ROM owns the interrupt mask / counting. No RAM counter injection. */
bool vintage_dp_step_ready(void){return active&&!(dp.s.dir[1]&2);}
uint32_t vintage_dp_tone(void){return active?dp.tone():0;}
uint32_t vintage_dp_state_size(void){return sizeof(DPowerCore::State);}
void vintage_dp_save(uint8_t *out){memcpy(out,&dp.s,sizeof dp.s);}
bool vintage_dp_load(const uint8_t *in,uint32_t n){
    if(!active||!in||n!=sizeof dp.s)return false;
    DPowerCore::State candidate;memcpy(&candidate,in,n);
    if(candidate.bank>7||candidate.frac>9||candidate.illegal||candidate.run>1||!(candidate.div==2||candidate.div==4||candidate.div==8||candidate.div==16)||candidate.credit>0||candidate.credit< -100000000)return false;
    dp.s=candidate;
    // Inputs are physical, not held across a checkpoint or reset.
    dp.s.in[2]&=(uint8_t)~0x17u;dp.s.in[1]&=(uint8_t)~0x06u;old_keys=0;card_phase=DP_CARD_IDLE;card_observe();return true;
}
uint16_t vintage_dp_pc(void){return dp.s.pc;}
uint8_t vintage_dp_fault_opcode(void){return dp.s.faultOp;}
}
