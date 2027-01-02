const LINE_MAX = 50, QUEUE_MS = 60000, SURE_MS = 120000, LOOK_MS = 1000, KEEP_MS = 600000;
const WAIT_MAX = 60000, MANY_MS = 10000;
const TRIES_MS = [2000, 5000, 10000, 30000], BUSY_MS = [1000, 2000, 5000, 10000];
const SHUT = [400, 403, 404, 405, 413, 415], KNOWN = ["done", "refused", "waits", "not_done"];
const safe = (f, ...a) => { try { return f?.(...a); } catch {} };
const gone = (n) => n === null || Boolean(n?.o);
const clamp = (v, lo, hi) => Math.min(Math.max(v, lo), hi);
const timed = (fn, ms) => new Promise((res) => {
  const end = (v) => { clearTimeout(k); res(v); };
  const k = setTimeout(end, ms, false);
  try { Promise.resolve(fn()).then(end, () => end(false)); } catch { end(false); }
});

export function makePressLine(t) {
  const q = [], waited = new Set(), longMs = t.longMs ?? 10000, sureMs = t.sureMs ?? SURE_MS;
  let active = null, running = false, again = false, paused = false, until = 0, timer = 0, rest = 0, tries = 0, bt = 0, dirty = false, dirtyAt = 0, owed = false, adopted = false;

  const full = () => q.length + Number(Boolean(active)) >= LINE_MAX;
  const hasOn = (s, skip) => Boolean(s) && ((active && active !== skip && active.here.surface === s) || q.some((x) => x !== skip && x.here.surface === s));
  const clear = () => { active = null; t.setBusy(0); t.asking() || t.bar(false); };
  const notify = () => { safe(t.tell); safe(t.plan); };
  const clearDirty = (k) => { if (k && dirty) owed = true; dirty = false; dirtyAt = 0; waited.clear(); };
  const drop = (x, off) => {
    const tag = x.tag;
    x.tag = null;
    if (tag) safe(t.release, x.here, tag, false, hasOn(x.here.surface, x));
    if (off) clear();
  };
  const hold = (x) => { q.unshift(x); clear(); };
  const cached = (x) => t.cached?.(x.id), read = (x) => t.read?.(x.id);
  const expiredNote = (n, src) => { const a = Date.now() - n.t; return (!src && (n.unchecked || a > QUEUE_MS)) || a > KEEP_MS; };
  const save = (id, { q: _, source: _s, unchecked: _u, ...n }, o, w) => { const next = { ...n, o, w }; t.keep(id, next); return next; };
  const giveUp = (x) => { tries = bt = 0; drop(x, 1); safe(t.unsure, x.id); notify(); };
  const unpause = () => { until = 0; paused = false; if (owed) { dirty = true; dirtyAt = 0; owed = false; } pump(); };
  const later = (ms) => {
    clearTimeout(timer); paused = true;
    const d = clamp(ms, 0, WAIT_MAX);
    rest = ms > WAIT_MAX ? ms - d : 0;
    timer = setTimeout(() => { timer = 0; rest > 0 ? later(rest) : unpause(); }, d);
  };
  const notTaken = (x, cur) => {
    const { tap, thing, seen } = x.sent;
    if (!x.unsure && !gone(cur)) { x.note = { ...(cur ?? x.note), q: { tap, thing, seen }, ...(x.source ? { source: x.source } : {}) }; t.keep(x.id, x.note); }
  };
  const backOff = (x, st, after) => {
    const raw = read(x), cur = raw === undefined ? cached(x) : raw;
    clearDirty(1);
    if (gone(cur)) { drop(x, 1); if (!st) notify(); return false; }
    if (st === 401) { notTaken(x, cur); drop(x); hold(x); paused = true; t.refused(401); return true; }
    let ms = 0;
    if (st) {
      notTaken(x, cur);
      const a = after > 0;
      ms = a ? clamp(after * 1000, 1000, WAIT_MAX) : st === 429 ? MANY_MS : BUSY_MS[bt];
      if (!a && st !== 429 && bt < 3) bt++;
      until = Date.now() + ms;
    } else {
      if (Date.now() - x.note.t > sureMs) { giveUp(x); return false; }
      x.unsure = true; safe(t.lost); drop(x); hold(x); notify();
      if (t.hidden?.()) { paused = true; return true; }
      ms = TRIES_MS[tries];
      if (tries < 3) tries++;
    }
    if (st) hold(x);
    later(ms);
    return true;
  };
  const record = (x, st, text, cur) => {
    const data = t.parsed(text), shut = SHUT.includes(st), out = st === 200 ? data?.outcome : "";
    const end = KNOWN.includes(out) ? out : shut || (st === 200 && out && out !== "unknown") ? "not_done" : "";
    const raw = String(data?.words ?? "").slice(0, 200), w = shut ? raw || t.noButton : raw;
    if (end) {
      if (cur !== null && (!cur?.o || cur.o === "waits")) x.note = save(x.id, cur ?? x.note, end, w);
    } else if (!out && w) t.noted("refused", w);
    return end;
  };
  const prep = (x) => {
    const who = t.me();
    if (who && x.note.m !== who) return drop(x);
    const cur = read(x);
    if (cur === null || (cur && !x.unsure && !cur.q)) return drop(x);
    if (cur?.o) { x.note = cur; tries = bt = 0; drop(x); return x.unsure && notify(); }
    const base = cur ?? x.note;
    if (x.unsure && t.hidden?.()) { clearDirty(1); hold(x); paused = true; return -1; }
    if (x.unsure && Date.now() - base.t > sureMs) return giveUp(x);
    if (!x.unsure && expiredNote(base, x.source)) return expire(x, base);
    if (!x.unsure && (!(x.okAt > 0) || Date.now() - x.okAt > QUEUE_MS)) return 2;
    const { q: _, unchecked: _u, ...next } = base;
    x.note = next; t.keep(x.id, next);
    return 1;
  };
  const endCheck = (x, off) => { if (!read(x)?.o) t.forget(x.id); safe(t.felt, "ended", x.tag, "failed"); drop(x, off); };
  const expire = (x, base = x.note) => {
    const cur = read(x);
    if (gone(cur)) { if (cur?.o) x.note = cur; drop(x, 1); return notify(); }
    save(x.id, cur ?? base, "unsent", t.unsent); drop(x, 1); notify();
  };
  async function check(x) {
    if (t.hidden?.()) { clearDirty(1); hold(x); paused = true; return; }
    t.setBusy(x.id);
    const began = Date.now(), r = await t.judge?.(x).catch(() => ({ st: 0 }));
    if (x.dropped) return;
    const cur = read(x), base = cur ?? x.note;
    if (cur === null || cur?.o || (cur && !cur.q)) { if (cur?.o) { x.note = cur; notify(); } return drop(x, 1); }
    if (r === 401 || r?.status === 401) { hold(x); paused = true; return t.refused(401); }
    if (r?.ok) {
      const at = r.began > 0 ? Math.min(r.began, began) : began;
      if (Date.now() - at <= QUEUE_MS) x.okAt = at;
      tries = bt = until = 0; q.unshift(x); return clear();
    }
    if (r?.ok === false) { endCheck(x, 1); return safe(t.changed, x.here, r.fg); }
    if (r?.retryNow) { q.unshift(x); return clear(); }
    if (Date.now() - base.t > KEEP_MS) return expire(x, base);
    const st = r?.st || 0, a = r?.after > 0;
    const ms = r?.ms || (a ? clamp(r.after * 1000, 1000, WAIT_MAX) : st === 429 ? MANY_MS : st ? BUSY_MS[bt] : TRIES_MS[tries]);
    clearDirty(1); if (st || a) until = Date.now() + ms;
    if (!a && st !== 429) st ? bt < 3 && bt++ : tries < 3 && tries++;
    hold(x); paused = true; (!t.hidden?.() || st === 429 || a) && later(ms);
  }
  async function finish(x, ans) {
    let held = false, end = "", told = false;
    try {
      if ([401, 409, 429, 503, 0].includes(ans.status)) return (held = backOff(x, ans.status, ans.after));
      const cur = read(x), base = cur === undefined ? cached(x) : cur;
      tries = bt = until = 0;
      end = record(x, ans.status, ans.text, base);
      if (!end) safe(t.lost);
      if (end === "done") safe(t.onDone, x.note, x.id);
      clear();
      if (end === "done") { waited.add(x.id); if (!dirty) { dirty = true; dirtyAt = Date.now(); } }
      if (dirty && (!q.length || Date.now() - dirtyAt >= LOOK_MS)) {
        clearDirty(0);
        told = await timed(() => t.look(t.goal(), end === "done" && t.top()?.at === x.here.at ? x.tag : null), longMs);
      }
    } finally {
      if (active === x) clear();
      if (!held) { notify(); if (!(end === "done" && told)) safe(t.release, x.here, x.tag, end === "done", hasOn(x.here.surface)); }
    }
    return held;
  }
  async function pump() {
    again = true;
    if (running) return;
    running = true;
    while (again) { again = false; await drain().catch(() => {}); }
    running = false;
    if (dirty && !paused && !q.length) {
      clearDirty(1);
      if (!t.asking()) { owed = false; timed(() => t.look(t.goal(), null), longMs); }
    }
  }
  async function drain() {
    while (!paused && !t.cannot() && q.length) {
      const x = active = q.shift();
      let late = 0;
      try {
        const go = prep(x);
        if (go === 2) { await check(x); continue; }
        if (go !== 1) continue;
        late = setTimeout(t.bar, t.lineMs, true); t.setBusy(x.id);
        let ans;
        try { ans = await t.send(x, !q.length); } catch { ans = { status: 0, text: "", after: 0 }; }
        clearTimeout(late);
        if (ans.status !== 200) safe(t.felt, "broke", x.tag);
        await finish(x, ans);
      } catch {} finally { clearTimeout(late); if (active === x) clear(); }
    }
  }
  function add(sent, tag, here, note, source, needCheck) {
    const free = () => t.release(here, tag, false, hasOn(here.surface));
    if (full()) { t.noted("refused", t.busyWords); return free(); }
    if (needCheck && !source) { safe(t.felt, "ended", tag, "failed"); safe(t.changed, here); return free(); }
    const { tap, thing, seen } = sent;
    note.q = { tap, thing, seen };
    if (source) note.source = source;
    if (needCheck) note.unchecked = true;
    if (!t.keep(sent.number, note) && !note.s) { t.forget(sent.number); t.fail("refused", t.noNote); return free(); }
    q.push({ id: sent.number, sent, tag, here, note, source, okAt: needCheck ? 0 : Date.now() });
    pump();
  }
  function dropChecks() {
    for (let i = q.length - 1; i >= 0; i--) if (q[i].okAt === 0 && !q[i].unsure) endCheck(q.splice(i, 1)[0]);
    if (active && active.okAt === 0 && !active.unsure) { active.dropped = 1; endCheck(active, 1); }
  }
  function resume(fromLook = false) {
    if (fromLook) owed = false;
    if (t.signedOut()) return;
    const who = t.me();
    for (let i = q.length - 1; i >= 0; i--) if (who && q[i].note.m !== who) drop(q.splice(i, 1)[0]);
    const known = new Set(q.map((x) => x.id));
    if (active) known.add(active.id);
    const adopt = fromLook && !adopted;
    if (adopt) adopted = true;
    let expired = false, added = false;
    for (const [id, note] of t.mine()) {
      if (!note.q || note.o || known.has(id)) continue;
      const src = note.source || "";
      if (expiredNote(note, src)) { save(id, note, "unsent", t.unsent); expired = true; }
      else if (adopt && !full()) {
        const here = { at: note.p, me: note.m, surface: null, title: note.n };
        q.push({ id, sent: { ...note.q, number: id }, tag: null, here, note: { ...note }, source: src, okAt: src ? 0 : note.t });
        added = true;
      }
    }
    if (added && q.length > 1) q.sort((a, b) => a.note.t - b.note.t);
    if (expired) notify();
    if (until && Date.now() < until) return timer || later(until - Date.now());
    clearTimeout(timer); timer = 0; unpause();
  }
  return { add, resume, dropChecks, hasOn, holds: (n) => waited.has(n) };
}
