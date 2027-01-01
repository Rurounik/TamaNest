// SPDX-License-Identifier: GPL-3.0-or-later
// No device IDs, external database, secrets or access to the Vault.
// Route the upgrade itself. Never put the room code in a URL or an event log.
const reject = status => new Response(null, {status, headers:{"Cache-Control":"no-store"}});
const route = /^H[DPWJ5-8]$|^J[DPWJ5-8][0-9]{6}$/;
const pin = () => {
  const r = new Uint32Array(1);
  do { crypto.getRandomValues(r); } while (r[0] >= 4294000000);
  return String(r[0] % 1000000).padStart(6, "0");
};

export default {
  async fetch(req, env) {
    const url = new URL(req.url);
    if (req.method !== "GET" || url.search) return reject(400);
    if (url.pathname === "/health") {
      return new Response("TamaNest R85 D/P v1\n", {headers:{"Cache-Control":"no-store"}});
    }
    if (url.pathname === "/plus-color/health") {
      return new Response("TamaNest R86 Plus Color v1\n", {headers:{"Cache-Control":"no-store"}});
    }
    if (url.pathname === "/id/health") {
      return new Response("TamaNest R90 iD and iD L v2\n", {headers:{"Cache-Control":"no-store"}});
    }
    if (url.pathname === "/ps/health") {
      return new Response("TamaNest R93 P's PLAY 2-4, EXCHANGE, PROPOSE, VISIT v1\n", {headers:{"Cache-Control":"no-store"}});
    }
    if (url.pathname === "/4u/health") {
      return new Response("TamaNest R99 4U and 4U+ v3\n", {headers:{"Cache-Control":"no-store"}});
    }
    if (url.pathname === "/meets/health") {
      return new Response("TamaNest R98 Meets and ON v1\n", {headers:{"Cache-Control":"no-store"}});
    }
    if (url.pathname === "/mix/health") {
      return new Response("TamaNest R101 Mix v1\n", {headers:{"Cache-Control":"no-store"}});
    }
    const mix = url.pathname === "/mix";
    const meets = url.pathname === "/meets";
    const four = url.pathname === "/4u";
    const ps = url.pathname === "/ps";
    const id = url.pathname === "/id";
    const plus = url.pathname === "/plus-color";
    if (!mix && !meets && !four && !ps && !plus && !id && url.pathname !== "/battle") return reject(404);
    if (req.headers.get("Upgrade")?.toLowerCase() !== "websocket") return reject(426);
    const raw = req.headers.get("X-TamaNest") || "";
    const follow = four && raw.startsWith("V");
    const resume = follow && /^VZ[sl][0-9]{6}[0-9a-f]{32}$/.test(raw);
    if((four && !follow && !raw.startsWith("U")) || (id && !raw.startsWith("9")) || (ps && !raw.startsWith("P")))return reject(400);
    const cmd=four||id||ps?raw.slice(1):raw;
    if (!resume && !(mix ? /^HK$|^JK[0-9]{6}$/ : meets ? /^HZ$|^JZ[0-9]{6}$/ : four && follow ? /^H[rgdsxaplmn]$|^J[rgdsxaplmn][0-9]{6}$/ : four ? /^H[rgdsxaplm]$|^J[rgdsxaplm][0-9]{6}$/ : ps ? /^H[234SNAOQ]$|^J[WSNAOQ][0-9]{6}$/ : id ? /^H[IVLGRFMUB]$|^J[IVLGRFMUB][0-9]{6}$/ : plus ? /^H[CTHXY]$|^J[CTHXY][0-9]{6}$/ : route).test(cmd)) return reject(400);
    const key = req.headers.get("CF-Connecting-IP") || "unknown";
    const limiter = mix ? env.MIX_ATTEMPTS : meets ? env.MEETS_ATTEMPTS : four ? env.FOUR_ATTEMPTS : ps ? env.PS_ATTEMPTS : id ? env.ID_ATTEMPTS : plus ? env.PLUS_ATTEMPTS : env.ATTEMPTS;
    const rooms = mix ? env.MIX_ROOMS : meets ? env.MEETS_ROOMS : four ? env.FOUR_ROOMS : ps ? env.PS_ROOMS : id ? env.ID_ROOMS : plus ? env.PLUS_COLOR : env.ROOMS;
    if (!(await limiter.limit({key})).success) return reject(429);
    const host = cmd[0] === "H";
    for (let attempt=0; attempt<3; attempt++) {
      const code = host ? pin() : cmd.slice(2,8);
      const stub = rooms.get(rooms.idFromName((mix?"mx1-":meets?"tm1-":four?"u41-":ps?"ps1-":id?"id2-":plus?"pc1-":"dp1-")+code));
      const res = await stub.fetch("https://room"+url.pathname, {
        headers: {Upgrade:"websocket", "X-Seat":cmd.slice(0,2)+code,
                  ...(follow?{"X-Follow":"1"}:{}),...(resume?{"X-Return":cmd.slice(8)}:{})}
      });
      if (!host || res.status !== 409) return res;
    }
    return reject(503);
  }
};

