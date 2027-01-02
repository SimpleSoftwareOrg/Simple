import { makeLine } from "./line.js";
const MAX_PAGES = 12;
const MAX_BYTES = 1048576;
const STALE_MS = 300000;
const MAX_AGE_MS = 1800000;
const PREFETCH_GAP_MS = 100;
const RECENT_MS = 600000;
const OWN_MS = 60000;
const OWN_PAGES = 3;
const READ_MS = 20000;
const MAX_LINE_MARK = "18446744073709551615";
const MAX_LINE_MARK_DIGITS = 20;
const LINE_MARK_PATTERN = /^(?:0|[1-9][0-9]{0,19})$/;
const LINE_RETRY_MS = 5000;
const LINE_REQUEUE_GAP_MS = 1000;
const PASS_MS = 250;
const AHEAD_ROOM = 10;
const AHEAD_WINDOW_MS = 60000;
const NEXT_MOST = 4;
const NIGHT_LISTS = new Set(["/", "/nights"]);
const DATA_ONLY = true;
const ON_DISK = true;
const DISK_MS = 1000, DISK_BYTES = 1048576, DISK_AGE_MS = 604800000;
const KINDS = ["/", "/nights", "/night/*", "/money", "/money/*", "/bar", "/bar/*", "/bar/group/*", "/menu", "/knowhow", "/knowhow/*", "/shifts", "/posts", "/posts/*", "/system"];
const NO_FRAME = /"_try|openUrl|[\w.]@[\w.]|_\w+\.\/(?!own)[\w-]+\/|\d{4}-\d\d|\d{5}|\d[.,]\d\d/;
const NEXT_ADDRESS = /^(?:\/[\w.-]{1,40}){1,4}$/;
const ROOM_ALL = [512, 2047, 32768, 81920];
const LEFT_MOST = 64;
const LEFT_BYTES = 64;
const PHONES_OWN = new Set(["nav", "answers", "try"]);
const TYPED = "form";
const TYPED_IN = /"@path":"\/([^"\/]+)\/form\//g;
const ROW_LIST = /^\/([^/]+)\/([^/]+)\/rows$/;
const INPUT_TYPES = new Set(["TextField", "MoneyInput", "Select", "CheckBox", "DateTimeInput"]);
const GO_LINK = /^_go\.(\/.*)$/;
const BACK_LINK = /^_back\.(\/.*)$/;
const NOT_ALLOWED = /"name":"(?:no_page|unknown)"|There is no such page for you\.|This sign-in is not known here/;
const SURFACE_KEYS = ["createSurface", "updateComponents", "updateDataModel", "deleteSurface"];
const FLAGS = ["hidden", "down", "pressing", "saveData", "userLook", "stopped"];
const FORM_TYPES = new Set(["Form", "FormItem", "TextField", "CheckBox", "DateTimeInput", "MoneyInput", "Select"]);
const CREATE_HEAD = '{"version":"1.0","createSurface":';
const DATA_HEAD = /^\{"version":"1\.0","updateDataModel":\{"surfaceId":"[^"\\]*","path":"([^"\\]+)"/;
const EMPTY = { status: 0, text: "", after: 0, requestNumber: 0 };
const encoder = typeof TextEncoder === "function" ? new TextEncoder() : null;
const tryJson = (t) => { try { return JSON.parse(t); } catch { return null; } };
const parsedHead = (t) => { const i = t.indexOf("\n"); return tryJson(i < 0 ? t : t.slice(0, i)); };
const queryOf = (u) => { const i = u.indexOf("?"); return i < 0 ? null : new URLSearchParams(u.slice(i + 1)); };
const queryLayout = (u) => {
const p = queryOf(u);
if (!p) return "";
for (const k of ["at", "from", "holds", "trouble", "was", "ahead", "again"]) p.delete(k);
return p.toString();
};
const byteLength = (t) => (encoder ? encoder.encode(t).length : t.length * 2);
const linesBytes = (lines) => lines.reduce((sum, line) => sum + byteLength(line) + 1, 0);
const plainOf = (at) => (typeof at === "string" ? at.split("?")[0] : "");
const makeKey = (at, layout) => `${at}\n${layout}`;
const isNotAllowed = (t) => NOT_ALLOWED.test(t);
const hasMe = (h) => Boolean(h && typeof h.me === "string" && h.me.length > 0);
const isLineMark = (value) =>
typeof value === "string" &&
LINE_MARK_PATTERN.test(value) &&
(value.length < MAX_LINE_MARK_DIGITS || value <= MAX_LINE_MARK);
const NO_MARK = "0";
const kindOf = (at) => KINDS.find((kind) => new RegExp(`^${kind.replace("*", "[^/?]+")}$`).test(at));
const isOlderMark = (first, second) => (first.length !== second.length ? first.length < second.length : first < second);
function roomFits(weight, list) {
if (!Array.isArray(weight) || weight.length < 4) return false;
for (let i = 0; i < 4; i++) {
let sum = Number(weight[i]);
if (!Number.isFinite(sum) || sum < 0 || sum > ROOM_ALL[i]) return false;
for (const other of list) {
const val = Array.isArray(other) && other.length >= 4 ? Number(other[i]) : NaN;
if (!Number.isFinite(val) || val < 0 || val > ROOM_ALL[i] - sum) return false;
sum += val;
}
}
return true;
}
function extractParent(lines) {
for (const line of lines ?? []) {
for (const item of tryJson(line)?.createSurface?.components ?? []) {
const hit = BACK_LINK.exec(item?.action?.event?.name ?? "");
if (hit) return hit[1];
}
}
return "";
}
function stripDeletes(lines) {
return (lines ?? []).filter((line) => !tryJson(line)?.deleteSurface);
}
function deleteInfo(lines) {
const all = [], before = [];
let created = false;
for (const line of lines ?? []) {
const msg = tryJson(line);
if (msg?.createSurface) created = true;
const id = msg?.deleteSurface?.surfaceId;
if (typeof id === "string") { all.push(id); if (!created) before.push(id); }
}
return { all, before };
}
function orderDeletesFirst(lines) {
const dels = [], rest = [];
for (const line of lines) (tryJson(line)?.deleteSurface ? dels : rest).push(line);
return [...dels, ...rest];
}
function mergeStayLines(baseLines, stayLines) {
const create = (baseLines ?? []).find((line) => line.startsWith(CREATE_HEAD) || tryJson(line)?.createSurface);
if (!create) return null;
const byPath = new Map(), comps = [];
const put = (line) => {
if (line === create) return;
const fast = DATA_HEAD.exec(line)?.[1], m = fast ? null : tryJson(line);
if (m?.updateComponents) { comps.push(line); return; }
const p = fast ?? (m?.updateDataModel ? (typeof m.updateDataModel.path === "string" ? m.updateDataModel.path : "/") : null);
if (p === null) return;
for (const old of [...byPath.keys()]) {
if (old === p || p === "/" || p === "" || old.startsWith(`${p}/`)) byPath.delete(old);
}
byPath.set(p, line);
};
for (const line of baseLines) put(line);
for (const line of stayLines) put(line);
return [create, ...byPath.values(), ...comps];
}
const valueLine=(s,p,v=null)=>JSON.stringify({version:"1.0",updateDataModel:{surfaceId:s,path:p,value:v}});
const createdIn=(ls)=>{for(const l of ls??[]){const m=tryJson(l)?.createSurface;if(m)return m;}return null;};
const formBlocks=(ls)=>new Set((ls??[]).flatMap((l)=>[...l.matchAll(TYPED_IN)].map((h)=>h[1])));
const isObj=(v)=>Boolean(v&&typeof v==="object"&&!Array.isArray(v));
const escPtr=(k)=>String(k).replace(/~/g,"~0").replace(/\//g,"~1");
const unescPtr=(k)=>k.replace(/~1/g,"/").replace(/~0/g,"~");
const sameJson=(a,b)=>JSON.stringify(a)===JSON.stringify(b);
const rowKey=(r)=>(isObj(r)&&(typeof r.id==="string"||typeof r.id==="number")&&r.id!==""?String(r.id):null);
const ptrOf=(r,p)=>p.slice(1).split("/").reduce((c,k)=>(c&&typeof c==="object"?c[unescPtr(k)]:undefined),r);
const putPtr=(r,p,v)=>{
if(!p||p==="/")return v;
const ks=p.slice(1).split("/").map(unescPtr);
if(ks.some((k)=>["__proto__","constructor","prototype"].includes(k)))return r;
const out=r&&typeof r==="object"?r:{};let o=out;
for(let i=0;i<ks.length-1;i++)o=o[ks[i]]&&typeof o[ks[i]]==="object"?o[ks[i]]:(o[ks[i]]={});
o[ks.at(-1)]=v;return out;
};
const latestComps=(ls)=>{const cs=new Map();for(const l of ls??[]){const m=tryJson(l);for(const x of m?.createSurface?.components??m?.updateComponents?.components??[])if(x?.id)cs.set(x.id,x);}return cs;};
const addSpec=(d,src)=>{
const o=d??{cs:new Set(),fs:new Set(),ids:new Set(),ns:src.ns?new Map():null};
for(const x of src.cs)o.cs.add(x);for(const x of src.ids)o.ids.add(x);for(const x of src.fs)o.fs.add(x);
if(src.ns)for(const [k,v] of src.ns)o.ns.set(k,addSpec(o.ns.get(k),v));
return o;
};
function scanRow(start,cs,ok){
const ids=new Set(),fs=new Set(),ns=new Map(),st=[start];
while(st.length){
const id=st.pop();if(!id||ids.has(id))continue;ids.add(id);
const c=cs.get(id);if(!c)continue;
const p=INPUT_TYPES.has(c.component)&&c.value?.["@path"];
if(typeof p==="string"&&p&&p[0]!=="/")fs.add(p);
if(typeof c.child==="string")st.push(c.child);
if(Array.isArray(c.children))st.push(...c.children);
else if(ok&&isObj(c.children)&&typeof c.children.path==="string"&&typeof c.children.componentId==="string"){
const sub=c.children.path;if(!sub||sub[0]==="/")continue;
const g=scanRow(c.children.componentId,cs,false);if(g.fs.size)ns.set(sub,addSpec(ns.get(sub),g));
}
}
return {cs:new Set([start]),fs,ids,ns};
}
function rowSpecs(ls,into=new Map()){
const cs=latestComps(ls);
for(const c of cs.values()){
const ch=c.children,h=isObj(ch)&&typeof ch.path==="string"&&ROW_LIST.exec(ch.path);
if(!h||typeof ch.componentId!=="string")continue;
const g=scanRow(ch.componentId,cs,true);if(!g.fs.size&&!g.ns.size)continue;
const b=unescPtr(h[1]),sc=unescPtr(h[2]),sm=into.get(b)??new Map();
sm.set(sc,addSpec(sm.get(sc),g));into.set(b,sm);
}
return into;
}
const modelOf=(ls)=>{let m={};for(const l of ls??[]){const j=tryJson(l);if(j?.createSurface&&Object.hasOwn(j.createSurface,"dataModel"))m=j.createSurface.dataModel??{};else if(j?.updateDataModel)m=putPtr(m,j.updateDataModel.path,Object.hasOwn(j.updateDataModel,"value")?j.updateDataModel.value:null);}return isObj(m)?m:{};};
function pushClears(out,s,base,cur,sent,sp){
const ids=Array.isArray(sent)&&new Set(sent.map(rowKey).filter((x)=>x!==null));
if(!Array.isArray(cur)||!ids)return;
cur.forEach((r,i)=>{
const id=rowKey(r);if(id===null||!ids.has(id))return;
for(const f of sp.fs)out.push(valueLine(s,`${base}/${i}/${escPtr(f)}`,Object.hasOwn(r,f)?r[f]:null));
const sr=sent.find((x)=>rowKey(x)===id);
if(sp.ns)for(const [sub,ss] of sp.ns)pushClears(out,s,`${base}/${i}/${escPtr(sub)}`,r[sub],sr?.[sub],ss);
});
}
function clearRows(a,here,cur){
if(!a||!cur||cur.at!==here?.at||!Array.isArray(cur.lines))return [];
const s=cur.surface,blk=String(a.sourceComponentId).split("__")[0],mod=modelOf(cur.lines);
const ctx=latestComps(cur.lines).get(a.sourceComponentId)?.action?.event?.context;
if(!isObj(ctx))return [valueLine(s,`/${escPtr(blk)}/form`,{})];
const outers=[],out=[];
for(const [b,sm] of rowSpecs(cur.lines))for(const [sc,sp] of sm)outers.push({p:`/${escPtr(b)}/${escPtr(sc)}/rows`,sp});
let form=false,lists=0;
for(const [k,v] of Object.entries(ctx)){
const p=v?.["@path"];if(typeof p!=="string")continue;
if(p.startsWith(`/${blk}/form/`)){form=true;continue;}
if(ROW_LIST.test(p)){const o=outers.find((x)=>x.p===p);if(o){lists++;pushClears(out,s,p,ptrOf(mod,p),a.context?.[k],o.sp);}continue;}
const o=p&&p[0]!=="/"&&outers.find((x)=>x.sp.ids.has(a.sourceComponentId)&&x.sp.ns.has(p)),rs=o&&ptrOf(mod,o.p);
if(!Array.isArray(rs))continue;lists++;
let ix=-1,si=false;
for(const [ck,cv] of Object.entries(ctx)){
const cp=cv?.["@path"];if(typeof cp!=="string"||!cp||cp[0]==="/"||cp===p)continue;if(cp==="id")si=true;
const hs=rs.flatMap((r,i)=>(isObj(r)&&String(r[cp]??"")===String(a.context?.[ck]??"")?[i]:[]));
if(hs.length===1){ix=hs[0];break;}
}
if(ix<0&&!si&&rs.length===1)ix=0;
if(ix>=0)pushClears(out,s,`${o.p}/${ix}/${escPtr(p)}`,rs[ix]?.[p],a.context?.[k],o.sp.ns.get(p));
}
if(form||!lists)out.unshift(valueLine(s,`/${escPtr(blk)}/form`,{}));
return out;
}
function uniqIds(rs){
const m=new Map(),d=new Set();
rs.forEach((r,i)=>{const k=rowKey(r);if(k!==null){if(m.has(k)){m.delete(k);d.add(k);}else if(!d.has(k))m.set(k,{i,r});}});
return m;
}
function diffRow(ctx,base,o,n,sp){
const eff={...o};
for(const [k,v] of Object.entries(n)){
if(sp.fs.has(k))continue;
const sub=sp.ns?.get(k);
if(sub)eff[k]=diffRows(ctx,`${base}/${escPtr(k)}`,o[k],v,sub);
else if(!Object.hasOwn(o,k)||!sameJson(o[k],v)){ctx.out.push(valueLine(ctx.s,`${base}/${escPtr(k)}`,v));eff[k]=v;}
}
for(const k of Object.keys(o))if(!sp.fs.has(k)&&!Object.hasOwn(n,k)){ctx.out.push(valueLine(ctx.s,`${base}/${escPtr(k)}`));delete eff[k];}
return eff;
}
function diffRows(ctx,base,o,n,sp){
const put=(v)=>{if(!sameJson(o,v))ctx.out.push(valueLine(ctx.s,base,v));return v;};
if(!Array.isArray(n))return put(n??null);
if(!Array.isArray(o)||!o.length||!n.length)return put(n);
const om=uniqIds(o),nm=uniqIds(n);
if(![...om.keys()].some((k)=>nm.has(k)))return put(n);
const add=n.filter((r)=>{const k=rowKey(r);return k===null||!om.has(k)||!nm.has(k);}),eff=[];
o.forEach((r,i)=>{
const k=rowKey(r);
if(k!==null&&om.get(k)?.i===i&&nm.has(k))eff.push(diffRow(ctx,`${base}/${i}`,r,nm.get(k).r,sp));
else if(add.length){const x=add.shift();ctx.out.push(valueLine(ctx.s,`${base}/${i}`,x));eff.push(x);}
else{if(!(isObj(r)&&!Object.keys(r).length))ctx.out.push(valueLine(ctx.s,`${base}/${i}`,{}));for(const id of sp.cs)ctx.hide.add(id);eff.push({});}
});
for(const x of add){ctx.out.push(valueLine(ctx.s,`${base}/${eff.length}`,x));eff.push(x);}
return eff;
}
const guardShown=(c)=>{const r={"@call":"required",args:{value:{"@path":"id"}}},o=c.juiShown;return o&&JSON.stringify(o).includes("\"value\":{\"@path\":\"id\"}")?c:{...c,juiShown:o?{"@call":"and",args:{values:[o,r]}}:r};};
function frameOf(at,kind,{lines,stamp}){
const {catalogId,components,dataModel}=(lines.length===1&&createdIn(lines))||{},route=dataModel?.nav?.route;
const text=`${CREATE_HEAD}${JSON.stringify({surfaceId:"p1",catalogId,components,dataModel:{nav:{route},answers:[]}})}}`,words=text.split(/[^\w.-]+/),own=at.split("/")[kind.split("/").indexOf("*")];
return !KINDS.includes(route)||words.includes(own)||NO_FRAME.test(text.replace(/\bb"?: ?\d+/g,""))||hasForm(lines)?null:{stamp,text,since:Date.now()};
}
const hasAll=(text,lines)=>[...text.matchAll(/"@?path":"\/([^"/]+)/g)].every(([,n])=>/^(nav|answers)$/.test(n)||lines.some((l)=>l.includes(`"path":"/${n}"`)));
function namesGiven(ls){
const g=new Map(),add=(k,ns)=>g.set(k,new Set([...(g.get(k)??[]),...ns])),u=(v)=>(isObj(v)?Object.keys(v):[]);
for(const [k,v] of Object.entries(createdIn(ls)?.dataModel??{}))add(k,u(v));
for(const l of ls??[]){const {path,value}=tryJson(l)?.updateDataModel??{},[,k,n]=(path??"").split("/");if(k)add(k,n?[n]:u(value));}
return g;
}
const withLeft=(w,l=[])=>w?.map((o,i)=>o+(i===0?l.length:i===3?l.length*LEFT_BYTES:0));
function besideObj(ctx,base,o,n,sk,names,sub,all){
const oo=isObj(o)?o:{},no=isObj(n)?n:{},eff={...oo};
for(const [k,v] of Object.entries(no)){if(sk(k))continue;const f=sub(k);if(f)eff[k]=f(oo[k],v);else if(all||!Object.hasOwn(oo,k)||!sameJson(oo[k],v)){ctx.out.push(valueLine(ctx.s,`${base}/${escPtr(k)}`,v));eff[k]=v;}}
for(const k of names??Object.keys(oo)){if(sk(k)||Object.hasOwn(no,k))continue;const f=sub(k);if(f)eff[k]=f(oo[k],undefined);else{ctx.out.push(valueLine(ctx.s,`${base}/${escPtr(k)}`));delete eff[k];}}
return eff;
}
const besideSource=(ctx,b,sc,o,n,sp)=>besideObj(ctx,`/${escPtr(b)}/${escPtr(sc)}`,o,n,()=>false,null,(k)=>(k==="rows"?(ov,nv)=>(nv===undefined?ov:diffRows(ctx,`/${escPtr(b)}/${escPtr(sc)}/rows`,ov,nv,sp)):null),false);
const besideTyped=(ctx,key,val,ns,om,rm,hf)=>besideObj(ctx,`/${escPtr(key)}`,om?.[key],val,(n)=>hf&&n===TYPED,ns??[],(n)=>{const sp=rm?.get(n);return sp?(ov,nv)=>besideSource(ctx,key,n,ov,nv??{},sp):null;},true);
const fieldHit=(sp,ps)=>Boolean(sp&&ps.length>=5&&(sp.fs.has(ps[4])||(ps.length>=7&&sp.ns?.get(ps[4])?.fs.has(ps[6]))));
function stayBesideTyped(lines,shown){
const forms=formBlocks(shown),rows=rowSpecs(shown);
if(!forms.size&&!rows.size)return {lines,merged:null};
const given=namesGiven(shown),om=modelOf(shown),em=modelOf(shown),ctx={s:"",out:[],hide:new Set()};
for(const l of lines){
const u=tryJson(l)?.updateDataModel;if(!u){ctx.out.push(l);continue;}
ctx.s=u.surfaceId;const p=u.path??"/";
if(p==="/"||p===""){
const val=isObj(u.value)?u.value:{};
for(const [k,v] of Object.entries(val)){if(PHONES_OWN.has(k)&&given.has(k))continue;if(forms.has(k)||rows.has(k))em[k]=besideTyped(ctx,k,v,given.get(k),om,rows.get(k),forms.has(k));else{ctx.out.push(valueLine(ctx.s,`/${escPtr(k)}`,v));em[k]=v;}}
for(const k of given.keys()){if(PHONES_OWN.has(k)||Object.hasOwn(val,k))continue;if(forms.has(k)||rows.has(k))em[k]=besideTyped(ctx,k,{},given.get(k),om,rows.get(k),forms.has(k));else{ctx.out.push(valueLine(ctx.s,`/${escPtr(k)}`));delete em[k];}}
continue;
}
const ps=p.slice(1).split("/").map(unescPtr),b=ps[0],sc=ps[1],sp=rows.get(b)?.get(sc);
if(ps.length===1&&(forms.has(b)||rows.has(b)))em[b]=besideTyped(ctx,b,u.value,given.get(b),om,rows.get(b),forms.has(b));
else if(ps.length>=2&&sc===TYPED&&forms.has(b)){}
else if(ps.length===2&&sp)em[b]={...(isObj(em[b])?em[b]:{}),[sc]:besideSource(ctx,b,sc,om?.[b]?.[sc],u.value,sp)};
else if(ps.length===3&&ps[2]==="rows"&&sp)putPtr(em,p,diffRows(ctx,p,om?.[b]?.[sc]?.rows,u.value,sp));
else if(ps.length===4&&ps[2]==="rows"&&sp&&/^\d+$/.test(ps[3])){const o=om?.[b]?.[sc]?.rows?.[+ps[3]],k=rowKey(o);if(k!==null&&k===rowKey(u.value))putPtr(em,p,diffRow(ctx,p,o,u.value,sp));else{ctx.out.push(l);putPtr(em,p,u.value);}}
else if(ps.length>=5&&ps[2]==="rows"&&fieldHit(sp,ps)){}
else{ctx.out.push(l);putPtr(em,p,u.value);}
}
const prev=ctx.hide.size?latestComps(shown):null,cs=prev?[...prev.values()].map((c)=>(ctx.hide.has(c.id)?guardShown(c):c)):null;
const ch=cs?cs.filter((c)=>ctx.hide.has(c.id)&&c!==prev.get(c.id)):[];
if(ch.length)ctx.out.push(JSON.stringify({version:"1.0",updateComponents:{surfaceId:ctx.s,components:ch}}));
const made=rows.size&&ctx.out.length?createdIn(shown):null;
return {lines:ctx.out,merged:made?[JSON.stringify({version:"1.0",createSurface:{...made,surfaceId:ctx.s||made.surfaceId,components:cs??[...latestComps(shown).values()],dataModel:em}})]:null};
}
function intoOpen(page,open){
const was=createdIn(open.lines),will=createdIn(page.lines);
if(!was||!will||!Array.isArray(was.components)||!Array.isArray(will.components))return null;
const cfg=({surfaceId,components,dataModel,...rest})=>JSON.stringify(rest);
if(cfg(was)!==cfg(will))return null;
const bef=new Map(was.components.map((o)=>[o.id,JSON.stringify(o)])),now=new Set(will.components.map((o)=>o.id));
const lb=new Set(open.left??[]),left=[...new Set([...lb,...bef.keys()])].filter((id)=>!now.has(id)),weight=withLeft(page.weight,left);
if(left.length>LEFT_MOST||!roomFits(weight,[]))return null;
const s=open.surface,given=namesGiven(open.lines),forms=new Set([...formBlocks(open.lines),...formBlocks(page.lines)]);
const rows=rowSpecs(page.lines,rowSpecs(open.lines)),om=modelOf(open.lines),em=JSON.parse(JSON.stringify(will.dataModel??{})),ctx={s,out:[],hide:new Set()};
for(const [k,v] of Object.entries(will.dataModel??{})){if(PHONES_OWN.has(k)&&given.has(k))continue;if(forms.has(k)||rows.has(k))em[k]=besideTyped(ctx,k,v,given.get(k),om,rows.get(k),forms.has(k));else ctx.out.push(valueLine(s,`/${escPtr(k)}`,v));}
const wc=ctx.hide.size?will.components.map((o)=>(ctx.hide.has(o.id)?guardShown(o):o)):will.components;
const cs=[...wc.filter((o)=>bef.get(o.id)!==JSON.stringify(o)),...left.filter((id)=>!lb.has(id)).map((id)=>({id,component:"Text",text:""}))];
if(cs.length)ctx.out.push(JSON.stringify({version:"1.0",updateComponents:{surfaceId:s,components:cs}}));
for(const k of given.keys()){if(PHONES_OWN.has(k)||Object.hasOwn(will.dataModel??{},k))continue;if(forms.has(k)||rows.has(k))em[k]=besideTyped(ctx,k,{},given.get(k),om,rows.get(k),forms.has(k));else ctx.out.push(valueLine(s,`/${escPtr(k)}`));}
const lines=rows.size?[JSON.stringify({version:"1.0",createSurface:{...will,surfaceId:s,components:wc,dataModel:em}})]:renameSurface(stripDeletes(page.lines),page.surface,s);
return {...page,surface:s,lines,weight,left,put:ctx.out};
}
const normalizeHeld = (args) => (Array.isArray(args?.held) ? args.held : []);
function readPage(text) {
const [head, ...lines] = text.split("\n").filter(Boolean), first = JSON.parse(head);
if (first.stamp) return { ...first, lines, clock: /"as_of":"[^"]*?(\d+:\d+)/.exec(text)?.[1] ?? "" };
const msgs = lines.map(JSON.parse), place = msgs.findIndex((m) => m.updateDataModel);
const readAt = msgs[place].updateDataModel.value._.read_at;
return { title: first.title, surface: first.surface, me: first.me, was: first.was, lines, place, clock: /\d+:\d+/.exec(readAt)?.[0] ?? "" };
}
function hasForm(lines) {
for (const line of lines ?? []) {
const m = tryJson(line);
const comps = m?.createSurface?.components ?? m?.updateComponents?.components;
if (Array.isArray(comps) && comps.some((c) => FORM_TYPES.has(c?.component))) return true;
}
return false;
}
function renameSurface(lines, oldId, newId) {
if (!oldId || oldId === newId) return lines;
return lines.map((line) => {
const msg = tryJson(line);
if (!msg) return line;
let changed = false;
for (const key of SURFACE_KEYS) if (msg[key]?.surfaceId === oldId) { msg[key].surfaceId = newId; changed = true; }
return changed ? JSON.stringify(msg) : line;
});
}
function pickFreeSurface(wanted, used) {
if (wanted && !used.has(wanted)) return wanted;
let i = 1;
while (used.has(`p${i}`)) i++;
return `p${i}`;
}
function extractMenu(lines) {
const found = [], seen = new Set();
for (const line of lines ?? []) {
for (const item of tryJson(line)?.createSurface?.components ?? []) {
const hit = item?.component === "NavItem" && GO_LINK.exec(item.action?.event?.name ?? "");
if (hit && !seen.has(hit[1])) { seen.add(hit[1]); found.push(hit[1]); }
}
}
return found;
}
function makePagesCore(onEvent, lineEnv) {
const kept = new Map(), blocked = new Set(), formPages = new Set(), openedAt = new Map(), inFlight = new Map(), prefetched = new Set();
const changedSince = new Map(), nextAsked = new Set(), wholeOnly = new Set(), misfits = new Set();
const flags = { hidden: false, down: false, pressing: false, saveData: false, userLook: false, stopped: false };
let keptBytes = 0, currentMe = null, generation = 0, aheadOk = true, aheadPaused = false, serverPause = 0, tempPause = 0;
let prefetching = false, prefetchStop = null, prefetchAt = "", prefetchIsChanged = false, prefetchTimer = 0, pauseTimer = 0, releaseGap = null, bgActive = 0;
let layoutQuery = "", menuList = [], activeMark, recentOnly = false, queue = [], changedQueue = [], activeAt = "", ownUntil = 0, ownLimit = false;
let line = null;
let lineMark = "";
let lineRefused = false;
let shownAt = "";
let shownMark = null;
let shownIsFresh = null;
let renewDue = false;
let passTimer = 0;
let passAt = 0;
let aheadPause = 0;
let aheadTimes = [];
let nextList = [], homeNames = [], ownNames = [], ownFirst = "", refusals = 0, ownRoom = AHEAD_ROOM, roomAt = 0;
let prefetchIsNext = false;
const frames = new Map(), toFrame = new Map();
let opened = null, disk = "new", turn = 0, saveTimer = 0, jui = "";
async function onDisk(step, isLast) {
try {
opened ??= new Promise((done, fail) => {
const ask = indexedDB.open("frames", 1);
ask.onupgradeneeded = () => ask.result.createObjectStore("frames");
ask.onsuccess = () => done(ask.result);
ask.onerror = fail;
});
const deal = (await opened).transaction("frames", "readwrite"), store = deal.objectStore("frames"), ask = store.get("");
ask.onsuccess = () => step(store, ask.result ?? { turn: Date.now() });
await new Promise((done, fail) => { deal.oncomplete = done; deal.onabort = fail; });
} catch {
opened = null;
if (!isLast) await onDisk(step, true);
}
}
function readFrames() {
if (disk !== "new" || !currentMe || flags.stopped) return;
if (!ON_DISK) return dropFrames();
const who = [currentMe, jui, globalThis.location?.pathname].join(" "), wait = setTimeout(goOn, DISK_MS);
function goOn() {
clearTimeout(wait);
disk &&= "open";
saveFrames(); pumpPrefetch();
}
disk = "read";
onDisk((store, top) => {
if (!disk) return;
turn = top.turn;
if (top.who !== who) { store.clear(); store.put({ who, turn: ++turn }, ""); }
store.openCursor().onsuccess = ({ target: { result: row } }) => {
if (!row || !disk) return;
const { key, value } = row;
if (key) value?.text && Math.abs(Date.now() - value.since) < DISK_AGE_MS ? frames.set(key, value) : row.delete();
row.continue();
};
}).then(goOn);
}
const saveSoon = () => { if (toFrame.size && !inFlight.size) saveTimer ||= setTimeout(saveFrames, 0); };
function noteFrame(at, layout, page) {
const kind = kindOf(at);
if (kind) toFrame.set(`${kind}\n${layout}`, { stamp: page.stamp, make: () => frameOf(at, kind, page) });
saveSoon();
}
function saveFrames() {
saveTimer = 0;
if (inFlight.size || disk === "read") return;
const list = [];
for (const [key, { stamp, make }] of toFrame) {
if (frames.get(key)?.stamp === stamp) continue;
frames.delete(key);
const one = make(), size = [...frames.values()].reduce((sum, { text }) => sum + text.length, 0), frame = size + one?.text.length <= DISK_BYTES && one;
if (frame) frames.set(key, frame);
list.push([key, frame]);
}
toFrame.clear();
if (turn && list.length) onDisk((store, top) => { for (const [key, frame] of top.turn === turn ? list : []) frame ? store.put(frame, key) : store.delete(key); });
}
function dropFrames() {
frames.clear(); toFrame.clear(); disk = ""; turn = 0;
onDisk((store, top) => { store.clear(); store.put({ turn: top.turn + 1 }, ""); });
}
const noFlagSet = () => FLAGS.every((key) => key === "saveData" || !flags[key]);
const isFresh = (address, mark) => Boolean(line && isLineMark(mark) && line.told(address, mark) && !changedSince.has(address) && !blocked.has(address));
const isKept = (address) => {
for (const entry of kept.values()) {
if (entry.at === address) return true;
}
return false;
};
const hasRead = (address, mark) => {
const marks = address === shownAt ? [shownMark] : [...kept.values()].filter((entry) => entry.at === address).map((entry) => entry.live);
return mark !== NO_MARK && marks.some((own) => own && !isOlderMark(own, mark));
};
function clearPauseTimer() {
if (!pauseTimer) return;
clearTimeout(pauseTimer);
pauseTimer = 0;
}
function clearChanged(address, mark, isStay, began) {
const news = changedSince.get(address);
if (!news || (mark ? mark !== NO_MARK && isOlderMark(mark, news.mark) : isStay)) return;
if ((news.isBlind || !mark || mark === NO_MARK) && began <= news.heardAt) return;
changedSince.delete(address);
if (address === shownAt) renewDue = false;
}
function askForRenew() {
if (!renewDue || !shownAt || !noFlagSet()) return false;
renewDue = false;
onEvent({ event: "live", at: shownAt, renew: 1 });
return true;
}
function clearPass() {
clearTimeout(passTimer);
passTimer = 0;
}
function startPass() {
if (passTimer) return;
passTimer = setTimeout(runPass, Math.max(1, Math.min(PASS_MS, passAt + PASS_MS - Date.now())));
}
function runPass() {
passTimer = 0;
if (!noFlagSet()) return;
passAt = Date.now();
const screenGoes = askForRenew();
if (!changedQueue.length && !nextWanted()) return;
if (screenGoes) {
startPass();
} else {
resumeAfterPause();
pumpPrefetch();
}
}
function tellShown(force) {
if (!line) return;
const freshNow = isFresh(shownAt, shownMark);
if (force || freshNow !== shownIsFresh) {
shownIsFresh = freshNow;
if (shownAt) onEvent({ event: "live", at: shownAt, fresh: freshNow });
}
}
function leaveShown(nextAt) {
if (nextAt === shownAt) return;
if (shownAt && changedSince.has(shownAt) && isKept(shownAt) && !changedQueue.includes(shownAt) && prefetchAt !== shownAt) {
changedQueue.push(shownAt);
}
renewDue = false;
shownIsFresh = null;
}
function setShown(nextAt, mark) {
leaveShown(nextAt);
activeAt = nextAt;
shownAt = nextAt;
shownMark = mark;
holdPages();
if (changedSince.has(nextAt)) renewDue = true;
if (renewDue || changedQueue.length) startPass();
}
function holdPages() {
if (!line) return;
const list = [];
const seen = new Set();
const add = (address, mark) => {
if (address && !seen.has(address) && !blocked.has(address) && isLineMark(mark)) {
seen.add(address);
list.push({ at: address, mark });
}
};
add(shownAt, shownMark);
const all = [...kept.values()].reverse();
for (const entry of all) {
if (entry.layout === layoutQuery) add(entry.at, entry.live);
}
for (const entry of all) {
add(entry.at, entry.live);
}
line.hold(list, lineMark);
tellShown();
}
function stopLine() {
clearPauseTimer();
clearPass();
changedQueue = [];
changedSince.clear();
shownAt = "";
lineMark = "";
shownMark = null;
shownIsFresh = null;
renewDue = false;
lineRefused = false;
const oldLine = line;
line = null;
oldLine?.stop();
}
const pausedUntil = () => Math.max(serverPause, tempPause, aheadPause);
const roomAge = () => Math.floor(Math.abs(Date.now() - roomAt) / AHEAD_WINDOW_MS), roomNow = () => Math.min(AHEAD_ROOM, ownRoom + roomAge());
function roomWaitMs() {
const time = Date.now(), room = roomNow();
aheadTimes = aheadTimes.filter((sentAt) => sentAt <= time && time - sentAt < AHEAD_WINDOW_MS);
return aheadTimes.length < room ? 0 : AHEAD_WINDOW_MS - (time - aheadTimes.at(-room));
}
const metOf = (got) => (got ? (got.stale ? 2 : 1) : 3) + (roomWaitMs() > 0 || Date.now() < aheadPause ? 4 : 0);
const aheadWaitMs = () => Math.max(0, pausedUntil() - Date.now(), roomWaitMs());
function resumeAfterPause() {
clearPauseTimer();
if ((!changedQueue.length && (aheadPaused || !hasMore())) || flags.stopped || !aheadOk) return;
const waitMs = aheadWaitMs();
if (waitMs > 0) {
pauseTimer = setTimeout(() => {
resumeAfterPause();
pumpPrefetch();
}, waitMs);
} else {
aheadPaused = false;
}
}
function whenChanged(hits, mark) {
if (!line || flags.stopped) return;
for (const address of hits) {
if (blocked.has(address) || hasRead(address, mark)) continue;
const onScreen = address === shownAt;
const keptCopy = !formPages.has(address) && isKept(address);
if (!onScreen && !keptCopy) continue;
const known = changedSince.get(address);
const isBlind = mark === NO_MARK;
if (!known || isBlind || isOlderMark(known.mark, mark)) {
changedSince.set(address, { mark: isBlind && known ? known.mark : mark, heardAt: Date.now(), isBlind: isBlind || known?.isBlind });
}
if (onScreen) {
renewDue = true;
tellShown();
} else if (keptCopy && !isUnopened(address) && !changedQueue.includes(address) && prefetchAt !== address) {
prefetched.delete(makeKey(address, layoutQuery));
changedQueue.push(address);
}
}
if (renewDue || changedQueue.length || nextWanted()) startPass();
}
function whenGone(list) {
if (!line || flags.stopped) return;
for (const address of list) {
const onScreen = address === shownAt;
blockAddress(address);
if (onScreen) {
renewDue = true;
startPass();
}
}
tellShown();
}
function onLineState(open) {
onEvent({ event: "live", open });
tellShown();
}
function raiseDoubt(hello) {
const isOther = currentMe !== null && hasMe(hello) && hello.me !== currentMe;
if (isOther) onEvent({ event: "doubt" });
return isOther;
}
function openLine() {
if (!lineEnv?.open) return null;
try {
return makeLine({
...lineEnv,
onChanged: whenChanged,
onGone: whenGone,
onOver: () => {
lineRefused = true;
},
onState: onLineState,
onTold: () => tellShown(),
isOther: raiseDoubt,
});
} catch {
return null;
}
}
function startLine(mark) {
if (!isLineMark(mark) || flags.stopped) return;
lineMark = mark;
if (!line) line = openLine();
if (!line) return;
holdPages();
if (lineRefused) {
lineRefused = false;
line.again(lineMark);
} else {
line.start(lineMark);
}
}
function putBackChanged(at, ms) {
aheadPaused = true;
changedQueue.unshift(at);
if (ms) tempPause = Math.max(tempPause, Date.now() + ms);
resumeAfterPause();
}
function putBackAhead(at, isNext) {
aheadPaused = true;
if (isNext) nextAsked.delete(at);
else queue.unshift(at);
}
function cancelPrefetch(putBack) {
if (prefetchTimer) { clearTimeout(prefetchTimer); prefetchTimer = 0; }
if (releaseGap) { const done = releaseGap; releaseGap = null; done(); }
if (prefetchStop) {
const stop = prefetchStop;
const at = prefetchAt;
if (prefetchIsNext) nextAsked.delete(at);
const targetQueue = prefetchIsChanged || (changedSince.has(at) && isKept(at)) ? changedQueue : queue;
prefetchStop = null;
prefetchAt = "";
prefetchIsChanged = false;
if (putBack && at && !prefetchIsNext && targetQueue[0] !== at) targetQueue.unshift(at);
prefetchIsNext = false;
stop.abort();
}
}
const isPast = (entry) => entry.behind && !entry.used && !nextList.includes(entry.at);
function firstToGo() {
let unused, behind;
for (const [key, entry] of kept) {
if (isPast(entry)) return key;
if (!entry.used && (entry.behind || NIGHT_LISTS.has(entry.at))) behind ??= key;
else if (!entry.used) unused ??= key;
}
return unused ?? behind ?? kept.keys().next().value;
}
function makePlace(own, bytes) {
const fits = () => kept.size < MAX_PAGES + kept.has(own) && keptBytes + bytes - (kept.get(own)?.bytes ?? 0) <= MAX_BYTES;
for (const [key, entry] of kept) if (!fits() && isPast(entry)) delKey(key);
return fits();
}
function learnNext(head, at, isShown) {
if (!Array.isArray(head?.next)) return;
const named = head.next.filter((one) => typeof one === "string" && NEXT_ADDRESS.test(one)).slice(0, NEXT_MOST), isHome = menuList.includes(at);
if (isHome) homeNames = named;
if (isShown) { ownNames = isHome ? [] : named; ownFirst = named.find((one) => one.startsWith(`${at}/`)) ?? ""; }
const all = [...new Set([...(ownFirst ? [ownFirst] : []), ...homeNames, ...ownNames])];
if (all.join() === nextList.join()) return;
nextList = all;
nextAsked.clear();
}
function isUnopened(at) {
const all = [...kept.values()].filter((entry) => entry.at === at);
return all.length > 0 && all.every((entry) => entry.behind && !entry.used);
}
function nextWanted() {
if (Date.now() < ownUntil) return undefined;
const isFull = kept.size >= MAX_PAGES && ![...kept.values()].some(isPast);
return nextList.find((at) => {
const entry = kept.get(makeKey(at, layoutQuery)), most = changedSince.has(at) && isUnopened(at) ? STALE_MS : MAX_AGE_MS;
const isDue = entry ? Date.now() - entry.fetchedAt > most : !isFull;
return isDue && at !== activeAt && !nextAsked.has(at) && !blocked.has(at) && !formPages.has(at);
});
}
const hasMore = () => changedQueue.length > 0 || queue.length > 0 || nextWanted() !== undefined;
function dropStore() {
generation++; cancelPrefetch();
clearPauseTimer();
clearPass();
kept.clear();
prefetched.clear();
nextAsked.clear();
wholeOnly.clear();
misfits.clear();
changedSince.clear();
keptBytes = 0;
queue = [];
changedQueue = [];
shownMark = null;
renewDue = false;
holdPages();
}
function clearAll() {
stopLine();
dropStore();
blocked.clear(); formPages.clear(); openedAt.clear(); menuList = []; activeAt = ""; recentOnly = false; currentMe = null; ownUntil = 0; ownLimit = false;
serverPause = tempPause = aheadPause = 0;
aheadTimes = []; refusals = 0; ownRoom = AHEAD_ROOM;
nextList = homeNames = ownNames = []; ownFirst = "";
dropFrames();
}
function nav() { generation++; cancelPrefetch(true); }
function setMark(next) {
if (next === undefined || next === activeMark) return;
activeMark = next;
}
const noteOpened = (at) => { if (typeof at === "string" && at) openedAt.set(at, Date.now()); };
const delKey = (k) => { keptBytes -= kept.get(k).bytes; kept.delete(k); };
const dropPageAll = (at) => {
let removed = false;
for (const [k, e] of kept) {
if (e.at === at) {
delKey(k);
removed = true;
}
}
if (removed) holdPages();
};
function blockAddress(at) {
if (!at) return;
blocked.add(at); dropPageAll(at); dropFrames();
queue = queue.filter((q) => q !== at);
changedQueue = changedQueue.filter((item) => item !== at);
changedSince.delete(at);
if (shownAt === at) shownMark = null;
if (prefetchAt === at) cancelPrefetch();
holdPages();
onEvent({ event: "blocked", at });
}
function wrongPerson(h) {
if (currentMe === null) return false;
if (hasMe(h) && h.me === currentMe) return false;
stopLine(); dropFrames();
onEvent({ event: "person", me: hasMe(h) ? h.me : null });
return true;
}
function storePage(at, layout, page, bytes, gen, reqMark, began = Date.now(), bg = false, isStay = false) {
if (flags.stopped || gen !== generation || blocked.has(at) || formPages.has(at) || !page?.stamp || page.ended || page.how !== "new" || !hasMe(page) || reqMark === undefined) return false;
if (bg && currentMe === null) return false;
const clean = isStay ? page.lines : stripDeletes(page.lines);
if (!isStay && !clean.some((line) => tryJson(line)?.createSurface)) return false;
if (!isStay && hasForm(clean)) {
formPages.add(at);
changedSince.delete(at);
changedQueue = changedQueue.filter((item) => item !== at);
dropPageAll(at);
return false;
}
if ((currentMe !== null && page.me !== currentMe) || bytes > MAX_BYTES) return true;
currentMe ??= page.me;
const stored = clean.length === page.lines.length ? page : { ...page, lines: clean, drop: [] };
const key = makeKey(at, layout), old = kept.get(key);
const live = isLineMark(page.live) ? page.live : null;
if (old) delKey(key);
while (kept.size && (kept.size >= MAX_PAGES || keptBytes + bytes > MAX_BYTES)) delKey(firstToGo());
kept.set(key, { key, at, layout, page: stored, bytes, fetchedAt: began, me: page.me, mark: reqMark, live, used: at === shownAt || openedAt.has(at) || Boolean(old?.used), behind: Boolean(old?.behind) });
keptBytes += bytes;
nextAsked.delete(at);
if (!isStay) noteFrame(at, layout, stored);
if (at !== shownAt || !bg) clearChanged(at, live, isStay, began);
holdPages();
return true;
}
function keepText(at, layout, text, gen, reqMark, began) {
const h = parsedHead(text);
if (!hasMe(h)) return false;
const bytes = byteLength(text);
if (!h.stamp || h.ended || h.how !== "new" || isNotAllowed(text) || bytes > MAX_BYTES) return true;
try {
const ok = storePage(at, layout, readPage(text), bytes, gen, reqMark, began, at === shownAt);
if (ok && h.me === currentMe) startLine(h.live);
return ok;
} catch {
return false;
}
}
function getPage(at, layout, used, heldList) {
const entry = kept.get(makeKey(at, layout));
if (!entry) return null;
const ageMs = Math.max(0, Date.now() - entry.fetchedAt);
if (flags.stopped || blocked.has(at) || formPages.has(at) || !entry.me || (currentMe !== null && entry.me !== currentMe) || ageMs > MAX_AGE_MS) {
delKey(entry.key);
if (!isKept(at) && at !== shownAt) changedSince.delete(at);
holdPages();
return null;
}
entry.used = true;
learnNext(entry.page, at, true);
kept.delete(entry.key); kept.set(entry.key, entry);
let page = entry.page;
const held = Array.isArray(heldList) ? heldList : [];
const usedIds = held.length ? held.map((h) => h.surface) : (Array.isArray(used) ? used : []);
if (usedIds.length) {
const free = pickFreeSurface(page.surface, new Set(usedIds));
if (free !== page.surface) page = { ...page, surface: free, lines: renameSurface(page.lines, page.surface, free) };
}
if (held.length) {
const parent = extractParent(page.lines);
const match = parent ? [...held].reverse().find((h) => h.stamp && plainOf(h.at) === parent) : null;
const keep = match && roomFits(page.weight, [match.weight]) ? [match.surface] : [];
const dropFirst = !roomFits(page.weight, held.map((h) => h.weight));
page = { ...page, keep, dropFirst };
}
const freshLive = isFresh(entry.at, entry.live);
const oldMark = !freshLive && activeMark !== undefined && entry.mark !== activeMark;
const stale = changedSince.has(entry.at) || (!freshLive && (ageMs > STALE_MS || oldMark));
return { at: entry.at, page, fetchedAt: entry.fetchedAt, ageMs, stale, oldMark, mark: entry.mark, freshLive };
}
function mergeKept(entry, page, text) {
const { surface, title, clock, weight } = entry.page, lines = mergeStayLines(entry.page.lines, renameSurface(page.lines, page.surface, surface));
const bytes = lines ? byteLength(text.slice(0, text.indexOf("\n") + 1)) + linesBytes(lines) : 0;
if (!lines || bytes > MAX_BYTES) return null;
const live = isLineMark(page.live) ? page.live : null;
return { bytes, page: { ...page, how: "new", drop: [], surface, lines, live, clock: page.clock || clock, title: page.title || title, weight: page.weight ?? weight } };
}
function mergeAhead(entry, text) {
try {
const page = readPage(text), { stamp, surface } = entry.page;
const isFor = page.how === "stay" && page.stamp === stamp && page.surface === surface && isLineMark(page.live);
const isOlder = page.live !== NO_MARK && entry.live && isOlderMark(page.live, entry.live);
const isWhole = text.endsWith("\n") && page.lines.length > 0 && page.lines.every((line) => {
const data = JSON.parse(line).updateDataModel;
return data.surfaceId === surface && typeof data.path === "string";
});
return isFor && !isOlder && isWhole && (!entry.kind || hasAll(entry.page.lines[0], page.lines)) ? mergeKept(entry, page, text) : null;
} catch {
return null;
}
}
function baseOf(at, layout) {
const key = makeKey(at, layout), entry = kept.get(key), kind = `${kindOf(at)}\n${layout}`, frame = frames.get(kind);
if (!DATA_ONLY || wholeOnly.has(key)) return null;
if (entry) return entry.live && Array.isArray(entry.page.weight) ? entry : null;
return frame ? { at, kind, page: { stamp: frame.stamp, surface: "p1", weight: [0, 0, 0, 0], lines: [frame.text] } } : null;
}
const holdsOf = ({ at, page }) => `&from=${at}&holds=${[page.surface, page.stamp, ...page.weight].join(".")}`;
function keepStay(at, layout, page, text, reqMark, began) {
const key = makeKey(at, layout), entry = kept.get(key);
if (!entry) return null;
if (entry.page.stamp !== page.stamp) { dropPageAll(at); return null; }
const next = mergeKept(entry, page, text);
if (!next) {
delKey(key);
holdPages();
return null;
}
storePage(at, layout, next.page, next.bytes, generation, reqMark, began, false, true);
return { surface: entry.page.surface, lines: next.page.lines };
}
function placeLive(outPage, held, usedIds, at) {
const cur = held.at(-1);
const targetId = pickFreeSurface(outPage.surface, new Set(usedIds));
let next = targetId !== outPage.surface ? { ...outPage, surface: targetId, lines: renameSurface(outPage.lines, outPage.surface, targetId) } : outPage;
if (!held.length) return next;
const delInfo = deleteInfo(next.lines);
const rep = next.how === "new" && cur?.at === at;
const ids = next.drop ?? [];
const outHeld = [], keptHeld = [];
for (const h of held) {
if (!h.stamp || ids.includes(h.surface) || delInfo.all.includes(h.surface) || (rep && h === cur)) outHeld.push(h);
else keptHeld.push(h);
}
while (keptHeld.length >= 2 || (keptHeld.length && !roomFits(next.weight, keptHeld.map((h) => h.weight)))) outHeld.push(keptHeld.shift());
const standing = [...keptHeld, ...outHeld.filter((h) => !delInfo.before.includes(h.surface))];
const dropFirst = !roomFits(next.weight, standing.map((h) => h.weight));
const lines = dropFirst && delInfo.all.length > delInfo.before.length ? orderDeletesFirst(next.lines) : next.lines;
return { ...next, lines, keep: keptHeld.map((h) => h.surface), del: delInfo.all, dropFirst };
}
function placeInOpen(page, held, at, open) {
const current = held.at(-1);
const next = open && page.how === "new" && current?.at === at && current.surface === open.surface ? intoOpen(page, open) : null;
if (!next) return null;
const keptHeld = held.slice(0, -1).filter((one) => one.stamp && !(page.drop ?? []).includes(one.surface));
while (keptHeld.length && !roomFits(next.weight, keptHeld.map((one) => one.weight))) keptHeld.shift();
return { ...next, drop: [], del: [], keep: keptHeld.map((one) => one.surface) };
}
function handleForegroundLook(target, status, text, args, gen, reqMark, reqMe, head, began) {
const at = args.at ?? queryOf(target)?.get("at") ?? "", bg = Boolean(args.bg);
if (status === 403 || status === 404) { if (reqMe === currentMe) blockAddress(at); return null; }
if (status < 200 || status >= 300) return null;
const notAllowed = isNotAllowed(text), live = gen === generation;
const settle = (headItem) => {
if (notAllowed) {
if (hasMe(headItem)) blockAddress(at);
} else if (headItem?.ended || headItem?.how === "over") {
dropPageAll(at);
} else {
return;
}
if (live && !bg && hasMe(headItem)) setShown(at, null);
};
if (live && !bg && currentMe === null && hasMe(head)) currentMe = head.me;
if (!args.parse) { settle(head); if (live && !notAllowed && !head?.ended && head?.how !== "over" && hasMe(head)) noteOpened(at); return null; }
let page;
try { page = readPage(text); } catch { return null; }
settle(page);
const ok = !notAllowed && !page.ended && page.how !== "over" && hasMe(page);
const layout = args.layout ?? queryLayout(target);
let stayKept = null;
if (live && ok) {
const pageMark = isLineMark(page.live) ? page.live : null;
learnNext(page, at, !bg);
if (!bg) {
tempPause = 0;
if (Date.now() >= serverPause) aheadPaused = false;
if (blocked.delete(at)) onEvent({ event: "unblocked", at });
noteOpened(at);
leaveShown(at);
activeAt = at;
shownAt = at;
shownMark = pageMark;
}
if (hasForm(page.lines)) {
formPages.add(at);
changedQueue = changedQueue.filter((item) => item !== at);
dropPageAll(at);
}
else if (!flags.stopped && page.stamp) {
if (page.how === "stay") { if (!bg && !formPages.has(at)) stayKept = keepStay(at, layout, page, text, reqMark, began); }
else { formPages.delete(at); if (page.how === "new") storePage(at, layout, page, byteLength(text), generation, reqMark, began, bg); }
}
if (at !== shownAt || !bg) clearChanged(at, pageMark, page.how === "stay", began);
startLine(page.live);
holdPages();
if (!bg && changedSince.has(at)) {
renewDue = Boolean(pageMark) || page.how !== "stay";
page = { ...page, stale: true };
}
if (changedQueue.length) startPass();
}
if (bg) return { page, notAllowed, began };
const held = normalizeHeld(args), usedIds = held.length ? held.map((h) => h.surface) : (Array.isArray(args.used) ? args.used : []);
const prevSurface = held.at(-1)?.surface ?? args.prevSurface;
let outPage = page;
if (outPage.how === "stay" && outPage.stamp) {
const targetId = prevSurface || outPage.surface;
if (targetId !== outPage.surface) outPage = { ...outPage, surface: targetId, lines: renameSurface(outPage.lines, outPage.surface, targetId) };
const stayed = stayBesideTyped(outPage.lines, args.open?.lines);
outPage = { ...outPage, weight: withLeft(outPage.weight, args.open?.left), lines: stayed.lines };
if (stayKept || stayed.merged) outPage = { ...outPage, merged: stayed.merged ?? renameSurface(stayKept.lines, stayKept.surface, targetId) };
} else if (!args.trial && outPage.stamp && usedIds.length) {
outPage = (ok && placeInOpen(outPage, held, at, args.open)) || placeLive(outPage, held, usedIds, at);
}
const menu = outPage.stamp && ok ? (outPage.how === "stay" ? (outPage.merged ? extractMenu(outPage.merged) : null) : extractMenu(outPage.lines)) : [];
return { page: outPage, menu, notAllowed, began };
}
function extractPress(lines, src) {
const cs = new Map(); let mod = null;
for (const l of lines ?? []) {
const m = tryJson(l), c = m?.createSurface, u = m?.updateComponents, d = m?.updateDataModel;
for (const x of [...(c?.components ?? []), ...(u?.components ?? [])]) if (x?.id) cs.set(x.id, x);
if (c && Object.hasOwn(c, "dataModel")) mod = c.dataModel;
if (d && Object.hasOwn(d, "value")) mod = putPtr(mod, d.path, d.value);
}
return { comp: src ? cs.get(src) ?? null : null, mod };
}
async function judgeAt(a, id) {
const r = await doRequest({ id, target: `/look?at=${a.at}&${a.layout}`, parse: true, at: a.at, layout: a.layout, bg: true, timeoutMs: READ_MS });
if (r.status !== 200) return { status: r.status, after: r.after };
return { status: 200, began: r.began, notAllowed: r.notAllowed, me: r.page?.me, ended: r.page?.ended, how: r.page?.how, lines: r.page?.lines };
}
const stopForUnauthorized = () => { clearAll(); flags.stopped = true; onEvent({ event: "unauthorized" }); };
async function doRequest(args) {
const { id, target, felt, links, timeoutMs, ahead, bg } = args;
if (typeof target !== "string" || !target.startsWith("/look?at=")) return EMPTY;
const waitMs = (ahead ? pausedUntil() : bg ? Math.max(serverPause, tempPause) : serverPause) - Date.now();
if (waitMs > 0) return { status: 429, text: "", after: Math.ceil(waitMs / 1000), requestNumber: 0 };
const stop = args.stop ?? new AbortController(), gen = generation, reqMark = activeMark, reqMe = currentMe, began = Date.now();
if (id !== undefined) inFlight.set(id, stop);
if (ahead) aheadTimes.push(began);
if (bg) { bgActive++; cancelPrefetch(true); }
const wait = setTimeout(() => stop.abort(), timeoutMs ?? READ_MS);
try {
const answer = await fetch(target, {
method: "GET", credentials: "same-origin", redirect: "manual", cache: "no-store",
headers: { "X-Requested-With": "XMLHttpRequest", ...(felt ? { Felt: felt, ...links } : {}) },
signal: stop.signal,
});
if (answer.type === "opaqueredirect") { stopForUnauthorized(); return { status: 401, text: "", after: 0, requestNumber: 0 }; }
const text = await answer.text(), raw = Number(answer.headers?.get?.("request-number"));
const requestNumber = raw > 0 && Number.isSafeInteger(raw) ? raw : 0, after = Number(answer.headers?.get?.("retry-after")) || 0;
if (answer.status === 401) { stopForUnauthorized(); return { status: 401, text, after, requestNumber }; }
if (answer.status === 429 || after > 0) {
const ms = after > 0 ? Math.min(Math.max(after * 1000, 1000), 60000) : 10000;
if (after <= 0) tempPause = Math.max(tempPause, Date.now() + ms);
else if (ahead) aheadPause = Date.now() + Math.min(ms * 2 ** refusals++, 60000);
else serverPause = Math.max(serverPause, Date.now() + ms);
if (ahead && answer.status === 429) {
aheadTimes.pop();
if (roomAge()) { ownRoom = Math.max(1, roomNow() >> 1); roomAt = Date.now(); }
}
aheadPaused ||= !ahead || after <= 0;
if (answer.status !== 200 || !ahead) cancelPrefetch(true);
if (changedQueue.length) resumeAfterPause();
if (!ahead) onEvent({ event: "limited", status: answer.status, after });
}
if (stop.signal.aborted) return EMPTY;
const head = parsedHead(text);
if (answer.status >= 200 && answer.status < 300 ? wrongPerson(head) : hasMe(head) && wrongPerson(head)) { aheadPaused = true; return EMPTY; }
const parsed = !ahead && handleForegroundLook(target, answer.status, text, args, gen, reqMark, reqMe, head, began);
return parsed ? { status: answer.status, after, requestNumber, ...parsed } : { status: answer.status, text, after, requestNumber, began };
} catch {
return EMPTY;
} finally {
clearTimeout(wait);
if (id !== undefined) { inFlight.delete(id); saveSoon(); }
if (bg) { bgActive--; if (!bgActive && hasMore()) pumpPrefetch(); }
}
}
const canPrefetch = () =>
aheadOk && !aheadPaused && disk !== "read" && !bgActive && Date.now() >= pausedUntil() &&
layoutQuery.length > 0 && activeMark !== undefined && FLAGS.every((k) => !flags[k]);
const isRecent = (at) => {
const seen = openedAt.get(at);
if (seen === undefined) return false;
if (Date.now() - seen <= RECENT_MS) return true;
openedAt.delete(at); return false;
};
const refillQueue = (onlyRecent) => {
queue = menuList.filter((at) => at !== activeAt && !blocked.has(at) && !formPages.has(at)
&& !prefetched.has(makeKey(at, layoutQuery)) && (!onlyRecent || isRecent(at))).sort((one, two) => NIGHT_LISTS.has(two) - NIGHT_LISTS.has(one));
if (ownLimit && Date.now() < ownUntil) {
if (queue.length) { queue = queue.slice(0, OWN_PAGES); ownLimit = false; }
} else ownLimit = false;
};
const waitGap = () => new Promise((r) => {
releaseGap = r;
prefetchTimer = setTimeout(() => { prefetchTimer = 0; releaseGap = null; r(); }, PREFETCH_GAP_MS);
});
async function pumpPrefetch() {
readFrames();
if (prefetching || !canPrefetch() || roomWaitMs() || !hasMore()) return;
prefetching = true;
try {
while (hasMore() && canPrefetch() && !roomWaitMs()) {
const isChanged = changedQueue.length > 0;
const wanted = nextWanted(), isNext = !isChanged && (!queue.length || (wanted !== undefined && (wanted === ownFirst || !NIGHT_LISTS.has(queue[0]))));
const at = isChanged ? changedQueue.shift() : isNext ? wanted : queue.shift();
const layout = layoutQuery, key = makeKey(at, layout);
const skip = isChanged ? !changedSince.has(at) || !isKept(at) : !isNext && prefetched.has(key);
if (blocked.has(at) || formPages.has(at) || at === activeAt || skip) continue;
const gen = generation, reqMark = activeMark, reqMe = currentMe, stop = prefetchStop = new AbortController(), base = baseOf(at, layout);
prefetchAt = at;
prefetchIsChanged = isChanged;
prefetchIsNext = isNext;
if (isNext) nextAsked.add(at);
const answer = await doRequest({ target: `/look?at=${at}&${layout}${base ? holdsOf(base) : ""}&ahead=1`, timeoutMs: READ_MS, stop, ahead: true });
if (prefetchStop !== stop) break;
const st = answer.status;
prefetchStop = null; prefetchAt = ""; prefetchIsChanged = prefetchIsNext = false;
if (stop.signal.aborted) {
if (isChanged) putBackChanged(at, LINE_RETRY_MS);
else putBackAhead(at, isNext);
break;
}
if (gen !== generation || flags.stopped || st === 401) {
if (isChanged && gen !== generation && !flags.stopped && st !== 401 && changedSince.has(at) && !changedQueue.includes(at)) changedQueue.unshift(at);
break;
}
if (st === 400) {
aheadOk = false;
queue = [];
changedQueue = [];
clearPauseTimer();
onEvent({ event: "aheadOff" });
break;
}
if (st === 403 || st === 404 || (st === 200 && isNotAllowed(answer.text))) {
if (st !== 200 ? reqMe === currentMe : hasMe(parsedHead(answer.text))) blockAddress(at);
} else if (st !== 200 && !(isNext && st >= 500)) {
if (isChanged) putBackChanged(at, Date.now() >= pausedUntil() ? LINE_RETRY_MS : 0);
else putBackAhead(at, isNext);
break;
} else if (st === 200) {
const head = parsedHead(answer.text), isData = base && head?.how !== "new" && !head?.ended, merged = isData ? mergeAhead(base, answer.text) : null;
const store = () => (merged ? storePage(at, layout, merged.page, merged.bytes, gen, reqMark, answer.began, at === shownAt, true) : keepText(at, layout, answer.text, gen, reqMark, answer.began));
refusals = 0;
learnNext(head, at);
if (isData && !merged) {
wholeOnly.add(key);
if (base.kind) { frames.delete(base.kind); toFrame.set(base.kind, { stamp: "", make: () => null }); }
if (isNext) nextAsked.delete(at);
else (isChanged ? changedQueue : queue).unshift(at);
} else if (head?.ended || head?.how === "over") {
dropPageAll(at);
changedSince.delete(at);
} else if ((!isNext || makePlace(key, merged?.bytes ?? byteLength(answer.text))) && store()) {
if (merged) { misfits.delete(key); startLine(merged.page.live); }
else if (wholeOnly.has(key) && !misfits.has(key)) { misfits.add(key); wholeOnly.delete(key); }
if (isNext && kept.has(key)) kept.get(key).behind = true;
if (changedSince.has(at) && !isUnopened(at)) {
if (!changedQueue.includes(at)) changedQueue.push(at);
tempPause = Math.max(tempPause, Date.now() + LINE_REQUEUE_GAP_MS);
resumeAfterPause();
} else if (reqMark === activeMark) {
prefetched.add(key);
}
}
}
if (hasMore() && canPrefetch()) { await waitGap(); if (gen !== generation) break; }
}
if (changedQueue.length || aheadWaitMs()) resumeAfterPause();
} finally { prefetching = false; }
}
function schedulePrefetch(info) {
if (!info) return;
const { at, layout, mark, force } = info;
const addresses = info.addresses?.length ? info.addresses : info.lines ? extractMenu(info.lines) : null;
if (typeof layout === "string" && layout !== layoutQuery) {
layoutQuery = layout;
prefetched.clear();
nextAsked.clear();
recentOnly = false;
holdPages();
}
if (typeof at === "string") {
activeAt = at;
if (at && at !== shownAt) {
setShown(at, kept.get(makeKey(at, layoutQuery))?.live ?? null);
}
}
if (Array.isArray(addresses) && addresses.length) menuList = addresses;
learnNext(info, at, true);
if (info.lines?.some(isNotAllowed)) dropFrames();
else if (info.stamp && info.lines) noteFrame(at, layout, info);
const hadMark = activeMark;
setMark(mark);
const onlyRecent = (mark !== undefined && hadMark !== undefined && mark !== hadMark) || Boolean(force);
if (onlyRecent) { recentOnly = true; cancelPrefetch(); prefetched.clear(); if (at && layoutQuery) prefetched.add(makeKey(at, layoutQuery)); }
if (onlyRecent || (!recentOnly && Array.isArray(addresses) && !queue.length)) refillQueue(onlyRecent);
pumpPrefetch();
}
function setState(next) {
if (!next || typeof next !== "object") return;
if (next.stopped) { clearAll(); flags.stopped = true; }
for (const k of FLAGS) if (k in next) flags[k] = Boolean(next[k]);
flags.naps ||= next.naps;
if (flags.naps) clearInterval(flags.beat), flags.beat = !flags.hidden && setInterval(() => {}, 500);
jui = next.jui ?? jui;
if (typeof next.aheadOk === "boolean") aheadOk = next.aheadOk;
if (currentMe === null && typeof next.me === "string" && next.me && !flags.stopped) currentMe = next.me;
for (const at of Array.isArray(next.blocked) ? next.blocked : []) if (typeof at === "string") blocked.add(at);
for (const e of Array.isArray(next.opened) ? next.opened : []) if (Array.isArray(e) && typeof e[0] === "string") openedAt.set(e[0], Number(e[1]) || 0);
const hadMark = activeMark;
if (typeof next.layout === "string" && next.layout !== layoutQuery) {
layoutQuery = next.layout;
holdPages();
}
if (typeof next.activeAt === "string") {
activeAt = next.activeAt;
if (activeAt !== shownAt) setShown(activeAt, isLineMark(next.shownLive) ? next.shownLive : null);
if (!line) startLine(next.shownLive);
tellShown(true);
}
setMark(next.activeMark);
if (line?.state() && hadMark !== undefined && activeMark !== hadMark && shownAt && !isFresh(shownAt, shownMark)) {
renewDue = true;
}
if (next.due && next.due === shownAt && changedSince.has(shownAt)) {
renewDue = true;
}
if (!canPrefetch()) cancelPrefetch(true);
if (renewDue || changedQueue.length) startPass();
else if (hasMore()) pumpPrefetch();
}
const handlers = {
request: (a, id) => doRequest({ ...a, id }),
judge: (a, id) => judgeAt(a, id),
extractPress: (a) => extractPress(a.lines, a.source),
clearRows: (a) => clearRows(a.a, a.h, a.c),
abort: (a) => { const s = inFlight.get(a.id); if (s) { inFlight.delete(a.id); s.abort(); } },
noteOpened: (a) => {
noteOpened(a.at);
if (typeof a.at === "string" && a.at) {
setShown(a.at, isLineMark(a.shownLive) ? a.shownLive : null);
}
},
clear: () => (clearAll(), true),
dropStore: () => (dropStore(), ownUntil = Date.now() + OWN_MS, ownLimit = true, true),
nav: () => (nav(), true),
ping: () => true,
woke: () => (line?.woke(), true),
doubt: () => (line?.doubt(), true),
schedulePrefetch: (a) => (schedulePrefetch(a), true),
setState: (a) => (setState(a), true),
stats: () => ({ count: kept.size, bytes: keptBytes, blocked: blocked.size, queue: queue.length, aheadOk }),
getPage: (a) => {
const got = getPage(a.at, a.layout, a.used, a.held);
onEvent({ event: "met", met: metOf(got), tap: a.tap });
return got;
},
};
return async (data, send) => {
const fn = data && Object.prototype.hasOwnProperty.call(handlers, data.cmd) && handlers[data.cmd];
if (!fn) return;
const result = await fn(data.args, data.id);
if (data.id !== undefined) send({ id: data.id, result });
};
}
if (typeof WorkerGlobalScope !== "undefined" && typeof self !== "undefined" && self instanceof WorkerGlobalScope) {
const Socket = typeof WebSocket === "function" ? WebSocket : null;
const handle = makePagesCore((event) => self.postMessage(event), Socket ? {
open: (url) => new Socket(url),
now: () => Date.now(),
after: (ms, fn) => {
const id = setTimeout(fn, ms);
return () => clearTimeout(id);
},
random: () => Math.random(),
location: self.location,
} : null);
self.onmessage = (event) => handle(event.data, (reply) => self.postMessage(reply));
}
