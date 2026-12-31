// TamaNest R83. Keep the two capabilities bound to their server-side sockets.
// No VPGH1 credentials, custody transfers, save data or pet statistics.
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
type RequestDB=(op:string,val?:string)=>Promise<Status>;
export function session(socket:WebSocket,db:RequestDB){
  let mode="",phase=0,cursor=0,first=false,busy=false,closed=false,registered=false;
  let inbox:string[]=[];
  let timer=0;
  const born=Date.now();
  let deadline=born+10000;
  const send=(s:string)=>{ if(!closed && socket.readyState===1)socket.send(s); };
  function stop(msg=""){
    if(closed)return;
    if(msg)send(msg);
    closed=true;
    clearTimeout(timer);
    try{socket.close(1000);}catch{}
    if(registered && msg!=="K")void db("X").catch(()=>{});
  }
  async function step(){
    if(busy || closed)return;
    busy=true; clearTimeout(timer);
    try{
      if(Date.now()>deadline || Date.now()-born>139000)return stop("X");
      const s=inbox.shift()||"";
      let state:Status;
      if(!phase){
        if(!s)return;
        if(!/^(H[DP]|J[DP][0-9]{6})$/.test(s))return stop("E");
        mode=s[1];
        const host=s[0]==="H";
        let pin=s.slice(2);
        if(host)pin=String(crypto.getRandomValues(new Uint32Array(1))[0]%1000000).padStart(6,"0");
        state=await db(s[0],mode+pin);
        if(state.err)return stop(state.err);
        registered=true;
        if(closed){await db("X");return;}
        phase=1;
        if(host)send("C"+pin);
        deadline=born+92000;
      }else if(s==="B" && phase===3){
        // A late button can cross the grant and even frame zero in flight.
        // Never grant twice or abort a battle for a redundant start.
        return;
      }else if(s==="B" && phase===2){
        state=await db("B");
      }else if(s.startsWith("F") && phase===3 && first===(cursor%2===0)
              && validFrame(s.slice(1),mode,cursor)){
        state=await db("F",s.slice(1));
        cursor++;
      }else if(s==="A" && phase===3 && first && cursor===4){
        state=await db("A");
      }else if(!s){
        state=await db("?");
      }else return stop("E");
      if(closed)return;
      if(state.err)return stop(state.err);
      if(phase===1 && state.paired){
        send("R"); phase=2;deadline=Date.now()+32000;
      }
      if(phase===2 && state.first!==null){
        first=state.first;
        send(first?"S":"W");
        phase=3;deadline=Date.now()+17500;
      }
      if(phase===3 && cursor<state.frames.length){
        if(first===(cursor%2===0) || state.frames.length!==cursor+1)return stop("E");
        send("F"+state.frames[cursor++]);
      }
      if(state.done && cursor===4)return stop("K");
    }catch{stop("E");}
    finally{
      busy=false;
      if(!closed)timer=setTimeout(step,inbox.length?0:phase<2?950:phase===2?320:110);
    }
  }
  socket.onclose=()=>stop();
  socket.onerror=()=>stop();
  socket.onmessage=({data})=>{
    if(typeof data!=="string" || !data || data.length>33 || inbox.length>1)return stop("E");
    if(data==="X")return stop("X");
    inbox.push(data); void step();
  };
  timer=setTimeout(()=>stop("X"),10000);
}
if(typeof Deno!=="undefined") Deno.serve(async (req:Request)=>{
  if(req.headers.get("upgrade")?.toLowerCase()!=="websocket")
    return new Response("TamaNest D/P relay 1",{status:426});
  const uri=Deno.env.get("SUPABASE_URL")+"/rest/v1/rpc/tn83_wire";
  const key=Deno.env.get("SUPABASE_SERVICE_ROLE_KEY");
  if(!key)return new Response(null,{status:503});
  // Trust the gateway hop, not an arbitrary client identifier.
  const origin=req.headers.get("cf-connecting-ip") || req.headers.get("x-forwarded-for")?.split(",").pop()?.trim() || "unknown";
  const bucket=await crypto.subtle.digest("SHA-256",new TextEncoder().encode(key.slice(-24)+origin.slice(0,64)));
  const gate=[...new Uint8Array(bucket,0,16)].map(n=>n.toString(16).padStart(2,"0")).join("");
  const sid=crypto.randomUUID();
  const {socket,response}=Deno.upgradeWebSocket(req);
  // The HTTP upgrade immediately finishes the request. Keep this worker
  // alive for the socket even while the host is just displaying the PIN.
  const runtime=(globalThis as typeof globalThis & {
    EdgeRuntime?:{waitUntil(p:Promise<void>):void}
  }).EdgeRuntime;
  runtime?.waitUntil(new Promise<void>(resolve=>{
    const timer=setTimeout(resolve,146000);
    socket.addEventListener("close",()=>{clearTimeout(timer);resolve();},{once:true});
  }));
  session(socket,async(op,val="")=>{
    const r=await fetch(uri,{method:"POST",signal:AbortSignal.timeout(5000),
      headers:{apikey:key,Authorization:"Bearer "+key,"Content-Type":"application/json"},
      body:JSON.stringify({op,sid,val,gate})});
    if(!r.ok){await r.body?.cancel(); throw Error("storage unavailable");}
    return await r.json();
  });
  return response;
});
