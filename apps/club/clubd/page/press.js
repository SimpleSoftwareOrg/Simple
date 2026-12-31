const LINE_MAX = 50;
const QUEUE_MS = 60000;
const LOOK_MS = 1000;
const SILENT_429_MS = 3000;
const TRIES_MS = [2000, 5000, 10000, 30000];
const MANY_MS = 10000;

export function makePressLine(tools) {
  const queue = [];
  let active = null;
  let paused = false;
  let timer = 0;
  let tries = 0;
  let dirty = false;
  let dirtyAt = 0;
  const waited = new Set();

  const clearWait = () => {
    clearTimeout(timer);
    timer = 0;
  };
  const hasOn = (surface) => Boolean(surface) && queue.some((item) => item.here.surface === surface);
  const later = (wait) => {
    clearWait();
    paused = true;
    timer = setTimeout(() => {
      timer = 0;
      paused = false;
      pump();
    }, wait);
  };
  const hold = (item) => {
    queue.unshift(item);
    active = null;
    tools.setBusy(0);
    if (!tools.asking()) tools.bar(false);
  };
  const unsent = ({ tap, thing, seen }) => ({ tap, thing, seen });
  const notTaken = (item) => {
    if (item.unsure) return;
    item.note.q = unsent(item.sent);
    tools.keep(item.sent.number, item.note);
  };
  const dropTag = (item) => {
    const tag = item.tag;
    item.tag = null;
    if (tag) tools.release(item.here, tag, false, queue.some((other) => other !== item && other.here.surface === item.here.surface));
  };
  const backOff = (item, status, after) => {
    if (status === 401) {
      notTaken(item);
      dropTag(item);
      hold(item);
      paused = true;
      return tools.refused(401);
    }
    if (status === 429) {
      notTaken(item);
      const wait = after > 0 ? after * 1000 : MANY_MS;
      if (wait >= SILENT_429_MS) {
        tools.refused(429);
        dropTag(item);
      }
      hold(item);
      return later(wait);
    }
    item.unsure = true;
    dropTag(item);
    hold(item);
    tools.tell();
    tools.plan();
    later(TRIES_MS[Math.min(tries, TRIES_MS.length - 1)]);
    if (tries < TRIES_MS.length - 1) tries++;
  };
  async function finish(item, answer) {
    const { status, text, after } = answer;
    if (status === 401 || status === 429 || status === 0) return backOff(item, status, after);
    tries = 0;
    const { sent, here, note, tag } = item;
    const data = tools.parsed(text);
    const shut = status === 403 || status === 404;
    const end = status === 200 ? data?.outcome : shut && "not_done";
    const words = shut ? tools.noButton : String(data?.words ?? "").slice(0, 200);
    if (["done", "refused", "waits", "not_done"].includes(end)) {
      tools.keep(sent.number, Object.assign(note, { o: end, w: words }));
    } else if (!end && words) {
      tools.noted("refused", words);
    }
    active = null;
    tools.setBusy(0);
    if (!tools.asking()) tools.bar(false);
    if (end === "done") {
      tools.onDone(note);
      waited.add(sent.number);
      if (!dirty) {
        dirty = true;
        dirtyAt = Date.now();
      }
    }
    const more = queue.length > 0;
    const same = tools.top()?.at === here.at;
    let told = false;
    if (dirty && (!more || Date.now() - dirtyAt >= LOOK_MS)) {
      dirty = false;
      dirtyAt = 0;
      waited.clear();
      told = await tools.look(tools.goal(), end === "done" && same ? tag : null);
    }
    tools.tell();
    tools.plan();
    if (!(end === "done" && told)) tools.release(here, tag, end === "done", hasOn(here.surface));
    pump();
  }
  async function pump() {
    if (active || paused || !queue.length || tools.cannot()) return;
    const item = queue.shift();
    active = item;
    delete item.note.q;
    tools.keep(item.sent.number, item.note);
    const late = setTimeout(tools.bar, tools.lineMs, true);
    tools.setBusy(item.sent.number);
    const answer = await tools.send(item);
    clearTimeout(late);
    if (answer.status !== 200) tools.felt("broke", item.tag);
    await finish(item, answer);
  }
  function add(sent, tag, here, note) {
    if (queue.length + (active ? 1 : 0) >= LINE_MAX) {
      tools.noted("refused", tools.busyWords);
      return tools.release(here, tag, false, hasOn(here.surface));
    }
    note.q = unsent(sent);
    if (!tools.keep(sent.number, note) && !note.s) {
      tools.forget(sent.number);
      tools.fail("refused", tools.noNote);
      return tools.release(here, tag, false, hasOn(here.surface));
    }
    queue.push({ sent, tag, here, note });
    pump();
  }
  function resume() {
    if (tools.signedOut()) return;
    const who = tools.me();
    for (let index = queue.length - 1; index >= 0; index--) {
      if (who && queue[index].note.m && queue[index].note.m !== who) queue.splice(index, 1);
    }
    const known = new Set(queue.map((item) => item.sent.number));
    if (active) known.add(active.sent.number);
    for (const [number, note] of tools.mine()) {
      if (!note.q || known.has(number)) continue;
      if (Date.now() - note.t > QUEUE_MS) {
        delete note.q;
        tools.keep(number, Object.assign(note, { o: "unsent", w: tools.unsent }));
      } else if (queue.length + (active ? 1 : 0) < LINE_MAX) {
        const { tap, thing, seen } = note.q;
        queue.push({ sent: { tap, thing, seen, number }, tag: null, here: { at: note.p, me: note.m, surface: null, title: note.n }, note });
      }
    }
    clearWait();
    paused = false;
    pump();
  }
  return {
    add,
    resume,
    holds: (number) => waited.has(number),
  };
}
