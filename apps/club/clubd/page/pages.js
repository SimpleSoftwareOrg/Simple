import { makeLine } from "./line.js";

const MAX_PAGES = 12;
const MAX_BYTES = 1048576;
const STALE_MS = 300000;
const MAX_AGE_MS = 1800000;
const PREFETCH_GAP_MS = 400;
const RECENT_MS = 600000;
const OWN_MS = 60000;
const OWN_PAGES = 3;
const READ_MS = 20000;
const ROOM_ALL = [512, 2047, 32768, 81920];
const GO_LINK = /^_go\.(\/.*)$/;
const BACK_LINK = /^_back\.(\/.*)$/;
const NOT_ALLOWED = /"name":"(?:no_page|unknown)"|There is no such page for you\.|This sign-in is not known here/;
const SURFACE_KEYS = ["createSurface", "updateComponents", "updateDataModel", "deleteSurface"];
const FLAGS = ["hidden", "down", "pressing", "saveData", "userLook", "stopped"];
const FORM_TYPES = new Set(["Form", "FormItem", "TextField", "CheckBox", "DateTimeInput", "MoneyInput", "Select"]);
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
const lmOk=(v)=>typeof v==="string"&&/^(?:0|[1-9][0-9]{0,19})$/.test(v)&&(v.length<20||v<="18446744073709551615");
const lmLt=(a,b)=>a.length!==b.length?a.length<b.length:a<b;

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
  const create = (baseLines ?? []).find((line) => tryJson(line)?.createSurface);
  if (!create) return null;
  const byPath = new Map(), comps = [];
  const put = (line) => {
    const m = tryJson(line);
    if (m?.updateComponents) { comps.push(line); return; }
    const p = m?.updateDataModel ? (typeof m.updateDataModel.path === "string" ? m.updateDataModel.path : "/") : null;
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
  const kept = new Map(), blocked = new Set(), formPages = new Set(), openedAt = new Map(), inFlight = new Map(), prefetched = new Set(), lOld = new Map();
  const flags = { hidden: false, down: false, pressing: false, saveData: false, userLook: false, stopped: false };
  let keptBytes = 0, currentMe = null, generation = 0, aheadOk = true, aheadPaused = false, serverPause = 0, tempPause = 0;
  let prefetching = false, prefetchStop = null, prefetchAt = "", pLive = 0, prefetchTimer = 0, pTim = 0, releaseGap = null, bgActive = 0;
  let layoutQuery = "", menuList = [], activeMark, recentOnly = false, queue = [], lQ = [], activeAt = "", ownUntil = 0, ownLimit = false;
  let line = null, lMk = "", lBlk = 0, sAt = "", sLv = null, sFr = 0, sDue = 0;
  const fOff=()=>FLAGS.every((k)=>!flags[k]);
  const lFr=(a,m)=>!!(line&&lmOk(m)&&line.told(a,m)&&!lOld.has(a)&&!blocked.has(a));
  const hasK=(a)=>{for(const e of kept.values())if(e.at===a)return true;};
  const sClear=(a,m,st)=>{if(m&&lOld.has(a)){if(!lmLt(m,lOld.get(a))){lOld.delete(a);if(a===sAt)sDue=0;}}else if(!m&&!st){lOld.delete(a);if(a===sAt)sDue=0;}};
  const askS=()=>{if(sDue&&sAt&&fOff()){sDue=0;onEvent({event:"live",at:sAt,renew:1});}};
  const sScr=(force)=>{const f=lFr(sAt,sLv);if(force||f!==sFr){sFr=f;if(sAt)onEvent({event:"live",at:sAt,fresh:f});}};
  const leaveS=(a)=>{if(a!==sAt){if(sAt&&lOld.has(sAt)&&hasK(sAt)&&!lQ.includes(sAt)&&prefetchAt!==sAt)lQ.push(sAt);sDue=0;}};
  const sSet=(a,l)=>{leaveS(a);activeAt=sAt=a;sLv=l;sHold();if(lQ.length){armP();pumpPrefetch();}};
  const sHold=()=>{
    if(!line)return;const l=[],s=new Set(),p=(a,m)=>{if(a&&!s.has(a)&&!blocked.has(a)&&lmOk(m)){s.add(a);l.push({at:a,mark:m});}};
    p(sAt,sLv);const all=[...kept.values()].reverse();
    for(const e of all)if(e.layout===layoutQuery)p(e.at,e.live);
    for(const e of all)p(e.at,e.live);
    line.hold(l,lMk);sScr();
  };
  const stopL=()=>{if(pTim){clearTimeout(pTim);pTim=0;}lQ=[];lOld.clear();sAt=lMk="";sLv=null;sFr=sDue=lBlk=0;const o=line;line=null;o?.stop();};
  const armP=()=>{
    if(pTim){clearTimeout(pTim);pTim=0;}if(!lQ.length||flags.stopped||!aheadOk)return;
    const w=Math.max(serverPause,tempPause)-Date.now();
    if(w>0)pTim=setTimeout(()=>{pTim=0;if(Date.now()>=Math.max(serverPause,tempPause)){aheadPaused=false;pumpPrefetch();}else armP();},w);else aheadPaused=false;
  };
  const onCh=(hits,m)=>{
    if(!line||flags.stopped)return;
    for(const a of hits){
      if(blocked.has(a))continue;const on=a===sAt,k=!formPages.has(a)&&hasK(a);if(!on&&!k)continue;
      const prev=lOld.get(a);if(!prev||lmLt(prev,m))lOld.set(a,m);
      if(on){sDue=1;sScr();}else if(k&&!lQ.includes(a)&&prefetchAt!==a){prefetched.delete(makeKey(a,layoutQuery));lQ.push(a);}
    }
    askS();if(lQ.length){armP();pumpPrefetch();}
  };
  const onGn=(list)=>{if(!line||flags.stopped)return;for(const a of list){const on=a===sAt;blockAddress(a);if(on){sDue=1;askS();}}sScr();};
  const noteL=(m)=>{
    if(!lmOk(m)||flags.stopped)return;lMk=m;
    if(!line&&lineEnv?.open)try{line=makeLine({...lineEnv,onChanged:onCh,onGone:onGn,onOver:()=>{lBlk=1;},onState:(o)=>{onEvent({event:"live",open:o});sScr();},onTold:()=>sScr()});}catch{line=null;}
    if(!line)return;sHold();if(lBlk){lBlk=0;line.again(lMk);}else line.start(lMk);
  };
  const backL=(at,ms)=>{aheadPaused=true;lQ.unshift(at);if(ms)tempPause=Math.max(tempPause,Date.now()+ms);armP();};

  function cancelPrefetch(putBack) {
    if (prefetchTimer) { clearTimeout(prefetchTimer); prefetchTimer = 0; }
    if (releaseGap) { const done = releaseGap; releaseGap = null; done(); }
    if (prefetchStop) {
      const stop = prefetchStop, at = prefetchAt, tgt = pLive ? lQ : queue;
      prefetchStop = null; prefetchAt = ""; pLive = 0;
      if (putBack && at && tgt[0] !== at) tgt.unshift(at);
      stop.abort();
    }
  }

  function dropStore() {
    generation++; cancelPrefetch();
    if(pTim){clearTimeout(pTim);pTim=0;}
    kept.clear(); prefetched.clear(); lOld.clear();
    keptBytes = 0; queue = []; lQ = []; sLv = null; sDue = 0; sHold();
  }

  function clearAll() {
    stopL(); dropStore();
    blocked.clear(); formPages.clear(); openedAt.clear(); menuList = []; activeAt = ""; recentOnly = false; currentMe = null; ownUntil = 0; ownLimit = false;
    serverPause = tempPause = 0;
  }

  function nav() { generation++; cancelPrefetch(true); }

  function setMark(next) {
    if (next === undefined || next === activeMark) return;
    activeMark = next;
  }

  const noteOpened = (at) => { if (typeof at === "string" && at) openedAt.set(at, Date.now()); };
  const delKey = (k) => { keptBytes -= kept.get(k).bytes; kept.delete(k); };
  const dropPageAll = (at) => { let hit=0; for (const [k, e] of kept) if (e.at === at) { delKey(k); hit=1; } if(hit) sHold(); };

  function blockAddress(at) {
    if (!at) return;
    blocked.add(at); dropPageAll(at);
    queue = queue.filter((q) => q !== at); lQ = lQ.filter((q) => q !== at); lOld.delete(at);
    if(sAt===at)sLv=null;
    if (prefetchAt === at) cancelPrefetch();
    sHold(); onEvent({ event: "blocked", at });
  }

  function wrongPerson(h) {
    if (currentMe === null) return false;
    if (hasMe(h) && h.me === currentMe) return false;
    stopL(); onEvent({ event: "person", me: hasMe(h) ? h.me : null });
    return true;
  }

  function storePage(at, layout, page, bytes, gen, reqMark, began = Date.now(), bg = false) {
    if (flags.stopped || gen !== generation || blocked.has(at) || formPages.has(at) || !page?.stamp || page.ended || page.how !== "new" || !hasMe(page) || reqMark === undefined) return false;
    if (bg && currentMe === null) return false;
    const clean = stripDeletes(page.lines);
    if (!clean.some((line) => tryJson(line)?.createSurface)) return false;
    if (hasForm(clean)) { formPages.add(at); lOld.delete(at); lQ=lQ.filter((q)=>q!==at); dropPageAll(at); return false; }
    if ((currentMe !== null && page.me !== currentMe) || bytes > MAX_BYTES) return true;
    currentMe ??= page.me;
    const stored = clean.length === page.lines.length ? page : { ...page, lines: clean, drop: [] };
    const key = makeKey(at, layout), old = kept.get(key), live = lmOk(page.live) ? page.live : null;
    if (old) delKey(key);
    while (kept.size && (kept.size >= MAX_PAGES || keptBytes + bytes > MAX_BYTES)) delKey(kept.keys().next().value);
    kept.set(key, { key, at, layout, page: stored, bytes, fetchedAt: began, me: page.me, mark: reqMark, live });
    keptBytes += bytes; sClear(at, live); sHold();
    return true;
  }

  function keepText(at, layout, text, gen, reqMark, began) {
    const h = parsedHead(text);
    if (!hasMe(h)) return false;
    const bytes = byteLength(text);
    if (!h.stamp || h.ended || h.how !== "new" || isNotAllowed(text) || bytes > MAX_BYTES) return true;
    try { const ok=storePage(at, layout, readPage(text), bytes, gen, reqMark, began, false); if(ok&&h.me===currentMe)noteL(h.live); return ok; } catch { return false; }
  }

  function getPage(at, layout, used, heldList) {
    const entry = kept.get(makeKey(at, layout));
    if (!entry) return null;
    const ageMs = Math.max(0, Date.now() - entry.fetchedAt);
    if (flags.stopped || blocked.has(at) || formPages.has(at) || !entry.me || (currentMe !== null && entry.me !== currentMe) || ageMs > MAX_AGE_MS) {
      delKey(entry.key); if(!hasK(at))lOld.delete(at); sHold(); return null;
    }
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
    const freshLive=lFr(entry.at,entry.live), oldMark = !freshLive && activeMark !== undefined && entry.mark !== activeMark;
    return { at: entry.at, page, fetchedAt: entry.fetchedAt, ageMs, stale: lOld.has(entry.at) || (!freshLive && (ageMs > STALE_MS || oldMark)), oldMark, mark: entry.mark, freshLive };
  }

  function keepStay(at, layout, page, text, reqMark, began) {
    const key = makeKey(at, layout), entry = kept.get(key);
    if (!entry) return null;
    if (entry.page.stamp !== page.stamp) { dropPageAll(at); return null; }
    const stayLines = renameSurface(page.lines, page.surface, entry.page.surface);
    const merged = mergeStayLines(entry.page.lines, stayLines);
    if (!merged) { delKey(key); sHold(); return null; }
    const nl = text.indexOf("\n");
    const headBytes = nl >= 0 ? byteLength(text.slice(0, nl + 1)) : 0;
    const totalBytes = headBytes + linesBytes(merged);
    if (totalBytes > MAX_BYTES) { delKey(key); sHold(); return null; }
    const next = { ...entry.page, ...page, how: "new", drop: [], surface: entry.page.surface, lines: merged, clock: page.clock || entry.page.clock, title: page.title || entry.page.title, live: lmOk(page.live)?page.live:null };
    storePage(at, layout, next, totalBytes, generation, reqMark, began, false);
    return { surface: entry.page.surface, lines: merged };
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

  function handleForegroundLook(target, status, text, args, gen, reqMark, reqMe, head, began) {
    const at = args.at ?? queryOf(target)?.get("at") ?? "", bg = Boolean(args.bg);
    if (status === 403 || status === 404) { if (reqMe === currentMe) blockAddress(at); return null; }
    if (status < 200 || status >= 300) return null;
    const notAllowed = isNotAllowed(text), live = gen === generation;
    const settle = (h) => {
      if (notAllowed) { if (hasMe(h)) blockAddress(at); }
      else if (h?.ended || h?.how === "over") dropPageAll(at);
      else return;
      if (live && !bg && hasMe(h)) sSet(at, null);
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
      const lm = lmOk(page.live) ? page.live : null;
      if (!bg) { tempPause = 0; if (Date.now() >= serverPause) aheadPaused = false; if (blocked.delete(at)) onEvent({ event: "unblocked", at }); noteOpened(at); leaveS(at); activeAt = sAt = at; sLv = lm; }
      if (hasForm(page.lines)) { formPages.add(at); lQ = lQ.filter((q) => q !== at); dropPageAll(at); }
      else if (!flags.stopped && page.stamp) {
        if (page.how === "stay") { if (!bg && !formPages.has(at)) stayKept = keepStay(at, layout, page, text, reqMark, began); }
        else { formPages.delete(at); if (page.how === "new") storePage(at, layout, page, byteLength(text), generation, reqMark, began, bg); }
      }
      sClear(at, lm, page.how === "stay"); noteL(page.live); sHold();
      if (!bg && lm && lOld.has(at)) { sDue = 1; page = { ...page, stale: true }; }
      if (lQ.length) { armP(); pumpPrefetch(); }
    }
    if (bg) return { page, notAllowed, began };
    const held = normalizeHeld(args), usedIds = held.length ? held.map((h) => h.surface) : (Array.isArray(args.used) ? args.used : []);
    const prevSurface = held.at(-1)?.surface ?? args.prevSurface;
    let outPage = page;
    if (outPage.how === "stay" && outPage.stamp) {
      const targetId = prevSurface || outPage.surface;
      if (targetId !== outPage.surface) outPage = { ...outPage, surface: targetId, lines: renameSurface(outPage.lines, outPage.surface, targetId) };
      if (stayKept) outPage = { ...outPage, merged: renameSurface(stayKept.lines, stayKept.surface, targetId) };
    } else if (!args.trial && outPage.stamp && usedIds.length) {
      outPage = placeLive(outPage, held, usedIds, at);
    }
    const menu = outPage.stamp && ok ? (outPage.how === "stay" ? (outPage.merged ? extractMenu(outPage.merged) : null) : extractMenu(outPage.lines)) : [];
    return { page: outPage, menu, notAllowed, began };
  }

  const putPtr = (r, p, v) => {
    if (!p || p === "/") return v;
    const ks = p.slice(1).split("/").map((k) => k.replace(/~1/g, "/").replace(/~0/g, "~"));
    if (ks.some((k) => ["__proto__", "constructor", "prototype"].includes(k))) return r;
    const out = r && typeof r === "object" ? r : {}; let o = out;
    for (let i = 0; i < ks.length - 1; i++) o = o[ks[i]] && typeof o[ks[i]] === "object" ? o[ks[i]] : (o[ks[i]] = {});
    o[ks.at(-1)] = v; return out;
  };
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
    const { id, target, felt, timeoutMs, ahead, bg } = args;
    if (typeof target !== "string" || !target.startsWith("/look?at=")) return EMPTY;
    const waitMs = (ahead || bg ? Math.max(serverPause, tempPause) : serverPause) - Date.now();
    if (waitMs > 0) return { status: 429, text: "", after: Math.ceil(waitMs / 1000), requestNumber: 0 };
    const stop = args.stop ?? new AbortController(), gen = generation, reqMark = activeMark, reqMe = currentMe, began = Date.now();
    if (id !== undefined) inFlight.set(id, stop);
    if (bg) { bgActive++; cancelPrefetch(true); }
    const wait = setTimeout(() => stop.abort(), timeoutMs ?? READ_MS);
    try {
      const answer = await fetch(target, {
        method: "GET", credentials: "same-origin", redirect: "manual", cache: "no-store",
        headers: { "X-Requested-With": "XMLHttpRequest", ...(felt ? { Felt: felt } : {}) },
        signal: stop.signal,
      });
      if (answer.type === "opaqueredirect") { stopForUnauthorized(); return { status: 401, text: "", after: 0, requestNumber: 0 }; }
      const text = await answer.text(), raw = Number(answer.headers?.get?.("request-number"));
      const requestNumber = raw > 0 && Number.isSafeInteger(raw) ? raw : 0, after = Number(answer.headers?.get?.("retry-after")) || 0;
      if (answer.status === 401) { stopForUnauthorized(); return { status: 401, text, after, requestNumber }; }
      if (answer.status === 429 || after > 0) {
        const ms = after > 0 ? Math.min(Math.max(after * 1000, 1000), 60000) : 10000;
        if (after > 0) serverPause = Math.max(serverPause, Date.now() + ms); else tempPause = Math.max(tempPause, Date.now() + ms);
        aheadPaused = true;
        if (answer.status !== 200 || !ahead) cancelPrefetch(true);
        if (lQ.length) armP();
        if (!ahead || after > 0) onEvent({ event: "limited", status: answer.status, after });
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
      if (id !== undefined) inFlight.delete(id);
      if (bg) { bgActive--; if (!bgActive && queue.length) pumpPrefetch(); }
    }
  }

  const canPrefetch = () =>
    aheadOk && !aheadPaused && !bgActive && Date.now() >= Math.max(serverPause, tempPause) &&
    layoutQuery.length > 0 && activeMark !== undefined && FLAGS.every((k) => !flags[k]);
  const isRecent = (at) => {
    const seen = openedAt.get(at);
    if (seen === undefined) return false;
    if (Date.now() - seen <= RECENT_MS) return true;
    openedAt.delete(at); return false;
  };
  const refillQueue = (onlyRecent) => {
    queue = menuList.filter((at) => at !== activeAt && !blocked.has(at) && !formPages.has(at)
      && !prefetched.has(makeKey(at, layoutQuery)) && (!onlyRecent || isRecent(at)));
    if (ownLimit && Date.now() < ownUntil) {
      if (queue.length) { queue = queue.slice(0, OWN_PAGES); ownLimit = false; }
    } else ownLimit = false;
  };
  const waitGap = () => new Promise((r) => {
    releaseGap = r;
    prefetchTimer = setTimeout(() => { prefetchTimer = 0; releaseGap = null; r(); }, PREFETCH_GAP_MS);
  });

  async function pumpPrefetch() {
    if (prefetching || !canPrefetch() || (!lQ.length && !queue.length)) return;
    prefetching = true;
    try {
      while ((lQ.length > 0 || queue.length > 0) && canPrefetch()) {
        const isL = lQ.length > 0, at = isL ? lQ.shift() : queue.shift(), layout = layoutQuery, key = makeKey(at, layout);
        if (blocked.has(at) || formPages.has(at) || at === activeAt || (isL ? !lOld.has(at) || !hasK(at) : prefetched.has(key))) continue;
        const gen = generation, reqMark = activeMark, reqMe = currentMe, stop = prefetchStop = new AbortController();
        prefetchAt = at; pLive = isL;
        const answer = await doRequest({ target: `/look?at=${at}&${layout}&ahead=1`, timeoutMs: READ_MS, stop, ahead: true });
        const mine = prefetchStop === stop, st = answer.status;
        if (mine) { prefetchStop = null; prefetchAt = ""; pLive = 0; }
        if (!mine) break;
        if (stop.signal.aborted) { isL ? backL(at, 5000) : (aheadPaused = true, queue.unshift(at)); break; }
        if (gen !== generation || flags.stopped || st === 401) { if (isL && gen !== generation && !flags.stopped && st !== 401 && lOld.has(at) && !lQ.includes(at)) lQ.unshift(at); break; }
        if (st === 400) { aheadOk = false; queue = []; lQ = []; if (pTim) { clearTimeout(pTim); pTim = 0; } onEvent({ event: "aheadOff" }); break; }
        if (st === 403 || st === 404 || (st === 200 && isNotAllowed(answer.text))) {
          if (st !== 200 ? reqMe === currentMe : hasMe(parsedHead(answer.text))) blockAddress(at);
        } else if (st !== 200) { isL ? backL(at, Date.now() >= Math.max(serverPause, tempPause) ? 5000 : 0) : (aheadPaused = true, queue.unshift(at)); break; }
        else {
          const h = parsedHead(answer.text);
          if (h?.ended || h?.how === "over") { dropPageAll(at); lOld.delete(at); }
          else if (keepText(at, layout, answer.text, gen, reqMark, answer.began)) {
            if (lOld.has(at)) { if (!lQ.includes(at)) lQ.push(at); tempPause = Math.max(tempPause, Date.now() + 1000); armP(); }
            else if (reqMark === activeMark) prefetched.add(key);
          }
        }
        if ((lQ.length || queue.length) && canPrefetch()) { await waitGap(); if (gen !== generation) break; }
      }
      if (lQ.length) armP();
    } finally { prefetching = false; }
  }

  function schedulePrefetch(info) {
    if (!info) return;
    const { at, layout, mark, force } = info;
    const addresses = info.addresses?.length ? info.addresses : info.lines ? extractMenu(info.lines) : null;
    if (typeof at === "string") { activeAt = at; if (at && at !== sAt) sSet(at, kept.get(makeKey(at, layoutQuery))?.live ?? null); }
    if (typeof layout === "string" && layout !== layoutQuery) { layoutQuery = layout; prefetched.clear(); recentOnly = false; }
    if (Array.isArray(addresses) && addresses.length) menuList = addresses;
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
    if (typeof next.aheadOk === "boolean") aheadOk = next.aheadOk;
    if (currentMe === null && typeof next.me === "string" && next.me && !flags.stopped) currentMe = next.me;
    for (const at of Array.isArray(next.blocked) ? next.blocked : []) if (typeof at === "string") blocked.add(at);
    for (const e of Array.isArray(next.opened) ? next.opened : []) if (Array.isArray(e) && typeof e[0] === "string") openedAt.set(e[0], Number(e[1]) || 0);
    const hadM = activeMark;
    if (typeof next.layout === "string" && next.layout !== layoutQuery) { layoutQuery = next.layout; sHold(); }
    if (typeof next.activeAt === "string") {
      activeAt = next.activeAt;
      if (activeAt !== sAt) { const e = kept.get(makeKey(activeAt, layoutQuery)); sSet(activeAt, e && (!next.fetchedAt || next.fetchedAt === e.fetchedAt) ? e.live : null); sScr(1); }
    }
    setMark(next.activeMark);
    if (line?.state() && hadM !== undefined && activeMark !== hadM && sAt && !lFr(sAt, sLv)) sDue = 1;
    if (next.due && next.due === sAt && lOld.has(sAt)) sDue = 1;
    askS();
    if (!canPrefetch()) cancelPrefetch(true);
    else if (lQ.length || queue.length) pumpPrefetch();
  }

  const handlers = {
    request: (a, id) => doRequest({ ...a, id }),
    judge: (a, id) => judgeAt(a, id),
    extractPress: (a) => extractPress(a.lines, a.source),
    abort: (a) => { const s = inFlight.get(a.id); if (s) { inFlight.delete(a.id); s.abort(); } },
    noteOpened: (a) => { noteOpened(a.at); if (typeof a.at === "string" && a.at) { activeAt = a.at; sSet(a.at, kept.get(makeKey(a.at, layoutQuery))?.live ?? null); } },
    clear: () => (clearAll(), true),
    dropStore: () => (dropStore(), ownUntil = Date.now() + OWN_MS, ownLimit = true, true),
    nav: () => (nav(), true),
    ping: () => true,
    woke: () => (line?.woke(), true),
    doubt: () => (line?.doubt(), true),
    schedulePrefetch: (a) => (schedulePrefetch(a), true),
    setState: (a) => (setState(a), true),
    stats: () => ({ count: kept.size, bytes: keptBytes, blocked: blocked.size, queue: queue.length, aheadOk }),
    getPage: (a) => getPage(a.at, a.layout, a.used, a.held),
  };
  return async (data, send) => {
    const fn = data && Object.prototype.hasOwnProperty.call(handlers, data.cmd) && handlers[data.cmd];
    if (!fn) return;
    const result = await fn(data.args, data.id);
    if (data.id !== undefined) send({ id: data.id, result });
  };
}

if (typeof WorkerGlobalScope !== "undefined" && typeof self !== "undefined" && self instanceof WorkerGlobalScope) {
  const Ws = typeof WebSocket === "function" ? WebSocket : null;
  const handle = makePagesCore((event) => self.postMessage(event), Ws ? {
    open: (url) => new Ws(url), now: () => Date.now(), after: (ms, fn) => { const id = setTimeout(fn, ms); return () => clearTimeout(id); },
    random: () => Math.random(), location: self.location,
  } : null);
  self.onmessage = (event) => handle(event.data, (reply) => self.postMessage(reply));
}
