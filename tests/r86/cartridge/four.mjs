// SPDX-License-Identifier: GPL-3.0-or-later
// node four.mjs empty.img ROM WAIT ROM2 WAIT2
// Supply disposable copies, entirely offline. The original inputs are read-only.
import {spawn} from "node:child_process";
import {mkdtempSync,readFileSync,writeFileSync,rmSync} from "node:fs";
import {tmpdir} from "node:os";
import {join} from "node:path";
import {createInterface} from "node:readline";
import assert from "node:assert/strict";
import {Tamagotchi4U} from "../../../online/cloudflare/worker.mjs";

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
  assert(save.subarray(0,4).toString()==="R88I" && save.readUInt32LE(4)===0x553496);assert(save.length<=0x200000);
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
const sockets=[],db=new Map();
let offset=0;
const ctx={acceptWebSocket:s=>sockets.push(s),getWebSockets:()=>sockets,
           waitUntil:()=>{},storage:{get:k=>db.get(k),put:(k,v)=>db.set(k,v),
               delete:k=>db.delete(k),setAlarm:()=>{}}};
const room=new Tamagotchi4U(ctx);
const message=(i,s)=>room.webSocketMessage(sockets[offset+i],s);
try{
  for(let i=0;i<2;i++)machines.push(start(i));
  const ready=await Promise.all(machines.map(m=>m.read()));
  let pair=ready.map(r=>r.at(-1)).join("");
  console.log('ready',pair)
  for(let i=0;i<2;i++){
    assert.match(ready[i],/^READY [rgdsxaplm]$/);
    const cmd="HJ"[i]+"n000001";
    assert.equal((await room.fetch(new Request("https://room/4u",{
      headers:{"X-Seat":cmd,"X-Follow":"1"}}))).status,101);
  }
  assert.deepEqual(sockets[0].inbox.splice(0),["C000001","P"]);
  assert.deepEqual(sockets[1].inbox.splice(0),["P"]);
  await message(1,"P"+pair[1]);await message(0,"P"+pair[0]);
  assert.deepEqual(sockets[0].inbox.splice(0),["R"+pair]);
  assert.deepEqual(sockets[1].inbox.splice(0),["R"+pair]);
  message(0,"B");message(1,"B");
  for(;;){
    const active=sockets.slice(offset);
    let tx=active[0].inbox[0]==="S"?0:1;
    const act=2+"gdsxap".indexOf(pair[tx]);
    machines.forEach((m,i)=>{assert.equal(active[i].inbox.shift(),tx===i?'S':'W');m.send(String(act));});
    const total=act===2?2:6;
    let bytes=0,parts=0;
    for(let j=0;j<total;j++){
      const [s,r]=[machines[tx],machines[1-tx]];
      const [a,b]=await Promise.all([s.read(),r.read()]);
      assert.match(a,/^WRITE [0-9]+$/);assert.equal(b,"READ");
      const n=Number(a.slice(6));
      let hx='';
      while(hx.length<n*2)hx+=await s.read();
      assert.equal(hx.length,n*2);
      const data=Buffer.from(hx,'hex');
      for(let i=0;i<n;i+=2048){
        message(tx,Uint8Array.from(data.subarray(i,i+2048)).buffer);
        parts++;
      }
      const recv=Buffer.concat(active[1-tx].inbox.splice(0).map(v=>{assert(v instanceof ArrayBuffer);return Buffer.from(v)}));
      assert.equal(recv.compare(data),0);bytes+=n;
      r.send(n.toString(16).padStart(4,"0"));
      for(let i=0;i<n;i+=48){
        assert.equal(await r.read(),'NEXT');
        r.send(recv.subarray(i,i+48).toString('hex'));
      }
      tx=1-tx;console.log("received",j,n);
    }
    const done=await Promise.all(machines.map(m=>m.read()));
    assert.deepEqual(done,['DONE '+total,'DONE '+total]);
    await message(1,'A');await message(0,'A');
    console.log('PASS records',pair,bytes,'bytes',parts,'frames',total,'records');
    if(act===3){
      const keys=active.map(s=>{
        const k=s.inbox.shift();
        assert.match(k,/^K[0-9a-f]{32}$/);
        return k.slice(1);
      });
      assert.notEqual(keys[0],keys[1]);
      offset=2;
      machines.forEach((m,i)=>m.send("2"+keys[i]));
      const returns=await Promise.all(machines.map(m=>m.read()));
      pair=pair==="dr"?"sl":"ls";
      for(let i=0;i<2;i++){
        assert.equal(returns[i],"RETURN "+pair[i]+"000001"+keys[i]);
        const headers={"X-Seat":"Z"+pair[i]+"000001","X-Return":keys[i],"X-Follow":"1"};
        assert.equal((await room.fetch(new Request("https://room/4u",{headers}))).status,101);
      }
      assert.equal(db.size,0);
      continue;
    }
    for(let i=0;i<2;i++){
      assert.equal(active[i].inbox.shift(),'K');machines[i].send("1");
    }
    assert.deepEqual(await Promise.all(machines.map(m=>m.read())),['OK','OK']);
    console.log('PASS',pair,offset?'both contacts, same room':'single contact');
    break;
  }
}finally{
  clearTimeout(watchdog);
  for(const m of machines)m.child.kill("SIGKILL");
  rmSync(dir,{recursive:true,force:true});
}
