const LINE_MS = 1000;
const SLOW_MS = 8000;
const LONG_MS = 10000;
const DRAW_MS = 45000;
const READ_MS = 20000;
const AWAY_MS = 20000;
const BACK_MS = 2000;
const DRAWN_MS = 500;
const MANY_MS = 10000;
const EMOJI_AGAIN_MS = 60000;
const TRIES_MS = [2000, 5000, 10000, 30000];
const CHANCE_MS = 5000;
const NARROW = 599;
const FLAT = 500;
const SIGN_WIDTH = 11;
const FRAMES = 60;
const AT_BYTES = 128;
const ASK_MS = [5000, 15000, 30000, 60000, 125000];
const SURE_MS = 120000;
const KEPT_MS = 2592000000;
const ADDRESS = /^(?:\/|\/nights|\/night\/20\d\d-(?:0[1-9]|1[0-2])-(?:0[1-9]|[12]\d|3[01])|\/shifts|\/bar|\/bar\/group\/(?:new-)?\d{1,10}|\/bar\/(?:new-)?\d{1,10}|\/knowhow|\/knowhow\/[1-9]\d{0,9}(?:\.[1-9]\d{0,9}){0,2}|\/posts|\/posts\/[0-9a-f]{32}|\/menu)(?:\?after=[a-z][a-z0-9_]{0,23}\.[A-Za-z0-9._-]{1,64})?$/;

const LOADING = "Loading";
const SLOW = "Still loading. Keep this page open.";
const SLOWER = "This connection is very slow. Keep the page open, or try again later.";
const LONG = "Still reading";
const CANNOT = "The page could not be drawn. Load it again, or open it in a current Safari, Chrome, Edge or Firefox.";
const REFUSED = "This page could not be shown.";
const LEFT = "Some of this page could not be shown. Load it again. If it stays like this, ask Claude.";
const LOST = "The picture was lost. Tap the page to bring it back, or load it again.";
const OVER = "Your sign-in is over.";
const AWAY = "Connecting again.";
const OFFLINE = "No connection.";
const MANY = "One moment. Too many at once.";
const NO_BUTTON = "This button does not work now. Look at the page.";
const UNSURE = "Not known whether it was done. Look at the page.";
const ASKING = "Not known yet. Asking again.";
const BUSY = "One moment. Your last press is still at work.";
const NO_NOTE = "Not sent: this browser cannot note it. Nothing was changed.";

const ORDER = ["cannot", "over", "lost", "refused", "away", "was", "left", "wait"];
const TROUBLE = { signs: 1, unsent: 2, left: 3, other: 4, refused: 5, lost: 6, broken: 7, package: 8 };
const NOTED = [[/^Signs no font has/, "signs"], [/it is not sent$/, "unsent"], [/the rest is left out$/, "left"], [/are sorted or filtered$/, "signs"]];

const FIELDS = /^text_input\.js:/;

const notes = {};
const troubles = new Set();
const told = new Set();
const feeding = new Map();
const spare = new Map();
const things = new Map();
const drawn = new Set();
const vain = new Set();
const eased = new Set();
let ready = null;
let pages = [];
let goal = null;
let shown = false;
let asking = null;
let leaving = false;
let fresh = false;
let again = false;
let clock = "";
let slow = [];
let failed = 0;
let tries = 0;
let retry = 0;
let hidden = 0;
let tags = 0;
let busy = 0;
let me = null;
let older = false;
let nag = 0;

const byId = (name) => document.getElementById(name);
const coarse = () => matchMedia("(pointer:coarse)").matches;
const reload = () => location.reload();
const top = () => pages.at(-1);
const plain = (at) => at.split("?")[0];
const known = (at) => at.length <= AT_BYTES && ADDRESS.test(at);
const own = () => (known(location.pathname + location.search) ? location.pathname + location.search : location.pathname);
const seen = () => (clock ? ` You see how it was at ${clock}.` : "");

