const PREFIX = "was.";
const KEPT_MS = 604800000;
const HEX_32 = /^[0-9a-f]{32}$/;

export function makeNotes() {
  const spare = new Map();
  let cache = null;
  const parsed = (text) => { try { return JSON.parse(text); } catch { return null; } };
  const valid = (number, note) =>
    HEX_32.test(number) && Number.isFinite(note?.t) && typeof note.m === "string" && typeof note.p === "string" && Date.now() - note.t < KEPT_MS;
  const copy = (note) => (note.q ? { ...note, q: { ...note.q } } : { ...note });
  const put = (number, note) => cache?.set(number, note);
  const del = (number) => cache?.delete(number);

  function keep(number, note) {
    const saved = copy(note);
    const text = JSON.stringify(saved);
    try {
      localStorage.setItem(`was.${number}`, text);
      if (localStorage.getItem(`was.${number}`) === text) {
        spare.delete(number);
        put(number, saved);
        return true;
      }
    } catch {}
    spare.set(number, saved);
    put(number, saved);
    return false;
  }
  function loadOne(number, target) {
    if (spare.has(number)) return target.set(number, spare.get(number));
    const raw = localStorage.getItem(`${PREFIX}${number}`);
    if (raw === null) return target.delete(number);
    const note = parsed(raw);
    if (!valid(number, note)) {
      target.delete(number);
      return forget(number);
    }
    if (note.t > Date.now()) {
      note.t = Date.now();
      keep(number, note);
    }
    target.set(number, note);
  }
  function stored() {
    if (cache) return cache;
    const all = new Map();
    let ok = false;
    try {
      for (let index = localStorage.length - 1; index >= 0; index--) {
        const key = localStorage.key(index);
        if (!key.startsWith("was.")) continue;
        loadOne(key.slice(4), all);
      }
      ok = true;
    } catch {}
    for (const [number, note] of spare) all.set(number, note);
    if (ok) cache = all;
    return all;
  }
  function read(number) {
    if (spare.has(number)) return spare.get(number);
    try {
      const note = parsed(localStorage.getItem(`${PREFIX}${number}`));
      if (!valid(number, note)) {
        del(number);
        return null;
      }
      put(number, note);
      return note;
    } catch { return undefined; }
  }
  function forget(number) {
    spare.delete(number);
    del(number);
    try { localStorage.removeItem(`was.${number}`); } catch {}
  }
  const oldest = () => [...stored()].sort((one, other) => one[1].t - other[1].t || (one[0] > other[0] ? 1 : -1));
  const mine = (me) => oldest().filter(([, note]) => me !== "" && note.m === (me ?? ""));
  const pending = (note) => !note.q && (!note.o || note.o === "waits");
  const wanted = (me, older, things) => {
    if (older || me === "") return "";
    const all = me === null ? oldest() : mine(me);
    const due = all.filter(([number, note]) => pending(note) || !things.has(number));
    return due.sort((one, other) => pending(other[1]) - pending(one[1])).slice(0, 8).map(([number]) => number).join(".");
  };
  function renew(event) {
    try { if (event?.storageArea && event.storageArea !== localStorage) return; } catch { return; }
    const key = event?.key;
    if (typeof key !== "string") cache = null;
    else if (cache && key.startsWith("was.")) try { loadOne(key.slice(4), cache); } catch { cache = null; }
  }
  return { parsed, stored, read, keep, forget, oldest, mine, pending, wanted, renew };
}

// Refreshes: eight at once, then one every three seconds. A tap that opens another page never waits for them, only for the server.
// What the line asks for leaves half of the room to the person.
export function makeRate(longMs, after, stopT, run) {
  const busy = [1000, 2000, 5000, 10000], most = 8, eachMs = 3000;
  let timer = 0, until = 0, renewAt = 0, tries = 0, status = 0, goal = null, room = most, roomAt = 0;
  const left = () => Math.max(0, until - Date.now());
  const refill = (now) => { room = Math.min(most, room + Math.max(0, now - roomAt) / eachMs); roomAt = now; };
  const wait = (renew, opens, auto) => {
    const now = Date.now(), need = auto ? most / 2 : 1, gap = renew && auto && renewAt ? Math.max(0, renewAt + 2000 - now) : 0;
    refill(now);
    return Math.max(left(), gap, opens || room >= need ? 0 : Math.ceil((need - room) * eachMs));
  };
  const due = () => (goal ? wait(goal.revalidate, !goal.revalidate, goal.auto) : left());
  const arm = () => { stopT(timer); const d = due(); timer = goal && d > 0 ? after(fire, d) : 0; };
  const fire = () => { timer = 0; if (due() > 0) return arm(); if (!goal || !run()) return; const g = goal; goal = null; run(g); };
  const drop = () => { stopT(timer); timer = 0; goal = null; };
  return {
    left, waitMs: wait, lastStatus: () => status, waiting: () => Boolean(goal), drop,
    noteLook: (renew) => { const now = Date.now(); if (renew) renewAt = now; refill(now); room = Math.max(0, room - 1); },
    clearGoal: () => { drop(); tries = status = 0; },
    stop: () => { drop(); until = renewAt = tries = status = roomAt = 0; room = most; },
    hold: (g, top) => { goal = { ...g, ...(top?.at === g.at ? { revalidate: true } : {}) }; arm(); },
    note: (s, st) => {
      const b = !(s > 0) && (st === 503 || st === 409);
      const ms = s > 0 ? Math.min(Math.max(s * 1000, 1000), 60000) : st === 429 || st === undefined ? longMs : b ? busy[tries] : 0;
      if (b && tries < 3) tries++;
      if (ms) { until = Math.max(until, Date.now() + ms); if (st !== undefined) status = st; arm(); }
    },
    ready: () => { if (!timer && goal) due() > 0 ? arm() : fire(); },
  };
}
