// SPDX-License-Identifier: GPL-3.0-or-later
#define ID "0123456789abcdef0123456789abcdef"
#define D0 "00000000000000000000000000000000"
#define D1 "00000000010000000000000000000000"
#define D2 "00000000020000000000000000000000"
#define D3 "00000000030000000000000000000000"
#define P0 "00000000100000000000000000000000"
#define P1 "00000000110000000000000000000000"
#define P2 "00000000120000000000000000000000"
#define P3 "00000000130000000000000000000000"
static void script(int mode,const char *buttons,const char **req,const char **res,int fail){
    int before=ws_connects;
    expected=req;responses=res;http_flag=0;
    run(mode,buttons,NULL,fail);
    assert(!*responses && !*expected && !live_clients && ws_connects==before);
}
static void check_https(void){
    http_enabled=true;configured=true;bad_tls=false;
    const char *req[]={"HD",ID "?",ID "B",ID "F"D0,ID "F"D0,ID "?",ID "F"D2,ID "A",NULL};
    const char *res[]={"C000012" ID,"R","S","DROP","S"D0,"S"D0 D1,"S"D0 D1 D2 D3,"K",NULL};
    const char *jr[]={"JP000012",ID "?",ID "F"P1,ID "F"P3,ID "?",NULL};
    const char *js[]={"R" ID,"W"P0,"W"P0 P1 P2,"W"P0 P1 P2 P3,"K",NULL};
    for(http_part=1;http_part<=129;http_part++){
        char start[93]=".H";memset(start+2,46,89);start[91]=66;
        script('D',start,req,res,0);
        script('P',".J.0.0.0.0.1.2.>",jr,js,0);
    }
    const char *cr[]={"HD",ID "X",NULL}, *cs[]={"C001122" ID,"X",NULL};
    script('D',"BC",cr,cs,1);
    const char *bad[]={"HD",ID "?",ID "X",NULL};
    const char *badres[]={"C023456" ID,"K","X",NULL};
    const char *skip[]={"C023456" ID,"W"D0 D1,"X",NULL};
    script('D',"B",bad,badres,1);
    script('D',"B",bad,skip,1);
    const char *init[]={"HD",NULL},*drop[]={"DROP",NULL},*cert[]={"TLS",NULL};
    script('D',"B",init,drop,1);
    const char *wide[]={"C029871" ID ID ID ID,NULL};
    script('D',"B",init,wide,1);
    int before=ws_connects;
    expected=init;responses=cert;http_flag=8;
    run('D',"B",NULL,1);
    assert(!live_clients && ws_connects==before && !strcmp(dc_net_detail,"CERT 0008"));
    http_flag=0;expected=init;responses=cert;
    const char *fallback[]={"C000012","R","S","F"D1,"F"D3,"K",NULL};
    run('D',".H..B",fallback,0);
    assert(!live_clients && ws_connects==before+1);
    puts("R84 HTTPS fragments 1..129, replay, cross-start, certificate errors, stale data, cancellation, WSS fallback OK");
}
