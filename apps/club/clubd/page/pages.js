import { makeLine } from "./line.js";

const MAX_PAGES = 24, MAX_BYTES = 1048576; // The line holds twelve of them.
const STALE_MS = 300000, MAX_AGE_MS = 1800000, PREFETCH_GAP_MS = 100, RECENT_MS = 600000, OWN_MS = 60000, OWN_PAGES = 3, READ_MS = 20000;
const LINE_RETRY_MS = 5000, LINE_REQUEUE_GAP_MS = 1000, PASS_MS = 250;
const AHEAD_ROOM = 28, AHEAD_SHARE = { news: 10, row: 8 }, AHEAD_WINDOW_MS = 60000, NEXT_MOST = 4, ROWS_MOST = 12;
const NIGHT_LISTS = new Set(["/", "/nights"]); // They name the nights, so they go first.
const DATA_ONLY = true; // A held page is asked for ahead as data alone. False: whole, as every other.
const ON_DISK = true; // False: no frame is kept on the phone, and what lies there is deleted.
const DISK_MS = 1000, DISK_BYTES = 1048576, DISK_AGE_MS = 604800000;
// The kinds of page whose frame, how it is built, holds no value: tests/page_frames_test.c.
const KINDS = ["/", "/nights", "/night/*", "/money", "/money/*", "/bar", "/bar/*", "/bar/group/*", "/menu", "/knowhow", "/knowhow/*", "/shifts", "/posts", "/posts/*", "/system"];
const NO_FRAME = /"_try|openUrl|[\w.]@[\w.]|_\w+\.\/(?!own)[\w-]+\/|\d{4}-\d\d|\d{5}|\d[.,]\d\d/; // A try, a way out, an e-mail, a way to one thing, a day, a long number, a sum. `b` is what a value is divided by.
const NEXT_ADDRESS = /^(?:\/[\w.-]{1,40}){1,4}$/;
const ROW_LINK = /"(?:to\w*":"|name":"_go\.)((?:\/[\w.-]{1,40}){1,4})"/g; // As data, or fixed in a part.
const ROOM_ALL = [512, 2047, 32768, 81920];
// Components of an open page that no longer belong to it: JUI keeps them, so they are few and empty until the page is built anew.
const LEFT_MOST = 64;
const LEFT_BYTES = 64;
const PHONES_OWN = new Set(["nav", "answers", "try"]), TYPED = "form";
const TYPED_IN = /"@path":"\/([^"\/]+)\/form\//g;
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
const isLineMark = (value) => typeof value === "string" && /^(?:0|[1-9][0-9]{0,19})$/.test(value) && (value.length < 20 || value <= "18446744073709551615");
const NO_MARK = "0"; // The server cannot say: news with it is always news.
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

const partsOf = (lines) => (lines ?? []).flatMap((line) => tryJson(line)?.createSurface?.components ?? []);
const goesBy = (item, link) => link.exec(item?.action?.event?.name ?? "")?.[1];
function extractParent(lines) {
  for (const item of partsOf(lines)) if (goesBy(item, BACK_LINK)) return goesBy(item, BACK_LINK);
  return "";
}

const stripDeletes = (lines) => (lines ?? []).filter((line) => !tryJson(line)?.deleteSurface);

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

const orderDeletesFirst = (lines) => [...lines.filter((line) => tryJson(line)?.deleteSurface), ...stripDeletes(lines)];

// The path stands at the head of a line: only a line of another form is parsed.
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
  for (const line of [...baseLines, ...stayLines]) put(line);
  return [create, ...byPath.values(), ...comps];
}

const valueLine = (surfaceId, path, value = null) => JSON.stringify({ version: "1.0", updateDataModel: { surfaceId, path, value } });
const createdIn = (lines) => { for (const line of lines ?? []) { const made = tryJson(line)?.createSurface; if (made) return made; } return null; };
const formBlocks = (lines) => new Set((lines ?? []).flatMap((line) => [...line.matchAll(TYPED_IN)].map((hit) => hit[1])));

// How a page is built. Null: a value would stay in it.
function frameOf(at, kind, { lines, stamp }) {
  const { catalogId, components, dataModel } = (lines.length === 1 && createdIn(lines)) || {}, route = dataModel?.nav?.route;
  const text = `${CREATE_HEAD}${JSON.stringify({ surfaceId: "p1", catalogId, components, dataModel: { nav: { route }, answers: [] } })}}`, words = text.split(/[^\w.-]+/), own = at.split("/")[kind.split("/").indexOf("*")];
  return !KINDS.includes(route) || words.includes(own) || NO_FRAME.test(text.replace(/\bb"?: ?\d+/g, "")) || hasForm(lines) ? null : { stamp, text, since: Date.now() };
}

// A frame has no values of before: each that it names has to be in the answer.
const hasAll = (text, lines) => [...text.matchAll(/"@?path":"\/([^"/]+)/g)].every(([, name]) => /^(nav|answers)$/.test(name) || lines.some((line) => line.includes(`"path":"/${name}"`)));

