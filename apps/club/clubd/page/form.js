const UNSURE="Not known whether it was done. Look at the page before you press again.",NOT_SENT="Nothing was sent. Try again.",BAD_REQ="The server could not read this. Nothing changed. Load the page again.",REFUSED="Nothing changed. Try again.";
const ENDED={"screens.keep":"Kept. Whoever may open it sees it now.","screens.drop":"Discarded. You see what everybody has now."};
let busy=false;
function el(t,x,k=[]){
const n=document.createElement(t);
if(x)n.textContent=x;
n.append(...k);
return n;
}
function asked(c){
return new Promise((done)=>{
const no=el("button",c.no??"Not now"),yes=el("button",c.yes??"Yes");
const ls=[...(c.lines??[]),...(c.more??[])].map((l)=>el("p",l));
const b=el("dialog","",[el("h2",c.title??""),el("div","",ls),no,yes]);
const end=(a)=>(b.remove(),done(a));
yes.disabled=true;
setTimeout(()=>(yes.disabled=false),Number(c.wait_ms)||1500);
yes.addEventListener("click",()=>end(true));
no.addEventListener("click",()=>end(false));
b.addEventListener("cancel",()=>end(false));
document.body.append(b);
b.showModal();
});
}
async function send(b,{request,here}){
const {status,text}=await request("/press",new AbortController(),0,JSON.stringify(here.me?{...b,who:here.me}:b));
if(status===413)return{status,outcome:"refused",words:"Too much to send. Nothing changed."};
try{return{status,...JSON.parse(text)};}catch{return{status,outcome:"lost"};}
}
function pressed({name,context}){
const [,tap,number]=/^([a-z]+\.[a-z_]+)\.(\d+)$/.exec((name==="note.press"&&context?.press)||"")??[];
return tap?{tap,fields:{number}}:{tap:name,fields:context??{}};
}
const dropEmpty=(c)=>c&&typeof c==="object"?Object.fromEntries(Object.entries(c).map(([k,v])=>[k,Array.isArray(v)?v.filter((r)=>!r||typeof r!=="object"||Array.isArray(r)||Object.keys(r).length):v])):c;
async function through(a,tools,put){
let d=await send({...pressed(a),number:tools.hex()},tools),sure=NOT_SENT,c=null;
await put("/faults",d.faults??{});
while(d.outcome==="ask"||d.outcome==="early"){
if(d.outcome==="ask")c=d;
const yes=await asked(c);
sure=yes?UNSURE:"";
d=await send(yes?{yes:c.number}:{no:c.number},tools);
}
if(d.outcome==="unknown")d.words||=UNSURE;
return d.outcome==="lost"?{...d,words:sure}:d;
}
function unseen(d,id,blk,ls){
if(d.outcome!=="faults"||!d.faults||!Array.isArray(ls))return"";
const pre=`/${blk}/form/faults/`,has=new Set();
for(const l of ls){
let m;
try{m=JSON.parse(l);}catch{continue;}
const b=m.createSurface??m.updateComponents;
if(b?.surfaceId===id)for(const p of b.components??[]){
const a=p?.error?.["@path"];
if(p?.component==="FormItem"&&a?.startsWith?.(pre))has.add(a.slice(pre.length));
}
}
return Object.entries(d.faults).filter(([k,v])=>v&&!has.has(k)).map(([k,v])=>`${k}: ${v}`).join(" ");
}
export async function fill(action, tools) {
if(busy||pressed(action).tap==="note.press")return;
busy=true;
const blk=String(action.sourceComponentId).split("__")[0],sent={...action,context:dropEmpty(action.context)};
const put=(p,v)=>tools.feed([JSON.stringify({version:"1.0",updateDataModel:{surfaceId:action.surfaceId,path:`/${blk}/form${p}`,value:v}})]);
try{
const d=await through(sent,tools,put);
if(d.outcome==="done"){
const c=await tools.clear?.(sent);
if(c){if(c.length)await tools.feed(c);}else await put("",{});
}
const end=d.outcome==="done"?ENDED[pressed(sent).tap]:undefined;
if(d.outcome==="done")await tools.look(end?tools.here.at.replace(/[?,]try=[\w.]+$/,""):undefined);
const w=[d.words,unseen(d,action.surfaceId,blk,tools.here?.lines)].filter(Boolean).join(" ");
const bad=d.outcome==="refused"||d.outcome==="not_done"||(d.status>=400&&d.outcome!=="done"&&d.outcome!=="faults");
const msg=w||(bad?d.status===400?BAD_REQ:REFUSED:"");
if(d.status===401)tools.over(d.status);
else if(end)tools.noted("left",end);
else if(msg&&d.outcome!=="closed")tools.noted("refused",msg.slice(0,400));
}finally{busy=false;}
}
