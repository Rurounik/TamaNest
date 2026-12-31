#pragma once
/* A single producer and single consumer per byte stream. The indices are in internal RAM;
 * bytes may reside in PSRAM. No locks, allocation or radio calls in the guest UART hooks. */
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#define NEST_IR_CAP 32768u
typedef struct { uint8_t *data; uint32_t head, tail, capacity; } nest_ir_ring;
static inline void nest_ir_init(nest_ir_ring *r,uint8_t *data) { r->capacity=NEST_IR_CAP; r->data=data; __atomic_store_n(&r->head,0,__ATOMIC_RELAXED); __atomic_store_n(&r->tail,0,__ATOMIC_RELAXED); }
static inline unsigned nest_ir_count(const nest_ir_ring *r) {
    uint32_t t=__atomic_load_n(&r->tail,__ATOMIC_ACQUIRE), h=__atomic_load_n(&r->head,__ATOMIC_ACQUIRE);
    return (unsigned)(h-t);
}
static inline bool nest_ir_push(nest_ir_ring *r,const uint8_t *d,unsigned n) {
    uint32_t h=__atomic_load_n(&r->head,__ATOMIC_RELAXED), t=__atomic_load_n(&r->tail,__ATOMIC_ACQUIRE);
    if(!r->data || n>r->capacity || h-t>r->capacity-n)return false;
    for(unsigned i=0;i<n;i++)r->data[(h+i)&(r->capacity-1)]=d[i];
    __atomic_store_n(&r->head,h+n,__ATOMIC_RELEASE);return true;
}
static inline unsigned nest_ir_peek(const nest_ir_ring *r,uint8_t *d,unsigned max) {
    uint32_t t=__atomic_load_n(&r->tail,__ATOMIC_RELAXED),h=__atomic_load_n(&r->head,__ATOMIC_ACQUIRE);
    unsigned n=h-t;if(n>max)n=max;
    for(unsigned i=0;i<n;i++)d[i]=r->data[(t+i)&(r->capacity-1)];
    return n;
}
static inline void nest_ir_consume(nest_ir_ring *r,unsigned n) {
    uint32_t t=__atomic_load_n(&r->tail,__ATOMIC_RELAXED);
    __atomic_store_n(&r->tail,t+n,__ATOMIC_RELEASE);
}
static inline bool nest_ir_pop(nest_ir_ring *r,uint8_t *d) {
    if(!nest_ir_peek(r,d,1))return false;
    nest_ir_consume(r,1);return true;
}