function paint() {
  const note = notes[ORDER.find((kind) => notes[kind])];
  const alone = !shown || Boolean(notes.cannot);
  const stage = byId("stage");
  byId("notice").className = note ? (alone ? "alone" : "band") : "gone";
  byId("notice-text").textContent = note?.words ?? "";
  byId("notice-link").textContent = note?.label ?? "";
  byId("notice-link").hidden = !note?.label;
  stage.inert = alone;
  stage.ariaHidden = alone ? "true" : null;
}

function say(kind, words, label, press) {
  notes[kind] = words && { words, label, press };
  paint();
}

function trouble(kind) {
  if (!told.has(kind)) troubles.add(kind);
}

function stored() {
  const all = new Map(spare);
  try {
    for (let index = localStorage.length - 1; index >= 0; index--) {
      const key = localStorage.key(index);
      if (!key.startsWith("was.")) continue;
      const number = key.slice(4);
      let note = null;
      try {
        note = JSON.parse(localStorage.getItem(key));
      } catch {
      }
      if (/^[0-9a-f]{32}$/.test(number) && Number.isFinite(note?.t) && typeof note.m === "string" && typeof note.p === "string" && Date.now() - note.t < KEPT_MS) {
        if (note.t > Date.now()) keep(number, Object.assign(note, { t: Date.now() }));
        all.set(number, note);
      } else localStorage.removeItem(key);
    }
  } catch {
  }
  return all;
}

function keep(number, note) {
  const text = JSON.stringify(note);
  try {
    localStorage.setItem(`was.${number}`, text);
    if (localStorage.getItem(`was.${number}`) === text) {
      spare.delete(number);
      return true;
    }
  } catch {
  }
  spare.set(number, note);
  return false;
}

function forget(number) {
  spare.delete(number);
  try {
    localStorage.removeItem(`was.${number}`);
  } catch {
  }
}

const mine = () => [...stored()].filter(([, note]) => (me === null ? note.m === "" : me !== "" && note.m === me)).sort((one, other) => one[1].t - other[1].t);
const pending = (note) => !note.o || note.o === "waits";

function wanted() {
  if (older || me === "") return "";
  const all = me === null ? [...stored()].sort((one, other) => one[1].t - other[1].t) : mine();
  const due = all.filter(([number, note]) => pending(note) || !things.has(number));
  return due.sort((one, other) => pending(other[1]) - pending(one[1])).slice(0, 8).map(([number]) => number).join(".");
}

function learn(head) {
  if (typeof head.me === "string") me = head.me;
  const all = new Map(mine());
  for (const one of head.was ?? []) {
    const note = all.get(one.number);
    if (!note) continue;
    things.set(one.number, one);
    vain.delete(one.number);
    if (["done", "refused", "waits"].includes(one.outcome)) Object.assign(note, { o: one.outcome, w: String(one.words).slice(0, 200) });
    else if (one.outcome === "unknown" && !note.o && Date.now() - note.t > SURE_MS) Object.assign(note, { o: "unknown", w: UNSURE });
    else continue;
    keep(one.number, note);
  }
  if (notes.refused?.label === "OK" && [...all.values()].every((note) => note.o)) say("refused", "");
}

function tell() {
  const due = [];
  const open = [];
  for (const [number, note] of mine()) {
    if (note.o === "done" && drawn.has(number)) {
      if (!document.hidden) forget(number);
    } else if (note.o || vain.has(number)) due.push([number, note]);
    else if (number !== busy && !eased.has(number) && things.get(number)?.outcome !== "open") open.push([number, note]);
  }
  const [number, note] = due[0] ?? open[0] ?? [];
  if (!note) return say("was", "");
  const thing = things.get(number) ?? {};
  const to = thing.address ?? plain(note.p);
  const there = to !== plain(top()?.at ?? "");
  const title = thing.title ?? (there && note.n);
  const name = title ? `${title}: ` : "";
  if (!due.length) {
    return say("was", name + ASKING, "OK", () => {
      eased.add(number);
      tell();
    });
  }
  if (notes.refused?.label === "OK") say("refused", "");
  const words = `${name}${note.w ?? UNSURE}${due.length > 1 ? ` (1 of ${due.length})` : ""}`;
  return say("was", words, there ? "Open" : ({ done: "Show", not_done: "Load again" }[note.o] ?? "OK"), () => {
    forget(number);
    tell();
    if (there) go(to);
    else if (note.o === "not_done") reload();
    else look(goal);
  });
}

