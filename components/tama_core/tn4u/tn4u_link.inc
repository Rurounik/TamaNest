/* SPDX-License-Identifier: GPL-3.0-or-later */
/* PN512 active NFC-DEP. Only installed between the two explicit online
 * confirmations and the transaction's commit/rollback. A normal UART,
 * BUMP, phone or spot session never takes this path. */
static EXT_RAM_BSS_ATTR struct {
    __typeof__(g_pn) pn;
    uint64_t due;
    uint32_t skipped;
    bool irq, live, saved;
    uint8_t n, data[64];
} dep;

int tc_dep_role(void)
{
    const uint8_t *r=g_pn.reg;
    if(!tn4u_enabled || !tn4u_exact || pn_card.armed || pn_peer.armed ||
       r[1]!=12 || r[0x12]!=0xa1 || r[0x13]!=0xa1)return 0;
    if(r[0x15]==0x8b)return -1;
    if(r[0x15]!=0x8f)return 0;
    return dep.live || (g_pn.fifo_n==17 && !memcmp(g_pn.fifo,"\x11\xd4\x00",3));
}

static void dep_capture(void)
{
    dep.n=g_pn.fifo_n;
    memcpy(dep.data,g_pn.fifo,dep.n);
    g_pn.fifo_n=g_pn.fifo_pos=0;
    g_pn.real_fifo=1;
    g_pn.reg[4]|=0x40;
    g_pn.reg[8]=5;
}

void tc_dep_checkpoint(void)
{
    if(dep.saved)return;
    dep.saved=true;
    dep.pn=g_pn;
    dep.due=tn4u_adc_due;
    dep.irq=tn4u_irq_owned;
    dep.skipped=tn4u_skip_cycles;
}

bool tc_dep_begin(Emu *e,int role)
{
    if(dep.live || g_pn.field || !e->dev.nfc_pn512 ||
       (role?tc_dep_role()!=role:!tc_tn4u_field_ready()))return false;
    tc_dep_checkpoint();
    dep.live=true;
    dep.n=0;
    if(role>0)dep_capture();
    tc_tn4u_field(e,true);
    return true;
}

void tc_dep_end(bool commit)
{
    if(!dep.saved)return;
    dep.saved=false;
    if(!commit){
        g_pn=dep.pn;
        tn4u_adc_due=dep.due;
        tn4u_irq_owned=dep.irq;
        tn4u_skip_cycles=dep.skipped;
    }
    dep.live=false;
    tc_tn4u_bump_end();
}

unsigned tc_dep_take(uint8_t *b)
{
    unsigned n=dep.n;
    if(n){memcpy(b,dep.data,n);dep.n=0;}
    return n;
}

bool tc_dep_give(const uint8_t *b,unsigned n)
{
    if(!dep.live || !n || n>64 || !tc_dep_role() || g_pn.fifo_n)return false;
    memcpy(g_pn.fifo,b,n);
    g_pn.fifo_n=n;
    g_pn.fifo_pos=0;
    g_pn.real_fifo=1;
    g_pn.reg[6]=0;
    g_pn.reg[8]=1;
    g_pn.reg[4]|=0x60;
    return true;
}

bool tc_dep_finished(void)
{
    return dep.live && g_pn.reg[1]==0x30 && (tc_tn4u_field_off_ready() ||
           ((g_pn.reg[3]&2) && !g_pn.tx && !g_pn.q_n && !tn4u_irq_owned));
}
