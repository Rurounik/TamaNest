// SPDX-License-Identifier: GPL-3.0-or-later
/* The EN cartridge stores entire words as packed RGB444 pictures.
 * Use its own glyphs and keep the original LCD bus, CPU and saves intact. */
typedef struct {
    unsigned base, stride;
} TgzLabelImage;

/* EN $0d:41e2 indexes the directory at data bank $43. $0d:41b7
 * moves a row to the next 32 KiB bank before it would cross the end.
 * In particular, only the first row of picture $91 fits in bank $6e. */
static bool label_image(const Tgz *m,TgzLabelImage *out,unsigned id,unsigned w,unsigned h)
{
    const uint8_t *entry=m->rom[0x21]+0x8000+id*4;
    unsigned start=0x218000u+(pair(entry+2)*0x8000u)+(pair(entry)&0x7fff);
    if (start>TGZ_ROM_BYTES-4 || (start&0x7fff)>0x7ffc) return false;
    const uint8_t *header=m->rom[start>>16]+(start&65535);
    if (pair(header)!=w || pair(header+2)!=h) return false;
    out->base=start+4;
    out->stride=w*3/2;
    return out->base+(h+1)*out->stride<=TGZ_ROM_BYTES;
}

static const uint8_t *label_row(const Tgz *m,TgzLabelImage image,unsigned y)
{
    unsigned p=image.base+y*image.stride;
    unsigned left=0x8000-(image.base&0x7fff);
    if ((y+1)*image.stride>=left)
        p=image.base+left+(y-(left-1)/image.stride)*image.stride;
    return m->rom[p>>16]+(p&65535);
}

static uint16_t label_pixel(const uint8_t *row,unsigned x)
{
    const uint8_t *p=row+x+x/2;
    return rgb444((x&1) ? ((p[0]&15)<<8)|p[1] : (p[0]<<4)|(p[1]>>4));
}

/* A price, cursor or confirmation dialog can arrive in its own window.
 * Require an exact match of the complete visible part of the old word.
 * This rejects partial updates and makes a second pass harmless. */
static bool label_matches(const Tgz *m,const uint16_t *frame,unsigned id,
                          unsigned x,unsigned y,unsigned w,unsigned h)
{
    TgzLabelImage image;
    if (!label_image(m,&image,id,w,h)) return false;
    unsigned visible=w<TGZ_W-x?w:TGZ_W-x;
    for (unsigned j=0;j<h;j++) {
        const uint8_t *row=label_row(m,image,j);
        const uint16_t *dst=frame+(y+j)*TGZ_W+x;
        for (unsigned i=0;i<visible;i++)
            if (dst[i]!=label_pixel(row,i)) return false;
    }
    return true;
}

static void fruit_label(const Tgz *m,uint16_t *frame,bool melon)
{
    /* $07:8243 places the two damaged images past the right border.
     * The seed pictures contain intact first lines, including descenders.
     * Fit each word between its fruit and the frame at x=156. */
    unsigned w=melon?80:56, h=melon?10:14;
    unsigned left=melon?76:98;
    TgzLabelImage seed,background;
    if (!label_image(m,&seed,melon?0x3c:0x3b,w,melon?22:24) ||
        !label_image(m,&background,0x95,160,82)) return;
    for (unsigned j=0;j<h;j++) {
        const uint8_t *word=label_row(m,seed,j);
        const uint8_t *bg=label_row(m,background,67-23+j);
        uint16_t *row=frame+(67+j)*TGZ_W;
        for (unsigned x=0;x<w;x++) row[left+x]=label_pixel(word,x);
        for (unsigned x=left+w;x<TGZ_W;x++) row[x]=label_pixel(bg,x);
    }
}

void tgz_present_labels(const Tgz *m,uint16_t *frame)
{
    if (m->s.ram[0x47e]!=0x95 || frame==m->s.fb) return;
    if (label_matches(m,frame,0x9b,90,67,82,10)) {
        fruit_label(m,frame,true);
    } else if (label_matches(m,frame,0x9a,112,67,54,14)) {
        fruit_label(m,frame,false);
    } else if (label_matches(m,frame,0x91,52,71,56,10)) {
        /* Sanwich -> Sandwich. Borrow the d and its space from Candy. */
        TgzLabelImage candy;
        if (!label_image(m,&candy,0x8a,44,14)) return;
        for (unsigned y=0;y<10;y++) {
            uint16_t *row=frame+(71+y)*TGZ_W;
            const uint8_t *src=label_row(m,candy,y);
            memmove(row+49,row+52,25*sizeof *row);
            memmove(row+82,row+77,28*sizeof *row);
            for (unsigned i=0;i<8;i++) row[74+i]=label_pixel(src,26+i);
        }
    } else if (label_matches(m,frame,0xa8,86,66,64,12)) {
        /* Unbrella -> Umbrella. Take the wider m from Pumpkin. */
        TgzLabelImage pumpkin;
        if (!label_image(m,&pumpkin,0x3b,56,24)) return;
        for (unsigned y=0;y<10;y++) {
            uint16_t *row=frame+(66+y)*TGZ_W+86;
            const uint8_t *src=label_row(m,pumpkin,y);
            memmove(row+10,row+13,9*sizeof *row);
            for (unsigned i=0;i<10;i++) row[19+i]=label_pixel(src,17+i);
        }
    } else {
        /* Magic milk and Roadster touch the black outline at x=156.
         * Move three blank columns from the left to the right. */
        unsigned h=label_matches(m,frame,0xb6,88,66,68,14)?14:
                   label_matches(m,frame,0xba,88,66,68,12)?12:0;
        for (unsigned y=0;y<h;y++) {
            uint16_t *row=frame+(66+y)*TGZ_W+88;
            memmove(row,row+3,65*sizeof *row);
            row[65]=row[66]=row[67]=0xffff;
        }
    }
}