function plan() {
  clearTimeout(nag);
  const ages = mine().filter(([, note]) => pending(note)).map(([, note]) => Date.now() - note.t);
  const waits = ages.map((age) => ASK_MS.find((step) => step > age) - age).filter((wait) => wait > 0);
  if (waits.length) nag = setTimeout(ask, Math.min(...waits));
}

function settle(sent, began) {
  for (const [number, note] of mine()) {
    if (!note.o && (older || sent.includes(number)) && began - note.t > SURE_MS && things.get(number)?.outcome !== "open") vain.add(number);
  }
  tell();
  plan();
}

async function ask() {
  if (document.hidden || !goal) return;
  const began = Date.now();
  const sent = wanted() && address(true);
  const answer = sent ? await request(sent, new AbortController()) : {};
  if (answer.status === 400) older = true;
  if (answer.status === 200) {
    try {
      learn(JSON.parse(answer.text.split("\n")[0]));
    } catch {
    }
    if (me !== top()?.me) look();
  }
  settle(sent, began);
}

function holding() {
  if (!top()?.stamp) return "";
  return `&from=${top().at}&holds=${pages.map((page) => [page.surface, page.stamp, ...page.weight].join(".")).join(",")}`;
}

function colours() {
  try {
    const pen = new OffscreenCanvas(32, 24).getContext("2d", { willReadFrequently: true });
    pen.font = "16px emoji, sans-serif";
    pen.fillStyle = "#000";
    pen.textBaseline = "top";
    const tinted = (sign) => {
      pen.clearRect(0, 0, 32, 24);
      pen.fillText(sign, 0, 2);
      const data = pen.getImageData(0, 0, 32, 24).data;
      let count = 0;
      for (let index = 0; index < data.length; index += 4) {
        const spread = Math.max(data[index], data[index + 1], data[index + 2]) - Math.min(data[index], data[index + 1], data[index + 2]);
        if (data[index + 3] >= 128 && spread >= 64) count++;
      }
      return count;
    };
    const one = pen.measureText("\u{1F600}").width;
    const single = (sign) => {
      const wide = pen.measureText(sign).width;
      return wide > 0 && wide <= one * 1.25;
    };
    const signs = ["\u{1FAE0}", "\u{1F1E7}\u{1F1EC}", "\u{1FAF1}\u{1F3FB}\u200D\u{1FAF2}\u{1F3FC}"];
    return tinted("A") === 0 && signs.every((sign) => tinted(sign) >= 12 && single(sign));
  } catch {
    return false;
  }
}

let emoji = null;
let emojiTries = 0;
let emojiAt = 0;

const uiBase = () => document.querySelector("meta[name=\"jui\"]").content;

async function probeEmoji() {
  const now = performance.now();
  if (!shown || emoji !== null || emojiTries >= 3 || (emojiTries > 0 && now - emojiAt < EMOJI_AGAIN_MS)) return;
  emojiTries++;
  emojiAt = now;
  try {
    const answer = await request(`${uiBase()}js/signs.js`, new AbortController(), true);
    if (emoji !== null || !answer.ok || answer.text.length === 0) return;
    const judge = () => {
      if (emoji === null) emoji = colours();
    };
    if (typeof requestIdleCallback === "function") requestIdleCallback(judge);
    else setTimeout(judge, 200);
  } catch {
    return;
  }
}

