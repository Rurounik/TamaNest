// SPDX-License-Identifier: GPL-3.0-or-later
// node pair.mjs empty.img ROM WAIT ROM2 WAIT2
// Supply disposable copies, entirely offline. The original inputs are read-only.
import {spawn} from "node:child_process";
import {mkdtempSync,readFileSync,writeFileSync,rmSync} from "node:fs";
import {tmpdir} from "node:os";
import {join} from "node:path";
import {createInterface} from "node:readline";
import assert from "node:assert/strict";
import {TamagotchiMeets,TamagotchiMix} from "../../../online/cloudflare/worker.mjs";

const [blank,...args]=process.argv.slice(2);
assert(args.length===4);
const dir=mkdtempSync(join(tmpdir(),"tn-private-"));
const machines=[];
const watchdog=setTimeout(()=>{for(const m of machines)m.child.kill("SIGKILL");},300000);
function start(i){
  const [rom,save]=args.slice(2*i,2*i+2).map(p=>readFileSync(p));
  const buf=readFileSync(blank);
  assert.equal(buf.length,0x1000000);
  assert.equal(rom.length,0x800000);
  assert(["T18S","MX01"].includes(save.subarray(0,4).toString()));assert(save.length<=0x200000);
  rom.copy(buf,0x400000); save.copy(buf,0xc00000);
  const file=join(dir,i+".img");
  writeFileSync(file,buf,{mode:0o600});
  const child=spawn("qemu-system-xtensa",["-machine","esp32s3","-nographic","-no-reboot",
     "-monitor","none","-serial","stdio","-m","8M","-nic","none",
     "-global","driver=ssi_psram,property=is_octal,value=true",
     "-drive","if=mtd,file="+file+",format=raw"],{stdio:["pipe","pipe","inherit"]});
  const stream=createInterface({input:child.stdout})[Symbol.asyncIterator]();
  async function read(){
    for(;;){
      const {done,value}=await stream.next();
      assert(!done,"guest exited");
      if(value.startsWith("TN PERF ")){console.log(i,value);continue;}
      if(value.startsWith("TN "))return value.slice(3);
      if(/panic|Guru Meditation|failed|abort\(|^ABI |Backtrace|^E \(/i.test(value)){
        console.error(i,value);
        if(/panic|Guru Meditation|failed|abort\(/i.test(value))throw Error("guest fault");
      }
    }
  }
  return {child,read,send:s=>child.stdin.write(s+"\n")};
}
// Stand-ins for the Cloudflare runtime only. Use the actual room implementation.
class Endpoint{
  readyState=1;inbox=[];
  serializeAttachment(s){this.s=structuredClone(s);}
  deserializeAttachment(){return structuredClone(this.s);}
  send(s){this.inbox.push(s);}
  close(){this.readyState=3;}
}
globalThis.WebSocketPair=class{constructor(){this[0]={};this[1]=new Endpoint();}};
globalThis.Response=class{constructor(body,init){Object.assign(this,init);}};
const sockets=[];
const ctx={acceptWebSocket:s=>sockets.push(s),getWebSockets:()=>sockets,
           waitUntil:()=>{},storage:{setAlarm:()=>{}}};
let room;
const message=(i,s)=>room.webSocketMessage(sockets[i],s);
try{
  for(let i=0;i<2;i++)machines.push(start(i));
  const ready=await Promise.all(machines.map(m=>m.read()));
  console.log("QEMU ready",ready);
  const mix=ready.some(line=>/[pgrmfsLD]$/.test(line));
  room=mix?new TamagotchiMix(ctx):new TamagotchiMeets(ctx);
  for(let i=0;i<2;i++){
    assert.match(ready[i],/^READY [PGRMIVTpgrmfsLD]$/);
    const headers={"X-Seat":"HJ"[i]+(mix?"K":"Z")+"000001"};
    assert.equal(room.fetch(new Request(mix?"https://room/mix":"https://room/meets",{headers})).status,101);
  }
  assert.deepEqual(sockets[0].inbox.splice(0),["C000001","R"]);
  assert.deepEqual(sockets[1].inbox.splice(0),["R"]);
  for(const i of [1,0])message(i,"B"+ready[i].at(-1));
  let packets=0,bytes=0,turns=0;
  const pending=[null,null];
  async function drive(i){
    const m=machines[i],self=sockets[i],peer=sockets[1-i];
    const seat=self.inbox.shift();
    assert(["S","W"].includes(seat));
    const profile=process.env.TN_INTERPRETER ? 2 : process.env.TN_FRAGMENTED ? 4 : 0;
    const checkHome=process.env.TN_VISIT ? 8 : 0;
    m.send((profile+checkHome+(seat==="S"?1:0)).toString(16));
    for(;;){
      const cmd=await m.read();
      if(cmd.startsWith("DONE ")){
        message(i,"A");
        return Number(cmd.slice(5));
      }
      if(cmd==="READ"){
        if(!self.inbox.length)await new Promise(r=>{pending[i]=r});
        const data=self.inbox.shift();
        assert(data instanceof ArrayBuffer);
        const b=Buffer.from(data);
        m.send(b.length.toString(16).padStart(4,"0"));
        // Pace the emulated UART with NEXT, at most 97 bytes per write.
        for(let off=0;off<b.length;off+=48){
          assert.equal(await m.read(),"NEXT");
          m.send(b.subarray(off,off+48).toString("hex"));
        }
      }else{
        assert.match(cmd,/^WRITE [0-9]+$/);
        const n=Number(cmd.slice(6));assert(n>=7 && n<=4096);
        let hex="";
        while(hex.length<n*2)hex+=await m.read();
        assert.equal(hex.length,2*n);
        const data=Uint8Array.from(Buffer.from(hex,"hex")).buffer;
        message(i,data);
        assert(peer.inbox.at(-1)===data,"unexpected room state");
        if(pending[1-i]){pending[1-i]();pending[1-i]=null;}
        packets++;bytes+=n;
        if(process.env.TRACE_PACKETS)console.log("progress",packets,bytes);
        if(new Uint8Array(data)[0]!==1)turns++;
      }
    }
  }
  const counts=await Promise.all([drive(0),drive(1)]);
  for(const i of [0,1]){
    assert.deepEqual(sockets[i].inbox,["K"]);
    machines[i].send(process.env.TEST_ROLLBACK?"0":"1");
  }
  assert.deepEqual(await Promise.all(machines.map(m=>m.read())),["OK","OK"]);
  console.log("PASS",ready,counts,"frames",packets,"WSS",turns,"turns",bytes,"bytes",process.env.TEST_ROLLBACK?"rollback":"commit");
}finally{
  clearTimeout(watchdog);
  for(const m of machines)m.child.kill("SIGKILL");
  rmSync(dir,{recursive:true,force:true});
}
