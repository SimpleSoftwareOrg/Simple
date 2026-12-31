const LINE_MAX = 50, QUEUE_MS = 60000, SURE_MS = 120000, LOOK_MS = 1000, KEEP_MS = 600000;
const WAIT_MAX = 30000, MANY_MS = 10000;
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
  const cached = (x) => t.cached?.(x.id);
  const save = (id, { q: _, ...n }, o, w) => { const next = { ...n, o, w }; t.keep(id, next); return next; };
  const giveUp = (x) => { tries = bt = 0; drop(x, 1); safe(t.unsure, x.id); notify(); };
  const unpause = () => { until = 0; paused = false; if (owed) { dirty = true; dirtyAt = 0; owed = false; } pump(); };
  const later = (ms) => {
    clearTimeout(timer); paused = true;
    const d = clamp(ms, 0, WAIT_MAX);
    rest = ms > WAIT_MAX ? ms - d : 0;
    timer = setTimeout(() => { timer = 0; rest > 0 ? later(rest) : unpause(); }, d);
  };
  const notTaken = (x) => {
    if (x.unsure) return;
    const cur = cached(x), { tap, thing, seen } = x.sent;
    if (!gone(cur)) { x.note = { ...(cur ?? x.note), q: { tap, thing, seen } }; t.keep(x.id, x.note); }
  };
  const backOff = (x, st, after) => {
    clearDirty(1);
    if (st === 401) { notTaken(x); drop(x); hold(x); paused = true; t.refused(401); return true; }
    if (gone(cached(x))) { drop(x, 1); if (!st) notify(); return false; }
    let ms = 0;
    if (st) {
      notTaken(x);
      const a = after > 0;
      ms = a ? clamp(after * 1000, 1000, WAIT_MAX) : st === 429 ? MANY_MS : BUSY_MS[bt];
      if (!a && st !== 429 && bt < 3) bt++;
      until = Date.now() + ms;
    } else {
      if (Date.now() - x.note.t > sureMs) { giveUp(x); return false; }
      x.unsure = true; drop(x); hold(x); notify();
      if (t.hidden?.()) { paused = true; return true; }
      ms = TRIES_MS[tries];
      if (tries < 3) tries++;
    }
    if (st) hold(x);
    later(ms);
    return true;
  };
  const record = (x, st, text) => {
    const data = t.parsed(text), shut = SHUT.includes(st), out = st === 200 ? data?.outcome : "";
    const end = KNOWN.includes(out) ? out : shut || (st === 200 && out && out !== "unknown") ? "not_done" : "";
    const raw = String(data?.words ?? "").slice(0, 200), w = shut ? raw || t.noButton : raw;
    if (end) {
      const cur = cached(x);
      if (cur !== null && (!cur?.o || cur.o === "waits")) x.note = save(x.id, cur ?? x.note, end, w);
    } else if (!out && w) t.noted("refused", w);
    return end;
  };
  const prep = (x) => {
    const who = t.me();
    if (who && x.note.m !== who) return drop(x);
    const cur = t.read?.(x.id);
    if (cur === null || (cur && !x.unsure && !cur.q)) return drop(x);
    if (cur?.o) { x.note = cur; tries = bt = 0; drop(x); return x.unsure && notify(); }
    const base = cur ?? x.note, age = Date.now() - base.t;
    if (x.unsure && t.hidden?.()) { clearDirty(1); hold(x); paused = true; return -1; }
    if (x.unsure && age > sureMs) return giveUp(x);
    if (!x.unsure && age > KEEP_MS) { save(x.id, base, "unsent", t.unsent); drop(x, 1); return notify(); }
    if (!x.unsure && ((x.check && !x.ok) || (age > QUEUE_MS && !x.rechecked))) return 2;
    const { q: _, ...next } = base;
    x.note = next; t.keep(x.id, next);
    return 1;
  };
  const endCheck = (x, off) => { t.forget(x.id); safe(t.felt, "ended", x.tag, "failed"); drop(x, off); };
  const expire = (x) => { save(x.id, x.note, "unsent", t.unsent); drop(x, 1); notify(); };
  async function check(x) {
    if (t.hidden?.()) { clearDirty(1); hold(x); paused = true; return; }
    t.setBusy(x.id);
    const r = await t.judge?.(x).catch(() => ({ st: 0 }));
    if (x.dropped) return;
    if (r === 401 || r?.status === 401) { hold(x); paused = true; return t.refused(401); }
    if (!r || (!r.ok && r.ok !== false && !r.retryNow && Date.now() - x.note.t > KEEP_MS)) return expire(x);
    if (r.ok) { x.ok = x.rechecked = true; tries = bt = until = 0; q.unshift(x); return clear(); }
    if (r.ok === false) { endCheck(x, 1); return safe(t.changed, x.here, r.fg); }
    if (r.retryNow) { q.unshift(x); return clear(); }
    const st = r.st, ms = r.ms || (st === 429 ? MANY_MS : st ? BUSY_MS[bt] : TRIES_MS[tries]);
    clearDirty(1); if (st === 429) until = Date.now() + ms; else if (st && bt < 3) bt++; else if (!st && tries < 3) tries++;
    hold(x); paused = true; (!t.hidden?.() || st === 429) && later(ms);
  }
  async function finish(x, ans) {
    let held = false, end = "", told = false;
    try {
      if ([401, 409, 429, 503, 0].includes(ans.status)) return (held = backOff(x, ans.status, ans.after));
      tries = bt = until = 0;
      end = record(x, ans.status, ans.text); clear();
      if (end === "done") { safe(t.onDone, x.note); waited.add(x.id); if (!dirty) { dirty = true; dirtyAt = Date.now(); } }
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
        try { ans = await t.send(x); } catch { ans = { status: 0, text: "", after: 0 }; }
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
    if (!t.keep(sent.number, note) && !note.s) { t.forget(sent.number); t.fail("refused", t.noNote); return free(); }
    q.push({ id: sent.number, sent, tag, here, note, source, check: Boolean(needCheck), ok: !needCheck, waitSince: Date.now() });
    pump();
  }
  function dropChecks() {
    for (let i = q.length - 1; i >= 0; i--) if (q[i].check && !q[i].ok) endCheck(q.splice(i, 1)[0]);
    if (active?.check && !active.ok) { active.dropped = 1; endCheck(active, 1); }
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
      if (Date.now() - note.t > QUEUE_MS) { save(id, note, "unsent", t.unsent); expired = true; }
      else if (adopt && !full()) {
        q.push({ id, sent: { ...note.q, number: id }, tag: null, here: { at: note.p, me: note.m, surface: null, title: note.n }, note: { ...note } });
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