function address(quiet) {
  const letter = parseFloat(getComputedStyle(document.documentElement).fontSize) / 16;
  const room = Math.round(innerWidth / letter);
  const wide = Math.min(Math.max(coarse() && innerHeight < FLAT ? Math.min(room, NARROW) : room, 200), 9999);
  const line = Math.min(Math.max(Math.round(wide / SIGN_WIDTH), 6), 80);
  const report = quiet ? "" : [...troubles].map((kind) => TROUBLE[kind]).sort().join(",");
  const was = wanted();
  return `/look?at=${goal.at}${holding()}&wide=${wide}&line=${line}&ground=${coarse() ? 1 : 0}${emoji ? "&emoji=1" : ""}${report ? `&trouble=${report}` : ""}${was ? `&was=${was}` : ""}`;
}

async function request(target, stop, full, body) {
  const wait = setTimeout(() => stop.abort(), body ? LONG_MS : READ_MS);
  try {
    const answer = await fetch(target, {
      method: body ? "POST" : "GET", body, credentials: "same-origin", redirect: "manual", cache: full ? "default" : "no-store",
      headers: body ? { "Content-Type": "application/json" } : { "X-Requested-With": "XMLHttpRequest" }, signal: stop.signal,
    });
    if (answer.type === "opaqueredirect") return { status: 401, text: "" };
    if (!full) return { status: answer.status, text: await answer.text() };
    const type = answer.headers.get("content-type") ?? "";
    if (!answer.ok || answer.redirected || !/^(?:text|application)\/(?:x-)?(?:java|ecma)script(?:\s*;|$)/i.test(type)) return { ok: false, text: "" };
    return { ok: true, text: await answer.text() };
  } catch {
    return { status: 0, text: "" };
  } finally {
    clearTimeout(wait);
  }
}

async function feed(lines) {
  const jui = await ready;
  const tag = `f${++tags}`;
  const url = URL.createObjectURL(new Blob([`${lines.join("\n")}\n`]));
  await new Promise((resolve) => {
    feeding.set(tag, resolve);
    jui.protocol.postMessage({ type: "stream", url, tag });
  });
  URL.revokeObjectURL(url);
}

const drop = (page) => JSON.stringify({ version: "1.0", deleteSurface: { surfaceId: page.surface } });

function read(text) {
  const [head, ...lines] = text.split("\n").filter(Boolean);
  const first = JSON.parse(head);
  if (first.stamp) return { ...first, lines, clock: /"as_of":"[^"]*?(\d+:\d+)/.exec(text)?.[1] ?? "" };
  const messages = lines.map((line) => JSON.parse(line));
  const place = messages.findIndex((message) => message.updateDataModel);
  return { title: first.title, surface: first.surface, me: first.me, was: first.was, lines, place, clock: /\d+:\d+/.exec(messages[place].updateDataModel.value._.read_at)?.[0] ?? "" };
}

function parted(page) {
  const held = top();
  if (!held) return page.lines;
  const same = page.lines.map((line, index) => line === held.lines[index]);
  if (held.stamp || page.lines.length !== held.lines.length || same.some((equal, index) => !equal && index !== page.place)) return [...pages.map(drop), ...page.lines];
  return same[page.place] ? [] : [page.lines[page.place]];
}

function laid(page) {
  const same = page.how === "stay" && page.lines.join() === top().lines.join();
  const old = page.how === "new" ? pages.filter((one) => !one.stamp) : [];
  if (page.how === "stay") pages.pop();
  if (page.how === "new") pages = pages.filter((one) => one.stamp && !page.drop.includes(one.surface));
  pages.push(page);
  return same ? [] : [...page.lines, ...old.map(drop)];
}

function written(page, from) {
  if (!page.stamp || page.at === own()) return;
  if (goal.push) history.pushState({ from }, "", page.at);
  else history.replaceState(history.state, "", page.at);
}

