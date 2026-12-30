// Synthetic, checksum-correct records only. No key, save, or cartridge.
import assert from "node:assert/strict";
const target = "wss://iimyaheqigbmwlrvdela.supabase.co/functions/v1/tn83-wire";
const pause = ms => new Promise(r=>setTimeout(r,ms));
function expect(ok,msg) { if(!ok)throw new Error(msg); }
function frame(mode,i){
  let b=Buffer.alloc(16);
  b.write(mode==="P"?"DGpD":"DGCL");
  b[4]=(mode==="P"?16:0)+i; b[6]=i;
  let sum=0;
  for(let j=0;j<14;j+=2)sum+=b.readUInt16LE(j);
  b.writeUInt16LE(sum&65535,14);return "F"+b.toString("hex");
}
async function station(first){
  let incoming=[],dead=false;
  const ws=new WebSocket(target);
  ws.onmessage=e=>incoming.push(e.data);
  ws.onclose=()=>{dead=true;};
  await new Promise((resolve,reject)=>{
    const timer=setTimeout(()=>reject(Error("TLS timeout")),15000);
    ws.onopen=()=>{clearTimeout(timer);resolve();};
    ws.onerror=e=>{clearTimeout(timer);reject(new Error(e.message||"WS unavailable"));};
  });
  ws.send(first);
  return {
    send:msg=>ws.send(msg),close:()=>ws.close(),
    async take(tag){
      const limit=Date.now()+11000;
      while(!incoming.length && !dead && Date.now()<limit)await pause(10);
      const s=incoming.shift();
      expect(!!s && (!tag||s[0]===tag),"wanted "+tag+" got "+(s?.[0]||"no data"));
      return s;
    }
  };
}
for(const svc of ["D","P"]){
  const host=await station("H"+svc);
  const code=(await host.take("C")).slice(1);
  expect(/^\d{6}$/.test(code),"bad code");
  if(svc==="D"){
    let wrong=await station("JP"+code);
    await wrong.take("N");wrong.close();
    const delay=Number(process.env.R83_JOIN_MS||0);
    if(delay){
      assert(delay>0 && delay<85000);
      console.log("Testing a waiting host for",delay,"ms");
      await pause(delay);
    }
  }
  const join=await station("J"+svc+code);
  await Promise.all([host.take("R"),join.take("R")]);
  const t=Date.now();
  host.send("B");if(svc==="P")join.send("B");
  let [a,b]=await Promise.all([host.take(),join.take()]);
  expect([a,b].sort().join("")==="SW","missing grant");
  let [tx,rx]=a==="S"?[host,join]:[join,host];
  for(let n=0;n<4;n++){
    if(n===2)await pause(1700);
    const f=frame(svc,n);
    tx.send(f);
    assert.equal(await rx.take("F"),f);
    if(n===0)rx.send("B"); // crossed start after the first record
    [tx,rx]=[rx,tx];
  }
  tx.send("A");
  await Promise.all([host.take("K"),join.take("K")]);
  console.log(svc,"4 frames + both ACKs OK, 1700ms pause,",Date.now()-t,"ms");
  host.close();join.close();
}
const h=await station("HD"), j=await station("JD"+(await h.take("C")).slice(1));
await h.take("R");await j.take("R");
j.send("X");await h.take("X");h.close();j.close();
console.log("incompatible mode and cancellation OK");
