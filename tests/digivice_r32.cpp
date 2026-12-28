// SPDX-License-Identifier: GPL-3.0-or-later
// Host regression from the project root, using personal cartridges only.
// g++ -std=c++20 -O2 -Wno-subobject-linkage -Icomponents/dmc -Icomponents/dmc/compat tests/digivice_r32.cpp components/dmc/isa/unsp_amalgam.cpp -o /tmp/dvr32
// /tmp/dvr32 path/to/*.bin
#include "digivice.cpp"
#include <cassert>

static unsigned audible;
static void listen(int16_t v) {if(v>10 || v<-10)++audible;}

// The D-3 sequence visits SOUND and triggers both streams. Other editions
// follow their own menus. Only measure PCM with the original SPU silent.
static U sequence(Digivice *d) {
    const char script[]="aaa....r..r.r.r.r.r.r..a..r.a.....a......r......a...b..b....r..a...r..b..a........";
    d->state->sectors=0; // clean host test fixture, no save file
    d->reset();
    const DvStats before=dv_stats(d);
    unsigned frames=0,steps=0;
    U hash=0;
    audible=0;
    while(frames<870) {
        assert(++steps<260000);
        unsigned j=frames<100?sizeof script:(frames-100)/10;
        char c=j<sizeof script && frames%10<2?script[j]:0;
        unsigned k=c=='a'?DV_OK:c=='b'?DV_BACK:c=='r'?DV_NEXT:0;
        int result=dv_run(d,250,k,4096);
        assert(result<DV_OFF);
        bool music_only=!d->reg(0x7b8f) && !d->active(0) && d->active(1);
        dv_audio(d,8,music_only?listen:nullptr);
        if(result==DV_FRAME) {
            ++frames;
            assert(!d->awaiting_palette);
            hash=fnv(d->pixels,DV_SIDE*DV_SIDE*2,hash);
        }
    }
    DvStats now=dv_stats(d);
    assert(now.music>before.music+100 && audible>16000);
    if(d->model==DV_D3)assert(now.voice>before.voice+30);
    printf(" %u page reads, %u music packets, %u voice packets, %u nonzero music samples\n",
        now.page_reads-before.page_reads,now.music-before.music,now.voice-before.voice,audible);
    return hash;
}

static void burst(Digivice *d) {
    d->reset();
    d->pc=d->hw.scan;
    d->reg(0x7871)=0xfff;
    for(unsigned k:{DV_NEXT,DV_NEXT,DV_OK,DV_BACK,DV_SLASH}) {
        dv_run(d,0,k,0);dv_run(d,0,0,0);
    }
    unsigned pulses[]={DV_NEXT,0,DV_NEXT,DV_OK,DV_BACK,DV_SLASH,0};
    for(unsigned k:pulses)for(unsigned j=0;j<6;j++)
        assert(d->read16(0x7870)==(0xfff&~dv_pins(DV_ARK,k)));
}
static void eviction(Digivice *d) {
    d->capacity=SLOTS;
    std::fill_n(d->directory->lookup,DV_BYTES/PAGE,H(0));
    std::fill_n(d->directory->slots,Digivice::group*Digivice::groups,Digivice::Page{});
    d->hand=d->recent=0;
    for(unsigned j=0;j<600;j++) {
        U a=PINNED+((j*211)%((DV_BYTES-PINNED)/PAGE))*PAGE+68;
        H value;
        assert(!fseek(d->file,a,SEEK_SET) && fread(&value,2,1,d->file)==1);
        assert(d->word(BOOT+a/2)==value && d->word(BOOT+a/2)==value);
    }
    H orig=d->word(BOOT+PINNED/2);
    B *overlay=d->sector(PINNED);assert(overlay);
    overlay[0]^=255;
    assert(d->word(BOOT+PINNED/2)==H(orig^255));
}
int main(int argc,char **argv) {
    assert(argc>1);
    for(int i=1;i<argc;i++) {
        FILE *f=fopen(argv[i],"rb");static B buf[65536];
        assert(f && fread(buf,1,sizeof buf,f)==sizeof buf);fclose(f);
        const char *why;
        Digivice *d=dv_open(argv[i],fnv(buf,sizeof buf),&why);
        assert(d && d->tiles && d->transform);
        printf("%s (%u KiB)\n",dv_title(d->model,d->edition),dv_stats(d).cache_kib);
        if(d->model==DV_ARK)burst(d);
        U a=sequence(d),reads=d->reads;
        assert(d->tile_hits>d->tile_misses);
        U b=sequence(d);
        assert(a==b && reads==d->reads);
        free(d->tiles);d->tiles=nullptr;
        U reference=sequence(d);
        assert(a==reference);
        eviction(d);
        dv_close(d);
    }
}
