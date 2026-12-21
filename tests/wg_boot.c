/* Host replay of initial publication. Only temporary private captures. */
#define WG_STAGE_SAVE
#define main create_save
#include "onmeets_local.c"
#undef main

int main(int argc,char **argv)
{
    assert(argc==5);
    if (!strcmp(argv[2],"seed")) {
        char *args[]={argv[0],argv[1],"fast",NULL};
        return create_save(3,args);
    }
    static uint8_t image[8388608];
    const uint8_t *blocks[128];
    FILE *file=fopen(argv[1],"rb");
    assert(file && fread(image,1,sizeof image,file)==sizeof image);
    fclose(file);
    for(int j=0;j<128;j++) blocks[j]=image+j*65536;
    assert(t18g_open(blocks,NULL) && t18g_wonder());
    t18g_set_cpu_k(4); t18g_set_native_rate(40); t18g_set_draw_mode(2);
    t18_hle_q=t18_fp_q=16;
    s_fast_menus=atoi(argv[3])!=0;
    if(strcmp(argv[2],"fresh")) {
        assert(t18g_load(argv[2]));
        t18g_set_time(2026,12,20,12,0,0);
    }
    s_show_all=true;
    unsigned coloured=0;
    for (int t=0;t<16000;t+=2) {
        step(0,2000);
        s_tone_tail=s_tone_head;
        if (s_t18_scr_on && s_ready_new) {
            for(int j=0;j<128*128;j++) coloured+=s_ready[j]!=0;
            if (coloured) break;
            s_show_all=false; s_ready_new=false;
        }
    }
    assert(coloured && frames && s_t18_scr_on && s_ready_new);
    unsigned varied=0;
    for(int i=1;i<128*128;i++) varied+=s_ready[i]!=s_ready[0];
    assert(varied);
    FILE *capture_file=fopen(argv[4],"wb");
    assert(capture_file && fwrite(s_ready,1,sizeof s_ready,capture_file)==sizeof s_ready);
    assert(fclose(capture_file)==0);
    printf("%s fast=%d first nonblank at %u guest ms, %u coloured pixels\n",
           argv[2],s_fast_menus,guest_ms,coloured);
    t18g_close();
    return 0;
}