// All modes use 16-byte contacts. PenC battle and Jogress have
// the same header but disjoint opcodes. Matching extended Jogress groups
// continue with 0x16/17. Keep the group number only, never the pet data.
// 5 SINGLE, 6 TAG, 7 OTHER (1997), 8 COPY. The software UART exchanges
// ten words each, except for OTHER which uses two words on each side.
function contactCount(mode, extended) {
  if(mode==="5" || mode==="6" || mode==="8")return 20;
  return mode==="J" && !extended ? 2 : 4;
}
export function validRecord(s, mode, turn, extended=false) {
  const serial=/^[5-8]$/.test(mode);
  const op=serial?0x30:{D:0,P:16,W:32,J:20}[mode];
  const prefix=serial?"F44473230":mode==="D"?"F4447434c":mode==="W"?"F44475857":"F44477044";
  if (typeof s !== "string" || s.length !== 33 || !/^F[0-9a-f]{32}$/.test(s) ||
      !Number.isInteger(op) || !Number.isInteger(turn) || turn<0 || turn>=contactCount(mode,extended) || !s.startsWith(prefix)) return false;
  const word = i => parseInt(s.slice(i+2,i+4)+s.slice(i,i+2),16);
  if (word(9) !== turn+op) return false;
  if (serial) {
    const role=word(21);
    if(word(13)!==mode.charCodeAt(0) || word(25)!==0 ||
       (mode==="8" ? role!==2 && role!==3 : role!==({"5":1,"6":4,"7":0})[mode])) return false;
  }
  let sum=0;
  for (let i=1;i<29;i+=4) sum+=word(i);
  return (sum&65535) === word(29);
}

// A single room is authoritative for the two seats. Only compact session
// metadata survives hibernation, in WebSocket attachments. Never store frames.
export class BattleRoom {
  constructor(ctx) { this.ctx=ctx; }
  seats() { return this.ctx.getWebSockets().filter(w=>w.readyState===1); }
  state(w) { return w.deserializeAttachment(); }
  schedule(state) {
    this.ctx.waitUntil(this.ctx.storage.setAlarm(state.until));
  }
  finish(list, message) {
    for (const w of list) {
      try { w.send(message); } catch {}
      try { w.close(1000); } catch {}
    }
  }
  validSeat(arg) { return /^[HJ][DPWJ5-8][0-9]{6}$/.test(arg); }
  matches(a,b) { return a===b; }
  fetch(req) {
    const arg=req.headers.get("X-Seat")||"";
    if (!this.validSeat(arg)) return reject(400);
    let live=this.seats();
    const now=Date.now();
    if (live.length && this.state(live[0]).until<=now) {
      this.finish(live,"X"); live=[];
    }
    const host=arg[0]==="H", mode=arg[1];
    if (host && live.length) return reject(409);
    const prev=live.length===1 ? this.state(live[0]) : null;
    if (!host && (!prev || prev.phase!=="wait" || !this.matches(prev.mode,mode) || prev.seat!==0)) return reject(404);
    const [client,ws]=Object.values(new WebSocketPair());
    this.ctx.acceptWebSocket(ws);
    // Only P's in its iD L menu may join an iD L PLAY or PROPOSE.
    // Tell both clients to request explicit consent before starting.
    const mixed=!host && ("UB".includes(mode) || "UB".includes(prev.mode));
    const state={mixed,guest:host?null:mode,id:host?crypto.randomUUID():prev.id,mode:host?mode:prev.mode,phase:host?"wait":"paired",
                 turn:0,first:-1,until:now+(host?90000:32000)};
    ws.serializeAttachment({...state,seat:host?0:1});
    if (!host) live[0].serializeAttachment({...state,seat:0});
    this.schedule(state);
    if (host) ws.send("C"+arg.slice(2));
    else { const ready=this.ready?.(state) ?? (mixed?"P":"R"); live[0].send(ready); ws.send(ready); }
    return new Response(null,{status:101,webSocket:client});
  }
  webSocketMessage(ws,msg) {
    const cur=this.state(ws);
    const list=this.seats().filter(w=>this.state(w).id===cur.id);
    const other=list.find(w=>w!==ws);
    if (!list.includes(ws)) return;
    if (cur.until<=Date.now() || msg==="X" || !other) return this.finish(list,"X");
    if (typeof msg!=="string" || msg.length>33) return this.finish(list,"E");
    const save=()=>{for (const w of list) w.serializeAttachment({...cur,seat:this.state(w).seat});};
    if (msg==="B" && cur.phase==="paired") {
      let first=cur.seat;
      if (cur.mode==="J") {
        // Evolution changes the pet. Require separate confirmations.
        // The first confirmation cannot count twice, even after hibernation.
        if (cur.first===-1) { cur.first=cur.seat; save(); return; }
        if (cur.first===cur.seat) return;
        first=cur.first;
      }
      cur.phase="battle"; cur.first=first; cur.until=Date.now()+17500;
      save(); this.schedule(cur);
      for (const peer of list) peer.send(this.state(peer).seat===first?"S":"W");
      return;
    }
    if (cur.phase!=="battle") return this.finish(list,"E");
    if (msg==="B") return; // Crossed start buttons, including an in-flight B.
    if (msg==="A" && cur.turn===contactCount(cur.mode,cur.jogressGroup) && cur.seat===cur.first) return this.finish(list,"K");
    if (cur.seat!==(cur.first^(cur.turn&1)) || !validRecord(msg,cur.mode,cur.turn,cur.jogressGroup))
      return this.finish(list,"E");
    if (cur.mode==="8") {
      const role=Number.parseInt(msg.slice(21,23),16);
      if(!cur.turn)cur.copyFirst=role;
      else if(role!==(cur.copyFirst^(cur.turn&1)))return this.finish(list,"E");
    }
    if (cur.mode==="J" && cur.turn<2) {
      const edition=parseInt(msg.slice(13,15),16);
      const group=msg.slice(15,17)!=="00" || edition<3 ? 0 : edition<6 ? 1 : 2;
      if (!cur.turn) cur.jogressGroup=group;
      else if (group!==cur.jogressGroup) cur.jogressGroup=0;
    }
    cur.turn++; save(); other.send(msg);
  }
  webSocketClose(ws) {
    const id=this.state(ws)?.id;
    if (id) this.finish(this.seats().filter(w=>w!==ws && this.state(w).id===id),"X");
  }
  webSocketError(ws) { this.webSocketClose(ws); try {ws.close(1011);} catch {} }
  async alarm() {
    const live=this.seats();
    if (!live.length) return;
    const until=this.state(live[0]).until;
    if (until<=Date.now()) this.finish(live,"X");
    else await this.ctx.storage.setAlarm(until);
  }
}