function named(page) {
  document.title = page.title || document.title;
  clock = page.clock;
  goal = { at: page.at };
}

async function take(text, sent, began) {
  const page = { ...read(text), at: goal.at };
  const from = top()?.at;
  const lines = page.stamp ? laid(page) : parted(page);
  if (!page.stamp) pages = [page];
  written(page, from);
  named(page);
  learn(page);
  const ended = mine().filter(([number, note]) => note.o === "done" && (note.p === page.at || things.get(number)?.address === plain(page.at)));
  if (lines.length > 0) await feed(lines);
  for (const [number] of ended) drawn.add(number);
  settle(sent, began);
}

function later(wait) {
  clearTimeout(retry);
  retry = setTimeout(() => (document.hidden ? null : look()), wait);
}

function away(words) {
  say("away", words, "Try now", look);
  if (tries < TRIES_MS.length) later(TRIES_MS[tries++] + Math.random() * CHANCE_MS);
}

function refused(status) {
  if (status === 401) return say("over", OVER, "Sign in again", reload);
  if (status === 429) return many();
  if (status === 0 && !navigator.onLine) return away(`${OFFLINE}${seen()}`);
  if (status === 0 || status >= 500) return away(`${AWAY}${seen()}`);
  goal = { at: top()?.at ?? goal.at };
  return say("refused", REFUSED, "Load again", reload);
}

function many() {
  say("away", MANY, "Try now", look);
  if (tries++ === 0) later(MANY_MS);
}

function answered(asked) {
  tries = 0;
  for (const kind of asked) {
    troubles.delete(kind);
    told.add(kind);
  }
  for (const kind of ["away", "over", "refused"]) notes[kind] = null;
  paint();
}

function settled() {
  asking?.abort();
  asking = null;
  clearTimeout(retry);
  slow.forEach(clearTimeout);
  byId("stage").classList.remove("busy");
  if (shown) say("wait", "");
}

async function look(next) {
  if (notes.cannot || (asking && !next)) return;
  goal = next ?? goal;
  settled();
  const stop = asking = new AbortController();
  const asked = [...troubles];
  const claimed = emoji === true;
  const sent = address();
  const began = Date.now();
  slow = [setTimeout(() => byId("stage").classList.add("busy"), LINE_MS), setTimeout(() => shown && say("wait", LONG), LONG_MS)];
  const answer = await request(sent, stop);
  if (stop !== asking) return;
  settled();
  if (answer.status === 400 && (claimed || sent.includes("&was="))) {
    if (claimed) emoji = false;
    older ||= sent.includes("&was=");
    return look(goal);
  }
  if (answer.status !== 200) {
    refused(answer.status);
    return settle(sent, began);
  }
  answered(asked);
  try {
    await take(answer.text, sent, began);
    probeEmoji();
  } catch {
    refused(200);
  }
}

function reveal(push) {
  const gone = pages.pop();
  settled();
  if (push) history.pushState({ from: gone.at }, "", top().at);
  named(top());
  feed([drop(gone)]);
  look();
}

function go(text) {
  const at = String(text).split("#")[0];
  if (!known(at) || (asking && goal.at === at)) return;
  if (top() && !top().stamp) location.assign(at);
  else if (top()?.at === at) look({ at });
  else if (pages.at(-2)?.at === at) reveal(true);
  else look({ at, push: true });
}

function goBack(to) {
  const from = history.state?.from;
  const below = pages.at(-2);
  if (leaving) return;
  leaving = Boolean(from) && (!to || plain(from) === to);
  if (leaving) history.back();
  else if (below && plain(below.at) === to) reveal(true);
  else go(to || "/");
}

function came() {
  const at = own();
  leaving = false;
  if (top() && !top().stamp) return;
  if (top()?.at !== at && pages.at(-2)?.at === at) reveal();
  else if (top()?.at !== at || goal.at !== at) look({ at });
}

