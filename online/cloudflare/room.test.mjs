// SPDX-License-Identifier: GPL-3.0-or-later
import test from "node:test";
import assert from "node:assert/strict";
import worker,{BattleRoom} from "./worker.mjs";

class Socket {
  readyState=1; inbox=[];
  serializeAttachment(a){ this.saved=structuredClone(a); }
  deserializeAttachment(){return structuredClone(this.saved);}
  send(s){this.inbox.push(s);}
  close(){this.readyState=3;}
}
globalThis.WebSocketPair=class { constructor(){this[0]={};this[1]=new Socket();} };
globalThis.Response=class { constructor(body,opts={}){Object.assign(this,opts);} };
function room() {
  const all=[];
  const ctx={acceptWebSocket:s=>all.push(s),getWebSockets:()=>all,waitUntil:()=>{},
             storage:{setAlarm(t){ctx.end=t;}}};
  const make=()=>new BattleRoom(ctx);
  const join=arg=>make().fetch(new Request("https://room/battle",{headers:{"X-Seat":arg+"000124"}})).status;
  return {all,ctx,make,join,msg:(who,m)=>make().webSocketMessage(all[who],m)};
}
function frame(mode,i) {
  const f=Buffer.alloc(16);f.write(mode==="D"?"DGCL":"DGpD");
  f[4]=i+(mode==="D"?0:16);f[6]=i;
  let sum=0;for(let j=0;j<14;j+=2)sum+=f.readUInt16LE(j);
  f.writeUInt16LE(sum&65535,14);return "F"+f.toString("hex");
}
for(const m of ["D","P"]) for(const starter of [0,1]) test(m+" first seat "+starter,()=>{
  const {all,join,msg}=room();
  assert.equal(join("J"+m),404);
  assert.equal(join("H"+m),101);
  assert.equal(join("H"+m),409);
  assert.equal(join(m==="D"?"JP":"JD"),404);
  assert.equal(join("J"+m),101);
  assert.equal(join("J"+m),404);
  assert.deepEqual(all[0].inbox,["C000124","R"]);assert.deepEqual(all[1].inbox,["R"]);
  msg(starter,"B");msg(1-starter,"B");
  assert.equal(all[starter].inbox.at(-1),"S");
  assert.equal(all[1-starter].inbox.at(-1),"W");
  for(let i=0;i<4;i++){
    let side=starter^(i%2);msg(side,frame(m,i));
    assert.equal(all[1-side].inbox.at(-1),frame(m,i));
  }
  msg(starter,"A");for (let s of all){assert.equal(s.inbox.at(-1),"K");assert.equal(s.readyState,3);}
});
test("invalid turns, replay, malformed messages and premature acknowledgement",()=>{
 for(const [who,m] of [[0,"A"],[1,frame("D",0)],[0,frame("P",0)],[0,frame("D",1)],[0,"F"+"0".repeat(32)],[0,frame("D",0).slice(0,-4)+"0000"],[0,new Uint8Array(8)],[0,"X"]]){
   const {all,join,msg}=room();join("HD");join("JD");msg(0,"B");msg(who,m);
   for(const s of all)assert.equal(s.inbox.at(-1),m==="X"?"X":"E");
 }
 const r=room();r.join("HP");r.join("JP");r.msg(1,"B");r.msg(1,frame("P",0));r.msg(1,frame("P",0));
 assert.equal(r.all[0].inbox.at(-1),"E");
});
test("expiration, disconnect, and delayed close from previous game",async()=>{
 const {all,join,make,ctx}=room();join("HD");
 all[0].saved.until=Date.now()-1;await make().alarm();assert.equal(all[0].inbox.at(-1),"X");
 join("HP");join("JP");make().webSocketClose(all[0]);
 assert.equal(all[1].inbox.at(-1),"R");
 await make().alarm();assert(ctx.end>Date.now());
 all[2].close();make().webSocketClose(all[2]);assert.equal(all[1].inbox.at(-1),"X");
});
test("rate limit and invalid upgrade",async()=>{
 const env={ATTEMPTS:{async limit(){return {success:false};}}};
 const ask=s=>worker.fetch(new Request("https://server/battle",{headers:{Upgrade:"websocket","X-TamaNest":s}}),env);
 assert.equal((await ask("JD000012")).status,429);
 for(const s of ["HD1","JD0","JW123456","JDa00112"])assert.equal((await ask(s)).status,400);
});
test("route only the intended upgrade and never include a PIN in the upstream URL",async()=>{
  let id,seat;
  const env={
    ATTEMPTS:{async limit(){return {success:true};}},
    ROOMS:{idFromName:s=>s,get(name){
      id=name;
      return {fetch(url,{headers}){
        assert.equal(url,"https://room/battle");
        seat=headers["X-Seat"];
        return new Response(null,{status:101});
      }};
    }}
  };
  for(const cmd of ["HD","JP001234"]) {
    const res=await worker.fetch(new Request("https://server/battle",{headers:{Upgrade:"websocket","X-TamaNest":cmd}}),env);
    assert.equal(res.status,101);
    assert.match(id,/^dp1-[0-9]{6}$/);
    assert.equal(cmd.slice(0,2)+id.slice(-6),seat);
    if(cmd[0]==="J")assert.equal(seat,cmd);
  }
});
