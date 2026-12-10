#ifndef TN_CLASSIC_POWER_POLICY_H
#define TN_CLASSIC_POWER_POLICY_H
#include <stdbool.h>
#include <stdint.h>
/* Delay only host tasks; the guest continues to use absolute wall-clock goals. */
static inline unsigned cl_pm_emu_delay(bool asleep,bool quiet,bool caught_up,unsigned normal){
    return asleep&&quiet&&caught_up?8u:normal;
}
static inline unsigned cl_pm_ui_delay(bool asleep,bool active,unsigned normal){
    return asleep&&!active?8u:normal;
}
static inline unsigned cl_pm_input_delay(bool asleep,bool active){return asleep&&!active?5u:2u;}
/* 32-bit counters wrap naturally; reports are at most ~60 s apart. */
static inline uint32_t cl_pm_delta(uint32_t now,uint32_t before){return now-before;}
#endif