// C = Plus Color. T = Hexagontchi using TMGC+COLOR. H = HEXAGONTCHI.
// X = iD / iD L using PLUS COLOR. Y = iD using HEXAGONTCHI.
// The cartridges still select and resolve the activity.
const pcListener=mode=>mode==="X" || mode==="Y";
const pcType=mode=>mode==="H" || mode==="Y" ? 0xad : 0x8d;
function pcTranslate(msg,from,to) {
  const toHexa=pcListener(from) && (to==="H" || to==="T");
  if(!toHexa && pcType(from)===pcType(to))return msg;
  // Work only on a verified frame in transit. Keep time and activity data.
  const d=Array.from({length:20},(_,i)=>parseInt(msg.slice(9+2*i,11+2*i),16));
  d[0]=pcType(to);
  if(toHexa){
    // Hexagontchi accepts name codes 00..6c. A-Z occupy e0..f9 on
    // English iD L and 01..1a on English Hexagontchi. 6c is padding.
    for(let i=5;i<10;i++){
      if(d[i]>=0xe0 && d[i]<=0xf9)d[i]-=0xdf;
      else if(d[i]>0x6c)d[i]=0x6c;
    }
    // TMGC+COLOR expects the Plus Color identifier on the reply only.
    if(to==="T" && d[1]===1 && d[11]===0x2a)d[11]=0;
  }
  d[19]=d.slice(0,19).reduce((a,b)=>a+b,0)&255;
  return msg.slice(0,9)+d.map(n=>n.toString(16).padStart(2,"0")).join("");
}
export class TamagotchiPlusColor extends BattleRoom {
  validSeat(arg) { return /^[HJ][CTHXY][0-9]{6}$/.test(arg); }
  matches(a,b) { return ["CC","CT","TC","HH","CX","XC","TX","XT","HX","XH","HY","YH"].includes(a+b); }
  webSocketMessage(ws,msg) {
    const cur=this.state(ws);
    const list=this.seats().filter(w=>this.state(w).id===cur.id);
    if (!list.includes(ws)) return;
    const other=list.find(w=>w!==ws);
    if (cur.until<=Date.now() || msg==="X" || !other) return this.finish(list,"X");
    const fail=()=>this.finish(list,"E");
    const save=()=>{for(const w of list)w.serializeAttachment({...cur,seat:this.state(w).seat});};
    if (msg==="B" && cur.phase==="paired") {
      // The Plus Color or Hexagontchi must make the first call.
      const first=pcListener(cur.mode)?1:pcListener(cur.guest)?0:cur.seat;
      Object.assign(cur,{phase:"link",first,until:Date.now()+30000,retries:0,ack:0});
      save(); this.schedule(cur);
      for(const w of list)w.send(this.state(w).seat===first?"S":"W");
      return;
    }
    if (cur.phase!=="link") return fail();
    if (msg==="B") return;
    if (cur.turn===6) {
      const flag=1<<cur.seat;
      if (msg!=="A" || (cur.ack&flag)) return fail();
      cur.ack|=flag;
      if (cur.ack===3) return this.finish(list,"K");
      save(); return;
    }
    if (cur.seat!==(cur.first^(cur.turn&1))) return fail();
    if (msg==="Y" && cur.turn===1 && cur.retries<4) {
      cur.retries++; cur.turn=0;
    } else {
      if (typeof msg!=="string" || msg.length!==49 || !/^F[0-9a-f]{48}$/.test(msg)) return fail();
      const t=parseInt(msg.slice(1,9),16);
      const byte=i=>parseInt(msg.slice(9+2*i,11+2*i),16);
      const op=byte(1);
      const from=cur.seat===0?cur.mode:cur.guest;
      const to=cur.seat===0?cur.guest:cur.mode;
      if (t>11000000 || (cur.last!==undefined && t<cur.last+150000) ||
          byte(0)!==pcType(from) ||
          (op!==cur.turn && !(cur.turn===2 && op===4))) return fail();
      let sum=0;
      for(let i=0;i<19;i++)sum+=byte(i);
      if ((sum&255)!==byte(19)) return fail();
      msg=pcTranslate(msg,from,to);
      cur.turn=op===3?6:op+1; cur.last=t;
    }
    save(); other.send(msg);
  }
}

