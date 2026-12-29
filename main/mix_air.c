/* The wire format fits ESP-NOW v1 and v2. Only discovery is broadcast.
 * All multi-byte fields are little endian. The two session tags prevent
 * late frames from an earlier launch from entering the native UART.
 * They are not credentials. This is a local, unencrypted link. */
#include "mix_air.h"
#include <string.h>

enum { HELLO=1, SYNC, PING, DATA, ACK };
enum { RETRY_MS=18, COLLECT_MS=4, KEEPALIVE_MS=280, CANDIDATE_MS=800 };
static const uint8_t tag[4]={'T','N','X',1};
static const uint8_t broadcast[6]={255,255,255,255,255,255};
static uint16_t get16(const uint8_t *p) {return p[0]|((uint16_t)p[1]<<8);}
static uint32_t get32(const uint8_t *p) {return get16(p)|((uint32_t)get16(p+2)<<16);}
static void put16(uint8_t *p,uint16_t v) {p[0]=(uint8_t)v; p[1]=(uint8_t)(v>>8);}
static void put32(uint8_t *p,uint32_t v) {put16(p,(uint16_t)v);put16(p+2,(uint16_t)(v>>16));}

static void air_reset(MixAir *a,uint8_t *storage,uint32_t session,uint8_t service,uint32_t capacity)
{
    memset(a,0,sizeof *a);
    nest_ir_init(&a->tx,storage);
    nest_ir_init(&a->rx,storage+capacity);
    a->tx.capacity=a->rx.capacity=capacity;
    a->local=session ? session : 1;
    a->service=service;
    a->next=1;
    a->hello_ms=29u+session%17u;
}

void mix_air_init(MixAir *a,uint8_t *storage,uint32_t session)
{
    air_reset(a,storage,session,tag[2],NEST_IR_CAP);
}
void mix_air_init_contact(MixAir *a,uint8_t *storage,uint32_t session,uint8_t service)
{
    _Static_assert(!(MIX_CONTACT_CAP & (MIX_CONTACT_CAP-1)) && (unsigned)MIX_CONTACT_CAP >= MIX_DATA,
                   "contact queue needs a power of two and at least one frame");
    air_reset(a,storage,session,service,MIX_CONTACT_CAP);
}

void mix_air_input(MixAir *a,const uint8_t mac[6],const uint8_t *p,unsigned n,uint32_t now)
{
    if (!mac || !p || (mac[0]&1) || n<MIX_HEADER || n>MIX_MTU ||
        memcmp(p,tag,2) || p[2]!=a->service || p[3]!=tag[3] || p[5]!=n-MIX_HEADER) {
        a->rejected++; return;
    }
    unsigned type=p[4],len=p[5];
    uint32_t from=get32(p+6),to=get32(p+10);
    uint16_t seq=get16(p+14),ack=get16(p+16);
    if (type<HELLO || type>ACK || !from || (type==DATA)!=(len!=0) ||
        (type!=DATA && seq) || (type==HELLO ? (to!=0 || ack!=0) : to!=a->local)) {
        a->rejected++;return;
    }
    if (a->remote && (memcmp(a->peer,mac,6) || from!=a->remote)) {
        a->rejected++; return;
    }
    if (!a->remote) {
        if (type!=HELLO && type!=SYNC) { a->rejected++;return; }
        memcpy(a->peer,mac,6);
        a->remote=from;
    }
    a->seen_at=now;
    if (type==HELLO) {a->reply=true;return;}
    if (type==SYNC) a->acknowledge=true;
    a->linked=true;
    /* A MAC-layer success does not confirm insertion into the peer FIFO. */
    if (a->outstanding && ack==a->next) {
        nest_ir_consume(&a->tx,a->outstanding);
        a->sent+=a->outstanding;
        a->outstanding=0;
        a->next++;
    }
    if (type!=DATA) return;
    if (seq==(uint16_t)(a->received_seq+1)) {
        if (nest_ir_push(&a->rx,p+MIX_HEADER,len)) {
            a->received_seq=seq;
            a->received+=len;
        }
    } else a->duplicates++;
    /* On overflow acknowledge only the last accepted packet. The sender
     * owns its bytes until our cumulative ACK advances. */
    a->acknowledge=true;
}

unsigned mix_air_output(MixAir *a,uint8_t dst[6],uint8_t *p,uint32_t now)
{
    if (a->remote && !a->sent && !a->received && !a->outstanding &&
        now-a->seen_at>=CANDIDATE_MS) {
        a->remote=0;
        a->linked=a->reply=a->acknowledge=a->sent_any=false;
    }
    unsigned type=0,len=0;
    if (a->reply) {
        type=SYNC; a->reply=false;
    } else if (!a->linked) {
        if (a->sent_any && now-a->sent_at<a->hello_ms) return 0;
        type=a->remote ? SYNC : HELLO;
    } else {
        if (a->outstanding) {
            if (now-a->retry_at>=RETRY_MS) {
                len=nest_ir_peek(&a->tx,p+MIX_HEADER,a->outstanding);
                a->retries++;
            }
        } else if (nest_ir_count(&a->tx)) {
            if (!a->collecting) {a->first_at=now; a->collecting=true;}
            len=nest_ir_peek(&a->tx,p+MIX_HEADER,MIX_DATA);
            /* Short native frames finish in a few emulator slices.
             * Never put this wait on the key, audio or guest clock. */
            if (len && len<MIX_DATA && p[MIX_HEADER+len-1]!=0xc1 &&
                now-a->first_at<COLLECT_MS) len=0;
        }
        if (len) {
            type=DATA;
            a->outstanding=(uint16_t)len;
            a->retry_at=now;
            a->collecting=false;
        } else if (a->acknowledge) type=ACK;
        else if (now-a->sent_at>=KEEPALIVE_MS) type=PING;
        else return 0;
    }
    if (type!=HELLO) a->acknowledge=false;
    memcpy(dst,type==HELLO ? broadcast : a->peer,6);
    memcpy(p,tag,sizeof tag);
    p[2]=a->service;
    p[4]=(uint8_t)type;p[5]=(uint8_t)len;
    put32(p+6,a->local);
    put32(p+10,type==HELLO ? 0 : a->remote);
    put16(p+14,type==DATA ? a->next : 0);
    put16(p+16,a->received_seq);
    a->sent_at=now;a->sent_any=true;
    return MIX_HEADER+len;
}

bool mix_air_drained(const MixAir *a)
{
    return !a->outstanding && !nest_ir_count(&a->tx) && !a->acknowledge;
}
