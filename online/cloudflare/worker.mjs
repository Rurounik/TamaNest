// SPDX-License-Identifier: GPL-3.0-or-later
// No device IDs, external database, secrets or access to the Vault.
// Route the upgrade itself. Never put the room code in a URL or an event log.
const reject = status => new Response(null, {status, headers:{"Cache-Control":"no-store"}});
const route = /^H[DP]$|^J[DP][0-9]{6}$/;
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
      return new Response("TamaNest R88 iD and iD L v1\n", {headers:{"Cache-Control":"no-store"}});
    }
    const id = url.pathname === "/id";
    const plus = url.pathname === "/plus-color";
    if (!plus && !id && url.pathname !== "/battle") return reject(404);
    if (req.headers.get("Upgrade")?.toLowerCase() !== "websocket") return reject(426);
    const cmd = req.headers.get("X-TamaNest") || "";
    if (!(id ? /^H[IVLGRFM]$|^J[IVLGRFM][0-9]{6}$/ : plus ? /^H[CTH]$|^J[CTH][0-9]{6}$/ : route).test(cmd)) return reject(400);
    const key = req.headers.get("CF-Connecting-IP") || "unknown";
    const limiter = id ? env.ID_ATTEMPTS : plus ? env.PLUS_ATTEMPTS : env.ATTEMPTS;
    const rooms = id ? env.ID_ROOMS : plus ? env.PLUS_COLOR : env.ROOMS;
    if (!(await limiter.limit({key})).success) return reject(429);
    const host = cmd[0] === "H";
    for (let attempt=0; attempt<3; attempt++) {
      const code = host ? pin() : cmd.slice(2);
      const stub = rooms.get(rooms.idFromName((id?"id1-":plus?"pc1-":"dp1-")+code));
      const res = await stub.fetch("https://room"+url.pathname, {
        headers: {Upgrade:"websocket", "X-Seat":cmd.slice(0,2)+code}
      });
      if (!host || res.status !== 409) return res;
    }
    return reject(503);
  }
};

