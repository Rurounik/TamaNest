/* Exercise the shared input, complete-window and indexed pixel paths without a cartridge. */
#include <assert.h>
#include <stdio.h>
#include "colour_window.h"
#include "tc_mix_raster.h"
#include "keys.inc"

int main(void)
{
    uint8_t k=0;
    uint64_t until=0;
    kq_reset();
    kq_push(2); kq_push(2); kq_push(0); kq_push(1);
    s_btn_mask=1;
    mix_key_step(0,&k,&until);
    assert(k==2 && until==32000000u);
    mix_key_step(31000000u,&k,&until);
    assert(k==2);
    mix_key_step(32000000u,&k,&until);
    assert(!k && until==48000000u);
    mix_key_step(47000000u,&k,&until);
    assert(!k);
    mix_key_step(48000000u,&k,&until);
    assert(k==1);
    for(unsigned i=0;i<KQ_N+2;i++) kq_push(i%2 ? 4:0);
    assert(s_kq_over);
    s_btn_mask=0;
    mix_key_step(50000000u,&k,&until);
    assert(!s_kq_over && !k && s_kq_head==s_kq_tail);

    r02_colour_gate_t g={0};
    assert(!colour_window_ready(&g,0,1,false,2500,true,0,0));
    assert(!colour_window_ready(&g,60000000,2,false,2500,true,0,0));
    assert(colour_window_ready(&g,61000000,3,true,2500,true,0,0));
    g.pending=g.meta_pending=false;
    assert(!colour_window_ready(&g,70000000,3,true,0,true,0,0));
    assert(!colour_window_ready(&g,74000000,4,true,2500,true,0,0));
    assert(!colour_window_ready(&g,85000000,4,true,2500,true,0,0));
    assert(colour_window_ready(&g,86000000,4,true,2500,true,0,0));
    g.pending=g.meta_pending=false;
    assert(!colour_window_ready(&g,87000000,4,true,0,true,1,0));
    assert(colour_window_ready(&g,93000000,4,true,0,true,1,0));
    assert(!colour_window_ready(&g,0,0,true,0,true,0,0));
    const uint8_t row[]={0x21,0xa0,0xcb,0xdf};
    assert(mix_row_texel(row,2,0)==0);
    assert(mix_row_texel(row,3,0)==10);
    assert(mix_row_texel(row,3,MIX_BYTES)==0xdf);
    assert(mix_row_texel(row,4,MIX_FACE|MIX_CUT)==0);
    assert(mix_row_texel(row,5,MIX_FACE|MIX_CUT)==12);
    assert(mix_sprite_x(8,MIX_FLIP,1)==6);
    assert(mix_colour_index(65535,3)==2);
    puts("Shared M!X and Wonder input, frame and palette checks passed.");
}
