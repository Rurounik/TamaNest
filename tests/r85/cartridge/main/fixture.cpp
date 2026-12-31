// SPDX-License-Identifier: GPL-3.0-or-later
// Offline QEMU-only target. CI always produces an EMPTY cartridge slot.
// Two independent guests run dmc.cpp and the shipping battle state machine.
// UART carries just the same turn messages and acknowledgement as /battle.
#include "dmc.cpp"
#undef BIT
#include "dmc_online.h"
#include "driver/uart.h"
#include "esp_partition.h"
#include "esp_heap_caps.h"
#include <cassert>

static Dmc *mount_fixture() {
    const esp_partition_t *part=esp_partition_find_first(ESP_PARTITION_TYPE_DATA,
        ESP_PARTITION_SUBTYPE_ANY,"fixture");
    assert(part && sizeof(Saved)<=block_size);
    esp_partition_mmap_handle_t handle;
    const void *start=nullptr;
    ESP_ERROR_CHECK(esp_partition_mmap(part,0,part->size,ESP_PARTITION_MMAP_DATA,&start,&handle));
    auto mask=static_cast<const uint8_t*>(start);
    const auto *rom=mask+2*block_size;
    const auto *ed=lookup(hash(rom,block_size));
    if(!ed || hash(mask,block_size)!=(ed->pendulum?penc_bios_hash:bios_hash))return nullptr;
    auto mem=heap_caps_calloc(1,sizeof(Dmc),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    assert(mem);
    auto d=new(mem) Dmc{};
    d->ed=ed;
    const unsigned number=1+(ed-editions);
    d->bank_edition=d->color20()?0:uint8_t(number+(number>=DB_MOD));
    d->bios=const_cast<uint8_t*>(mask);
    auto buf=heap_caps_malloc(d->save_size(),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    assert(buf);
    d->save=new(buf) Saved{};
    if(d->color20()){
        d->rom.extra=static_cast<uint8_t*>(heap_caps_malloc(SparseRom::extra_size,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
        assert(d->rom.extra && part->size>=2*block_size+SparseRom::total+d->save_size());
    }
    memcpy(buf,d->color20()?rom+SparseRom::total:mask+block_size,d->save_size());
    for(unsigned i=0;i<128;i++)d->rom.blocks[i]=rom+i*block_size;
    memcpy(d->rom.nv,rom+SparseRom::first,sizeof d->rom.nv);
    d->boot();
    if(!d->restore(*d->save))return nullptr;
    return d;
}

extern "C" void app_main() {
    ESP_ERROR_CHECK(uart_driver_install(UART_NUM_0,1024,0,0,nullptr,0));
    printf("ABI %u\n",unsigned(sizeof(Saved)));
    Dmc *d=mount_fixture();
    if(!d){puts("TN EMPTY");return;}
    auto port=dmc_pins(d);
    assert(dc_net_port(port) && dmc_online_checkpoint(d,false));
    const auto m=layout(*d->ed);
    auto *pet=d->g.ram+m.pet;
    const bool jog=port.service==DMC_PORT_JOGRES;
    const bool xros=port.service==DMC_PORT_XROS;
    assert(d->color20() || d->bank_edition==1 || d->ed->prefix==0x9d67ab38u || xros || (jog && d->ed->pendulum));
    const unsigned original=pet[4],role=d->g.ram[0xf25];
    unsigned count=d->ed->pendulum?9:10, wins=d->ed->pendulum || xros?11:12;
    int before=pet[count],score=pet[wins];
    printf("TN READY %c\n",port.service);
    DcBattle b={d,port.service,0,false,false,false,0};
    while(!b.done){
        char in[34]={},out[34]={};
        int n=0;
        while(n<34){
            assert(uart_read_bytes(UART_NUM_0,in+n,1,pdMS_TO_TICKS(120000))==1);
            if(in[n]=='\n')break;
            n++;
        }
        assert(n>0 && n<=33);
        int send=dc_net_step(&b,in,n,out);
        assert(send>=0);
        if(send)printf("TN TX %.*s\n",send,out);
        else if(!b.done)puts("TN WAIT");
        fflush(stdout);
    }
    assert(b.turn==dc_net_count(&b) && !dmc_pins(d).service && !dmc_pins(d).driving);
    puts("TN CONFIRMED");
    unsigned frames=0,prev=0;
    for(int ms=0;ms<40000;ms+=2){
        assert(dmc_step(d,2000,0));
        if(ms%100==0){
            auto f=hash(reinterpret_cast<const uint8_t*>(dmc_screen(d)),DMC_PITCH*DMC_HEIGHT*2);
            if(f!=prev)frames++;
            prev=f;
            if(d->g.ram[m.home]!=4 || d->g.ram[m.home+1]!=4)continue;
            if(port.service==DMC_PORT_COPY){
                assert(pet[count]==before && pet[wins]==score && pet[4]==original);
                printf("TN COPY %u %u %d\n",role,frames,ms);
                fflush(stdout);return;
            }
            if(jog && pet[4]!=original){
                assert(frames>10 && !pet[m.flag]);
                printf("TN EVOLVED %u %u %u %d\n",original,pet[4],frames,ms);
                fflush(stdout);return;
            }
            if(!jog && pet[count]==before+1){
                assert(frames>10 && (pet[wins]==score || pet[wins]==score+1));
                printf("TN RESULT %c %d %d %u %d\n",port.service,pet[count]-before,pet[wins]-score,frames,ms);
                fflush(stdout);return;
            }
        }
    }
    puts("TN FAIL no result");
}
