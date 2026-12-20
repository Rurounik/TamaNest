"""Host regression of the actual peer bridge and native ROM/UART integration."""
from pathlib import Path
import unittest,subprocess,tempfile,json,hashlib
ROOT=Path(__file__).resolve().parents[1]
MAIN=ROOT/'main'
class NestIR(unittest.TestCase):
    def compile(self,src,extra=()):
        with tempfile.TemporaryDirectory() as td:
            p=Path(td);c=p/'test.c';c.write_text(src)
            exe=p/'test'
            subprocess.run(['gcc','-std=c11','-Wall','-Wextra','-Werror','-I',str(MAIN),'-I',str(ROOT/'tests/nest_ir_mock'),str(c),*extra,'-o',str(exe)],check=True)
            subprocess.run([str(exe)],check=True)
    def test_peer_both_roles(self):
        with tempfile.TemporaryDirectory() as td:
            exe=Path(td)/'peer'
            subprocess.run(['gcc','-std=c11','-Wall','-Wextra','-Werror','-I',str(MAIN),'-I',str(ROOT/'tests/nest_ir_mock'),str(ROOT/'tests/test_nest_ir.c'),'-o',str(exe)],check=True)
            subprocess.run([str(exe)],check=True)
    def test_peer_only_controller_budget_wrap(self):
        with tempfile.TemporaryDirectory() as td:
            exe=Path(td)/'budget'
            subprocess.run(['gcc','-std=c11','-Wall','-Wextra','-Werror',
                            '-I',str(MAIN),'-I',str(ROOT/'tests/nest_ir_mock'),
                            str(ROOT/'tests/test_nest_bt_budget.c'),
                            str(ROOT/'tests/test_nest_bt_budget_controller.c'),
                            str(MAIN/'nest_bt_budget.c'),
                            '-Wl,--wrap=esp_bt_controller_init','-o',str(exe)],check=True)
            subprocess.run([str(exe)],check=True)
    def test_two_independent_endpoints(self):
        with tempfile.TemporaryDirectory() as td:
            p=Path(td)
            common=['gcc','-std=c11','-Wall','-Wextra','-Werror','-I',str(MAIN),'-I',str(ROOT/'tests/nest_ir_mock')]
            functions=('prepare','register','sync','reset','close','release','service','ready','tx','rx','rx_avail','active','rx_count','tx_space','rx_many','drained')
            objs=[]
            for prefix in ('a','b'):
                obj=p/(prefix+'.o');objs.append(str(obj))
                flags=[f'-Dt18nest_{f}={prefix}_{f}' for f in functions]
                subprocess.run(common+flags+['-c',str(MAIN/'t18_nest_link.c'),'-o',str(obj)],check=True)
            exe=p/'pair'
            subprocess.run(common+[str(ROOT/'tests/test_nest_ir_pair.c'),*objs,'-o',str(exe)],check=True)
            subprocess.run([str(exe)],check=True)
    def test_first_byte_hold_is_bounded(self):
        s=(MAIN/'t18_ble.c').read_text()
        fun=s[s.index('bool t18ble_peer_waiting(void)'):s.index('bool t18ble_on(void)')]
        self.compile(r"""
#include <stdint.h>
#include <stdbool.h>
#include <assert.h>
enum { BLE_MODE_NONE, BLE_MODE_PHONE, BLE_MODE_PEER };
static int s_mode;
static int64_t s_ir_hold_until,now;
#include "t18_peer_turn.h"
static bool active,ready,s_ir_fast_slice;
static tn_turn s_turn;
static bool t18nest_active(void){return active;}
static bool t18nest_ready(void){return ready;}
static int64_t esp_timer_get_time(void){return now;}
"""+fun+r"""
int main(void){
 s_mode=BLE_MODE_PEER;active=true;s_ir_hold_until=0;
 assert(!t18ble_peer_waiting());
 s_ir_hold_until=5500000;assert(t18ble_peer_waiting());
 now=5499999;assert(t18ble_peer_waiting());
 ready=true;assert(!t18ble_peer_waiting());
 s_ir_fast_slice=true;s_turn.paused=true;assert(t18ble_peer_waiting());
 s_mode=BLE_MODE_PHONE;assert(!t18ble_peer_waiting());s_mode=BLE_MODE_PEER;
 s_ir_fast_slice=false;ready=false;
 now=5500000;assert(!t18ble_peer_waiting());now=0;
 active=false;assert(!t18ble_peer_waiting());active=true;
 s_mode=BLE_MODE_PHONE;assert(!t18ble_peer_waiting());
 return 0;
}""")
    def test_live_native_connection_frame(self):
        s=(MAIN/'t18_game.c').read_text()
        fun=s[s.index('int t18g_ir_menu(void)'):s.index('int t18g_ir_rx_enabled(void)')]
        self.compile(r'''
#include <stdint.h>
#include <string.h>
#include <assert.h>
typedef struct {uint32_t r[16],cpsr,bank_usr[7];} arm7_t;
static arm7_t cpu,*T=&cpu;
static arm7_t *tg18_cpu(arm7_t *t){return t;}
static uint8_t ram[0x20000],*t18_sram=ram;
static uint32_t s_away_ret[3]={0,0,0x20123457};
'''+fun+r'''
int main(void){
 uint32_t ret=s_away_ret[2];
 memcpy(ram+0x17920,&ret,4);
 cpu.r[13]=0xf8017900;assert(t18g_ir_menu()==1);
 cpu.r[13]=0xf8017930;assert(t18g_ir_menu()==0); /* stale, popped frame */
 cpu.cpsr=0x12;cpu.bank_usr[5]=0xf8017900;assert(t18g_ir_menu()==1);
 cpu.cpsr=0;cpu.r[13]=0xf8017a00;assert(t18g_ir_menu()==0);
 s_away_ret[2]=0;assert(t18g_ir_menu()==-1);
 return 0;
}''')
    def test_uart_rx_delivery_preserves_line_rate(self):
        s=(ROOT/'components/t18_core/t18soc.c').read_text()
        fun=s[s.index('static void ur_feed(tg18_t *t)'):s.index('static uint32_t ur_status(tg18_t *t) {')]
        self.compile(r'''
#include <stdint.h>
#include <assert.h>
#define T18_LINK 1
typedef struct {struct {uint64_t cycles;} cpu;uint64_t ur_next_rx,ir_last_activity,ur_tx_busy_until,ur_tx_evt;uint8_t ur_rx[64];unsigned ur_rx_w,ur_rx_r;int ur_fast;} tg18_t;
static uint32_t ctl;
#define R(a) ctl
static uint32_t ur_byte_cycles(tg18_t*t){(void)t;return 100;}
static int ur_rx_count(tg18_t*t){return (int)(t->ur_rx_w-t->ur_rx_r);}
static void ur_irq(tg18_t*t){(void)t;}
static int supplied,available=40;
static int tg18_link_ir_avail(void){return supplied<available;}
static int tg18_link_ir_in(uint8_t*b){if(supplied==available)return 0;*b=(uint8_t)supplied++;return 1;}
static unsigned tg18_link_ir_in_many(uint8_t*d,unsigned n){unsigned i=0;while(i<n&&tg18_link_ir_in(d+i))i++;return i;}
'''+fun+r'''
int main(void){
 tg18_t t={0};t.cpu.cycles=1000;
 ur_feed(&t);assert(!supplied);
 ctl=0x2000;ur_feed(&t);assert(supplied==1&&t.ur_rx[0]==0);
 ur_feed(&t);assert(supplied==1);
 for(unsigned n=1;n<16;n++){t.cpu.cycles+=100;ur_feed(&t);}
 assert(supplied==16&&ur_rx_count(&t)==16);
 t.cpu.cycles+=100;ur_feed(&t);assert(supplied==16);
 t.ur_rx_r++;ur_feed(&t);assert(supplied==17&&t.ur_rx[16]==16);
 ctl=0;t.ur_rx_r++;t.cpu.cycles+=100;ur_feed(&t);assert(supplied==17);
 /* No catch-up before data arrives or while RX is disabled; but when data
    are continuously pending, delayed service may deliver elapsed bytes. */
 t.ur_rx_r=t.ur_rx_w;ctl=0x2000;t.cpu.cycles=100000;ur_feed(&t);
 assert(supplied==18);
 t.cpu.cycles+=500;ur_feed(&t);assert(supplied==23);
 t.ur_rx_r=t.ur_rx_w;available=supplied;t.cpu.cycles+=20000;ur_feed(&t);
 available+=16;ur_feed(&t);assert(supplied==24);
 t.cpu.cycles+=100;ur_feed(&t);assert(supplied==25);
 return 0;
}''')
    def test_virtual_fifo_batching_backpressure_and_irq(self):
        s=(ROOT/'components/t18_core/t18soc.c').read_text()
        fun=s[s.index('static int ur_rx_count('):s.index('/* ---------------- clock tree')]
        self.compile(r"""
#include <stdint.h>
#include <assert.h>
#include <stdio.h>
#define T18_LINK 1
typedef struct {
 struct {uint64_t cycles;} cpu;
 uint64_t ur_next_rx,ur_tx_busy_until,ur_tx_evt,ir_last_activity,next_event;
 uint8_t ur_rx[64];unsigned ur_rx_w,ur_rx_r,ir_tx_count;int ur_fast;
} tg18_t;
static uint32_t uart_ctl;
#define R(a) uart_ctl
static unsigned n_in,visible,space=32768,irq,tx_count;
static uint8_t tx_data[32];
static uint32_t ur_byte_cycles(tg18_t*t){(void)t;return 100;}
static void set_irq(tg18_t*t,int n,int on){(void)t;assert(n==14);irq=on!=0;}
static int tg18_link_ir_avail(void){return n_in<visible;}
static int tg18_link_ir_in(uint8_t*b){if(n_in>=visible)return 0;*b=(uint8_t)n_in++;return 1;}
static unsigned tg18_link_ir_in_many(uint8_t*d,unsigned n){unsigned i=0;while(i<n&&tg18_link_ir_in(d+i))i++;return i;}
static unsigned tg18_link_ir_tx_room(void){return space;}
static void tg18_link_ir_out(uint8_t b){assert(space&&tx_count<sizeof tx_data);space--;tx_data[tx_count++]=b;}
"""+fun+r"""
int main(void){
 tg18_t t={0};t.ur_fast=1;t.cpu.cycles=1000;visible=40;
 t.ur_tx_busy_until=999999;t.ur_tx_evt=999999;t.ur_next_rx=999999;
 ur_feed(&t);
 assert(!n_in&&!irq&&t.ur_tx_busy_until==0&&t.ur_tx_evt==~0ull&&t.ur_next_rx==0);
 uart_ctl=0x2000|0x8000;ur_feed(&t);assert(n_in==16&&irq&&ur_rx_count(&t)==16);
 assert(t.ur_rx[0]==0&&t.ur_rx[15]==15);
 ur_feed(&t);assert(n_in==16);
 for(unsigned i=0;i<40;i++){
   assert(ur_rx_count(&t)>0&&t.ur_rx[t.ur_rx_r&63]==i);
   t.ur_rx_r++;ur_feed(&t);
 }
 assert(n_in==40&&!irq&&ur_rx_count(&t)==0&&(ur_status(&t)&0x10));
 uart_ctl=0;visible=56;ur_feed(&t);assert(n_in==40);
 uart_ctl=0x2000;ur_feed(&t);assert(n_in==56&&ur_rx_count(&t)==16);
 uart_ctl=0x4000;space=17;ur_feed(&t);assert(irq&&(ur_status(&t)&0x4000));
 ur_tx(&t,0x42);ur_tx(&t,0x43);
 assert(tx_count==2&&tx_data[0]==0x42&&tx_data[1]==0x43&&space==15);
 assert(!irq&&(ur_status(&t)&0x20)&&!(ur_status(&t)&0x80));
 space=32768;ur_feed(&t);assert(irq&&(ur_status(&t)&0xc0)==0xc0);
 assert(t.ur_tx_busy_until==0&&t.ur_tx_evt==~0ull);
 /* Non-peer returns to the original clocked transmitter. */
 t.ur_fast=0;ur_tx(&t,0x44);assert(t.ur_tx_busy_until==1100&&tx_count==3);
 return 0;
}""")
    def test_virtual_slice_budgets_are_frozen(self):
        s=(MAIN/'t18_ble.c').read_text()
        fun=s[s.index('static tn_turn s_turn;'):s.index('static bool s_ir_rx_prev')]
        self.compile(r"""
#include <stdint.h>
#include <stdbool.h>
#include <assert.h>
#include <stdio.h>
#define ESP_LOGI(tag,...) do{(void)(tag);if(0)printf(__VA_ARGS__);}while(0)
static const char *TAG="test";
enum {BLE_MODE_NONE,BLE_MODE_PHONE,BLE_MODE_PEER};
static int s_mode=BLE_MODE_PEER;static bool ready=true;
#include "t18_peer_turn.h"
#define T18G_HZ 96000000u
static uint64_t cycles;
static uint64_t t18g_cycles(void){return cycles;}
static unsigned queued=12,space=32768,nout;
static int64_t now=1,s_ir_wanted_at;
static int64_t esp_timer_get_time(void){return now;}
static bool t18nest_ready(void){return ready;}
static unsigned t18nest_rx_count(void){return queued;}
static unsigned t18nest_tx_space(void){return space;}
static unsigned t18nest_rx_many(uint8_t*d,unsigned n){
 if(!ready)return 0;
 if(n>queued)n=queued;
 for(unsigned i=0;i<n;i++)d[i]=(uint8_t)nout++;
 queued-=n;return n;
}
"""+fun+r"""
int main(void){
 uint8_t data[16];
 t18ble_peer_slice();assert(tg18_link_ir_fast()&&s_ir_rx_budget==12);
 queued+=20; /* host arrived during ARM slice: not visible yet */
 assert(tg18_link_ir_in_many(data,16)==12&&s_ir_rx_budget==0&&queued==20);
 assert(tg18_link_ir_in_many(data,16)==0);
 t18ble_peer_slice();assert(s_ir_rx_budget==20);
 assert(tg18_link_ir_in_many(data,16)==16&&data[0]==12&&data[15]==27&&queued==4);
 queued=0;tn_turn_tx(&s_turn,192);tn_turn_tx(&s_turn,5);tn_turn_tx(&s_turn,0x34);
 tn_turn_tx(&s_turn,33);tn_turn_tx(&s_turn,193);
 t18ble_peer_slice();assert(!s_turn.paused);
 cycles+=T18G_HZ/4;t18ble_peer_slice();assert(s_turn.paused&&s_turn_holds==1);
 now+=350000;queued=5;t18ble_peer_slice();assert(!s_turn.paused&&!s_turn.expired);
 ready=false;assert(tg18_link_ir_in_many(data,16)==0&&s_ir_rx_budget==0);
 t18ble_peer_slice();assert(!tg18_link_ir_fast()&&!tg18_link_ir_tx_room());
 return 0;
}""")
    def test_reply_window(self):
        self.compile((ROOT/'tests/test_nest_turn.c').read_text())
    def test_actual_arm_soc_echo(self):
        core=ROOT/'components/t18_core'
        with tempfile.TemporaryDirectory() as td:
            exe=Path(td)/'core'
            subprocess.run(['gcc','-std=gnu11','-O2','-include','stdio.h','-DT18_LINK',
                            '-DT18_IDLE_MEMO','-DT18_FAST_LOOP','-DT18_CPU_SLOW=4',
                            '-DT18_THUMB_FAST','-DT18_ARM_FAST','-DT18_RADIO',
                            '-I',str(core),str(ROOT/'tests/test_nest_ir_core.c'),
                            str(core/'t18soc.c'),str(core/'t18cpu.c'),'-o',str(exe)],check=True)
            subprocess.run([str(exe)],check=True)
    def test_no_new_user_menu_and_scope(self):
        # The actual code recognizes native dispatch, not a launcher menu command.
        s=(MAIN/'t18_ble.c').read_text()
        self.assertIn('int menu=t18g_ir_menu()',s)
        self.assertIn('if(peer)nest_bt_budget_begin();',s)
        self.assertIn('bool peer_budget_ok=peer?nest_bt_budget_end():true;',s)
        self.assertIn('if(!peer_budget_ok)',s)
        self.assertIn('--wrap=esp_bt_controller_init',(MAIN/'CMakeLists.txt').read_text())
        self.assertIn('CONFIG_BT_CTRL_BLE_MAX_ACT=2',(ROOT/'sdkconfig.defaults').read_text())
        self.assertIn('s_mode=disc?BLE_MODE_PHONE:BLE_MODE_PEER',s)
        self.assertIn('if(disc || !transport_ok || (!want_peer && t18nest_drained()))',s)
        self.assertIn('if(s_mode==BLE_MODE_PEER)t18nest_sync(s_own_addr)',s)
        self.assertIn('(!s_ir_rx_prev || rearm)',s)
        self.assertIn('s_ir_hold_used=true;s_ir_hold_until=now+IR_HOLD_US',s)
        self.assertIn('if (t18ble_peer_waiting())', (MAIN/'main.c').read_text())
        self.assertIn('tg18_link_ir_arm();',(ROOT/'components/t18_core/t18soc.c').read_text())
        main=(MAIN/'main.c').read_text()
        quick=main[main.index('static void quick_menu(void)\n{'):main.index('/* SCREEN sub-menu:',main.index('static void quick_menu(void)\n{'))]
        self.assertNotIn('NestIR',quick)
        self.assertNotIn('NEST LINK',quick)
        a=json.loads((ROOT/'SOURCE_AUDIT.json').read_text())
        for k,v in a['r12_peer_turn']['changed_and_new_sha256'].items():
            self.assertEqual(hashlib.sha256((ROOT/k).read_bytes()).hexdigest(),v,k)
if __name__=='__main__':unittest.main(verbosity=2)
