// R84 HTTPS adapter. Only the two existing room roles access tn83_wire.
// A fresh bearer capability per seat travels only inside the TLS body.
// It is unrelated to the room code, the device or the Vault account.
export function validFrame(hex:string, mode:string, turn:number) {
  if (!/^[0-9a-f]{32}$/.test(hex) || turn<0 || turn>=4) return false;
  const b = Uint8Array.from(hex.match(/../g)!, x=>parseInt(x,16));
  const v = new DataView(b.buffer);
  let sum = 0;
  for(let i=0;i<14;i+=2) sum+=v.getUint16(i,true);
  return (sum&65535)===v.getUint16(14,true) && hex.startsWith(mode==="D"?"4447434c":"44477044")
    && v.getUint16(4,true)===turn+(mode==="D"?0:16);
}
type Status={err?:string,paired:boolean,first:boolean|null,frames:string[],done:boolean};
const reply=(body:string,status=200)=>new Response(body,{
  status,headers:{"Cache-Control":"private, no-store","Content-Type":"text/plain"}
});
async function digest(data:string) {
  const d=await crypto.subtle.digest("SHA-256",new TextEncoder().encode(data));
  return [...new Uint8Array(d,0,16)].map(n=>n.toString(16).padStart(2,"0")).join("");
}
function snapshot(s:Status) {
  if(s.err)return reply(s.err);
  if(s.done)return reply("K");
  if(!s.paired)return reply(".");
  if(s.first===null)return reply("R");
  return reply((s.first?"S":"W")+s.frames.join(""));
}
export async function handle(req:Request) {
  if(req.method!=="POST")return reply("E",405);
  const length=Number(req.headers.get("content-length"));
  if(!Number.isInteger(length)||length<2||length>65)return reply("E",400);
  const raw=await req.text();
  if(raw.length!==length)return reply("E",400);
  const open=/^(H[DP]|J[DP][0-9]{6})$/.test(raw);
  if(!open && !/^[0-9a-f]{32}([?BAX]|F[0-9a-f]{32})$/.test(raw))return reply("E",400);
  const key=Deno.env.get("SUPABASE_SERVICE_ROLE_KEY");
  if(!key)return reply("E",503);
  const uri=Deno.env.get("SUPABASE_URL")+"/rest/v1/rpc/tn83_wire";
  const token=open?crypto.randomUUID().replaceAll("-",""):raw.slice(0,32);
  const sid=await digest("tn84 seat "+token);
  const origin=req.headers.get("cf-connecting-ip") || req.headers.get("x-forwarded-for")?.split(",").pop()?.trim() || "unknown";
  const gate=open?await digest(key.slice(-24)+origin.slice(0,64)):"";
  async function db(op:string,val=""):Promise<Status> {
    const r=await fetch(uri,{method:"POST",signal:AbortSignal.timeout(4500),
      headers:{apikey:key,Authorization:"Bearer "+key,"Content-Type":"application/json"},
      body:JSON.stringify({op,sid,val,gate})});
    if(!r.ok){await r.body?.cancel();throw Error("room service");}
    return await r.json();
  }
  if(open){
    const host=raw[0]==="H";
    const pin=host?String(crypto.getRandomValues(new Uint32Array(1))[0]%1000000).padStart(6,"0"):raw.slice(2);
    const result=await db(raw[0],raw[1]+pin);
    if(result.err)return reply(result.err);
    return reply((host?"C"+pin:"R")+token);
  }
  const op=raw[32];
  if(op!=="F")return snapshot(await db(op));
  const hex=raw.slice(33);
  const mode=hex.startsWith("4447434c")?"D":"P";
  const turn=parseInt(hex.slice(8,10),16)-(mode==="P"?16:0);
  if(!validFrame(hex,mode,turn))return reply("E");
  const s=await db("F",hex);
  if(s.err==="E"){
    // A dropped response after a successful write must not append twice.
    const old=await db("?");
    if(!old.err && old.first===(turn%2===0) && old.frames[turn]===hex)return snapshot(old);
  }
  return snapshot(s);
}
if(typeof Deno!=="undefined")Deno.serve((req:Request)=>handle(req).catch(()=>reply("E",503)));
