// SPDX-License-Identifier: GPL-3.0-or-later
// node run.mjs empty.img BIOS ROM WAIT [BIOS2 ROM2 WAIT2]
// Use --boot in place of WAIT for a single unplayed Color20TH cartridge.
// Supply disposable copies, entirely offline. The original inputs are read-only.
import {spawn} from "node:child_process";
import {mkdtempSync,readFileSync,writeFileSync,rmSync} from "node:fs";
import {tmpdir} from "node:os";
import {join} from "node:path";
import {createInterface} from "node:readline";
import assert from "node:assert/strict";
import {createHash} from "node:crypto";
import {BattleRoom} from "../../../online/cloudflare/worker.mjs";

const [blank,...args]=process.argv.slice(2);
const cold=args.length===3 && args[2]==="--boot";
assert(args.length===3 || args.length===6);
const dir=mkdtempSync(join(tmpdir(),"tn-private-"));
const machines=[];
const watchdog=setTimeout(()=>{for(const m of machines)m.child.kill("SIGKILL");},300000);
function start(i){
  const [mask,rom,save]=args.slice(args.length===6?i*3:0).map((p,k)=>cold && k===2?null:readFileSync(p));
  const buf=readFileSync(blank);
  assert.equal(buf.length,0x1000000);
  assert.equal(mask.length,65536);assert.equal(rom.length,0x800000);
  if(cold)buf.fill(255,0xc20000);
  else {assert.equal(save.length,save.readUInt32LE(12));assert(save.length<=0x30000);}
  mask.copy(buf,0x400000);save?.copy(buf,save.length>65536?0xc20000:0x410000);rom.copy(buf,0x420000);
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
const room=new BattleRoom(ctx);
const message=(i,s)=>room.webSocketMessage(sockets[i],s);
try{
  if(cold){
    machines.push(start(0));
    const result=await machines[0].read();
    assert.match(result,/^BOOT (NORMAL EGG|JP1 BANK)$/);
    console.log("PASS S3",result);
  }else{
  for(let i=0;i<2;i++)machines.push(start(i));
  const readBoth=()=>Promise.all(machines.map(m=>m.read()));
  const ready=await readBoth();
  console.log("S3",ready);
  assert.equal(ready[0],ready[1]);assert.match(ready[0],/^READY [DPWJ5-8]$/);
  const mode=ready[0].at(-1), first=Number(process.env.TN_FIRST??(mode==="D"?0:1));
  for(const role of ["H","J"]){
    const res=room.fetch(new Request("https://room/battle",{headers:{"X-Seat":role+mode+"000001"}}));
    assert.equal(res.status,101);
  }
  assert.deepEqual(sockets[0].inbox.splice(0),["C000001","R"]);
  assert.deepEqual(sockets[1].inbox.splice(0),["R"]);
  message(first,"B");
  if(mode==="J"){
    for(const s of sockets)assert.equal(s.inbox.length,0);
    message(1-first,"B");
  }
  for(let i=0;i<2;i++)machines[i].send(sockets[i].inbox.shift());
  assert.equal(await machines[1-first].read(),"WAIT");
  const digest=createHash("sha256");
  let count="568".includes(mode)?20:4;
  const ids=[];
  for(let turn=0;turn<count;turn++){
    const sender=first^(turn&1),other=1-sender;
    const tx=await machines[sender].read();
    assert.match(tx,/^TX F[a-f0-9]{32}$/);
    const frame=tx.slice(3);
    if(mode==="J" && turn<2){
      ids.push(Buffer.from(frame.slice(1),"hex").readUInt16LE(6));
      if(turn===1 && !ids.every(v=>[3,4,5].includes(v)) && !ids.every(v=>[6,7,8,9,11].includes(v)))count=2;
    }
    message(sender,frame);
    const rx=sockets[other].inbox.shift();
    assert.equal(rx,frame);
    digest.update(frame);
    machines[other].send(rx);
  }
  console.log(count,"validated records, SHA256",digest.digest("hex"));
  assert.equal(await machines[first].read(),"TX A");
  message(first,"A");
  for(let i=0;i<2;i++){
    assert.deepEqual(sockets[i].inbox,["K"]);
    machines[i].send(sockets[i].inbox.shift());
  }
  assert.deepEqual(await readBoth(),["CONFIRMED","CONFIRMED"]);
  const results=await readBoth();
  console.log("Mode, battles, wins, screen changes, guest ms",results);
  let wins=0;
  for (const result of results){
    if(mode==="8"){
      assert.match(result,/^COPY [23] [0-9]+ [0-9]+ [0-9]+$/);
      continue;
    }
    if(mode==="J"){
      const evolution=result.match(/^EVOLVED (\d+) (\d+) (\d+) (\d+)$/);
      assert(evolution && evolution[1]!==evolution[2] && Number(evolution[3])>10);
      continue;
    }
    const match=result.match(/^RESULT ([DPWJ5-7]) 1 ([01]) (\d+) (\d+)$/);
    assert(match && match[1]===mode && Number(match[3])>10);
    wins+=Number(match[2]);
  }
  if(mode==="8"){
    assert.deepEqual(results.map(x=>x[5]).sort(),["2","3"]);
    assert.equal(results[0].split(" ")[2],results[1].split(" ")[2]);
  }
  else if(mode!=="J")assert.equal(wins,1);
  console.log("PASS",mode,"two S3s back home,",mode==="8"?"one sender and one receiver":mode==="J"?"both evolved":"exactly one winner");
  }
}finally{
  clearTimeout(watchdog);
  for(const m of machines)m.child.kill("SIGKILL");
  rmSync(dir,{recursive:true,force:true});
}