function listed(action) {
  const { list, source, after } = action.context;
  const at = plain(top().at) + (action.name === "_next" ? `?after=${list ?? source}.${after}` : "");
  if (known(at)) look({ at });
}

async function anew() {
  if (again) return say("left", LEFT, "Load again", reload);
  const gone = pages;
  settled();
  again = true;
  pages = [];
  fresh = true;
  await feed(gone.map(drop));
  fresh = false;
  look(goal);
}

function cannot() {
  trouble("broken");
  say("cannot", CANNOT, "Load again", reload);
}

function lost() {
  if (!shown) return cannot();
  trouble("lost");
  say("lost", LOST, "Load again", reload);
}

function back() {
  if (!notes.lost) return;
  setTimeout(() => {
    say("lost", "");
    look();
  }, BACK_MS);
}

function judged(error) {
  if (error.code !== "VALIDATION_FAILED") return "other";
  return NOTED.find(([form]) => form.test(error.message))?.[1] ?? "other";
}

const hex = () => [...crypto.getRandomValues(new Uint8Array(16))].map((val) => val.toString(16).padStart(2, 0)).join("");

function release(here, tag, done) {
  if (asking || notes.cannot || top()?.at !== here.at) return;
  const out = done ? [] : [`{"version":"1.0","updateDataModel":{"surfaceId":"${here.surface}","path":"/answers","value":[]}}`];
  if (tag) out.push(`{"version":"1.0","juiAnswered":{"press":"${tag}"}}`);
  if (out.length) feed(out);
}

async function press(sent, tag) {
  if (notes.cannot) return;
  const here = top();
  const calm = () => say("refused", "");
  if (busy) {
    say("refused", BUSY, "OK", calm);
    return release(here, tag);
  }
  const note = { t: Date.now(), m: here.me ?? me ?? "", p: here.at, n: here.title };
  if (!keep(sent.number, note) && sent.tap !== "knowhow.read") {
    forget(sent.number);
    say("refused", NO_NOTE, "Load again", reload);
    return release(here, tag);
  }
  const bar = setTimeout(() => byId("stage").classList.add("busy"), LINE_MS);
  busy = sent.number;
  const { status, text } = await request("/press", new AbortController(), 0, JSON.stringify(here.me ? { ...sent, who: here.me } : sent));
  clearTimeout(bar);
  busy = 0;
  if (!asking) byId("stage").classList.remove("busy");
  let data;
  try {
    data = JSON.parse(text);
  } catch {
  }
  const shut = [403, 404].includes(status);
  const end = status === 200 ? data?.outcome : shut && "not_done";
  const words = shut ? NO_BUTTON : String(data?.words ?? "").slice(0, 200);
  if (["done", "refused", "waits", "not_done"].includes(end)) keep(sent.number, Object.assign(note, { o: end, w: words }));
  else if ([401, 429].includes(status)) refused(status);
  else if (!end && words) say("refused", words, "OK", calm);
  if (end === "done") await look(goal);
  tell();
  plan();
  return release(here, tag, end === "done");
}

function acted({ action, error }) {
  if (action?.name === "_again") look();
  if (action?.name === "_next" || action?.name === "_first") listed(action);
  if (action?.name === "_signin") reload();
  if (action?.name.startsWith("_go")) go(action.name.slice(4) || action.context.to);
  if (action?.name.startsWith("_back")) goBack(action.name.slice(6));
  if (action?.name === "_press") {
    const { tap, thing, seen } = action.context;
    const raw = action.metadata?.extensions?.org_simplesoftware_jui_press;
    const hit = /^([0-9a-f]{16})-([1-9]\d{0,9})$/.exec(typeof raw === "string" ? raw : "");
    const num = hit && hit[2] < 2 ** 32 && hit[1] + (+hit[2]).toString(16).padStart(16, 0);
    press({ tap, thing, seen, number: num || hex() }, num && raw);
  }
  if (!error || error.code === "INVALID_ACTION") return;
  const kind = judged(error);
  trouble(kind);
  if (kind === "left") anew();
}

