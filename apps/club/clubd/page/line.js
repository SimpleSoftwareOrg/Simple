const WAIT=[250,1000,3000,5000,15000],MAX="18446744073709551615",MRK=/^(?:0|[1-9][0-9]{0,19})$/;
const has=Object.hasOwn,str=(v)=>typeof v==="string",num=(v)=>Number.isSafeInteger(v)&&v>0,noop=()=>{};
const obj=(v)=>!!v&&typeof v==="object"&&!Array.isArray(v),arr=(v)=>Array.isArray(v)&&v.every((x)=>str(x)&&!!x);
const mrk=(v)=>str(v)&&MRK.test(v)&&(v.length<20||v<=MAX),enc=new TextEncoder();
// A page may close with 1000 or 3000 to 4999 only; any other code throws and leaves the line open.
const okAt=(a)=>str(a)&&a[0]==="/"&&enc.encode(a).length<=128&&!/[\x00-\x1f\x7f]/.test(a);
const mapOf=(l)=>new Map(l.map((e)=>[e.at,e.mark]));
const pack=(l)=>[...new Map(l.filter((e)=>obj(e)&&okAt(e.at)&&mrk(e.mark)).map((e)=>[e.at,e.mark]))].slice(0,12).map(([at,mark])=>({at,mark}));
const urlOf=(l)=>!obj(l)||!str(l.host)||!l.host||/[\s/?#@]/.test(l.host)?"":
 l.protocol==="https:"?`wss://${l.host}/live`:l.protocol==="http:"?`ws://${l.host}/live`:"";
export function makeLine({open,now,after,random=()=>0,location,onChanged=noop,onGone=noop,onOver=noop,onState=noop,onTold=noop}){
 const url=urlOf(location),sent=[],timers={};
 let mode="idle",sock=null,gen=0,step=0,next=0,seen=null,good=null,opened=null,heldAt=null,mark="0",want=[],server=new Map();
 const isOpen=()=>mode==="open",isDone=()=>mode==="stop"||mode==="block";
 const off=(k)=>{timers[k]?.();delete timers[k];};
 const arm=(k,ms,fn)=>{off(k);const c=after(ms>0?ms:0,()=>{if(timers[k]===c){delete timers[k];fn();}});timers[k]=c;};
 const waitRoom=(cap,t)=>{while(sent.length&&t-sent[0]>60000)sent.shift();return sent.length<cap?0:60001-(t-sent[sent.length-cap]);};
 const spread=(b)=>{const r=Number(random());return b+Math.round(b*0.2*(Number.isFinite(r)?Math.min(Math.max(r,0),1):0));};
 const reset=()=>{if(good!==null&&now()-good>=30000)step=0;};
 const back=()=>{const w=WAIT[step];if(step<4)step++;return w;};
 const same=()=>want.length===server.size&&want.every((e)=>server.get(e.at)===e.mark);
 const shut=(code,to)=>{
  const old=sock,was=isOpen();sock=null;gen++;seen=good=opened=heldAt=null;next=0;mode=to;
  for(const k in timers)off(k);
  if(old){old.onopen=old.onmessage=old.onclose=old.onerror=null;try{old.close(code);}catch{}}
  return was;
 };
 const retry=(ms)=>{if(!isDone()){mode="wait";arm("wait",ms,connect);}};
 const fail=(code,base)=>{reset();const w=spread(base??back()),was=shut(code,"wait");arm("wait",w,connect);if(was)onState(false);};
 const renew=()=>{if(!isDone()){reset();const was=shut(1000,"idle");if(was)onState(false);connect();}};
 const block=(why)=>{if(!isDone()){const was=shut(1000,"block");if(was)onState(false);onOver(why);}};
 const send=(data,cap)=>{
  const t=now();if(!sock||waitRoom(cap,t))return false;
  try{sock.send(JSON.stringify(data));}catch{fail(1000);return null;}
  sent.push(t);return true;
 };
 const ask=()=>{if(isOpen()&&!timers.ask&&send({ask:true},59)===true)arm("ask",2000,renew);};
 const flush=()=>{
  if(!isOpen()||same())return off("held");
  const t=now(),w=Math.max(heldAt===null?0:250-(t-heldAt),waitRoom(50,t)); // Leave 9 slots under 59/min.
  if(w>0)return timers.held||arm("held",w,flush);
  if(send({held:want},50)===true){heldAt=t;server=mapOf(want);onTold();}
 };
 const read=(raw)=>{
  if((mode!=="greet"&&!isOpen())||!str(raw))return fail(4007);
  let m;try{m=JSON.parse(raw);}catch{return fail(4007);}
  if(!obj(m)||!has(m,"n")||!num(m.n))return fail(4007);
  if(m.n!==next)return fail(4002);
  if(has(m,"over"))return str(m.over)?block(m.over):fail(4007); // May arrive before hello.
  const t=now();
  if(mode==="greet"){
   const h=m.hello;
   if(!obj(h)||h.v!==1||!mrk(h.mark)||(has(h,"every")&&!num(h.every)))return fail(4007);
   off("greet");mode="open";good=seen=t;next=2;arm("quiet",45000,renew);onState(true);onTold();return flush();
  }
  if(has(m,"hello"))return fail(4007);
  const ch=has(m,"changed"),gn=has(m,"gone"),al=has(m,"alive");
  if((ch&&(!arr(m.changed)||!mrk(m.mark)))||(gn&&!arr(m.gone))||(al&&(m.alive!==true||(has(m,"mark")&&!mrk(m.mark)))))return fail(4007);
  next=m.n+1;seen=t;off("ask");arm("quiet",45000,renew);
  if(al)send({alive:m.n},59);
  const gone=gn?[...new Set(m.gone)]:[];
  if(gone.length&&isOpen()){gone.forEach((a)=>server.delete(a));onGone(gone);}
  if(ch&&isOpen()){ // Leave server marks alone so unrefetched holds do not loop.
   const held=mapOf(want),hits=[...new Set(m.changed)].filter((a)=>held.has(a)&&!gone.includes(a));
   if(hits.length)onChanged(hits,m.mark);
  }
 };
 function connect(){
  if(isDone()||!url||sock)return;
  off("wait");const w=waitRoom(59,now());if(w>0)return retry(w);
  let s;try{s=open(url);}catch{return retry(spread(back()));}
  if(!s)return retry(spread(back()));
  const id=++gen,cur=()=>mode!=="stop"&&id===gen&&sock===s;
  sock=s;opened=now();mode="dial";next=1;arm("greet",5000,()=>cur()&&fail(1000));
  s.onopen=()=>{
   if(!cur()||mode!=="dial")return;
   mode="greet";const held=want,ok=send({v:1,hello:{mark,held}},59);
   if(ok===true)server=mapOf(held);
   else if(ok===false){const left=waitRoom(59,now());shut(1000,"wait");arm("wait",left||spread(back()),connect);}
  };
  s.onmessage=(e)=>cur()&&read(e?.data);
  s.onclose=(e)=>{if(!cur())return;const c=e?.code;if(c===1008)return block("");fail(1000,c===1001?250:c===1013?15000:undefined);};
  s.onerror=noop;
 }
 const set=(m)=>{if(mrk(m))mark=m;};
 return{
  start(m){set(m);if(!isDone()&&mode==="idle")connect();},
  stop(){if(mode!=="stop"&&shut(1000,"stop"))onState(false);},
  again(m){set(m);if(mode==="block"){mode="idle";step=0;connect();}},
  woke(){
   if(isDone())return;
   if(mode==="wait")return connect();
   if(mode==="dial"||mode==="greet")return opened!==null&&now()-opened>=5000&&renew();
   if(isOpen())return seen!==null&&now()-seen>40000?renew():ask();
  },
  doubt(){if(isOpen()&&seen!==null&&now()-seen>20000)ask();},
  hold(list,m){set(m);if(mode!=="stop"&&Array.isArray(list)){want=pack(list);flush();}},
  state:isOpen,
  told:(a,m)=>isOpen()&&server.get(a)===m,
 };
}
