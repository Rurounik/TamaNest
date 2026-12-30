// SPDX-License-Identifier: GPL-3.0-or-later
// node run.mjs empty.img ROM WAIT ROM2 WAIT2
// Supply disposable copies, entirely offline. The original inputs are read-only.
import {spawn} from "node:child_process";
import {mkdtempSync,readFileSync,writeFileSync,rmSync} from "node:fs";
import {tmpdir} from "node:os";
import {join} from "node:path";
import {createInterface} from "node:readline";
import assert from "node:assert/strict";
import {createHash} from "node:crypto";
import {TamagotchiId,TamagotchiPs} from "../../../online/cloudflare/worker.mjs";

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
  assert.equal(save.subarray(0,4).toString(),"R88I");assert(save.length<=0x200000);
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
const message=(i,s)=>room.webSocketMessage(sockets[i],
    s[0]==="Z"?Uint8Array.from(Buffer.from(s.slice(1),"hex")).buffer:s);
const lineOf=s=>s instanceof ArrayBuffer?"Z"+Buffer.from(s).toString("hex"):s;
try{
  for(let i=0;i<2;i++)machines.push(start(i));
  const ready=await Promise.all(machines.map(m=>m.read()));
  for(let i=0;i<2;i++){
    assert.match(ready[i],/^READY [IVLFGRMSNAOQUB]$/);
    if(!i)room=/[SNAOQ]$/.test(ready[i])?new TamagotchiPs(ctx):new TamagotchiId(ctx);
    const cmd="HJ"[i]+ready[i].at(-1)+"000001";
    const res=room.fetch(new Request("https://room/id",{headers:{"X-Seat":cmd}}));
    assert.equal(res.status,101);
  }
  const mixed=ready.some(m=>/[UB]$/.test(m));
  const paired=mixed?"P":"R";
  assert.deepEqual(sockets[0].inbox.splice(0),["C000001",paired]);
  assert.deepEqual(sockets[1].inbox.splice(0),[paired]);
  const digest=createHash("sha256");
  let count=0,acks=0;
  message(0,"B");
  if(mixed || room instanceof TamagotchiPs)message(1,"B");
  // Each VM stops its guest clock when it needs input from the peer.
  for(let round=0;round<800 && acks!==2;round++){
    for(let i=0;i<2;i++){
      const input=lineOf(sockets[i].inbox[0]);
      if(!input || input==="K")continue;
      assert.match(input,/^([sw]|U[0-9a-f]{5,2431}|Z[0-9a-f]{16,7168})$/);
      sockets[i].inbox.shift();machines[i].send(input);
      for(;;){
        const line=await machines[i].read();
        if(line==="WAIT")break;
        assert.match(line,/^TX (A|U[0-9a-f]{5,2431}|Z[0-9a-f]{16,7168})$/);
        const frame=line.slice(3);
        if(frame==="A")acks++;
        else {digest.update(frame);count++;}
        message(i,frame);
      }
    }
  }
  assert.equal(acks,2);
  for(let i=0;i<2;i++){
    assert.deepEqual(sockets[i].inbox,["K"]);
    machines[i].send("K");
  }
  const done=await Promise.all(machines.map(m=>m.read()));
  for(const x of done)assert.match(x,/^DONE [1-9][0-9]* [1-9][0-9]*$/);
  console.log("PASS",ready.map(s=>s.at(-1)).join(""),count,"messages",digest.digest("hex"),"updates",done);
}finally{
  clearTimeout(watchdog);
  for(const m of machines)m.child.kill("SIGKILL");
  rmSync(dir,{recursive:true,force:true});
}