function streamed({ tag, failures }) {
  const more = failures > failed;
  failed = failures;
  feeding.get(tag)?.();
  feeding.delete(tag);
  if (!more || fresh) return;
  trouble("refused");
  anew();
}

function tint(frames) {
  const dot = new OffscreenCanvas(1, 1).getContext("2d");
  dot.drawImage(byId("screen"), 0, 0, 1, 1, 0, 0, 1, 1);
  const [red, green, blue, solid] = dot.getImageData(0, 0, 1, 1).data;
  if (solid === 255) document.documentElement.style.setProperty("--colorBgLayout", `rgb(${red} ${green} ${blue})`);
  else if (frames > 0) requestAnimationFrame(() => tint(frames - 1));
}

function pictured() {
  const stage = byId("stage");
  if (shown || !top() || !stage.querySelector("[data-id]") || stage.querySelector("[aria-busy=\"true\"]")) return;
  shown = true;
  say("wait", "");
  tint(FRAMES);
  probeEmoji();
}

function failing(message) {
  if (message.lost) lost();
  else if (shown && FIELDS.test(message.error)) trouble("package");
  else cannot();
}

function heard(source, message) {
  if (message.type === "a11y") pictured();
  if (message.type === "streamed") streamed(message);
  if (message.type === "error") failing(message);
  if (message.type === "action") message.json.split("\n").filter(Boolean).forEach((line) => acted(JSON.parse(line)));
  if (message.type === "package" && message.loaded === false) {
    trouble("package");
    say("left", LEFT, "Load again", reload);
  }
}

async function start() {
  const base = uiBase();
  const { startJui } = await import(`${base}js/main.js`);
  return startJui(byId("screen"), {
    core: `${base}jui.wasm`, protocol: `${base}protocol.wasm`, packages: `${base}catalogs/site.json`, layout: `${base}catalogs/site.json`,
    shader: `${base}quad.wgsl`, fonts: `${base}fonts/fonts.json`, theme: "work", scheme: "dark", page: true,
    density: coarse() ? "touch" : "comfortable", onMessage: heard,
  });
}

function rolled(event) {
  const screen = byId("screen").getBoundingClientRect();
  if (!event.isTrusted || event.ctrlKey || byId("stage").contains(event.target)) return;
  const clientX = screen.x + screen.width / 2;
  const clientY = screen.y + screen.height / 2;
  const { deltaX, deltaY, deltaMode } = event;
  document.elementFromPoint(clientX, clientY)?.dispatchEvent(new WheelEvent("wheel", { deltaX, deltaY, deltaMode, clientX, clientY, bubbles: true, cancelable: true }));
}

function turned() {
  if (document.hidden) {
    hidden = Date.now();
    return;
  }
  back();
  if (notes.away || Date.now() - hidden > AWAY_MS) look();
  else ask();
}

function waits(words, wait) {
  setTimeout(() => (shown ? null : say("wait", words)), wait);
}

goal = { at: own() };
history.replaceState(history.state, "", `${location.origin}${goal.at}`);
byId("notice-link").addEventListener("click", () => notes[ORDER.find((kind) => notes[kind])].press());
byId("screen").addEventListener("pointerdown", back);
matchMedia("(forced-colors: active)").addEventListener("change", () => setTimeout(tint, DRAWN_MS, FRAMES));
document.addEventListener("visibilitychange", turned);
addEventListener("wheel", rolled, { passive: true });
addEventListener("popstate", came);
addEventListener("online", () => (notes.away ? look() : null));
addEventListener("pageshow", (event) => (event.persisted ? look() : null));
say("wait", LOADING);
waits(SLOW, SLOW_MS);
waits(SLOWER, DRAW_MS);
ready = start();
ready.catch(cannot);
look();
