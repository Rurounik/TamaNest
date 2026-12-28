// SPDX-License-Identifier: GPL-3.0-or-later
// g++ -std=c++20 -O2 -Wno-subobject-linkage -Icomponents/dmc -Icomponents/dmc/compat tests/digivice_r37.cpp components/dmc/isa/unsp_amalgam.cpp -o /tmp/dvr37
// /tmp/dvr37 path/to/*.bin
#include "digivice.cpp"
#include <cassert>
#include <unistd.h>

static void play(const char *path,bool smooth) {
    FILE *fp=fopen(path,"rb");
    static B header[65536];
    assert(fp && fread(header,1,sizeof header,fp)==sizeof header);
    fclose(fp);
    const U hash=fnv(header,sizeof header);
    auto open=[&]() {
        const char *why=nullptr;
        auto d=dv_open(path,hash,&why);
        assert(d && !why);
        dv_square(d,true);
        assert(d->square==(d->model==DV_25 || d->model==DV_ARK));
        assert(!d->has_picture && d->reads==0 && d->tile_misses==0);
        return d;
    };
    auto d=open();
    auto tween=smooth?new DvTween{}:nullptr;
    static constexpr char path_keys[]="aaa....r..r.r.r.r.r.r.a....a....r.r.r.r.r.a";
    char save[]="/tmp/dv37-XXXXXX";
    int fd=mkstemp(save);
    assert(fd>=0);
    close(fd);
    unsigned frames=0,restores=0,changes=0,white=0;
    static H previous[DV_SIDE*DV_SIDE];
    const bool d3=d->model==DV_D3;
    const unsigned end=d3?960:450;
    bool audible=false;
    for(unsigned slice=0;frames<end;++slice) {
        assert(slice<500000);
        unsigned index=(frames-100)/10;
        char key=frames>=100 && frames%10<2 && index<sizeof path_keys?path_keys[index]:0;
        unsigned button=key=='a'?DV_OK:key=='r'?DV_NEXT:0;
        int result=dv_run_video(d,250,button,4096,tween);
        assert(result<DV_OFF);
        audible|=dv_audio(d,8,nullptr);
        if(result!=DV_FRAME)continue;
        ++frames;
        assert(d->has_picture);
        if(d3 && frames>=764 && frames<853) {
            if(frames>764 && memcmp(previous,dv_display(d),sizeof previous))++changes;
            memcpy(previous,dv_display(d),sizeof previous);
            white+=std::count(previous,previous+DV_SIDE*DV_SIDE,H(65535))>=16000;
        }
        // Recreate the entire cartridge and its caches, including a resume
        // in the middle of the D-3 evolution on each video setting.
        if(frames==163 || (d3 && frames==798) || (!d3 && frames==300)) {
            static H image[DV_SIDE*DV_SIDE];
            memcpy(image,dv_display(d),sizeof image);
            assert(dv_save(d,save));
            dv_close(d);
            d=open();
            if(tween)memset(tween->tiles,0,sizeof tween->tiles);
            assert(dv_load(d,save) && d->has_picture);
            assert(!memcmp(image,dv_display(d),sizeof image));
            ++restores;
        }
    }
    assert(restores==2 && audible);
    if(d3 && d->edition==0)assert(changes>=80 && white && white<=8);
    printf("%s %s %u frames, %u restores, %u evolution changes, %u flashes\n",
           dv_title(d->model,d->edition),smooth?"smooth":"native",frames,restores,changes,white);
    dv_close(d);delete tween;
    assert(unlink(save)==0);
}
int main(int argc,char **argv) {
    assert(argc>=2);
    for(int i=1;i<argc;i++)for(bool smooth:{false,true})play(argv[i],smooth);
}
