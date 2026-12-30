// Optional live integration using the C++ test adapter on two local cores.
// Run from a private test directory with ./guest and six paths (one ROM,
// mask and parked snapshot per station). No files leave the computer.
import {spawn} from "node:child_process";
import {createInterface} from "node:readline";
import assert from "node:assert/strict";
import {setTimeout as sleep} from "node:timers/promises";
const url="wss://iimyaheqigbmwlrvdela.supabase.co/functions/v1/tn83-wire";
const paths=process.argv.slice(2);
assert.equal(paths.length,6);
const children=[];
async function open(side,code){
  const p=spawn("./guest",paths.slice(3*side,3*side+3),{stdio:["pipe","pipe","inherit"]});
  children.push(p);
  const lines=createInterface({input:p.stdout})[Symbol.asyncIterator]();
  const mode=(await lines.next()).value;
  assert(["D","P"].includes(mode));
  const ws=new WebSocket(url),inbox=[];
  ws.onmessage=e=>inbox.push(e.data);
  await new Promise((ok,no)=>{ws.onopen=ok;ws.onerror=()=>no(Error("WSS connection failed"));});
  ws.send(side?"J"+mode+code:"H"+mode);
  return {ws,mode,async read(){
    const start=Date.now();
    while(!inbox.length){
      if(ws.readyState!==1 || Date.now()-start>13000)throw Error("relay timeout or disconnect");
      await sleep(5);
    }
    return inbox.shift();
  },async apply(s){
    p.stdin.write(s+"\n");
    const l=await lines.next();
    assert(!l.done);
    return l.value;
  }};
}
let timer=setTimeout(()=>{for(const p of children)p.kill();process.exit(1)},60000);
try {
  const h=await open(0,"");
  const room=await h.read();
  assert.match(room,/^C\d{6}$/);
  const j=await open(1,room.slice(1));
  assert.equal(h.mode,j.mode);
  assert.equal(await h.read(),"R");assert.equal(await j.read(),"R");
  const at=Date.now();
  h.ws.send("B");
  assert.equal(await h.read(),"S");assert.equal(await j.read(),"W");
  assert.equal(await j.apply("W"),"");
  let [tx,rx]=[h,j],out=await h.apply("S");
  for(let i=0;i<4;i++){
    assert.match(out,/^F[0-9a-f]{32}$/);
    if(i===2 && process.env.HOLD_MS)await sleep(Number(process.env.HOLD_MS));
    tx.ws.send(out);
    let wire=await rx.read();assert(wire===out,"relay data mismatch");
    out=await rx.apply(wire);
    [tx,rx]=[rx,tx];
  }
  assert.equal(out,"A");tx.ws.send(out);
  for(const endpoint of [tx,rx]){
    assert.equal(await endpoint.read(),"K");
    assert.equal(await endpoint.apply("K"),"done");
    endpoint.ws.close();
  }
  console.log(h.mode,"WSS: both cores consumed all four messages and ran another 24 s each",Date.now()-at,"ms");
}finally{
  for(const p of children)if(p.exitCode===null)p.kill();
  clearTimeout(timer);
}
