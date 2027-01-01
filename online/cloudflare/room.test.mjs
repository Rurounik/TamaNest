// SPDX-License-Identifier: GPL-3.0-or-later
import test from "node:test";
import assert from "node:assert/strict";
import worker,{TamagotchiMix,TamagotchiMeets,Tamagotchi4U,BattleRoom,TamagotchiPlusColor,TamagotchiPs,TamagotchiId,idRecord} from "./worker.mjs";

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
             storage:{setAlarm(t){ctx.end=t;},get(k){return structuredClone(ctx[k]);},
                      put(k,v){ctx[k]=structuredClone(v);},delete(k){delete ctx[k];}}};
  const make=()=>new Room(ctx);
  const join=arg=>{
    const result=make().fetch(new Request("https://room/battle",{headers:{"X-Seat":arg+"000124"}}));
    return result.then?result.then(r=>r.status):result.status;
  };
  return {all,ctx,make,join,msg:(who,m)=>make().webSocketMessage(all[who],m)};
}
function frame(mode,i,edition=i) {
  const f=Buffer.alloc(16);f.write(mode==="D"?"DGCL":mode==="W"?"DGXW":"DGpD");
  f[4]=i+({D:0,P:16,W:32,J:20})[mode];f.writeUInt16LE(edition,6);
  if(/^[5-8]$/.test(mode)){
    f.write("DG20");f[4]=0x30+i;f.writeUInt16LE(mode.charCodeAt(0),6);
    f[10]=mode==="8"?2+(edition&1):({"5":1,"6":4,"7":0})[mode];
  }
  let sum=0;for(let j=0;j<14;j+=2)sum+=f.readUInt16LE(j);
  f.writeUInt16LE(sum&65535,14);return "F"+f.toString("hex");
}
for(const m of ["D","P","W","J","5","6","7","8"]) for(const starter of [0,1]) test(m+" first seat "+starter,()=>{
  const {all,join,msg}=room();
  assert.equal(join("J"+m),404);
  assert.equal(join("H"+m),101);
  assert.equal(join("H"+m),409);
  assert.equal(join(m==="D"?"JP":"JD"),404);
  assert.equal(join("J"+m),101);
  assert.equal(join("J"+m),404);
  assert.deepEqual(all[0].inbox,["C000124","R"]);assert.deepEqual(all[1].inbox,["R"]);
  msg(starter,"B");
  if(m==="J"){
    msg(starter,"B");
    for(const s of all)assert.equal(s.inbox.at(-1),"R");
  }
  msg(1-starter,"B");
  assert.equal(all[starter].inbox.at(-1),"S");
  assert.equal(all[1-starter].inbox.at(-1),"W");
  for(let i=0;i<("568".includes(m)?20:m==="J"?2:4);i++){
    let side=starter^(i%2);msg(side,frame(m,i));
    assert.equal(all[1-side].inbox.at(-1),frame(m,i));
  }
  msg(starter,"A");for (let s of all){assert.equal(s.inbox.at(-1),"K");assert.equal(s.readyState,3);}
});
test("20th rejects incompatible games, duplicate COPY roles, and early completion",()=>{
  for (const second of ["A",frame("8",1,0),frame("5",1),frame("8",0)]) {
    const {all,join,msg}=room();
    assert.equal(join("H8"),101);assert.equal(join("J6"),404);assert.equal(join("J8"),101);
    msg(0,"B");msg(0,frame("8",0));msg(1,second);
    for (const s of all)assert.equal(s.inbox.at(-1),"E");
  }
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
 for(const s of ["HD1","JD0","JW12345","JDa00112"])assert.equal((await ask(s)).status,400);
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
  for(const cmd of ["HD","JP001234","HW","JW001234","HJ","JJ001234","H5","J6001234","H7","J8001234"]) {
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
 assert.equal((await ask("plus-color","JY001234")).status,101);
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
  assert.equal((await ask("id","9JI123456")).status,101);
  assert.equal(name,"id2-123456");
  for(const cmd of ["HC","HD","HP","JO000001","JL00000","JI123456","HI","9JL00000","9HD"])assert.equal((await ask("id",cmd)).status,400);
  for(const path of ["battle","plus-color"])assert.equal((await ask(path,"HI")).status,400);
});
function spec(code,len,address=4){
  const side=["ok","read","bye-ok","ua"].includes(code);
  const n=({put:36,write:13+len,ok:10,get:31,read:13+len,bye:10,"bye-ok":10,disc:4,ua:12})[code];
  const d=new Uint8Array(n);
  d[0]=address+(side?0:1);
  d[1]=code==="disc"?83:code==="ua"?115:16;
  if(code!=="disc" && code!=="ua"){
    d[2]=side?2:3;d[3]=side?3:2;d[4]=1;
    d[5]=({put:2,write:130,ok:160,get:131,read:160,bye:129,"bye-ok":160})[code];
    d[6]=(n-7)>>8;d[7]=n-7;
    if(code==="put"){d[29]=195;d[32]=len>>8;d[33]=len;}
    if(code==="write" || code==="read"){d[8]=73;d[9]=(n-10)>>8;d[10]=n-10;}
  }
  let fcs=65535;
  for(const x of d.slice(0,-2)){
    fcs^=x;
    for(let i=0;i<8;i++)fcs=fcs&1?(fcs>>>1)^0x8408:fcs>>>1;
  }
  d[n-2]=~fcs;d[n-1]=~(fcs>>8);
  return [n>>8,n&255,...d];
}
const block=(i,...parts)=>new Uint8Array([137,i,...parts.flat()]).buffer;
function discoveryBody(i,address){
  if(i===2)return [255,0x93,1,2,3,4,5,6,7,8,address,192,193,125];
  if(i===3)return [address,0x73,5,6,7,8,1,2,3,4,125,192,193];
  return [5,17,192,193,125];
}
function discover(r,start,address=4){
  r.msg(start,"B");r.msg(1-start,"B");
  assert.equal(r.all[start].inbox.at(-1),"s");
  assert.equal(r.all[1-start].inbox.at(-1),"w");
  for(let i=0;i<4;i++){
    const data=uart(50+i*75,i,discoveryBody(i,address));
    r.msg(start^(i&1),data);
    assert.equal(r.all[1-(start^(i&1))].inbox.at(-1),data);
  }
}
test("iD compatibility, both B starters, two complete objects and mutual commit",()=>{
  for(const a of "IVLFGRM")for(const b of "IVLFGRM"){
    const good=["II","IV","VI","LL","FF","GR","RG","MM"].includes(a+b);
    for(const start of [0,1]){
      const r=room(TamagotchiId);
      assert.equal(r.join("H"+a),101);
      assert.equal(r.join("J"+b),good?101:404);
      if(!good)continue;
      assert.equal(r.join("J"+b),404);
      discover(r,start);
      const round=[[spec("put",35),spec("write",35)],[spec("ok")],[spec("get")],[spec("read",496)]];
      const all=[...round,...round,[spec("bye")],[spec("bye-ok")],[spec("disc")],[spec("ua")]];
      for(const [i,parts] of all.entries()){
        const who=start^(i&1),record=block(i,...parts);
        r.msg(who,record);
        assert.equal(r.all[1-who].inbox.at(-1),record);
        assert.equal(r.all[who].saved.block,i+1);
      }
      r.msg(1,"A");
      assert.equal(r.all[0].readyState,1);
      r.msg(0,"A");
      for(const w of r.all)assert.equal(w.inbox.at(-1),"K");
    }
  }
});
test("binary mode rejects wrong seat, size, order, corrupt bytes and early commit",()=>{
  const valid=block(0,spec("put",35)),corrupt=valid.slice(0);
  new Uint8Array(corrupt)[21]^=1;
  for(const [who,bad] of [[1,valid],[0,corrupt],[0,"A"],[0,uart(350,4)],
    [0,new ArrayBuffer(3585)],[0,block(1,spec("put",35))],[0,valid.slice(0,-1)],
    [0,block(0,spec("put",35),spec("write",34))],[0,block(0,spec("disc"))],
    [0,block(0,spec("put",35),spec("write",35),spec("ok"))]]){
    const r=room(TamagotchiId);r.join("HI");r.join("JI");discover(r,0);
    r.msg(who,bad);
    for(const w of r.all)assert.equal(w.inbox.at(-1),"E");
  }
});
test("iD cancellation, silence and repeated block restore both clients",()=>{
  for(const end of ["cancel","repeat","timeout"]){
    const r=room(TamagotchiId);r.join("HG");r.join("JR");discover(r,1);
    const b=block(0,spec("put",35));r.msg(1,b);
    if(end==="timeout")r.all[1].saved.until=Date.now()-5;
    r.msg(1,end==="cancel"?"X":b);
    for(const w of r.all)assert.equal(w.inbox.at(-1),end==="repeat"?"E":"X");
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

test("iD negotiates each address, including escaped bytes, through DISC and UA",()=>{
  for(let a=0;a<254;a+=2){
    const r=room(TamagotchiId);
    r.join("HL");r.join("JL");
    const first=(a>>1)&1;
    discover(r,first,a);
    for(const w of r.all)assert.equal(w.saved.address,a);
    const make=(code,len)=>spec(code,len,a);
    const object=[[make("put",35),make("write",35)],[make("ok")],[make("get")],[make("read",496)]];
    const all=[...object,...object,[make("bye")],[make("bye-ok")],[make("disc")],[make("ua")]];
    for(const [i,parts] of all.entries()){
      const from=first^(i&1),data=block(i,...parts);
      r.msg(from,data);
      assert.equal(r.all[1-from].inbox.at(-1),data);
    }
    r.msg(0,"A");r.msg(1,"A");
    for(const w of r.all)assert.equal(w.inbox.at(-1),"K");
  }
});
test("iD rejects a stale address even with a correct FCS",()=>{
  for(const a of [3,125,254,255])
    assert.equal(idRecord(uart(300,2,discoveryBody(2,a)),{turn:2}),null);
  for(const body of [[255,0x93],[255,0x73,...new Array(9).fill(4)]])
    assert.equal(idRecord(uart(300,2,body),{turn:2}),null);
  assert.equal(idRecord(uart(400,3,discoveryBody(3,4)),{turn:3,address:14}),null);
  for(const at of [0,1,2]){
    const r=room(TamagotchiId);
    r.join("HL");r.join("JL");discover(r,0,14);
    if(at===0)r.msg(0,block(0,spec("put",35,4)));
    if(at===1)r.msg(0,block(0,spec("put",35,14),spec("write",35,4)));
    if(at===2){
      r.msg(0,block(0,spec("put",35,14),spec("write",35,14)));
      r.msg(1,block(1,spec("ok",0,4)));
    }
    for(const w of r.all)assert.equal(w.inbox.at(-1),"E");
  }
});

const psFrame=(cmd,seat,data,off=0,last=1)=>new Uint8Array([cmd.charCodeAt(0),seat,off,last,...data]).buffer;
function psLobby(n){
  const r=room(TamagotchiPs);
  assert.equal(r.join("JW"),404);
  assert.equal(r.join("H"+n),101);
  assert.equal(r.join("H"+n),409);
  for(let i=1;i<n;i++)assert.equal(r.join("JW"),101);
  assert.equal(r.join("JW"),404);
  r.all.forEach((w,i)=>assert.equal(w.inbox.at(-1),"L"+i+n+n));
  return r;
}
for(const n of [2,3,4])test("P's PLAY "+n+" seats, targeted replies and all acknowledgements",()=>{
  const {msg,all}=psLobby(n);
  msg(0,"B");
  all.forEach((w,i)=>assert.equal(w.inbox.at(-1),"S"+i+n));
  for(let i=n-1;i;i--)msg(i,psFrame("D",i,[i,0,0,0,0,0,0]));
  msg(0,psFrame("I",0,[1,...new Uint8Array(35)]));
  for(let i=1;i<n;i++)msg(i,psFrame("U",i,new Uint8Array(1904),0,0));
  for(let i=n-1;i;i--)msg(i,psFrame("U",i,new Uint8Array(476),4));
  const group=psFrame("V",0,new Uint8Array(476));msg(0,group);
  for(let i=1;i<n;i++){
    assert.equal(all[i].inbox.at(-1),group);
    const end=psFrame("Z",i,[0,1,...new Uint8Array(7),n-1,i,...new Uint8Array(6)]);
    msg(0,end);assert.equal(all[i].inbox.at(-1),end);
    msg(i,"A");
  }
  assert(all.every(w=>w.readyState===1));msg(0,"A");
  assert(all.every(w=>w.inbox.at(-1)==="K" && w.readyState===3));
});
test("P's rejects premature start, wrong seat, replay, invalid length and premature commit",()=>{
  for(const [who,data] of [[1,"B"],[3,"A"],[1,psFrame("D",2,new Uint8Array(7))],
      [3,psFrame("D",3,new Uint8Array(8))],[1,psFrame("D",1,new Uint8Array(7))],
      [2,psFrame("U",2,new Uint8Array(476))],[0,new ArrayBuffer(1909)]]){
    const r=psLobby(4);r.msg(0,"B");r.msg(1,psFrame("D",1,new Uint8Array(7)));
    r.msg(who,data);assert(r.all.every(w=>w.inbox.at(-1)==="E"));
  }
  const r=room(TamagotchiPs);r.join("H4");r.join("JW");r.msg(0,"B");
  assert(r.all.every(w=>w.inbox.at(-1)==="E"));
});
test("P's expired lobby, stale close and cancellation",async()=>{
  const r=room(TamagotchiPs);r.join("H4");r.join("JW");r.all[0].saved.until=0;
  await r.make().alarm();assert(r.all.every(w=>w.inbox.at(-1)==="X"));
  r.join("H3");r.join("JW");r.make().webSocketClose(r.all[1]);
  assert.equal(r.all[2].inbox.at(-1),"L023");r.msg(3,"X");
  assert(r.all.every(w=>w.inbox.at(-1)==="X"));
});

test("P's two-player pins stay separate from PLAY, iD and other activities",async()=>{
  const env={PS_ATTEMPTS:{limit:async()=>({success:true})},PS_ROOMS:{
    idFromName:k=>k,get:k=>({fetch:()=>new Response(null,{status:101})})}};
  const ask=(path,h)=>worker.fetch(new Request("https://server/"+path,
    {headers:{Upgrade:"websocket","X-TamaNest":h}}),env);
  for(const a of "SNAOQ"){
    assert.equal((await ask("ps","PH"+a)).status,101);
    assert.equal((await ask("ps","PJ"+a+"000001")).status,101);
    assert.equal((await ask("id","9H"+a)).status,400);
    for(const b of "SNAOQW"){
      const r=room(TamagotchiPs);
      assert.equal(r.join("H"+a),101);
      assert.equal(r.join("J"+b),["SN","NS","AA","OO","QQ"].includes(a+b)?101:404);
    }
    const r=room(TamagotchiPs);r.join("H4");
    assert.equal(r.join("J"+a),404);
  }
  for(const h of ["HA","9HA","PJA12345","PHW","PHQ0","PJ2123456"])
    assert.equal((await ask("ps",h)).status,400);
});
test("P's both players must confirm once, either order; HOST initiates the stream",()=>{
  for(const modes of ["SN","NS","AA","OO","QQ"])for(const first of [0,1]){
    const r=room(TamagotchiPs);
    r.join("H"+modes[0]);r.join("J"+modes[1]);
    assert.equal(r.join("J"+modes[1]),404);
    r.msg(first,"B");r.msg(first,"B");
    for(const w of r.all)assert.equal(w.inbox.at(-1),"R");
    r.msg(1-first,"B");
    assert.equal(r.all[0].inbox.at(-1),"s");
    assert.equal(r.all[1].inbox.at(-1),"w");
    for(let i=0;i<4;i++)r.msg(i&1,uart(50+i*75,i,discoveryBody(i,4)));
    const obj=[[spec("put",35),spec("write",35)],[spec("ok")],[spec("get")],[spec("read",496)]];
    const end=[[spec("bye")],[spec("bye-ok")],[spec("disc")],[spec("ua")]];
    for(const [i,parts] of [...obj,...obj,...end].entries())r.msg(i&1,block(i,...parts));
    r.msg(0,"A");assert.equal(r.all[0].readyState,1);
    r.msg(1,"A");for(const w of r.all)assert.equal(w.inbox.at(-1),"K");
  }
});
test("P's proposal cancellation and no implicit approval on disconnect or bad input",()=>{
  for(const action of ["close","cancel","early","expiry"]){
    const r=room(TamagotchiPs);
    r.join("HA");r.join("JA");r.msg(1,"B");
    if(action==="close")r.make().webSocketClose(r.all[0]);
    else if(action==="cancel")r.msg(0,"X");
    else if(action==="early")r.msg(1,"A");
    else {r.all[0].saved.until=0;r.msg(0,"B");}
    assert.equal(r.all[1].inbox.at(-1),action==="early"?"E":"X");
  }
});

for(const pair of ["UL","LU","MB","BM"])test("P's + iD L "+pair+" require both players",()=>{
  const {all,join,msg}=room(TamagotchiId);
  assert.equal(join("H"+pair[0]),101);
  for(const mode of "IVLGRFMUB") {
    if(mode===pair[1] || (mode===pair[0] && "LM".includes(mode)))continue;
    assert.equal(join("J"+mode),404);
  }
  assert.equal(join("J"+pair[1]),101);
  assert.equal(all[0].inbox.at(-1),"P");assert.equal(all[1].inbox.at(-1),"P");
  msg(1,"B");msg(1,"B");
  assert.equal(all[0].inbox.at(-1),"P");assert.equal(all[1].inbox.at(-1),"P");
  msg(0,"B");
  assert.equal(all[0].inbox.at(-1),"s");assert.equal(all[1].inbox.at(-1),"w");
});
function namePacket(type,op,name,kind){
  const d=Buffer.from(packet(op,500000+op*330000,type).slice(9),"hex");
  d[3]=0x5e; d[4]=0x3e; d.set(name,5); d[10]=1; d[11]=kind; d[13]=43; d[18]=0xff;
  d[19]=d.subarray(0,19).reduce((a,b)=>a+b,0)&255;
  return "F"+(500000+op*330000).toString(16).padStart(8,"0")+d.toString("hex");
}
for(const pair of ["CX","XC","TX","XT","HX","XH","HY","YH"])for(const starter of [0,1])
test(pair+" carrier exchange, B at "+starter,()=>{
  for(const tail of [2,4]){
    const {all,join,msg}=room(TamagotchiPlusColor);
    assert.equal(join("H"+pair[0]),101);
    const denied={X:"XY",Y:"CTXY",C:"HY",T:"THY",H:"CT"};
    for(const mode of denied[pair[0]])assert.equal(join("J"+mode),404);
    assert.equal(join("J"+pair[1]),101);
    msg(starter,"B");
    const i=pair.search(/[CTH]/),j=1-i;
    const caller=pair[i]==="H"?0xad:0x8d, listener=pair[j]==="Y"?0xad:0x8d;
    assert.equal(all[i].inbox.at(-1),"S");
    assert.equal(all[j].inbox.at(-1),"W");
    msg(i,packet(0,100000,caller));msg(j,"Y");assert.equal(all[i].inbox.at(-1),"Y");
    const name=[0xe0,0x6c,0x6d,0x35,0xf9];
    const mapped=pair[i]==="C"?name:[1,0x6c,0x6c,0x35,26];
    for(const op of [0,1,tail,tail+1]){
      if(op%2===0){
        msg(i,namePacket(caller,op,name,42));
        assert.equal(all[j].inbox.at(-1),namePacket(listener,op,name,42));
      }else{
        const kind=op===1?42:2;
        msg(j,namePacket(listener,op,name,kind));
        assert.equal(all[i].inbox.at(-1),namePacket(caller,op,mapped,op===1&&pair[i]==="T"?0:kind));
      }
    }
    msg(i,"A");msg(j,"A");for(const w of all)assert.equal(w.inbox.at(-1),"K");
  }
});
test("Hexagontchi checks checksum and sender type before translating",()=>{
  const frame=namePacket(0x8d,1,[0xe0,1,2,3,4],42);
  for(const bad of [frame.slice(0,-2)+(frame.endsWith("ff")?"00":"ff"),packet(1,900000,0xad)]){
    const {all,join,msg}=room(TamagotchiPlusColor);
    join("HX");join("JH");msg(0,"B");msg(1,packet(0,400000,0xad));msg(0,bad);
    for(const w of all)assert.equal(w.inbox.at(-1),"E");
  }
});

for(const roles of ["gr","dr","sl","xr","am","pr"]){
  for(const reverse of [false,true])test("4U "+roles+" reverse="+reverse,async()=>{
    const {all,join,msg}=room(Tamagotchi4U), order=reverse?roles[1]+roles[0]:roles;
    const first=Number(reverse), id=2+"gdsxap".indexOf(roles[0]);
    assert.equal(await join("H"+order[0]),101);
    assert.equal(await join("J"+order[0]),404);
    assert.equal(await join("J"+order[1]),101);
    assert.equal(await join("J"+order[1]),404);
    msg(1,"B");msg(1,"B");
    assert.equal(all[0].inbox.at(-1),"R"+order);
    msg(0,"B");
    assert.equal(all[first].inbox.at(-1),"S");
    assert.equal(all[1-first].inbox.at(-1),"W");
    const body=[0,0,160,32,34,36,40,38][id];
    const ops=id===2?[160,161]:[0,1,body,body+1,144,145];
    for(const [i,op] of ops.entries()){
      const size=id===2?364:i===2?20322:262;
      const b=new Uint8Array(size), v=new DataView(b.buffer);
      v.setUint32(0,size-4,true);v.setUint32(76,size-4,true);
      b.set(Buffer.from("TAMAGO"),4);b[80]=id;b[98]=op;
      const s=first^(i&1);
      for(let j=0;j<size;j+=2048){
        const part=b.slice(j,j+2048).buffer;
        msg(s,part);assert.deepEqual(all[1-s].inbox.at(-1),part);
      }
    }
    msg(0,"A");msg(0,"A");assert.equal(all[0].readyState,1);
    msg(1,"A");assert.ok(all.every(x=>x.inbox.at(-1)==="K"));
  });
}
test("4U rejects cross-activity, single confirmation, early or malformed messages",async()=>{
  for(const bad of ["A",new ArrayBuffer(2049),new ArrayBuffer(1),new ArrayBuffer(262),"X"]){
    const {all,join,msg}=room(Tamagotchi4U);
    assert.equal(await join("Ha"),101);assert.equal(await join("Jr"),404);
    assert.equal(await join("Jl"),404);assert.equal(await join("Jm"),101);
    msg(0,"B");if(bad!=="A")msg(1,"B");
    msg(0,bad);
    assert.ok(all.every(s=>s.inbox.at(-1)===(bad==="X"?"X":"E")));
  }
});

// Re-create the object for every event, including the gap without sockets.
async function dressRoom(order="dr",versions="VV"){
  const ctx=room(Tamagotchi4U);
  const {all,make,msg}=ctx;
  const open=async(arg,v="V",key="")=>{
    const headers={"X-Seat":arg+"000124","X-Follow":v==="V"?"1":"0","X-Return":key};
    return (await make().fetch(new Request("https://room/4u",{headers}))).status;
  };
  assert.equal(await open("H"+order[0],versions[0]),101);
  assert.equal(await open("J"+order[1],versions[1]),101);
  msg(0,"B");msg(1,"B");
  const play=(base,first,body)=>{
    for(const [turn,op] of [0,1,body,body+1,144,145].entries()){
      const b=new Uint8Array(262),v=new DataView(b.buffer);
      v.setUint32(0,258,true);v.setUint32(76,258,true);
      b.set(Buffer.from("TAMAGO"),4);b[80]=body===32?3:4;b[98]=op;
      msg(base+(first^(turn&1)),b.buffer);
    }
  };
  const first=order.indexOf("d");
  play(0,first,32);
  await msg(0,"A");
  assert.equal(ctx.ctx.dress,undefined);
  await msg(1,"A");
  const k=all.map(w=>w.inbox.at(-1));
  if(versions!=="VV"){
    assert.deepEqual(k,["K","K"]);
    assert.equal(ctx.ctx.dress,undefined);
    return;
  }
  k.forEach(v=>assert.match(v,/^K[0-9a-f]{32}$/));
  assert.notEqual(k[0],k[1]);
  assert.ok(all.every(w=>w.readyState===3));
  assert.deepEqual(Object.keys(ctx.ctx.dress).sort(),["l","s","until"]);
  const keys={s:k[first].slice(1),l:k[1-first].slice(1)};
  return {...ctx,open,keys,play};
}
for(const order of ["dr","rd"])for(const back of ["sl","ls"]){
  test("Dress Up "+order+" returns "+back+" without code entry or B",async()=>{
    const {ctx,all,make,msg,play,keys,open}=await dressRoom(order);
    await make().alarm();
    assert.equal(ctx.end,ctx.dress.until);
    assert.equal(await open("Hd"),409);
    assert.equal(await open("Jr","U"),404);
    assert.equal(await open("Zs","V",keys.l),404);
    assert.equal(await open("Zl","V",keys.s),404);
    assert.equal(await open("Zl","V","bad"),400);
    const [a,b]=back;
    assert.equal(await open("Z"+a,"V",keys[a]),101);
    assert.equal(ctx.dress,undefined);
    assert.equal(await open("Z"+a,"V",keys[a]),404);
    assert.equal(await open("J"+b),404);
    assert.equal(await open("Z"+b,"V",keys[a]),404);
    make().webSocketClose(all[0]);
    assert.deepEqual(all[2].inbox,[]);
    assert.equal(await open("Z"+b,"V",keys[b]),101);
    assert.equal(await open("Z"+b,"V",keys[b]),404);
    const first=back.indexOf("s");
    assert.deepEqual(all[2+first].inbox,["S"]);
    assert.deepEqual(all[3-first].inbox,["W"]);
    assert(!("key" in all[2].saved));
    play(2,first,34);
    await msg(3,"A");await msg(2,"A");
    assert.ok(all.slice(2).every(w=>w.inbox.at(-1)==="K" && w.readyState===3));
    assert.equal(await open("Zs","V",keys.s),404);
    assert.equal(await open("Hl"),101);
  });
}
test("R96 peer keeps explicit second contact in either seat",async()=>{
  await dressRoom("dr","UV");
  await dressRoom("rd","VU");
});
test("Dress Up expiry, cancellation and early data invalidate both tickets",async()=>{
  for(const end of ["expire","cancel","early","disconnect","timeout"]){
    const {ctx,make,all,msg,keys,open}=await dressRoom();
    if(end==="expire"){
      ctx.dress.until=Date.now()-1;
      await make().alarm();
    }else{
      assert.equal(await open("Zs","V",keys.s),101);
      if(end==="timeout"){all[2].saved.until=Date.now()-1;await make().alarm();}
      if(end==="disconnect"){all[2].close();make().webSocketClose(all[2]);}
      if(end==="cancel" || end==="early")msg(2,end==="cancel"?"X":"B");
      assert.equal(all[2].readyState,3);
    }
    assert.equal(await open("Zl","V",keys.l),404);
    assert.equal(await open("Zs","V",keys.s),404);
    assert.equal(await open("Hd"),101);
  }
});
test("4U return routes to the same room number, no credentials in URL or name",async()=>{
  const names=[],key="a".repeat(32);
  const env={FOUR_ATTEMPTS:{limit:()=>({success:true})},
    FOUR_ROOMS:{idFromName:n=>{names.push(n);return n;},get:()=>({fetch(url,opts){
      assert.equal(url,"https://room/4u");
      if(opts.headers["X-Seat"]==="Zs012345"){
        assert.equal(opts.headers["X-Follow"],"1");
        assert.equal(opts.headers["X-Return"],key);
      }
      return {status:101};
    }})}};
  const ask=async s=>(await worker.fetch(new Request("https://server/4u",{
    headers:{Upgrade:"websocket","X-TamaNest":s}}),env)).status;
  assert.equal(await ask("VJr012345"),101);
  assert.equal(await ask("VZs012345"+key),101);
  for(const bad of ["UZs012345"+key,"VZr012345"+key,"VZs012345","VZs012345"+key+"f"])
    assert.equal(await ask(bad),400);
  assert.deepEqual(names,["u41-012345","u41-012345"]);
});

function meetsRoom(){
  const r=room(TamagotchiMeets);
  assert.equal(r.join("HX"),400);assert.equal(r.join("HZ"),101);
  assert.equal(r.join("JZ"),101);assert.equal(r.join("JZ"),404);
  assert.deepEqual(r.all[0].inbox.splice(0),["C000124","R"]);
  assert.deepEqual(r.all[1].inbox.splice(0),["R"]);
  return r;
}
for(const acts of ["PP","GR","RG","MM","IV","VI","TT"])test("Meets/ON "+acts,()=>{
  const {msg,all}=meetsRoom();
  msg(1,"B"+acts[1]);assert.equal(all[0].inbox.length,0);msg(0,"B"+acts[0]);
  const a=acts==="VI"?1:0,b=1-a;
  assert.equal(all[a].inbox.pop(),"S");assert.equal(all[b].inbox.pop(),"W");
  function forward(seat,bytes){
    const frame=Uint8Array.from(bytes).buffer;
    msg(seat,frame);assert.equal(all[1-seat].inbox.pop(),frame);
  }
  for(let i=0;i<8;i++){
    forward(a,[0,192,5,16,1,1,193]);
    forward(b,[0,192,4,48,1,1,193]);
  }
  forward(a,[1,192,5,16,...Array(4091).fill(0),193]);
  forward(a,[2,192,5,83,225,17,193]);forward(b,[3,192,4,115,1,1,193]);
  msg(b,"A");assert.equal(all[a].inbox.length,0);msg(a,"A");
  for(const w of all)assert.deepEqual(w.inbox,["K"]);
});
test("Meets rejects mismatches, packet faults and single-party completion",()=>{
  for(const pair of ["PM","GG","RR","II","PT","VM"]){
    const {all,msg}=meetsRoom();msg(0,"B"+pair[0]);msg(1,"B"+pair[1]);
    assert(all.every(s=>s.inbox.at(-1)==="M" && s.readyState===3));
  }
  for(const [seat,p] of [[1,new Uint8Array([0,192,4,16,1,1,193]).buffer],
      [0,new ArrayBuffer(4097)],[0,"A"],[1,"B"],[0,"BP"],[0,new Uint8Array([2,192,5,83,225,17,193]).buffer]]){
    const {all,msg}=meetsRoom();msg(0,"BP");msg(1,"BP");msg(seat,p);
    assert(all.every(s=>s.inbox.at(-1)==="E" && s.readyState===3));
  }
  const {all,msg}=meetsRoom();msg(0,"BP");msg(1,"X");
  assert(all.every(s=>s.inbox.at(-1)==="X"));
});

// R99 accepts the room code before learning either guest's activity.
for (const [offers,expected] of Object.entries({
  gg:"gr",dd:"dr",xx:"xr",pp:"pr",gr:"gr",rg:"rg",dr:"dr",rd:"rd",
  xr:"xr",rx:"rx",pr:"pr",rp:"rp",ma:"ma",am:"am",sl:"sl",ls:"ls",
  rr:"N",aa:"Y",mm:"Y",ga:"M",pd:"M",mx:"M",ar:"M",ss:"M",xl:"M"
}))test("4U number first, offers "+offers,async()=>{
  const {make,msg,all}=room(Tamagotchi4U);
  const open=async arm=>(await make().fetch(new Request("https://room/4u",{
    headers:{"X-Seat":arm+"012345","X-Follow":"1"}}))).status;
  assert.equal(await open("Jn"),404);
  assert.equal(await open("Hn"),101);
  assert.deepEqual(all[0].inbox.splice(0),["C012345"]);
  assert.equal(await open("Jn"),101);
  for(const w of all)assert.deepEqual(w.inbox.splice(0),["P"]);
  msg(1,"P"+offers[1]);assert.ok(all.every(w=>!w.inbox.length));
  msg(0,"P"+offers[0]);
  for(const w of all)assert.deepEqual(w.inbox.splice(0),[expected.length===2?"R"+expected:expected]);
  if(expected.length===1){assert.ok(all.every(w=>w.readyState===3));return;}
  msg(1,"B");assert.ok(all.every(w=>!w.inbox.length));
  msg(0,"B");
  const first="gdsxap".includes(expected[0])?0:1;
  assert.deepEqual(all[first].inbox,["S"]);assert.deepEqual(all[1-first].inbox,["W"]);
});
test("4U neutral room cannot accept early start, duplicate offers, or a third participant",async()=>{
  for(const bad of ["B","Px","Pg1",new ArrayBuffer(262)]){
    const {make,all,msg}=room(Tamagotchi4U);
    const open=async arm=>(await make().fetch(new Request("https://room/4u",{
       headers:{"X-Seat":arm+"012345","X-Follow":"1"}}))).status;
    assert.equal(await open("Hn"),101);
    assert.equal(await open("Jn"),101);
    assert.equal(await open("Jn"),409);
    msg(0,"Pg");msg(0,bad);
    assert.ok(all.every(w=>w.readyState===3 && w.inbox.at(-1)==="E"));
  }
});
test("4U separates missing, expired and incompatible rooms",async()=>{
  for(const m of ["g","n"]){
    const {make,all}=room(Tamagotchi4U);
    const open=async arm=>(await make().fetch(new Request("https://room/4u",{
       headers:{"X-Seat":arm+"012345","X-Follow":"1"}}))).status;
    assert.equal(await open("H"+m),101);
    if(m==="g")assert.equal(await open("Jn"),412);
    all[0].saved.until=Date.now()-1;
    assert.equal(await open("Jn"),410);
  }
});

test("M!X roles, both confirmations and incompatible activities",()=>{
  const order={pp:0,ff:0,mm:0,gr:0,rg:0,sr:0,rs:1,Lp:0,pL:1,Dg:0,gD:1};
  for(const a of "pgrmfsLD")for(const b of "pgrmfsLD"){
    const {join,msg,all}=room(TamagotchiMix);
    assert.equal(join("HZ"),400);
    assert.equal(join("HK"),101);
    assert.equal(join("JK"),101);
    msg(1,"B"+b);
    assert(all.every(w=>w.inbox.at(-1)==="R"));
    msg(0,"B"+a);
    const first=order[a+b];
    if(first===undefined)assert(all.every(w=>w.inbox.at(-1)==="M" && w.readyState===3));
    else{
      assert.equal(all[first].inbox.at(-1),"S");
      assert.equal(all[1-first].inbox.at(-1),"W");
      msg(1-first,"X");
      assert(all.every(w=>w.inbox.at(-1)==="X"));
    }
  }
});

for(const m of ["J","W"]) test(m+" requires its own native records, count and partner",()=>{
  for(const wrong of "DPJW")if(wrong!==m){
    const {join,all,msg}=room();
    assert.equal(join("H"+m),101);
    assert.equal(join("J"+wrong),404);
    assert.equal(join("J"+m),101);
    msg(0,"B");msg(1,"B");msg(0,frame(wrong,0));
    for(const ws of all)assert.equal(ws.inbox.at(-1),"E");
  }
  for(const wrong of ["A",frame(m,1),frame(m,0).slice(0,-4)+"0000"]){
    const {join,all,msg}=room();
    join("H"+m);join("J"+m);msg(0,"B");msg(1,"B");msg(0,wrong);
    for(const ws of all)assert.equal(ws.inbox.at(-1),"E");
  }
});
test("Jogress rejects data before both approvals and a third payload",()=>{
  for(const count of [0,2]){
    const {join,msg,all}=room();
    join("HJ");join("JJ");msg(0,"B");
    if(count){msg(1,"B");msg(0,frame("J",0));msg(1,frame("J",1));}
    msg(0,frame("J",count));
    for(const ws of all)assert.equal(ws.inbox.at(-1),"E");
  }
});
test("Jogress editions negotiate both directions across room hibernation",()=>{
  for(const a of [0,1,2,3,4,5,6,7,8,9,11])for(const b of [0,1,2,3,4,5,6,7,8,9,11])for(const first of [0,1]){
    const {join,msg,all}=room();
    join("HJ");join("JJ");msg(first,"B");msg(1-first,"B");
    const n=(a>=6 && b>=6) || ([3,4,5].includes(a) && [3,4,5].includes(b)) ? 4 : 2;
    for(let t=0;t<n;t++){
      const f=frame("J",t,t%2?b:a);
      const who=first^(t%2);msg(who,f);
      assert.equal(all[1-who].inbox.at(-1),f);
    }
    msg(first,"A");
    for(const w of all)assert.equal(w.inbox.at(-1),"K");
  }
});
test("extended Jogress rejects early ack, duplicate, skipped and extra turns",()=>{
  for(const bad of ["A",frame("J",0),frame("J",3),frame("P",2)]){
    const {join,msg,all}=room();
    join("HJ");join("JJ");msg(0,"B");msg(1,"B");
    msg(0,frame("J",0,8));msg(1,frame("J",1,9));msg(0,bad);
    for(const w of all)assert.equal(w.inbox.at(-1),"E");
  }
});
test("Jogress cancel while waiting for consent",()=>{
  const {join,msg,all}=room();
  join("HJ");join("JJ");msg(1,"B");msg(0,"X");
  for(const ws of all)assert.equal(ws.inbox.at(-1),"X");
});
