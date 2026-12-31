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
const MAX_LINE_MARK = "18446744073709551615";
const MAX_LINE_MARK_DIGITS = 20;
const LINE_MARK_PATTERN = /^(?:0|[1-9][0-9]{0,19})$/;
const LINE_RETRY_MS = 5000;
const LINE_REQUEUE_GAP_MS = 1000;
const PASS_MS = 250;
const AHEAD_ROOM = 10;
const AHEAD_WINDOW_MS = 60000;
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
const isLineMark = (value) =>
  typeof value === "string" &&
  LINE_MARK_PATTERN.test(value) &&
  (value.length < MAX_LINE_MARK_DIGITS || value <= MAX_LINE_MARK);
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
  const kept = new Map(), blocked = new Set(), formPages = new Set(), openedAt = new Map(), inFlight = new Map(), prefetched = new Set();
  const changedSince = new Map();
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

  const noFlagSet = () => FLAGS.every((key) => !flags[key]);
  const isFresh = (address, mark) => Boolean(line && isLineMark(mark) && line.told(address, mark) && !changedSince.has(address) && !blocked.has(address));
  const isKept = (address) => {
    for (const entry of kept.values()) {
      if (entry.at === address) return true;
    }
    return false;
  };
  // The server tells a change again when it hears an old mark again: what was read at that mark or later is no news.
  const hasRead = (address, mark) => {
    const marks = address === shownAt ? [shownMark] : [...kept.values()].filter((entry) => entry.at === address).map((entry) => entry.live);
    return marks.some((own) => own && !isOlderMark(own, mark));
  };

  function clearPauseTimer() {
    if (!pauseTimer) return;
    clearTimeout(pauseTimer);
    pauseTimer = 0;
  }

  // Without a mark only a whole page that was asked for after the news is surely newer than the news.
  function clearChanged(address, mark, isStay, began) {
    const news = changedSince.get(address);
    if (!news || (mark ? isOlderMark(mark, news.mark) : isStay || began <= news.heardAt)) return;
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

  // All news of 250 ms go in one pass: the page on the screen first, the kept ones after it, one at a time.
  function startPass() {
    if (passTimer) return;
    const waitMs = Math.min(PASS_MS, passAt + PASS_MS - Date.now());
    if (waitMs > 0) passTimer = setTimeout(runPass, waitMs);
    else runPass();
  }

  function runPass() {
    passTimer = 0;
    if (!noFlagSet()) return;
    passAt = Date.now();
    const screenGoes = askForRenew();
    if (!changedQueue.length) return;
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

  // The server gives a person ten looks ahead in a minute. They are counted here, so that it need not refuse one.
  function roomWaitMs() {
    const time = Date.now();
    aheadTimes = aheadTimes.filter((sentAt) => sentAt <= time && time - sentAt < AHEAD_WINDOW_MS);
    return aheadTimes.length < AHEAD_ROOM ? 0 : AHEAD_WINDOW_MS - (time - aheadTimes[0]);
  }

  const aheadWaitMs = () => Math.max(0, pausedUntil() - Date.now(), roomWaitMs());

  function resumeAfterPause() {
    clearPauseTimer();
    if (!changedQueue.length || flags.stopped || !aheadOk) return;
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
      if (!known || isOlderMark(known.mark, mark)) changedSince.set(address, { mark, heardAt: Date.now() });
      if (onScreen) {
        renewDue = true;
        tellShown();
      } else if (keptCopy && !changedQueue.includes(address) && prefetchAt !== address) {
        prefetched.delete(makeKey(address, layoutQuery));
        changedQueue.push(address);
      }
    }
    if (renewDue || changedQueue.length) startPass();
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

  function cancelPrefetch(putBack) {
    if (prefetchTimer) { clearTimeout(prefetchTimer); prefetchTimer = 0; }
    if (releaseGap) { const done = releaseGap; releaseGap = null; done(); }
    if (prefetchStop) {
      const stop = prefetchStop;
      const at = prefetchAt;
      const targetQueue = prefetchIsChanged || (changedSince.has(at) && isKept(at)) ? changedQueue : queue;
      prefetchStop = null;
      prefetchAt = "";
      prefetchIsChanged = false;
      if (putBack && at && targetQueue[0] !== at) targetQueue.unshift(at);
      stop.abort();
    }
  }

  function dropStore() {
    generation++; cancelPrefetch();
    clearPauseTimer();
    clearPass();
    kept.clear();
    prefetched.clear();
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
    aheadTimes = [];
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
    blocked.add(at); dropPageAll(at);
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
    stopLine();
    onEvent({ event: "person", me: hasMe(h) ? h.me : null });
    return true;
  }

  function storePage(at, layout, page, bytes, gen, reqMark, began = Date.now(), bg = false, isStay = false) {
    if (flags.stopped || gen !== generation || blocked.has(at) || formPages.has(at) || !page?.stamp || page.ended || page.how !== "new" || !hasMe(page) || reqMark === undefined) return false;
    if (bg && currentMe === null) return false;
    const clean = stripDeletes(page.lines);
    if (!clean.some((line) => tryJson(line)?.createSurface)) return false;
    if (hasForm(clean)) {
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
    while (kept.size && (kept.size >= MAX_PAGES || keptBytes + bytes > MAX_BYTES)) delKey(kept.keys().next().value);
    kept.set(key, { key, at, layout, page: stored, bytes, fetchedAt: began, me: page.me, mark: reqMark, live });
    keptBytes += bytes;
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

  function keepStay(at, layout, page, text, reqMark, began) {
    const key = makeKey(at, layout), entry = kept.get(key);
    if (!entry) return null;
    if (entry.page.stamp !== page.stamp) { dropPageAll(at); return null; }
    const stayLines = renameSurface(page.lines, page.surface, entry.page.surface);
    const merged = mergeStayLines(entry.page.lines, stayLines);
    if (!merged) {
      delKey(key);
      holdPages();
      return null;
    }
    const nl = text.indexOf("\n");
    const headBytes = nl >= 0 ? byteLength(text.slice(0, nl + 1)) : 0;
    const totalBytes = headBytes + linesBytes(merged);
    if (totalBytes > MAX_BYTES) {
      delKey(key);
      holdPages();
      return null;
    }
    const next = {
      ...entry.page,
      ...page,
      how: "new",
      drop: [],
      surface: entry.page.surface,
      lines: merged,
      clock: page.clock || entry.page.clock,
      title: page.title || entry.page.title,
      live: isLineMark(page.live) ? page.live : null,
    };
    storePage(at, layout, next, totalBytes, generation, reqMark, began, false, true);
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
        headers: { "X-Requested-With": "XMLHttpRequest", ...(felt ? { Felt: felt } : {}) },
        signal: stop.signal,
      });
      if (answer.type === "opaqueredirect") { stopForUnauthorized(); return { status: 401, text: "", after: 0, requestNumber: 0 }; }
      const text = await answer.text(), raw = Number(answer.headers?.get?.("request-number"));
      const requestNumber = raw > 0 && Number.isSafeInteger(raw) ? raw : 0, after = Number(answer.headers?.get?.("retry-after")) || 0;
      if (answer.status === 401) { stopForUnauthorized(); return { status: 401, text, after, requestNumber }; }
      if (answer.status === 429 || after > 0) {
        const ms = after > 0 ? Math.min(Math.max(after * 1000, 1000), 60000) : 10000;
        // Looks ahead have a counter of their own at the server: its refusal of one holds back no look of the person.
        if (after <= 0) tempPause = Math.max(tempPause, Date.now() + ms);
        else if (ahead) aheadPause = Math.max(aheadPause, Date.now() + ms);
        else serverPause = Math.max(serverPause, Date.now() + ms);
        aheadPaused = true;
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
      if (id !== undefined) inFlight.delete(id);
      if (bg) { bgActive--; if (!bgActive && (changedQueue.length || queue.length)) pumpPrefetch(); }
    }
  }

  const canPrefetch = () =>
    aheadOk && !aheadPaused && !bgActive && Date.now() >= pausedUntil() &&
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
    if (prefetching || !canPrefetch() || roomWaitMs() || (!changedQueue.length && !queue.length)) return;
    prefetching = true;
    try {
      while ((changedQueue.length > 0 || queue.length > 0) && canPrefetch() && !roomWaitMs()) {
        const isChanged = changedQueue.length > 0;
        const at = isChanged ? changedQueue.shift() : queue.shift();
        const layout = layoutQuery, key = makeKey(at, layout);
        const skip = isChanged ? !changedSince.has(at) || !isKept(at) : prefetched.has(key);
        if (blocked.has(at) || formPages.has(at) || at === activeAt || skip) continue;
        const gen = generation, reqMark = activeMark, reqMe = currentMe, stop = prefetchStop = new AbortController();
        prefetchAt = at;
        prefetchIsChanged = isChanged;
        const answer = await doRequest({ target: `/look?at=${at}&${layout}&ahead=1`, timeoutMs: READ_MS, stop, ahead: true });
        const mine = prefetchStop === stop, st = answer.status;
        if (mine) {
          prefetchStop = null;
          prefetchAt = "";
          prefetchIsChanged = false;
        }
        if (!mine) break;
        if (stop.signal.aborted) {
          if (isChanged) {
            putBackChanged(at, LINE_RETRY_MS);
          } else {
            aheadPaused = true;
            queue.unshift(at);
          }
          break;
        }
        if (gen !== generation || flags.stopped || st === 401) {
          if (isChanged && gen !== generation && !flags.stopped && st !== 401 && changedSince.has(at) && !changedQueue.includes(at)) {
            changedQueue.unshift(at);
          }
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
        } else if (st !== 200) {
          if (isChanged) {
            putBackChanged(at, Date.now() >= pausedUntil() ? LINE_RETRY_MS : 0);
          } else {
            aheadPaused = true;
            queue.unshift(at);
          }
          break;
        } else {
          const head = parsedHead(answer.text);
          if (head?.ended || head?.how === "over") {
            dropPageAll(at);
            changedSince.delete(at);
          } else if (keepText(at, layout, answer.text, gen, reqMark, answer.began)) {
            if (changedSince.has(at)) {
              if (!changedQueue.includes(at)) changedQueue.push(at);
              tempPause = Math.max(tempPause, Date.now() + LINE_REQUEUE_GAP_MS);
              resumeAfterPause();
            } else if (reqMark === activeMark) {
              prefetched.add(key);
            }
          }
        }
        if ((changedQueue.length || queue.length) && canPrefetch()) { await waitGap(); if (gen !== generation) break; }
      }
      if (changedQueue.length) resumeAfterPause();
    } finally { prefetching = false; }
  }

  function schedulePrefetch(info) {
    if (!info) return;
    const { at, layout, mark, force } = info;
    const addresses = info.addresses?.length ? info.addresses : info.lines ? extractMenu(info.lines) : null;
    if (typeof layout === "string" && layout !== layoutQuery) {
      layoutQuery = layout;
      prefetched.clear();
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
    else if (queue.length) pumpPrefetch();
  }

  const handlers = {
    request: (a, id) => doRequest({ ...a, id }),
    judge: (a, id) => judgeAt(a, id),
    extractPress: (a) => extractPress(a.lines, a.source),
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