// The names below each value that the open page has been given: what a newer answer no longer names has to go one by one.
function namesGiven(lines) {
  const given = new Map();
  const add = (key, names) => given.set(key, new Set([...(given.get(key) ?? []), ...names]));
  const under = (value) => (value && typeof value === "object" && !Array.isArray(value) ? Object.keys(value) : []);
  for (const [key, value] of Object.entries(createdIn(lines)?.dataModel ?? {})) add(key, under(value));
  for (const line of lines ?? []) {
    const { path, value } = tryJson(line)?.updateDataModel ?? {}, [, key, name] = (path ?? "").split("/");
    if (key) add(key, name ? [name] : under(value));
  }
  return given;
}

const withLeft = (weight, left = []) => weight?.map((one, index) => one + (index === 0 ? left.length : index === 3 ? left.length * LEFT_BYTES : 0));

// The block of a form is written name by name, so that the words typed at /<block>/form stand as they are.
function besideTyped(surface, key, value, names) {
  const lines = Object.entries(value ?? {}).filter(([name]) => name !== TYPED).map(([name, one]) => valueLine(surface, `/${key}/${name}`, one));
  const gone = [...(names ?? [])].filter((name) => name !== TYPED && !Object.hasOwn(value ?? {}, name));
  return [...lines, ...gone.map((name) => valueLine(surface, `/${key}/${name}`))];
}

function stayBesideTyped(lines, shown) {
  const typed = formBlocks(shown);
  if (!typed.size) return lines;
  const given = namesGiven(shown);
  return lines.flatMap((line) => {
    const { surfaceId, path, value } = tryJson(line)?.updateDataModel ?? {}, key = path?.slice(1);
    return typed.has(key) ? besideTyped(surfaceId, key, value, given.get(key)) : [line];
  });
}

