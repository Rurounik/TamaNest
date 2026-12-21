/* Check the normal Thumb interpreter and the conditions shared with Thumb Fast
 * and XJIT. All guest writes in this test are confined to the fixture. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "t18cpu.c"

static int paired;
int tg18_link_ir_fast(void) { return paired; }
static uint8_t ram[T18_SRAM_SIZE], bank[65536];

static void check_read(uint32_t pc, uint32_t base, unsigned expected)
{
    arm7_t c = {0};
    c.r[0] = base;
    c.r[3] = 0xfb;
    c.r[15] = pc + 2;
    uint8_t before[256];
    memcpy(before, ram, sizeof before);
    assert(exec_thumb(&c, T18_GIFT_LDRB) == 3);
    assert(c.r[3] == expected && c.r[0] == base && c.r[15] == pc+2);
    assert(!memcmp(before, ram, sizeof before));
}
int main(int argc, char **argv)
{
    assert(argc == 2);
    const uint32_t pc=0x201706dau, base=0xf8000000u;
    FILE *game=fopen(argv[1], "rb"); /* Wonder Garden */
    assert(game && !fseek(game, 0x170000, SEEK_SET));
    assert(fread(bank,1,sizeof bank,game)==sizeof bank);
    fclose(game);
    t18_sram=ram;
    t18_fblk[0x17]=bank;
    assert(t18_gift_interpret(pc, T18_GIFT_LDRB));
    assert(!t18_gift_interpret(pc+2,T18_GIFT_LDRB));
    assert(!t18_gift_interpret(pc,T18_GIFT_LDRB^1));
    memcpy(ram,"TAMAGO\0",8);
    ram[0x4c]=14; ram[0x4d]=0x2f; ram[0xff]=6;
    check_read(pc,base,0); /* no radio */
    paired=1;
    for (unsigned i=0;i<256;i++) {
        ram[0x4c]=i;
        check_read(pc,base,(i==14 || i==15)?2:0);
    }
    ram[0x4c]=15;
    for (unsigned i=1;i<256;i++) {
        ram[0xfb]=i;
        check_read(pc,base,i);
    }
    ram[0xfb]=0;
    ram[0x82]=17; check_read(pc,base,0);
    ram[0x82]=18; check_read(pc,base,0);
    ram[0x82]=0;
    ram[0xff]=4; check_read(pc,base,0);
    ram[0xff]=6;
    ram[0]=0; check_read(pc,base,0);
    ram[0]='T'; check_read(pc+2,base,0);
    assert(!t18_gift_flags(pc,base+T18_SRAM_SIZE-255));
    assert(!t18_gift_flags(pc,0x30000000u));
    t18_fblk[0x17]=NULL;
    check_read(pc,base,0);
    t18_fblk[0x17]=bank;
    check_read(pc,base,2);
    paired=0;
    check_read(pc,base,0);
    assert(t18_gift_end(0xf801780au,32)==32);
    assert(t18_gift_end(0xf801780bu,32)==32);
    puts("PASS edition flags, non-gift activity, special cases, unmapped memory, inactive peer and packet integrity");
    return 0;
}