export function validRecord(s, mode, turn) {
  if (typeof s !== "string" || s.length !== 33 || !/^F[0-9a-f]{32}$/.test(s) ||
      turn<0 || turn>=4 || !s.startsWith(mode==="D"?"F4447434c":"F44477044")) return false;
  const word = i => parseInt(s.slice(i+2,i+4)+s.slice(i,i+2),16);
  if (word(9) !== turn+(mode==="D"?0:16)) return false;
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
  validSeat(arg) { return /^[HJ][DP][0-9]{6}$/.test(arg); }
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
    const state={id:host?crypto.randomUUID():prev.id,mode:host?mode:prev.mode,phase:host?"wait":"paired",
                 turn:0,first:-1,until:now+(host?90000:32000)};
    ws.serializeAttachment({...state,seat:host?0:1});
    if (!host) live[0].serializeAttachment({...state,seat:0});
    this.schedule(state);
    if (host) ws.send("C"+arg.slice(2));
    else { live[0].send("R"); ws.send("R"); }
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
      cur.phase="battle"; cur.first=cur.seat; cur.until=Date.now()+17500;
      save(); this.schedule(cur);
      other.send("W"); ws.send("S"); return;
    }
    if (cur.phase!=="battle") return this.finish(list,"E");
    if (msg==="B") return; // Crossed start buttons, including an in-flight B.
    if (msg==="A" && cur.turn===4 && cur.seat===cur.first) return this.finish(list,"K");
    if (cur.seat!==(cur.first^(cur.turn&1)) || !validRecord(msg,cur.mode,cur.turn))
      return this.finish(list,"E");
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
// The two cartridges, rather than the relay, select and resolve the activity.
export class TamagotchiPlusColor extends BattleRoom {
  validSeat(arg) { return /^[HJ][CTH][0-9]{6}$/.test(arg); }
  matches(a,b) { return ["CC","CT","TC","HH"].includes(a+b); }
  webSocketMessage(ws,msg) {
    const cur=this.state(ws);
    const list=this.seats().filter(w=>this.state(w).id===cur.id);
    if (!list.includes(ws)) return;
    const other=list.find(w=>w!==ws);
    if (cur.until<=Date.now() || msg==="X" || !other) return this.finish(list,"X");
    const fail=()=>this.finish(list,"E");
    const save=()=>{for(const w of list)w.serializeAttachment({...cur,seat:this.state(w).seat});};
    if (msg==="B" && cur.phase==="paired") {
      Object.assign(cur,{phase:"link",first:cur.seat,until:Date.now()+30000,retries:0,ack:0});
      save(); this.schedule(cur);
      other.send("W"); ws.send("S"); return;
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
      if (t>11000000 || (cur.last!==undefined && t<cur.last+150000) ||
          byte(0)!==(cur.mode==="H"?0xad:0x8d) ||
          (op!==cur.turn && !(cur.turn===2 && op===4))) return fail();
      let sum=0;
      for(let i=0;i<19;i++)sum+=byte(i);
      if ((sum&255)!==byte(19)) return fail();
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
     !/^U[0-9a-f]+$/.test(msg) || state.turn>=768)return null;
  const start=parseInt(msg.slice(1,5),16);
  if(start>=30000 || (state.next!==undefined && start<state.next))return null;
  const expected=state.turn===0?3:state.turn===2?2:1;
  let at=5,ticks=0,frames=0,inside=false,escaped=false,fcs=65535,bytes=0,addr,ctrl;
  while(at<msg.length){
    let count=parseInt(msg[at++],16);
    if(at+count*2>msg.length || (!ticks && !count) || ++ticks>700)return null;
    while(count--){
      let b=parseInt(msg.slice(at,at+2),16);at+=2;
      if(!inside){
        if(state.turn<4 && b===255)continue;
        if(b!==192)return null;
        fcs=65535;inside=true;bytes=0;continue;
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
      if(++bytes>1032)return null;
      fcs^=b;
      for(let i=0;i<8;i++)fcs=fcs&1?(fcs>>>1)^0x8408:fcs>>>1;
    }
  }
  if(inside || frames!==expected || start+ticks>30000)return null;
  const disc=addr===5 && ctrl===0x53;
  if(disc && (state.turn<16 || bytes!==4))return null;
  if(state.disc && (addr!==4 || ctrl!==0x73 || bytes!==12))return null;
  return {next:start+ticks+5,disc,complete:!!state.disc};
}

// I = iD, V = iD L set to iD. The other codes are native iD L activities.
export class TamagotchiId extends BattleRoom {
  validSeat(arg){return /^[HJ][IVLGRFM][0-9]{6}$/.test(arg);}
  matches(a,b){return ["II","IV","VI","VV","LL","GR","RG","FF","MM"].includes(a+b);}
  webSocketMessage(ws,msg){
    const cur=this.state(ws);
    const list=this.seats().filter(w=>this.state(w).id===cur.id);
    if(!list.includes(ws))return;
    const other=list.find(w=>w!==ws);
    if(cur.until<=Date.now() || msg==="X" || !other)return this.finish(list,"X");
    const fail=()=>this.finish(list,"E");
    const save=()=>{for(const w of list)w.serializeAttachment({...cur,seat:this.state(w).seat});};
    if(cur.phase==="paired" && msg==="B"){
      Object.assign(cur,{phase:"uart",first:cur.seat,until:Date.now()+150000,ack:0});
      save();this.schedule(cur);
      other.send("W");ws.send("S");return;
    }
    if(cur.phase!=="uart")return fail();
    if(msg==="B" && !cur.turn)return;
    if(cur.complete){
      const flag=1<<cur.seat;
      if(msg!=="A" || (cur.ack&flag))return fail();
      cur.ack|=flag;
      if(cur.ack===3)return this.finish(list,"K");
      save();return;
    }
    if(cur.seat!==(cur.first^(cur.turn&1)))return fail();
    const rec=idRecord(msg,cur);
    if(!rec)return fail();
    Object.assign(cur,rec);cur.turn++;
    save();other.send(msg);
  }
}
