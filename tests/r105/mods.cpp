// SPDX-License-Identifier: GPL-3.0-or-later
// Synthetic dispatch tables only. No ROMs, BIOS or saves required.
#include "dmc.cpp"
#include <cassert>
#include <cstdio>

static void install(uint8_t *window,const Dispatch &entry,unsigned mask) {
    for(size_t k=0;k<sizeof slots;++k){
        const unsigned at=entry.offset-DMC_LAYOUT_OFFSET+4*slots[k];
        assert(at+4<=DMC_LAYOUT_SIZE);
        if((mask>>k)&1)
            for(unsigned j=0;j<4;++j)window[at+j]=uint8_t(entry.handler[k]>>(8*j));
    }
}

int main(){
    uint8_t window[DMC_LAYOUT_SIZE];
    constexpr unsigned all=(1u<<sizeof slots)-1;
    assert(!dmc_identify(nullptr,DMC_LAYOUT_SIZE));
    for(const auto &cart:dispatch){
        assert(lookup(cart.id) && lookup(cart.id)->prefix==cart.id);
        for(unsigned mask=0;mask<=all;++mask){
            std::memset(window,0x5a,sizeof window);
            install(window,cart,mask);
            const auto id=dmc_identify(window,sizeof window);
            assert(id==(__builtin_popcount(mask)>int(sizeof slots/2) ? cart.id : 0));
        }
        assert(!dmc_identify(window,sizeof window-1));
        // Do not silently reassign saves when another edition hooks two calls.
        for(const auto &other:dispatch) if(other.offset==cart.offset && other.id!=cart.id){
            for(unsigned i=0;i<sizeof slots;++i)for(unsigned j=0;j<i;++j){
                install(window,cart,all);
                install(window,other,(1u<<i)|(1u<<j));
                assert(dmc_identify(window,sizeof window)==cart.id);
            }
        }
    }
    std::memset(window,0,sizeof window);
    assert(!dmc_identify(window,sizeof window));
    install(window,dispatch[0],all);
    install(window,dispatch[7],all);
    assert(!dmc_identify(window,sizeof window));
    assert(lookup(DMC_FP_20TH_JP1)==lookup(DMC_FP_20TH));
    assert(lookup(DMC_FP_MOD)==lookup(DMC_FP_V1));
    assert(lookup(0x685e8449u)==lookup(0x868e0002u));
    puts("DMC and PenC: edited dispatch tables, ambiguous layouts and legacy aliases OK");
}