// Timed IrDA bursts. U, guest millisecond (4 hex), then one nibble count
// and that many hex byte pairs for each millisecond, including quiet ones.
// Inspect only frame headers and the IrLAP frame check. Never store payloads.
export function idRecord(msg, state) {
  if(typeof msg!=="string" || msg.length<6 || msg.length>2432 ||
     !/^U[0-9a-f]+$/.test(msg) || state.turn>=4)return null;
  const start=parseInt(msg.slice(1,5),16);
  if(start>=30000 || (state.next!==undefined && start<state.next))return null;
  const expected=state.turn===0?3:state.turn===2?2:1;
  let at=5,ticks=0,frames=0,inside=false,escaped=false,fcs=65535,bytes=0,addr,ctrl,offer;
  while(at<msg.length){
    let count=parseInt(msg[at++],16);
    if(at+count*2>msg.length || (!ticks && !count) || ++ticks>700)return null;
    while(count--){
      let b=parseInt(msg.slice(at,at+2),16);at+=2;
      if(!inside){
        if(state.turn<4 && b===255)continue;
        if(b!==192)return null;
        fcs=65535;inside=true;bytes=0;offer=undefined;continue;
      }
      if(b===193){
        if(escaped || bytes<4 || fcs!==0xf0b8)return null;
        if(++frames===expected && at!==msg.length)return null;
        inside=false;continue;
      }
      if(b===192)return null;
      if(escaped){b^=32;escaped=false;}
      else if(b===125){escaped=true;continue;}
      if(!bytes)addr=b;
      if(bytes===1)ctrl=b;
      if(bytes===10)offer=b;
      if(++bytes>1032)return null;
      fcs^=b;
      for(let i=0;i<8;i++)fcs=fcs&1?(fcs>>>1)^0x8408:fcs>>>1;
    }
  }
  if(inside || frames!==expected || start+ticks>30000)return null;
  // SNRM carries the session address after the two device IDs. Keep
  // just that byte, validate UA, then bind both directions until close.
  if(ctrl===0x53)return null;
  if(state.turn===2){
    if(addr!==255 || ctrl!==0x93 || bytes<13 || (offer&1) || offer===254)return null;
    return {next:start+ticks+5,address:offer};
  }
  if(state.turn===3 && (addr!==state.address || ctrl!==0x73 || bytes<12))return null;
  return {next:start+ticks+5};
}

// One binary message carries consecutive native frames from one sender.
// Only lengths, phase and block number survive hibernation. Flow-control
// replies belong to the two local IrLAP links and never cross the network.
function idBlock(msg,cur,seat){
  if(!(msg instanceof ArrayBuffer) || msg.byteLength<8 || msg.byteLength>3584 || cur.block>=255)return false;
  const b=new Uint8Array(msg);
  if(b[0]!==0x89 || b[1]!==cur.block)return false;
  let at=2;
  const side=["ok","read","bye-ok","ua"].includes(cur.stage)?1:0;
  if(seat!==(cur.first^side))return false;
  while(at<b.length){
    if(at+2>b.length)return false;
    const n=b[at]*256+b[at+1];at+=2;
    if(n<4 || n>509 || at+n>b.length)return false;
    const d=b.subarray(at,at+n);at+=n;
    if(cur.address===undefined || d[0]!==cur.address+1-side)return false;
    let fcs=65535;
    for(const byte of d){
      fcs^=byte;
      for(let i=0;i<8;i++)fcs=fcs&1?(fcs>>>1)^0x8408:fcs>>>1;
    }
    if(fcs!==0xf0b8)return false;
    if(cur.stage==="disc" || cur.stage==="ua"){
      if(side ? n!==12 || d[1]!==0x73 : n!==4 || d[1]!==0x53)return false;
      cur.stage=side?"done":"ua";cur.complete=!!side;
    }else{
      if(n<10 || (d[1]&17)!==16 || d[2]!==3-side || d[3]!==2+side || d[4]!==1 ||
         d[6]*256+d[7]!==n-7)return false;
      const op=d[5];
      switch(cur.stage){
        case "put":
          if(n!==36 || op!==2 || d[29]!==195 || d[30] || d[31])return false;
          cur.length=d[32]*256+d[33];
          if(!cur.length)return false;
          cur.total=0;cur.stage="write";break;
        case "write":case "read":{
          const last=op===(side?160:130);
          if(n<13 || (!last && (n!==509 || op!==(side?144:2))) ||
             d[8]!== (last?73:72) || d[9]*256+d[10]!==n-10)return false;
          cur.total+=n-13;
          if(cur.total>65535 || (!side && cur.total>cur.length))return false;
          if(!last)break;
          if(!side && cur.total!==cur.length)return false;
          cur.stage=side?(++cur.objects===2?"bye":"put"):"ok";
          break;
        }
        case "ok":case "bye-ok":
          if(n!==10 || op!==160)return false;
          cur.stage=cur.stage==="ok"?"get":"disc";break;
        case "get":
          if(n!==31 || op!==131)return false;
          cur.total=0;cur.stage="read";break;
        case "bye":
          if(n!==10 || op!==129)return false;
          cur.stage="bye-ok";break;
        default:return false;
      }
    }
    if(at<b.length && cur.stage!=="write" && cur.stage!=="read")return false;
  }
  cur.block++;return true;
}