// A page built anew for the address on the screen: the messages that turn the open surface into it, so that JUI keeps place, focus,
// caret and open parts by the names of the components. Null: an update cannot carry it, the surface has to be made again.
function intoOpen(page, open) {
  const was = createdIn(open.lines), will = createdIn(page.lines);
  if (!was || !will || !Array.isArray(was.components) || !Array.isArray(will.components)) return null;
  const settings = ({ surfaceId, components, dataModel, ...rest }) => JSON.stringify(rest);
  if (settings(was) !== settings(will)) return null;
  const before = new Map(was.components.map((one) => [one.id, JSON.stringify(one)])), now = new Set(will.components.map((one) => one.id));
  const leftBefore = new Set(open.left ?? []), left = [...new Set([...leftBefore, ...before.keys()])].filter((id) => !now.has(id));
  const weight = withLeft(page.weight, left);
  if (left.length > LEFT_MOST || !roomFits(weight, [])) return null;
  const surface = open.surface, given = namesGiven(open.lines), typed = new Set([...formBlocks(open.lines), ...formBlocks(page.lines)]);
  const components = [
    ...will.components.filter((one) => before.get(one.id) !== JSON.stringify(one)),
    ...left.filter((id) => !leftBefore.has(id)).map((id) => ({ id, component: "Text", text: "" })),
  ];
  const model = Object.entries(will.dataModel ?? {}).filter(([key]) => !(PHONES_OWN.has(key) && given.has(key)));
  const gone = [...given.keys()].filter((key) => !PHONES_OWN.has(key) && !Object.hasOwn(will.dataModel ?? {}, key));
  const put = [
    ...model.flatMap(([key, value]) => (typed.has(key) ? besideTyped(surface, key, value, given.get(key)) : [valueLine(surface, `/${key}`, value)])),
    ...(components.length ? [JSON.stringify({ version: "1.0", updateComponents: { surfaceId: surface, components } })] : []),
    ...gone.flatMap((key) => (typed.has(key) ? besideTyped(surface, key, {}, given.get(key)) : [valueLine(surface, `/${key}`)])),
  ];
  const lines = renameSurface(stripDeletes(page.lines), page.surface, surface);
  return { ...page, surface, lines, weight, left, put };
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
  return (lines ?? []).some((line) => {
    const made = tryJson(line), parts = made?.createSurface?.components ?? made?.updateComponents?.components;
    return Array.isArray(parts) && parts.some((one) => FORM_TYPES.has(one?.component));
  });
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

const extractMenu = (lines) => [...new Set(partsOf(lines).flatMap((item) => (item?.component === "NavItem" && goesBy(item, GO_LINK)) || []))];

function makePagesCore(onEvent, lineEnv) {
  const kept = new Map(), blocked = new Set(), formPages = new Set(), openedAt = new Map(), inFlight = new Map(), prefetched = new Set();
  const changedSince = new Map(), nextAsked = new Set(), wholeOnly = new Set(), misfits = new Set();
  const flags = { hidden: false, down: false, pressing: false, saveData: false, userLook: false, stopped: false };
  let keptBytes = 0, currentMe = null, generation = 0, aheadOk = true, aheadPaused = false, serverPause = 0, tempPause = 0;
  let prefetching = false, prefetchStop = null, prefetchAt = "", prefetchIsChanged = false, prefetchTimer = 0, pauseTimer = 0, releaseGap = null, bgActive = 0;
  let layoutQuery = "", menuList = [], activeMark, recentOnly = false, queue = [], changedQueue = [], activeAt = "", ownUntil = 0, ownLimit = false;
  let line = null, lineMark = "", lineRefused = false, shownAt = "", shownMark = null, shownIsFresh = null, renewDue = false;
  let passTimer = 0, passAt = 0, aheadPause = 0, aheadTimes = [];
  let nextList = [], homeNames = [], ownNames = [], ownRows = [], menuRows = [], ownFirst = "", refusals = 0, ownRoom = AHEAD_ROOM, roomAt = 0, prefetchIsNext = false;
  const frames = new Map(), toFrame = new Map(); // By kind and layout.
  let opened = null, disk = "new", turn = 0, saveTimer = 0, jui = "";

  // One transaction for each step. Each deleting begins a new turn, and no tab writes in a turn that it has not read. The browser may delete all itself: the first turn is the time.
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
      opened = null; // The browser may have closed it: once more. Then all goes on as if nothing had been kept.
      if (!isLast) await onDisk(step, true);
    }
  }

  // Once the server has named the person. A frame is no page: each page waits for its own answer.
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

  // Never while a tap waits: the end of its answer comes back here.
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

  // Here and for every tab. This one writes no more until it is opened anew.
  function dropFrames() {
    frames.clear(); toFrame.clear(); disk = ""; turn = 0;
    onDisk((store, top) => { store.clear(); store.put({ turn: top.turn + 1 }, ""); });
  }

  const forgetNews = (at) => { changedQueue = changedQueue.filter((item) => item !== at); };
  const noFlagSet = () => FLAGS.every((key) => key === "saveData" || !flags[key]);
  const isFresh = (address, mark) => Boolean(line && isLineMark(mark) && line.told(address, mark) && !changedSince.has(address) && !blocked.has(address));
  const isKept = (address) => [...kept.values()].some((entry) => entry.at === address);
  // The server tells a change again when it hears an old mark again: what was read at that mark or later is no news.
  const hasRead = (address, mark) => {
    const marks = address === shownAt ? [shownMark] : [...kept.values()].filter((entry) => entry.at === address).map((entry) => entry.live);
    return mark !== NO_MARK && marks.some((own) => own && !isOlderMark(own, mark));
  };

  const clearPauseTimer = () => { clearTimeout(pauseTimer); pauseTimer = 0; };

  // Where one of the marks says nothing, only what was asked for after the news is surely newer; without any mark only a whole page.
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

  const clearPass = () => { clearTimeout(passTimer); passTimer = 0; };

  // All news of 250 ms go in one pass: the page on the screen first, the kept ones after it, one at a time.
  function startPass() {
    passTimer ||= setTimeout(runPass, Math.max(1, Math.min(PASS_MS, passAt + PASS_MS - Date.now()))); // Later than the news, by the clock too.
  }

  function runPass() {
    passTimer = 0;
    if (!noFlagSet()) return;
    passAt = Date.now();
    const screenGoes = askForRenew();
    if (!changedQueue.length && !nextWanted()) return;
    if (screenGoes) return startPass();
    resumeAfterPause();
    pumpPrefetch();
  }

  function tellShown(force) {
    if (!line) return;
    const fresh = isFresh(shownAt, shownMark);
    if ((!force && fresh === shownIsFresh) || (fresh && !line.sure(shownAt, shownMark))) return;
    shownIsFresh = fresh;
    if (shownAt) onEvent({ event: "live", at: shownAt, fresh });
  }

  function leaveShown(nextAt) {
    if (nextAt === shownAt) return;
    if (shownAt && changedSince.has(shownAt) && isKept(shownAt) && !changedQueue.includes(shownAt) && prefetchAt !== shownAt) changedQueue.push(shownAt);
    renewDue = false;
    shownIsFresh = null;
  }

  function setShown(nextAt, mark) {
    leaveShown(nextAt);
    activeAt = shownAt = nextAt;
    shownMark = mark;
    holdPages();
    if (changedSince.has(nextAt)) renewDue = true;
    if (renewDue || changedQueue.length) startPass();
  }

  function holdPages() {
    if (!line) return;
    const list = new Map();
    const add = (at, mark) => { if (at && !list.has(at) && !blocked.has(at) && isLineMark(mark)) list.set(at, { at, mark }); };
    add(shownAt, shownMark);
    const all = [...kept.values()].reverse().sort((one, two) => (two.layout === layoutQuery) - (one.layout === layoutQuery) || rankOf(two) - rankOf(one));
    for (const entry of all) add(entry.at, entry.live);
    line.hold([...list.values()], lineMark);
    tellShown();
  }

  function stopLine() {
    clearPauseTimer(); clearPass();
    changedQueue = []; changedSince.clear();
    shownAt = lineMark = "";
    shownMark = shownIsFresh = null;
    renewDue = lineRefused = false;
    const oldLine = line;
    line = null;
    oldLine?.stop();
  }

  const pausedUntil = () => Math.max(serverPause, tempPause, aheadPause);

  // The server gives a person thirty looks ahead in a minute; this page counts its own and leaves two: one may be longer on its way than the next.
  // A refusal halves its room, at most once a minute; each minute gives three back. News and rows have a share each, so that neither holds back the other, and two pages that both browse fit in.
  const roomAge = () => Math.floor(Math.abs(Date.now() - roomAt) / AHEAD_WINDOW_MS), roomNow = () => Math.min(AHEAD_ROOM, ownRoom + 3 * roomAge());
  function roomWaitMs(kind) {
    const time = Date.now(), all = roomNow();
    aheadTimes = aheadTimes.filter(({ since }) => since <= time && time - since < AHEAD_WINDOW_MS);
    const wait = (list, room) => (list.length < room ? 0 : AHEAD_WINDOW_MS - (time - list.at(-room).since));
    return Math.max(wait(aheadTimes, all), AHEAD_SHARE[kind] ? wait(aheadTimes.filter((one) => one.kind === kind), Math.ceil(all * AHEAD_SHARE[kind] / AHEAD_ROOM)) : 0);
  }

  // What a tap met: 1 a held page that is current, 2 an old one, 3 none; 4 more when no row may be fetched ahead now.
  const metOf = (got) => (got ? (got.stale ? 2 : 1) : 3) + (roomWaitMs("row") > 0 || Date.now() < aheadPause ? 4 : 0);

  function resumeAfterPause() {
    clearPauseTimer();
    if (!kindsLeft().length || (!changedQueue.length && aheadPaused) || flags.stopped || !aheadOk) return;
    const waitMs = Math.max(pausedUntil() - Date.now(), Math.min(...kindsLeft().map(roomWaitMs)));
    if (waitMs > 0) pauseTimer = setTimeout(() => { resumeAfterPause(); pumpPrefetch(); }, waitMs);
    else aheadPaused = false;
  }

  function whenChanged(hits, mark) {
    if (!line || flags.stopped) return;
    for (const address of hits) {
      if (blocked.has(address) || hasRead(address, mark)) continue;
      const onScreen = address === shownAt, keptCopy = !formPages.has(address) && isKept(address);
      if (!onScreen && !keptCopy) continue;
      const known = changedSince.get(address), isBlind = mark === NO_MARK;
      if (!known || isBlind || isOlderMark(known.mark, mark)) {
        changedSince.set(address, { mark: isBlind && known ? known.mark : mark, heardAt: Date.now(), isBlind: isBlind || known?.isBlind });
      }
      if (onScreen) { renewDue = true; tellShown(); } else if (keptCopy && !isUnopened(address) && !changedQueue.includes(address) && prefetchAt !== address) {
        prefetched.delete(makeKey(address, layoutQuery));
        changedQueue.push(address);
      }
    }
    if (renewDue || changedQueue.length || nextWanted()) startPass();
  }

  function whenGone(list) {
    if (!line || flags.stopped) return;
    for (const address of list) {
      blockAddress(address);
      if (address === shownAt) { renewDue = true; startPass(); }
    }
    tellShown();
  }

  const onLineState = (open) => { onEvent({ event: "live", open }); tellShown(); };

  // Only a look decides who the person is: a greeting that names another one asks for it.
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
        onOver: () => { lineRefused = true; },
        onState: onLineState, onTold: () => tellShown(),
        isOther: raiseDoubt,
      });
    } catch { return null; }
  }

  function startLine(mark) {
    if (!isLineMark(mark) || flags.stopped) return;
    lineMark = mark;
    if (!line) line = openLine();
    if (!line) return;
    holdPages();
    const how = lineRefused ? "again" : "start";
    lineRefused = false;
    line[how](lineMark);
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
      const stop = prefetchStop, at = prefetchAt;
      if (prefetchIsNext) nextAsked.delete(at);
      const targetQueue = prefetchIsChanged || (changedSince.has(at) && isKept(at)) ? changedQueue : queue;
      prefetchStop = null; prefetchAt = ""; prefetchIsChanged = false;
      if (putBack && at && !prefetchIsNext && targetQueue[0] !== at) targetQueue.unshift(at);
      prefetchIsNext = false;
      stop.abort();
    }
  }

  // Nobody used it, and the server no longer names it.
  const isPast = (entry) => entry.behind && !entry.used && !allNext().includes(entry.at);
  const allNext = () => [...nextList, ...menuRows, ...ownRows];
  const menuRest = () => (queue.length ? nextList : [...nextList, ...menuRows]);

  // The order of dropping: a past page, then a row, then one of the menu that was only fetched ahead, then a list or one that the server named, then a used one; among equals the one that lay longest.
  const rankOf = (entry) => (isPast(entry) ? 0 : entry.used ? 4 : nextList.includes(entry.at) || NIGHT_LISTS.has(entry.at) ? 3 : entry.behind ? 1 : 2);
  const firstToGo = () => [...kept.values()].reduce((one, two) => (rankOf(two) < rankOf(one) ? two : one)).key;

  // A page behind a row takes a free place or that of a past page, never another one.
  function makePlace(own, bytes) {
    const fits = () => kept.size < MAX_PAGES + kept.has(own) && keptBytes + bytes - (kept.get(own)?.bytes ?? 0) <= MAX_BYTES;
    for (const [key, entry] of kept) if (!fits() && isPast(entry)) delKey(key);
    return fits();
  }

  // The pages behind the rows, as the server names them in the order of their use.
  // First the money of the night on the screen, then what the menu's pages name, then the rest of the night's own.
  // When these and the menu are held: what /menu leads to, then the rows of the page on the screen.
  function learnNext(head, at, isShown) {
    const rows = [...new Set([...(menuList.length && head?.lines || []).join().matchAll(ROW_LINK)].map((hit) => hit[1]))].filter((one) => !menuList.includes(one));
    if (rows.length && at === "/menu") menuRows = rows;
    if (rows.length && isShown) ownRows = rows.slice(0, ROWS_MOST);
    if (!Array.isArray(head?.next)) return;
    const named = head.next.filter((one) => typeof one === "string" && NEXT_ADDRESS.test(one)).slice(0, NEXT_MOST), isHome = menuList.includes(at);
    if (isHome) homeNames = named;
    if (isShown) { ownNames = isHome ? [] : named; ownFirst = named.find((one) => one.startsWith(`${at}/`)) ?? ""; }
    const all = [...new Set([...(ownFirst ? [ownFirst] : []), ...homeNames, ...ownNames])];
    if (all.join() === nextList.join()) return;
    nextList = all;
    nextAsked.clear();
  }

  // News of such a page do not fetch it at once: every sale is news of all nights. One that the server named is renewed when it is STALE_MS old, a row is not; a tap shows and renews both.
  function isUnopened(at) {
    const all = [...kept.values()].filter((entry) => entry.at === at); // In every layout: a turned phone asks for it anew.
    return all.length > 0 && all.every((entry) => entry.behind && !entry.used);
  }

  function nextWanted(list = allNext()) {
    if (Date.now() < ownUntil) return undefined;
    const isFull = kept.size >= MAX_PAGES && ![...kept.values()].some(isPast);
    return list.find((at) => {
      const entry = kept.get(makeKey(at, layoutQuery)), most = nextList.includes(at) && changedSince.has(at) && isUnopened(at) ? STALE_MS : MAX_AGE_MS;
      const isDue = entry ? Date.now() - entry.fetchedAt > most : !isFull;
      return isDue && at !== activeAt && !nextAsked.has(at) && !blocked.has(at) && !formPages.has(at);
    });
  }

  // What there is to fetch, in this order, and the first of it that has room.
  const kindsLeft = () => [changedQueue.length && "news", (queue.length || nextWanted(menuRest())) && "menu", nextWanted(ownRows) && "row"].filter(Boolean);
  const nextKind = () => kindsLeft().find((kind) => !roomWaitMs(kind));

  function dropStore() {
    generation++; cancelPrefetch();
    clearPauseTimer();
    clearPass();
    for (const one of [kept, prefetched, nextAsked, wholeOnly, misfits, changedSince]) one.clear();
    keptBytes = 0;
    queue = []; changedQueue = []; shownMark = null;
    renewDue = false;
    holdPages();
  }

  function clearAll() {
    stopLine();
    dropStore();
    blocked.clear(); formPages.clear(); openedAt.clear(); menuList = []; activeAt = ""; recentOnly = false; currentMe = null; ownUntil = 0; ownLimit = false;
    serverPause = tempPause = aheadPause = 0;
    aheadTimes = []; refusals = 0; ownRoom = AHEAD_ROOM;
    nextList = homeNames = ownNames = ownRows = menuRows = []; ownFirst = "";
    dropFrames();
  }

  function nav() { generation++; cancelPrefetch(true); }

  const setMark = (next) => { if (next !== undefined) activeMark = next; };

  const noteOpened = (at) => { if (typeof at === "string" && at) openedAt.set(at, Date.now()); };
  const delKey = (k) => { keptBytes -= kept.get(k).bytes; kept.delete(k); };
  const dropPageAll = (at) => {
    const gone = [...kept.values()].filter((entry) => entry.at === at);
    for (const { key } of gone) delKey(key);
    if (gone.length) holdPages();
  };

  function blockAddress(at, isRow) {
    if (!at) return;
    blocked.add(at); dropPageAll(at);
    if (!isRow) dropFrames();
    queue = queue.filter((q) => q !== at);
    forgetNews(at);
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
    const clean = isStay ? page.lines : stripDeletes(page.lines); // What was merged into a kept page was looked at when that one came.
    if (!isStay && !clean.some((line) => tryJson(line)?.createSurface)) return false;
    if (!isStay && hasForm(clean)) {
      formPages.add(at);
      changedSince.delete(at);
      forgetNews(at);
      dropPageAll(at);
      return false;
    }
    if ((currentMe !== null && page.me !== currentMe) || bytes > MAX_BYTES) return true;
    currentMe ??= page.me;
    const stored = clean.length === page.lines.length ? page : { ...page, lines: clean, drop: [] }, key = makeKey(at, layout), old = kept.get(key);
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
    const freshLive = isFresh(entry.at, entry.live) && line.sure(entry.at, entry.live), oldMark = !freshLive && activeMark !== undefined && entry.mark !== activeMark;
    const stale = changedSince.has(entry.at) || (!freshLive && (!!line || ageMs > STALE_MS || oldMark));
    return { at: entry.at, page, fetchedAt: entry.fetchedAt, ageMs, stale, oldMark, mark: entry.mark, freshLive };
  }

  // The kept page with the data of this answer and its head. The kept one stays as it is; null: nothing was made.
  function mergeKept(entry, page, text) {
    const { surface, title, clock, weight } = entry.page, lines = mergeStayLines(entry.page.lines, renameSurface(page.lines, page.surface, surface));
    const bytes = lines ? byteLength(text.slice(0, text.indexOf("\n") + 1)) + linesBytes(lines) : 0;
    if (!lines || bytes > MAX_BYTES) return null;
    const live = isLineMark(page.live) ? page.live : null;
    return { bytes, page: { ...page, how: "new", drop: [], surface, lines, live, clock: page.clock || clock, title: page.title || title, weight: page.weight ?? weight } };
  }

  // An answer of data alone to a look ahead. Null: it is not for the kept page, older than it, or not whole.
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

  // What a look ahead may be told of: the held page, or else the frame of its kind. None after an answer that did not fit.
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
    if (!next) { delKey(key); holdPages(); return null; }
    storePage(at, layout, next.page, next.bytes, generation, reqMark, began, false, true);
    return { surface: entry.page.surface, lines: next.page.lines };
  }

  function placeLive(outPage, held, usedIds, at) {
    const cur = held.at(-1), targetId = pickFreeSurface(outPage.surface, new Set(usedIds));
    let next = targetId !== outPage.surface ? { ...outPage, surface: targetId, lines: renameSurface(outPage.lines, outPage.surface, targetId) } : outPage;
    if (!held.length) return next;
    const delInfo = deleteInfo(next.lines), rep = next.how === "new" && cur?.at === at, ids = next.drop ?? [], outHeld = [], keptHeld = [];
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
        activeAt = shownAt = at;
        shownMark = pageMark;
      }
      if (hasForm(page.lines)) {
        formPages.add(at);
        forgetNews(at);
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
      outPage = { ...outPage, weight: withLeft(outPage.weight, args.open?.left), lines: stayBesideTyped(outPage.lines, args.open?.lines) };
      if (stayKept) outPage = { ...outPage, merged: renameSurface(stayKept.lines, stayKept.surface, targetId) };
    } else if (!args.trial && outPage.stamp && usedIds.length) {
      outPage = (ok && placeInOpen(outPage, held, at, args.open)) || placeLive(outPage, held, usedIds, at);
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
    const { id, target, felt, links, timeoutMs, ahead, kind, bg } = args;
    if (typeof target !== "string" || !target.startsWith("/look?at=")) return EMPTY;
    const waitMs = (ahead ? pausedUntil() : bg ? Math.max(serverPause, tempPause) : serverPause) - Date.now();
    if (waitMs > 0) return { ...EMPTY, status: 429, after: Math.ceil(waitMs / 1000) };
    const stop = args.stop ?? new AbortController(), gen = generation, reqMark = activeMark, reqMe = currentMe, began = Date.now();
    if (id !== undefined) inFlight.set(id, stop);
    if (ahead) aheadTimes.push({ since: began, kind });
    if (bg) { bgActive++; cancelPrefetch(true); }
    const wait = setTimeout(() => stop.abort(), timeoutMs ?? READ_MS);
    try {
      const answer = await fetch(target, {
        method: "GET", credentials: "same-origin", redirect: "manual", cache: "no-store",
        headers: { "X-Requested-With": "XMLHttpRequest", ...(felt ? { Felt: felt, ...links } : {}) },
        signal: stop.signal,
      });
      if (answer.type === "opaqueredirect") { stopForUnauthorized(); return { ...EMPTY, status: 401 }; }
      const text = await answer.text(), raw = Number(answer.headers?.get?.("request-number"));
      const requestNumber = raw > 0 && Number.isSafeInteger(raw) ? raw : 0, after = Number(answer.headers?.get?.("retry-after")) || 0;
      if (answer.status === 401) { stopForUnauthorized(); return { status: 401, text, after, requestNumber }; }
      if (answer.status === 429 || after > 0) {
        const ms = after > 0 ? Math.min(Math.max(after * 1000, 1000), 60000) : 10000;
        // Looks ahead have a counter of their own at the server: its refusal of one holds back no look of the person.
        if (after <= 0) tempPause = Math.max(tempPause, Date.now() + ms);
        else if (ahead) aheadPause = Date.now() + Math.min(ms * 2 ** refusals++, 60000);
        else serverPause = Math.max(serverPause, Date.now() + ms);
        if (ahead && answer.status === 429) {
          aheadTimes.pop(); // Not counted there.
          if (roomAge()) { ownRoom = Math.max(1, roomNow() >> 1); roomAt = Date.now(); }
        }
        aheadPaused ||= !ahead || after <= 0; // A refused look ahead goes on by itself.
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
      if (bg) { bgActive--; if (!bgActive && nextKind()) pumpPrefetch(); }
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
      && !changedQueue.includes(at) && !prefetched.has(makeKey(at, layoutQuery)) && (!onlyRecent || isRecent(at))).sort((one, two) => NIGHT_LISTS.has(two) - NIGHT_LISTS.has(one));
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
    if (prefetching || !canPrefetch() || !nextKind()) return;
    prefetching = true;
    try {
      while (nextKind() && canPrefetch()) {
        const kind = nextKind(), isChanged = kind === "news", isRow = kind === "row";
        const wanted = nextWanted(isRow ? ownRows : menuRest()), isNext = !isChanged && (isRow || !queue.length || (wanted !== undefined && (wanted === ownFirst || !NIGHT_LISTS.has(queue[0]))));
        const at = isChanged ? changedQueue.shift() : isNext ? wanted : queue.shift();
        const layout = layoutQuery, key = makeKey(at, layout);
        const skip = isChanged ? !changedSince.has(at) || !isKept(at) : !isNext && prefetched.has(key);
        if (blocked.has(at) || formPages.has(at) || at === activeAt || skip) continue;
        const gen = generation, reqMark = activeMark, reqMe = currentMe, stop = prefetchStop = new AbortController(), base = baseOf(at, layout);
        prefetchAt = at; prefetchIsChanged = isChanged; prefetchIsNext = isNext;
        if (isNext) nextAsked.add(at);
        const answer = await doRequest({ target: `/look?at=${at}&${layout}${base ? holdsOf(base) : ""}&ahead=1`, timeoutMs: READ_MS, stop, ahead: true, kind });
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
          queue = []; changedQueue = [];
          clearPauseTimer();
          onEvent({ event: "aheadOff" });
          break;
        }
        if (st === 403 || st === 404 || (st === 200 && isNotAllowed(answer.text))) {
          if (st !== 200 ? reqMe === currentMe : hasMe(parsedHead(answer.text))) blockAddress(at, isNext && !nextList.includes(at));
        } else if (st !== 200 && !(isNext && st >= 500)) {
          if (isChanged) putBackChanged(at, Date.now() >= pausedUntil() ? LINE_RETRY_MS : 0);
          else putBackAhead(at, isNext);
          break;
        } else if (st === 200) {
          const head = parsedHead(answer.text), isData = base && head?.how !== "new" && !head?.ended, merged = isData ? mergeAhead(base, answer.text) : null;
          const store = () => (merged ? storePage(at, layout, merged.page, merged.bytes, gen, reqMark, answer.began, at === shownAt, true) : keepText(at, layout, answer.text, gen, reqMark, answer.began));
          refusals = 0;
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
            else if (wholeOnly.has(key) && !misfits.has(key)) { misfits.add(key); wholeOnly.delete(key); } // The second in a row: whole from now on.
            if (isNext && kept.has(key)) kept.get(key).behind = true;
            if (changedSince.has(at) && !isUnopened(at)) {
              if (!changedQueue.includes(at)) changedQueue.push(at);
              tempPause = Math.max(tempPause, Date.now() + LINE_REQUEUE_GAP_MS);
              resumeAfterPause();
            } else if (reqMark === activeMark) prefetched.add(key);
          }
        }
        if (st === 200) learnNext(kept.get(key)?.page ?? parsedHead(answer.text), at);
        if (nextKind() && canPrefetch()) { await waitGap(); if (gen !== generation) break; }
      }
      resumeAfterPause();
    } finally { prefetching = false; }
  }

  function schedulePrefetch(info) {
    if (!info) return;
    const { at, layout, mark, force } = info, addresses = info.addresses?.length ? info.addresses : info.lines ? extractMenu(info.lines) : null;
    if (typeof layout === "string" && layout !== layoutQuery) {
      layoutQuery = layout;
      prefetched.clear(); nextAsked.clear();
      recentOnly = false;
      holdPages();
    }
    if (typeof at === "string") {
      activeAt = at;
      if (at && at !== shownAt) setShown(at, kept.get(makeKey(at, layoutQuery))?.live ?? null);
    }
    if (Array.isArray(addresses) && addresses.length) menuList = addresses;
    learnNext(info, at, true); // The first page was fetched before there was a worker.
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
    // Safari since 26.4 can hold an idle worker for a second (WebKit bug 301665), but not one with an empty timer.
    flags.naps ||= next.naps;
    if (flags.naps) clearInterval(flags.beat), flags.beat = !flags.hidden && setInterval(() => {}, 500);
    jui = next.jui ?? jui;
    if (typeof next.aheadOk === "boolean") aheadOk = next.aheadOk;
    if (currentMe === null && typeof next.me === "string" && next.me && !flags.stopped) currentMe = next.me;
    for (const at of Array.isArray(next.blocked) ? next.blocked : []) if (typeof at === "string") blocked.add(at);
    for (const e of Array.isArray(next.opened) ? next.opened : []) if (Array.isArray(e) && typeof e[0] === "string") openedAt.set(e[0], Number(e[1]) || 0);
    const hadMark = activeMark;
    if (typeof next.layout === "string" && next.layout !== layoutQuery) { layoutQuery = next.layout; holdPages(); }
    if (typeof next.activeAt === "string") {
      activeAt = next.activeAt;
      if (activeAt !== shownAt) setShown(activeAt, isLineMark(next.shownLive) ? next.shownLive : null);
      if (!line) startLine(next.shownLive);
      tellShown(true);
    }
    setMark(next.activeMark);
    if (line?.state() && hadMark !== undefined && activeMark !== hadMark && shownAt && !isFresh(shownAt, shownMark)) renewDue = true;
    if (next.due && next.due === shownAt && changedSince.has(shownAt)) renewDue = true;
    if (!canPrefetch()) cancelPrefetch(true);
    if (renewDue || changedQueue.length) startPass();
    else if (nextKind()) pumpPrefetch();
  }

  const handlers = {
    request: (a, id) => doRequest({ ...a, id }),
    judge: (a, id) => judgeAt(a, id),
    extractPress: (a) => extractPress(a.lines, a.source),
    abort: (a) => { const s = inFlight.get(a.id); if (s) { inFlight.delete(a.id); s.abort(); } },
    noteOpened: (a) => {
      noteOpened(a.at);
      if (typeof a.at === "string" && a.at) setShown(a.at, isLineMark(a.shownLive) ? a.shownLive : null);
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
    const fn = data && Object.hasOwn(handlers, data.cmd) && handlers[data.cmd];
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
    after: (ms, fn) => { const id = setTimeout(fn, ms); return () => clearTimeout(id); },
    random: () => Math.random(),
    location: self.location,
  } : null);
  self.onmessage = (event) => handle(event.data, (reply) => self.postMessage(reply));
}
