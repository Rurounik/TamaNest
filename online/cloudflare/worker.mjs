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
    if (url.pathname !== "/battle") return reject(404);
    if (req.headers.get("Upgrade")?.toLowerCase() !== "websocket") return reject(426);
    const cmd = req.headers.get("X-TamaNest") || "";
    if (!route.test(cmd)) return reject(400);
    const key = req.headers.get("CF-Connecting-IP") || "unknown";
    if (!(await env.ATTEMPTS.limit({key})).success) return reject(429);
    const host = cmd[0] === "H";
    for (let attempt=0; attempt<3; attempt++) {
      const code = host ? pin() : cmd.slice(2);
      const stub = env.ROOMS.get(env.ROOMS.idFromName("dp1-"+code));
      const res = await stub.fetch("https://room/battle", {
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
  fetch(req) {
    const arg=req.headers.get("X-Seat")||"";
    if (!/^[HJ][DP][0-9]{6}$/.test(arg)) return reject(400);
    let live=this.seats();
    const now=Date.now();
    if (live.length && this.state(live[0]).until<=now) {
      this.finish(live,"X"); live=[];
    }
    const host=arg[0]==="H", mode=arg[1];
    if (host && live.length) return reject(409);
    const prev=live.length===1 ? this.state(live[0]) : null;
    if (!host && (!prev || prev.phase!=="wait" || prev.mode!==mode || prev.seat!==0)) return reject(404);
    const [client,ws]=Object.values(new WebSocketPair());
    this.ctx.acceptWebSocket(ws);
    const state={id:host?crypto.randomUUID():prev.id,mode,phase:host?"wait":"paired",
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