// I = iD, V = iD L set to iD. Two iD L games need the native iD L menu.
export class TamagotchiId extends BattleRoom {
  validSeat(arg){return /^[HJ][IVLGRFMUB][0-9]{6}$/.test(arg);}
  matches(a,b){return ["II","IV","VI","LL","GR","RG","FF","MM","UL","LU","BM","MB"].includes(a+b);}
  webSocketMessage(ws,msg){
    const cur=this.state(ws);
    const list=this.seats().filter(w=>this.state(w).id===cur.id);
    if(!list.includes(ws))return;
    const other=list.find(w=>w!==ws);
    if(cur.until<=Date.now() || msg==="X" || !other)return this.finish(list,"X");
    const fail=()=>this.finish(list,"E");
    const save=()=>{for(const w of list)w.serializeAttachment({...cur,seat:this.state(w).seat});};
    if(cur.phase==="paired" && msg==="B"){
      if(cur.mixed){
        cur.ready=(cur.ready||0)|(1<<cur.seat);
        save();
        if(cur.ready!==3)return;
      }
      const first=cur.mixed?0:cur.seat;
      Object.assign(cur,{phase:"stream",first,until:Date.now()+150000,ack:0,
                         stage:"put",block:0,objects:0});
      save();this.schedule(cur);
      for(const w of list)w.send(this.state(w).seat===first?"s":"w");
      return;
    }
    if(cur.phase!=="stream")return fail();
    if(msg==="B" && !cur.turn)return;
    if(cur.complete){
      const flag=1<<cur.seat;
      if(msg!=="A" || (cur.ack&flag))return fail();
      cur.ack|=flag;
      if(cur.ack===3)return this.finish(list,"K");
      save();return;
    }
    if(cur.turn<4){
      if(cur.seat!==(cur.first^(cur.turn&1)))return fail();
      const rec=idRecord(msg,cur);
      if(!rec)return fail();
      if(cur.turn===2)cur.address=rec.address;
      cur.next=rec.next;cur.turn++;
    }else if(!idBlock(msg,cur,cur.seat))return fail();
    save();other.send(msg);
  }
}

// One namespace for all P's pins. Two-player activities reuse the
// existing IrLAP validator. Neither ROM runs until both players confirm.
// Seat 0 initiates, so the VISIT host receives the visitor.
class PsPair extends TamagotchiId {
  validSeat(arg){return /^[HJ][SNAOQ][0-9]{6}$/.test(arg);}
  matches(a,b){return ["SN","NS","AA","OO","QQ"].includes(a+b);}
  webSocketMessage(ws,msg){
    const cur=this.state(ws);
    if(cur.phase!=="paired" || msg!=="B")return super.webSocketMessage(ws,msg);
    const pair=this.seats().filter(w=>this.state(w).id===cur.id);
    if(!pair.includes(ws))return;
    if(pair.length!==2 || cur.until<=Date.now())return this.finish(pair,"X");
    const ready=(cur.ready||0)|(1<<cur.seat);
    for(const w of pair)w.serializeAttachment({...this.state(w),ready});
    if(ready===3)super.webSocketMessage(pair.find(w=>!this.state(w).seat),"B");
  }
}

