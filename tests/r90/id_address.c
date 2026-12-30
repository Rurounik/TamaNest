// SPDX-License-Identifier: GPL-3.0-or-later
// Independent SIR framing for a host regression. No ROM or network required.
#include <assert.h>
#include <stdio.h>
#include "id_stream.h"

static void octet(IdLink *p,unsigned b)
{
    assert(p->size+3<ID_WIRE);
    p->size+=sprintf(p->msg+p->size,"1%02x",b);
}

static void frame(IdLink *p,uint8_t *d,unsigned n)
{
    is_finish(d,n);
    octet(p,0xc0);
    for(unsigned k=0;k<n+2;k++){
        unsigned b=d[k];
        if(b==0x7d || b==0xc0 || b==0xc1){octet(p,0x7d);b^=32;}
        octet(p,b);
    }
    octet(p,0xc1);
}

static bool propose(IdLink *p,unsigned a)
{
    uint8_t xid[5]={255,0x3f,0x7d};
    uint8_t snrm[14]={255,0x93,0xc0,0xc1,0x7d,0x12,5,6,7,8,a,0};
    p->turn=2;p->size=5;
    frame(p,xid,3);
    frame(p,snrm,12);
    return id_check(p);
}

static bool reply(IdLink *p,unsigned turn,unsigned a,unsigned ctrl,unsigned n)
{
    uint8_t d[12]={a,ctrl};
    p->turn=turn;p->size=5;
    frame(p,d,n);
    return id_check(p);
}

static void check(IdLink *p,unsigned a)
{
    id_reset(p,NULL);
    assert(propose(p,a) && p->address==a);
    // A stale connection has a perfectly valid FCS, including for UA.
    unsigned stale=a==4?14:4;
    assert(!reply(p,3,stale,0x73,10));
    assert(reply(p,3,a,0x73,10));
    uint8_t d[32];
    for(unsigned t=4;t<14;t++){
        unsigned n=is_setup(t,p->address,d);
        assert(d[0]==a+1-(t&1) && is_fcs(d,n)==0x0f47);
    }
    IdStream stream={.cont=0x90};
    assert(is_reply(&stream,p->address,d)==10 && d[0]==a);
    stream.cont=0x83;
    assert(is_reply(&stream,p->address,d)==10 && d[0]==a+1);
    assert(!reply(p,14,stale+1,0x11,2));
    assert(!reply(p,154,stale+1,0x53,2) && !p->disc);
    assert(reply(p,154,a+1,0x53,2) && p->disc);
    assert(!reply(p,155,stale,0x73,10) && !p->final);
    assert(reply(p,155,a,0x73,10) && p->final);
}

int main(void)
{
    IdLink p;
    check(&p,4);
    check(&p,14);
    for(unsigned a=0;a<254;a+=2)check(&p,a);
    for(unsigned a=1;a<=255;a+=2){
        id_reset(&p,NULL);
        assert(!propose(&p,a));
    }
    id_reset(&p,NULL);
    assert(!propose(&p,254));
    puts("PASS: SNRM, UA, local replies, DISC, stale and escaped addresses");
}
