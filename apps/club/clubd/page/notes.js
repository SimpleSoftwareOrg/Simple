const PREFIX = "was.";
const KEPT_MS = 604800000;
const HEX_32 = /^[0-9a-f]{32}$/;

export function makeNotes() {
  const spare = new Map();
  let cache = null;

  const parsed = (text) => {
    try {
      return JSON.parse(text);
    } catch {
      return null;
    }
  };
  const valid = (number, note) =>
    HEX_32.test(number) && Number.isFinite(note?.t) && typeof note.m === "string" && typeof note.p === "string" && Date.now() - note.t < KEPT_MS;
  const copy = (note) => (note.q ? { ...note, q: { ...note.q } } : { ...note });

  function keep(number, note) {
    const saved = copy(note);
    const text = JSON.stringify(saved);
    try {
      localStorage.setItem(`was.${number}`, text);
      if (localStorage.getItem(`was.${number}`) === text) {
        spare.delete(number);
        if (cache) cache.set(number, saved);
        return true;
      }
    } catch {
    }
    spare.set(number, saved);
    if (cache) cache.set(number, saved);
    return false;
  }

  function loadOne(number, target) {
    if (spare.has(number)) {
      target.set(number, spare.get(number));
      return;
    }
    const raw = localStorage.getItem(`${PREFIX}${number}`);
    if (raw === null) {
      target.delete(number);
      return;
    }
    const note = parsed(raw);
    if (valid(number, note)) {
      if (note.t > Date.now()) {
        note.t = Date.now();
        keep(number, note);
      }
      target.set(number, note);
    } else {
      target.delete(number);
      localStorage.removeItem(`was.${number}`);
    }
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
    } catch {
    }
    for (const [number, note] of spare) all.set(number, note);
    if (ok) cache = all;
    return all;
  }

  function read(number) {
    if (spare.has(number)) return spare.get(number);
    try {
      const note = parsed(localStorage.getItem(`${PREFIX}${number}`));
      if (!valid(number, note)) {
        if (cache) cache.delete(number);
        return null;
      }
      if (cache) cache.set(number, note);
      return note;
    } catch {
      return undefined;
    }
  }

  function forget(number) {
    spare.delete(number);
    if (cache) cache.delete(number);
    try {
      localStorage.removeItem(`was.${number}`);
    } catch {
    }
  }

  const oldest = () => [...stored()].sort((one, other) => one[1].t - other[1].t || (one[0] > other[0] ? 1 : -1));

  function renew(event) {
    try {
      if (event?.storageArea && event.storageArea !== localStorage) return;
    } catch {
      return;
    }
    const key = event?.key;
    if (typeof key !== "string") {
      cache = null;
    } else if (cache && key.startsWith("was.")) {
      try {
        loadOne(key.slice(4), cache);
      } catch {
        cache = null;
      }
    }
  }

  return { parsed, stored, read, keep, forget, oldest, renew };
}