// P's PLAY: seat zero invites 1..3 friends. Attachments contain only room
// bookkeeping (including offsets). Pet records are forwarded, never stored.
export class TamagotchiPs extends BattleRoom {
  fetch(req){
    const arg=req.headers.get("X-Seat")||"";
    if(/^[HJ][SNAOQ]/.test(arg))return new PsPair(this.ctx).fetch(req);
    if(!/^(H[234]|JW)[0-9]{6}$/.test(arg))return reject(400);
    let live=this.seats();
    const now=Date.now(),host=arg[0]==="H";
    if(live.length && this.state(live[0]).until<=now){
      this.finish(live,"X");live=[];
    }
    if(host && live.length)return reject(409);
    const cur=host?{id:crypto.randomUUID(),total:Number(arg[1]),phase:"lobby",
      until:now+120000,joined:0}:live.length?this.state(live[0]):null;
    if(!cur || cur.phase!=="lobby" || cur.joined!==live.length || live.length>=cur.total)return reject(404);
    const [client,ws]=Object.values(new WebSocketPair());
    this.ctx.acceptWebSocket(ws);
    ws.serializeAttachment({...cur,seat:cur.joined++});
    live.push(ws);
    if(cur.joined===cur.total){cur.phase="ready";cur.until=now+45000;}
    if(host)ws.send("C"+arg.slice(2));
    for(const w of live){
      const seat=this.state(w).seat;
      w.serializeAttachment({...cur,seat});
      w.send("L"+seat+cur.joined+cur.total);
    }
    this.schedule(cur);
    return new Response(null,{status:101,webSocket:client});
  }
  webSocketMessage(ws,msg){
    const cur=this.state(ws);
    const list=this.seats().filter(w=>this.state(w).id===cur.id);
    if(!list.includes(ws))return;
    if(cur.mode)return new PsPair(this.ctx).webSocketMessage(ws,msg);
    if(cur.until<=Date.now() || msg==="X" || list.length!==cur.joined)return this.finish(list,"X");
    const fail=()=>this.finish(list,"E");
    const save=()=>{for(const w of list)w.serializeAttachment({...cur,seat:this.state(w).seat});};
    const me=cur.seat,bit=1<<me,all=(1<<cur.total)-1,guests=all-1;
    if(cur.phase==="ready" && me===0 && msg==="B"){
      Object.assign(cur,{phase:"discover",seen:0,acks:0,offset:[0,0,0,0],until:Date.now()+180000});
      save();this.schedule(cur);
      for(const w of list)w.send("S"+this.state(w).seat+cur.total);
      return;
    }
    if(cur.phase==="ack" || (cur.phase==="end" && msg==="A" && (cur.seen&bit))){
      if(msg!=="A" || cur.acks&bit)return fail();
      cur.acks|=bit;
      if(cur.acks===all)return this.finish(list,"K");
      save();return;
    }
    if(!(msg instanceof ArrayBuffer) || msg.byteLength<5 || msg.byteLength>1908)return fail();
    const b=new Uint8Array(msg),[kind,seat,off,last]=b,len=b.length-4;
    const cmd=String.fromCharCode(kind),single=!off && last===1;
    if(seat>=cur.total || last>1)return fail();
    let dest=me?1:guests;
    switch(cur.phase){
      case "discover":
        if(cmd!=="D" || !me || seat!==me || !single || len!==7 || cur.seen&bit)return fail();
        cur.seen|=bit;
        if(cur.seen===guests){cur.phase="invite";cur.seen=0;}
        break;
      case "invite":
        if(cmd!=="I" || me || seat || !single || len!==36 || (b[4]!==1 && b[4]!==2) ||
            b[5] || b[6] || b[7])return fail();
        cur.game=b[4];cur.phase="upload";break;
      case "upload":
      case "group":{
        const upload=cur.phase==="upload";
        if(cmd!==(upload?"U":"V") || upload!==!!me || seat!==me || cur.seen&bit ||
            off!==cur.offset[me] || len%476 || (!last && len!==1904))return fail();
        const next=off+len/476;
        if(next>(upload?72:144))return fail();
        cur.offset[me]=next;
        if(last)cur.seen|=bit;
        if(cur.seen===(upload?guests:1)){cur.phase=upload?"group":"end";cur.seen=0;}
        break;
      }
      case "end":
        if(cmd!=="Z" || me || !seat || !single || len!==17 || cur.seen&(1<<seat) ||
           b[5]!==cur.game || b[13]!==cur.total-1 || !b[14] || b[14]>=cur.total)return fail();
        dest=1<<seat;cur.seen|=dest;
        if(cur.seen===guests){cur.phase="ack";cur.seen=0;}
        break;
      default:return fail();
    }
    save();
    for(const w of list)if(dest&(1<<this.state(w).seat))w.send(msg);
  }
}

