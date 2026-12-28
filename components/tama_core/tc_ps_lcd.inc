/* P's Station and Pocket Designer. The controller has 176x220 addressable
 * pixels. Both firmwares select Y-first, decrement X, in landscape. */
static inline uint16_t ps_rgb565(uint16_t p, bool swap)
{
    return swap ? (uint16_t)((p>>11)|(p&0x07e0u)|((p&31u)<<11)) : p;
}

#include "tc_pd_en.inc"

static void ps_lcd_commit(Emu *e)
{
    if (e->dev.ps_unit==TC_PS_DESIGNER)
        pd_end_frame(e->lcd.xe-e->lcd.xs==TC_PS_H-1 && e->lcd.ye-e->lcd.ys==TC_PS_W-1);
    g_lcd_wdone++;
    if (e->lcd.xe-e->lcd.xs==TC_PS_H-1 && e->lcd.ye-e->lcd.ys==TC_PS_W-1)
        g_lcd_full++;
    mark_all(&e->lcd);
    if (tc_lcd_done_hook) tc_lcd_done_hook(e,0,0,GRAM_W-1,GRAM_H-1);
}

static void ps_lcd_write(Emu *e, uint8_t d)
{
    Lcd *l=&e->lcd;
    if (!l->pix_n) { l->pix_buf[0]=d; l->pix_n=1; return; }
    unsigned v=((unsigned)l->pix_buf[0]<<8)|d;
    l->pix_n=0;
    const bool was_on=l->disp_on && l->sleep_out;
    switch (l->cmd) {
    case 0x03: l->colmod=(uint8_t)v; l->args[0]=(v&0x1000u)==0; break;
    case 0x07: l->disp_on=(v&3)!=0; mark_all(l); break;
    case 0x10: l->sleep_out=!(v&1); mark_all(l); break;
    case 0x20: l->cx=v; break;
    case 0x21: l->cy=v; break;
    case 0x36: l->xe=v; break;
    case 0x37: l->xs=v; break;
    case 0x38: l->ye=v; break;
    case 0x39: l->ys=v; break;
    case 0x22:
        if ((unsigned)l->cx<TC_PS_H && (unsigned)l->cy<TC_PS_W && tc_ps_state)
            tc_ps_state->frame[TC_PS_H-1-l->cx][l->cy]=ps_rgb565(v,l->args[0]);
        g_lcd_px++;
        if (++l->cy>l->ye) {
            l->cy=l->ys;
            if (--l->cx<l->xs) { l->cx=l->xe; ps_lcd_commit(e); }
        }
        break;
    }
    /* A wake sequence may preload GRAM while the backlight is dark. */
    if (!was_on && l->disp_on && l->sleep_out && tc_lcd_done_hook)
        tc_lcd_done_hook(e,0,0,GRAM_W-1,GRAM_H-1);
}

/* Channel 0 on Designer is armed before GRAM write. Station instead
 * starts a descriptor in DSTRAM after selecting the GRAM register.
 * Resolve guest addresses only inside their actual memory regions. */
void tc_ps_dma(Emu *e)
{
    if (!tc_ps_state || e->lcd.cmd!=0x22) return;
    unsigned src,dst,n;
    if (e->dev.ps_unit==TC_PS_STATION) {
        unsigned desc=ioram_r32(e,0x301100);
        if (desc-0x84000u>DSTRAM_MAX-16u || (desc&3u)) return;
        n=mem_read32(e,desc+4);
        src=mem_read32(e,desc+8);
        dst=mem_read32(e,desc+12);
    } else if (e->dev.ps_unit==TC_PS_DESIGNER) {
        n=ioram_r32(e,0x301120)&0xffffffu;
        src=ioram_r32(e,0x301124)&0xffffffu;
        dst=ioram_r32(e,0x301128)&0xffffffu;
    } else return;
    /* Station also streams subwindows, e.g. three overlapping 220x88
     * tiles and a narrow part of a dialog. The source is tightly packed. */
    Lcd *l=&e->lcd;
    if (l->xs<0 || l->ys<0 || l->xe>=TC_PS_H || l->ye>=TC_PS_W ||
        l->xe<l->xs || l->ye<l->ys || l->cx!=l->xe || l->cy!=l->ys) return;
    const unsigned w=l->ye-l->ys+1, h=l->xe-l->xs+1;
    const unsigned off=src-0x100000u;
    if (dst!=e->dev.lcd_data_addr || n!=2u*w*h ||
        off>TC_PS_SRAM-n || (off&1u)) return;
    const uint8_t *s=tc_ps_state->ram+off;
    const bool swap=l->args[0];
    for (unsigned y=0;y<h;y++) {
        uint16_t *out=&tc_ps_state->frame[TC_PS_H-1-l->xe+y][l->ys];
        for (unsigned x=0;x<w;x++,s+=2) out[x]=ps_rgb565(((unsigned)s[0]<<8)|s[1],swap);
    }
    e->lcd_writes+=n; g_lcd_px+=n/2; g_lcd_2c++;
    ps_lcd_commit(e);
}
