// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// One bit per button, plus the PIN field. Owned only by the UI task while
// the guest is parked for any online keypad. The initial page always uses a full blit.
static unsigned on_pad_mask;
static unsigned on_pad_delta(int old_focus,int old_count,int focus,int count)
{
    unsigned mask=old_focus==focus?0:(1u<<old_focus)|(1u<<focus);
    return mask | (count==old_count?0:1u<<12);
}

// Both boards accept even panel coordinates in the 480x480 menu space.
// Keep the same palette, 3x grid and byte order as vlcd_panel_present.
static bool on_pad_blit(const uint16_t *pal,const uint16_t *grid)
{
    for(unsigned bits=on_pad_mask;bits;bits&=bits-1){
        int k=__builtin_ctz(bits);
        int x=k==12?32:((k%3)*160/3)&~1, y=k==12?6:(28+k/3*33)&~1;
        int width=k==12?96:54, end=y+(k==12?16:34);
        // 6 PIN rows or 12 key rows fit the existing 12 KiB strip.
        while(y<end){
            int top=y, rows=k==12?6:12;
            if(rows>end-y)rows=end-y;
            uint16_t *out=s_strip;
            for(;y<top+rows;y++){
                const uint8_t *src=s_vlcd+y*VL+x;
                int stride=width*3;
                for(int j=0;j<width;j++){
                    uint16_t ink=__builtin_bswap16(pal[src[j]]);
                    uint16_t g=__builtin_bswap16(grid[src[j]]);
                    out[0]=out[1]=out[stride]=out[stride+1]=ink;
                    out[2]=out[stride+2]=out[2*stride]=out[2*stride+1]=out[2*stride+2]=g;
                    out+=3;
                }
                out+=2*stride;
            }
            if(esp_lv_adapter_dummy_draw_blit(s_disp,3*x,3*top,3*(x+width),3*y,s_strip,true)!=ESP_OK)
                return false;
        }
    }
    return true;
}
