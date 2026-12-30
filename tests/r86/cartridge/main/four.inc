// SPDX-License-Identifier: GPL-3.0-or-later
// Offline only. The host supplies both cartridges and the two initial
// states locally. No game or save content is included in the CI image.
#include "u4_link.h"
#include "u4_dress.h"
static unsigned hex_digit(void)
{
    uint8_t c;
    assert(uart_read_bytes(UART_NUM_0,&c,1,pdMS_TO_TICKS(120000))==1);
    if(c>='0' && c<='9')return c-'0';
    assert(c>='a' && c<='f');
    return c-'a'+10;
}
static void line_end(void)
{
    uint8_t c;
    assert(uart_read_bytes(UART_NUM_0,&c,1,pdMS_TO_TICKS(120000))==1 && c=='\n');
}
static void four_test(Emu *e,const uint8_t *src)
{
    static const char hex[]="0123456789abcdef";
    unsigned activity=*src++,role=*src++,press=*src++;
    uint16_t session;
    memcpy(&session,src,2);src+=2;
    while(1){
        uint16_t i;
        memcpy(&i,src,2);src+=2;
        if(i==0xffff)break;
        assert(i<1024 && !tc_pg_page[i]);
        tc_pg_page[i]=heap_caps_malloc(OVL_SIZE,MALLOC_CAP_SPIRAM);
        assert(tc_pg_page[i]);
        memcpy(tc_pg_page[i],src,OVL_SIZE);src+=OVL_SIZE;
    }
    assert(!memcmp(src,"END!",4) && session<sizeof e->a0ram);
    for(int b=0;b<128;b++)tc_blk_update(e,b);
    tc_tn4u_enable(true);tc_tn4u_exact(true);tc_tn4u_resume_idle(e);
    char mode='r';
    if(role==2 && activity==4 && e->a0ram[session]==4 && tc_tn4u_field_ready())mode='l';
    else if(role){
        for(unsigned i=0;i<7200 && !tc_dep_role();i++){
            int key=(press && i<90)?2:0;
            if(key!=e->btn_mask)periph_buttons(e,key);
            assert(!tc_run(e,e->cycles+30001));periph_rtc_ms(e);
        }
        // 1 presses B and parks immediately. Larger values also model a
        // delayed UI at the boundary between two native activation polls.
        if(press>1){
            for(unsigned i=0;i<press;i++){
                assert(!tc_run(e,e->cycles+30001));periph_rtc_ms(e);
            }
        }
        mode=u4_mode(e->a0ram[session],tc_dep_role());
    }
    assert(mode && u4_role(mode)==(role==2?-1:(int)role));
    for(;;){
        s_emu=s_emu_buf=e;
        e->fw_len=0;e->fw_ptr=e->a0ram;
        colour_reserve();e=s_emu;
        assert(colour_external);
        U4Link *u=heap_caps_malloc(sizeof *u,MALLOC_CAP_SPIRAM);
        assert(u);
        id_pages_begin(&pages,e);
        if(u4_returning(mode)){
            char pin[7]={0};
            assert(u4_rejoin(mode,pin,0));
            printf("TN RETURN %c%s%s\n",mode,pin,u4_dress.key);
            u4_forget();
        }else printf("TN READY %c\n",mode);
        assert(hex_digit()==activity);line_end();
        assert(u4_start(u,e,mode,activity));
        for(;;){
            int r=u4_step(u);
            if(r==U4_MORE)continue;
            if(r<0)printf("TN ERROR %u/%u pc=%lx\n",u->turn,u->ticks,(unsigned long)e->pc);
            assert(r>0 && id_pages_ok(e));
            if(r==U4_DONE)break;
            if(r==U4_READ){
                puts("TN READ");
                unsigned n=0;
                for(int i=0;i<4;i++)n=16*n+hex_digit();
                line_end();
                assert(n && n<=U4_MAX);
                for(unsigned j=0;j<n;){
                    puts("TN NEXT");
                    unsigned end=n-j>192?j+192:n;
                    for(;j<end;j++){
                        unsigned h=hex_digit();
                        u->data[j]=h*16+hex_digit();
                    }
                    line_end();
                }
                assert(u4_accept(u,n));
            }else{
                printf("TN WRITE %u\n",u->size);
                for(unsigned j=0;j<u->size;){
                    char out[385];unsigned at=0;
                    while(j<u->size && at<384){
                        unsigned v=u->data[j++];
                        out[at++]=hex[v>>4];out[at++]=hex[v&15];
                    }
                    out[at]=0;printf("TN %s\n",out);
                }
                u->size=0;
            }
        }
        printf("TN DONE %u\n",u->turn);
        unsigned ack=hex_digit();
        assert(ack==1 || (ack==2 && activity==3));
        if(ack==2){
            char key[33]={0};
            for(unsigned i=0;i<32;i++)key[i]=hex[hex_digit()];
            assert(u4_remember(mode,"000001",key,0));
        }
        line_end();
        tc_dep_end(true);id_pages_end(true);
        heap_caps_free(u);
        colour_restore();
        if(ack==1)break;
        // Keep these same two guests running through outfit selection. No
        // snapshot reload, second code entry or second start confirmation.
        e=s_emu;
        // The production game restores its normal flash pager between
        // contacts. The standalone fixture has no SD pager, so give the
        // outfit selection its own writable pages, separate from either
        // transfer. The ROM erases a sector before requesting contact 2.
        id_pages_begin(&pages,e);
        activity=4;
        mode=0;
        for(unsigned i=0;i<90000 && !mode;i++){
            int key=role==1 && ((i>=6200 && i<6296) || (i>=8100 && i<8196) ||
                                (i>=9900 && i<9996))?2:0;
            if(key!=e->btn_mask)periph_buttons(e,key);
            unsigned hz=e->cmu.mclk_hz?e->cmu.mclk_hz:20000000;
            assert(!tc_run(e,e->cycles+hz/1000+1));periph_rtc_ms(e);
            if(e->a0ram[session]!=4)continue;
            if(role==0 && tc_tn4u_field_ready())mode='l';
            if(role==1 && tc_dep_role()>0)mode='s';
        }
        assert(id_pages_ok(e) && !e->flash_lost_writes);
        id_pages_end(true);
        assert(mode==u4_dress.mode && !e->stopped);
    }
    id_pages_begin(&pages,s_emu);
    for(unsigned i=0;i<900;i++){
        assert(!tc_run(s_emu,s_emu->cycles+30001));periph_rtc_ms(s_emu);
    }
    assert(id_pages_ok(s_emu));
    id_pages_end(true);
    assert(!s_emu->flash_lost_writes && !s_emu->stopped);
    puts("TN OK");
}
