// No secrets or game data in logs. Both HTTP/1.1 clients share the WSS rooms.
import assert from "node:assert/strict";
import {setTimeout as delay} from "node:timers/promises";
const url="https://iimyaheqigbmwlrvdela.supabase.co/functions/v1/tn84-room";
const valid=(value,regex)=>assert(regex.test(value),"invalid room response");
async function post(body,code=200) {
  const r=await fetch(url,{method:"POST",redirect:"error",headers:{"Content-Type":"text/plain"},body,
                          signal:AbortSignal.timeout(16000)});
  assert.equal(r.status,code);
  return r.text();
}
function frame(mode,i){
  let b=Buffer.alloc(16);
  b.write(mode==="P"?"DGpD":"DGCL");
  b[4]=(mode==="P"?16:0)+i; b[6]=i;
  let sum=0;
  for(let j=0;j<14;j+=2)sum+=b.readUInt16LE(j);
  b.writeUInt16LE(sum&65535,14);return "F"+b.toString("hex");
}
assert.equal(await post("H3",400),"E");
assert.equal(await post("0".repeat(32)+"?"),"X");
for(const mode of ["D","P"]){
  const result=await post("H"+mode);
  valid(result,/^C\d{6}[0-9a-f]{32}$/);
  const code=result.slice(1,7);
  const h=cmd=>post(result.slice(7)+cmd);
  assert.equal(await h("?"),".");
  if(mode==="D"){
    assert.equal(await post("JP"+code),"N");
    if(process.env.R84_JOIN_MS)await delay(Number(process.env.R84_JOIN_MS));
  }
  const jn=await post("J"+mode+code);
  valid(jn,/^R[0-9a-f]{32}$/);
  assert(jn.slice(1)!==result.slice(7));
  const j=cmd=>post(jn.slice(1)+cmd);
  if(mode==="D")assert.equal(await post("JD"+code),"N");
  assert.equal(await h("?"),"R");
  let [tx,rx]=mode==="D"?[h,j]:[j,h];
  assert.equal(await tx("B"),"S");
  assert.equal(await rx("B"),"W");
  assert.equal(await rx(frame(mode,0)),"E");
  assert.equal(await tx(frame(mode,2)),"E");
  assert.equal(await tx(frame(mode,0).slice(0,-4)+"0000"),"E");
  let seen="";
  for(let i=0;i<4;i++){
    const p=frame(mode,i);
    seen+=p.slice(1);
    assert.equal(await tx(p),(i%2?"W":"S")+seen);
    if(i===1)assert.equal(await tx(p),"W"+seen);
    assert.equal(await rx("?"),(i%2?"S":"W")+seen);
    [tx,rx]=[rx,tx];
  }
  assert.equal(await tx("A"),"K");
  assert.equal(await rx("?"),"K");
  console.log(mode,"room, PIN, grant, frame validation, duplicate, ACK passed");
}
const c=await post("HD");
valid(c,/^C\d{6}[0-9a-f]{32}$/);
const other=await post("JD"+c.slice(1,7));
valid(other,/^R[0-9a-f]{32}$/);
assert.equal(await post(c.slice(7)+"X"),"X");
assert.equal(await post(other.slice(1)+"?"),"X");
console.log("cancellation passed");
