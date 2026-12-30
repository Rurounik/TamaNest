// SPDX-License-Identifier: GPL-3.0-or-later
import test from "node:test";
import assert from "node:assert/strict";
import worker,{BattleRoom,TamagotchiPlusColor,TamagotchiId,idRecord} from "./worker.mjs";

class Socket {
  readyState=1; inbox=[];
  serializeAttachment(a){ this.saved=structuredClone(a); }
  deserializeAttachment(){return structuredClone(this.saved);}
  send(s){this.inbox.push(s);}
  close(){this.readyState=3;}
}
globalThis.WebSocketPair=class { constructor(){this[0]={};this[1]=new Socket();} };
globalThis.Response=class { constructor(body,opts={}){Object.assign(this,opts);} };
function room(Room=BattleRoom) {
  const all=[];
  const ctx={acceptWebSocket:s=>all.push(s),getWebSockets:()=>all,waitUntil:()=>{},
             storage:{setAlarm(t){ctx.end=t;}}};
  const make=()=>new Room(ctx);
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

function packet(op,us,type=0x8d) {
  const f=Buffer.alloc(20); f[0]=type; f[1]=op; f[19]=type+op;
  return "F"+us.toString(16).padStart(8,"0")+f.toString("hex");
}
for(const a of "CTH") for(const b of "CTH") test("Plus Color "+a+b,()=>{
  const ok=["CC","TC","CT","HH"].includes(a+b);
  for(const starter of [0,1]) for(const tail of [2,4]){
    const {join,all,msg}=room(TamagotchiPlusColor);
    assert.equal(join("HD"),400);
    assert.equal(join("H"+a),101);
    assert.equal(join("J"+b),ok?101:404);
    if(!ok){assert.equal(all.length,1);continue;}
    assert.equal(join("J"+b),404);
    msg(starter,"B"); msg(1-starter,"B");
    let t=0;
    for(const op of [0,"Y",0,1,tail,tail+1]){
      const side=starter^(op==="Y"?1:op%2);
      const s=op==="Y"?op:packet(op,t+=330000,a==="H"?0xad:0x8d);
      msg(side,s);assert.equal(all[1-side].inbox.at(-1),s);
    }
    msg(1,"A");assert.equal(all[0].readyState,1);
    msg(0,"A");for(const w of all)assert.equal(w.inbox.at(-1),"K");
  }
});
test("Plus Color invalid frames, replay, retry cap and early finish",()=>{
 const f=packet(0,500000);
 for(const seq of [[f,packet(1,500001)],[f,f],[f,"Y",f],["A"],["Y"],[f,"A"],[packet(0,11000001)],
    [f.slice(0,-2)+"00"],[packet(0,510000,0xad)],[frame("P",0)],[new Uint8Array(49)],
    Array.from({length:5},(_,i)=>[packet(0,500000+i*900000),"Y"]).flat()]){
    const {join,all,msg}=room(TamagotchiPlusColor);
    join("HC");join("JC");msg(1,"B");seq.forEach((s,i)=>msg(1-i%2,s));
    for(const w of all)assert.equal(w.inbox.at(-1),"E");
 }
});
test("Plus and battle routes cannot cross even with an identical code",async()=>{
 const ask=(p,h)=>worker.fetch(new Request("https://server/"+p,{headers:{Upgrade:"websocket","X-TamaNest":h}}),{
   PLUS_ATTEMPTS:{async limit(){return {success:true};}},
   PLUS_COLOR:{idFromName:s=>s,get(name){assert.equal(name,"pc1-001234");return {
     fetch(url){assert.equal(url,"https://room/plus-color");return new Response(null,{status:101});}
   };}}
 });
 assert.equal((await ask("plus-color","JT001234")).status,101);
 assert.equal((await ask("plus-color","JD001234")).status,400);
 assert.equal((await ask("battle","JC001234")).status,400);
});

function uart(t,turn,body=[4,0x11]){
  let fcs=65535;
  for(const b of body){
    fcs^=b;
    for(let i=0;i<8;i++)fcs=fcs&1?(fcs>>>1)^0x8408:fcs>>>1;
  }
  const raw=[192,...[...body,255^(fcs&255),255^(fcs>>8)]
    .flatMap(b=>[192,193,125].includes(b)?[125,b^32]:[b]),193];
  const frame=raw.map(b=>"1"+b.toString(16).padStart(2,"0")).join("");
  return "U"+t.toString(16).padStart(4,"0")+frame.repeat(turn===0?3:turn===2?2:1);
}
test("iD and iD L route isolated from earlier devices",async()=>{
  let name;
  const env={ID_ATTEMPTS:{limit:async()=>({success:true})},ID_ROOMS:{
    idFromName:k=>k,get:k=>({fetch:()=>{name=k;return new Response(null,{status:101});}})}};
  const ask=(path,cmd)=>worker.fetch(new Request("https://server/"+path,{headers:{Upgrade:"websocket","X-TamaNest":cmd}}),env);
  assert.equal((await ask("id","JI123456")).status,101);
  assert.equal(name,"id1-123456");
  for(const cmd of ["HC","HD","HP","JO000001","JL00000"])assert.equal((await ask("id",cmd)).status,400);
  for(const path of ["battle","plus-color"])assert.equal((await ask(path,"HI")).status,400);
});
test("iD activities, both initiators, escaped bytes, address, final acknowledgements",()=>{
  for(const a of "IVLFGRM")for(const b of "IVLFGRM"){
    const good=["II","IV","VI","VV","LL","FF","GR","RG","MM"].includes(a+b);
    for(const start of [0,1]){
      const {all,join,msg}=room(TamagotchiId);
      assert.equal(join("H"+a),101);
      assert.equal(join("J"+b),good?101:404);
      if(!good)continue;
      assert.equal(join("J"+b),404);
      msg(start,"B");msg(1-start,"B");
      for(let i=0;i<18;i++){
        const frame=uart(50+i*75,i,i===17?[4,115,1,2,3,4,5,6,7,8]:i===16?[5,83]:[5,17,192,193,125]);
        const who=start^(i&1);
        msg(who,frame);
        assert.equal(all[1-who].inbox.at(-1),frame);
        assert(!JSON.stringify(all[who].saved).includes(frame));
      }
      msg(1,"A");msg(0,"A");
      for(const w of all)assert.equal(w.inbox.at(-1),"K");
    }
  }
});
test("iD rejects corruption, non-text, stale turns and invalid lengths",()=>{
  const valid=uart(20,0);
  for(const bad of [null,{},new Uint8Array(20),"","A",valid.slice(0,-2),valid+"0",valid.replace("04","05"),
        "U0000fc1",uart(25,1),"U"+"f".repeat(2500),uart(35000,0)])assert.equal(idRecord(bad,{turn:0}),null);
  for(const who of [0,1]){
    const r=room(TamagotchiId);r.join("HI");r.join("JV");r.msg(0,"B");r.msg(0,valid);r.msg(who,uart(20,1));
    assert.equal(r.all[1].inbox.at(-1),"E");
  }
});