// "r" receives at home. Marriage requires the two native choices (a/m).
// Only two V clients can reserve their room for Dress Up. No toy records
// survive the first contact. The two temporary tickets are role-specific.
export class Tamagotchi4U extends BattleRoom {
  validSeat(arg){return /^[HJ][rgdsxaplmn][0-9]{6}$/.test(arg);}
  matches(a,b){
    return (a==="n" && b==="n") || ["gr","dr","sl","xr","am","pr"].some(pair=>pair===a+b || pair===b+a);
  }
  ready(state){return state.mode==="n" ? "P" : "R"+state.mode+state.guest;}
  async fetch(req){
    const arg=req.headers.get("X-Seat")||"";
    const returning=/^Z[sl][0-9]{6}$/.test(arg);
    if(!returning && !this.validSeat(arg))return reject(400);
    const follow=req.headers.get("X-Follow")==="1";
    const db=this.ctx.storage;
    let hold=await db.get("dress");
    const now=Date.now();
    if(hold && hold.until<=now){await db.delete("dress");hold=null;}
    if(!returning){
      // R99 binds the two sockets by room number only. Keep the old
      // handshake for existing firmware. Never convert a live old room.
      const neutral=arg[1]==="n";
      if(neutral && !follow)return reject(400);
      if(neutral && arg[0]==="J"){
        const host=this.stateOfHost();
        if(this.seats().length>1)return reject(409);
        if(hold)return reject(409);
        if(!host)return reject(404);
        if(host.until<=now)return reject(410);
        if(host.phase!=="wait")return reject(409);
        if(host.mode!=="n")return reject(412);
      }
      if(hold)return reject(arg[0]==="H"?409:404);
      const both=follow && (arg[0]==="H" || this.stateOfHost()?.follow===true);
      const response=super.fetch(req);
      if(response.status===101 && both){
        for(const w of this.seats()){
          const st={...this.state(w),follow:true};
          if(neutral && st.phase==="wait"){st.until=now+180000;this.schedule(st);}
          w.serializeAttachment(st);
        }
      }
      return response;
    }
    const key=req.headers.get("X-Return")||"";
    if(!follow || !/^[0-9a-f]{32}$/.test(key))return reject(400);
    const mode=arg[1],peer=mode==="s"?"l":"s";
    const live=this.seats();
    let state;
    if(hold && !live.length && hold[mode]===key){
      // Move the remaining ticket into the waiting socket's attachment.
      // Disconnecting, cancelling or timing out invalidates both tickets.
      await db.delete("dress");
      state={phase:"resume",id:crypto.randomUUID(),mode,until:hold.until,key:hold[peer]};
    }else{
      const prev=live.length===1?this.state(live[0]):null;
      if(!prev || prev.phase!=="resume" || prev.until<=now ||
         prev.mode!==peer || prev.key!==key)return reject(404);
      state={phase:"transfer",id:prev.id,mode:peer,guest:mode,activity:4,
             turn:0,first:mode==="s"?1:0,left:0,done:0,until:now+140000};
    }
    const [client,ws]=Object.values(new WebSocketPair());
    this.ctx.acceptWebSocket(ws);
    ws.serializeAttachment({...state,seat:live.length});
    if(live.length){
      live[0].serializeAttachment({...state,seat:0});
      live[0].send(state.first?"W":"S");
      ws.send(state.first?"S":"W");
    }
    this.schedule(state);
    return new Response(null,{status:101,webSocket:client});
  }
  stateOfHost(){
    const live=this.seats();
    return live.length===1?this.state(live[0]):null;
  }
  async reserve(list,first){
    const ticket=()=>crypto.randomUUID().replaceAll("-","");
    const db=this.ctx.storage;
    const hold={s:ticket(),l:ticket(),until:Date.now()+240000};
    try{
      await Promise.all([db.put("dress",hold),db.setAlarm(hold.until)]);
    }catch{
      return this.finish(list,"E");
    }
    for(const w of list)this.finish([w],"K"+(this.state(w).seat===first?hold.s:hold.l));
  }
  async alarm(){
    const db=this.ctx.storage;
    const hold=await db.get("dress");
    if(hold && hold.until>Date.now())return db.setAlarm(hold.until);
    if(hold)await db.delete("dress");
    await super.alarm();
  }
  webSocketMessage(ws,msg){
    const cur=this.state(ws);
    if(!cur || ws.readyState!==1)return;
    const list=this.seats().filter(w=>this.state(w).id===cur.id);
    const other=list.find(w=>w!==ws);
    if(!other || cur.until<=Date.now() || msg==="X")return this.finish(list,"X");
    const save=()=>{for(const w of list)w.serializeAttachment({...cur,seat:this.state(w).seat});};
    const fail=()=>this.finish(list,"E");
    if(cur.phase==="paired" && cur.mode==="n"){
      if(typeof msg!=="string" || !/^P[rgdsxaplm]$/.test(msg))return fail();
      const key=cur.seat?"guestOffer":"hostOffer";
      if(cur[key])return fail();
      cur[key]=msg[1];
      if(!cur.hostOffer || !cur.guestOffer){save();return;}
      const a=cur.hostOffer,b=cur.guestOffer;
      // Both games can be at their own TOUCH prompt. Only a matching
      // action may change the joining toy's role, before dual consent.
      cur.mode=a;
      cur.guest=a===b && "gdxp".includes(a)?"r":b;
      if(!this.matches(cur.mode,cur.guest)){
        const why=a==="r" && b==="r"?"N":a===b && "am".includes(a)?"Y":"M";
        return this.finish(list,why);
      }
      delete cur.hostOffer;delete cur.guestOffer;
      cur.until=Date.now()+60000;
      save();this.schedule(cur);
      for(const w of list)w.send(this.ready(cur));
      return;
    }
    if(cur.phase==="paired" && msg==="B"){
      cur.confirm=(cur.confirm||0)|(1<<cur.seat);
      if(cur.confirm!==3)return save();
      cur.first="gdsxap".includes(cur.mode)?0:1;
      cur.activity=2+"gdsxap".indexOf(cur.first?cur.guest:cur.mode);
      cur.phase="transfer";cur.until=Date.now()+140000;
      cur.left=0;cur.done=0;
      save();this.schedule(cur);
      for(const w of list)w.send(this.state(w).seat===cur.first?"S":"W");
      return;
    }
    if(cur.phase!=="transfer")return fail();
    const end=cur.activity===2?2:6;
    if(msg==="A" && cur.turn===end && !cur.left){
      cur.done|=1<<cur.seat;
      if(cur.done!==3)return save();
      if(cur.activity===3 && cur.follow){
        cur.phase="holding";save();
        return this.reserve(list,cur.first);
      }
      return this.finish(list,"K");
    }
    if(cur.turn>=end || cur.seat!==(cur.first^(cur.turn&1)) ||
       !(msg instanceof ArrayBuffer) || !msg.byteLength || msg.byteLength>2048)return fail();
    if(!cur.left){
      if(msg.byteLength<100)return fail();
      const v=new DataView(msg);
      const size=v.getUint32(0,true)+4;
      const op=cur.activity===2?0xa0+cur.turn:
        [0,1,({3:32,4:34,5:36,6:40,7:38})[cur.activity],null,144,145][cur.turn===3?2:cur.turn]+(cur.turn===3?1:0);
      if(size<262 || size>49152 || (cur.activity===2?size!==364:
         (cur.turn<2 || cur.turn>3) && size!==262) ||
         v.getUint32(4)!==0x54414d41 || v.getUint16(8)!==0x474f ||
         v.getUint32(76,true)!==size-4 || v.getUint8(80)!==cur.activity ||
         v.getUint8(98)!==op)return fail();
      cur.left=size;
    }
    if(msg.byteLength!==Math.min(2048,cur.left))return fail();
    cur.left-=msg.byteLength;
    if(!cur.left)cur.turn++;
    save();other.send(msg);
  }
}

// Native T18 UART. Both people must confirm the selected activities. A
// travel invitation initiates discovery even when the visitor made the room.
export class TamagotchiMeets extends BattleRoom {
  validSeat(arg){return /^[HJ]Z[0-9]{6}$/.test(arg);}
  validStart(msg){return /^B[PGRMIVT]$/.test(msg);}
  firstSeat(a,b){
    if(!["PP","GR","RG","MM","IV","VI","TT"].includes(a+b))return -1;
    return b==="I"?1:0;
  }
  webSocketMessage(ws,msg){
    const cur=this.state(ws);
    const list=this.seats().filter(w=>this.state(w).id===cur.id);
    if(!list.includes(ws))return;
    const other=list.find(w=>w!==ws);
    const abort=()=>this.finish(list,"E");
    if(!other || cur.until<=Date.now() || msg==="X")return this.finish(list,"X");
    const save=()=>{for(const w of list)w.serializeAttachment({...cur,seat:this.state(w).seat});};
    if(cur.phase==="paired"){
      if(typeof msg!=="string" || !this.validStart(msg))return abort();
      const key=cur.seat?"b":"a";
      if(cur[key])return abort();
      cur[key]=msg[1];
      if(!cur.a || !cur.b){save();return;}
      cur.first=cur.next=this.firstSeat(cur.a,cur.b);
      if(cur.first<0)return this.finish(list,"M");
      cur.phase="data";cur.until=Date.now()+120000;cur.bytes=0;
      save();this.schedule(cur);
      for(const w of list)w.send(this.state(w).seat===cur.first?"S":"W");
      return;
    }
    if(cur.phase==="ack"){
      const bit=1<<cur.seat;
      if(msg!=="A" || (cur.ack&bit))return abort();
      cur.ack|=bit;
      if(cur.ack===3)return this.finish(list,"K");
      save();return;
    }
    if(cur.seat!==cur.next || !(msg instanceof ArrayBuffer) ||
       msg.byteLength<7 || msg.byteLength>4096 || ++cur.turn>1024 ||
       (cur.bytes+=msg.byteLength)>524288)return abort();
    const p=new Uint8Array(msg),type=p[0],primary=cur.seat===cur.first;
    if(type>3 || p[p.length-1]!==0xc1)return abort();
    let i=1;
    while(i<11 && p[i]===255)i++;
    if(p[i]!==0xc0 || (p[i+1]!== (primary?5:4) && !(i===11 && p[i+1]===(primary?255:254))))return abort();
    if(cur.phase==="disc"){
      if(type!==3 || primary || i!==1 || p[3]!==0x73)return abort();
      cur.phase="ack";cur.ack=0;
    }else if(cur.phase==="data"){
      if(type===3 || (type===1 && p.length<512))return abort();
      if(type===2){
        if(!primary || cur.turn<16 || p.length!==7 || p[3]!==0x53)return abort();
        cur.phase="disc";
      }
    }else return abort();
    if(type!==1)cur.next^=1;
    save();other.send(msg);
  }
}

// Separate PIN space. The room creator need not be the IrLAP primary.
// L/D are the native Meets M!X menu. Anniversary Gift's special present
// starts discovery too, and explicitly requires a peer M!X item receiver.
export class TamagotchiMix extends TamagotchiMeets {
  validSeat(arg){return /^[HJ]K[0-9]{6}$/.test(arg);}
  validStart(msg){return /^B[pgrmfsLD]$/.test(msg);}
  firstSeat(a,b){
    if(!["pp","ff","mm","gr","rg","sr","rs","Lp","pL","Dg","gD"].includes(a+b))return -1;
    return "LDs".includes(b)?1:0;
  }
}
