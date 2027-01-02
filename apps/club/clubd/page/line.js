const RETRY_WAITS_MS = [250, 1000, 3000, 5000, 15000];
const MAX_MARK = "18446744073709551615", MAX_MARK_DIGITS = 20;
const MARK_PATTERN = /^(?:0|[1-9][0-9]{0,19})$/;
const MAX_ADDRESS_BYTES = 128, MAX_HELD_PAGES = 12;
const WINDOW_MS = 60000, STABLE_MS = 30000, GREET_TIMEOUT_MS = 5000, QUIET_TIMEOUT_MS = 45000, WOKE_RENEW_MS = 40000, HELD_GAP_MS = 250;
const DOUBT_ASK_MS = 20000, ASK_TIMEOUT_MS = 2000, PATIENT_MS = 15000, QUICK_WORDS = 5, SURE_MS = 22000; // A beat comes every 20 s.
const MAX_SENT_PER_MINUTE = 59, MAX_HELD_PER_MINUTE = 50;
const JITTER_RATIO = 0.2, PROTOCOL_VERSION = 1, FIRST_UPDATE_SEQUENCE = 2;
const CLOSE_NORMAL = 1000, CLOSE_GOING_AWAY = 1001, CLOSE_POLICY = 1008, CLOSE_TRY_AGAIN = 1013;
const CLOSE_PLACE_TAKEN = 4001, CLOSE_BAD_ORDER = 4002, CLOSE_BAD_MESSAGE = 4007;
const GOING_AWAY_RETRY_MS = 250, TRY_AGAIN_RETRY_MS = 15000;
const CONTROL_CHAR_PATTERN = /[\x00-\x1f\x7f]/;
const BAD_HOST_PATTERN = /[\s/?#@]/;

const hasOwn = Object.hasOwn, isString = (value) => typeof value === "string";
const isPositiveInt = (value) => Number.isSafeInteger(value) && value > 0;
const doNothing = () => {}, isObject = (value) => Boolean(value) && typeof value === "object" && !Array.isArray(value);
const isStringArray = (value) => Array.isArray(value) && value.every((item) => isString(item) && Boolean(item));
const isLineMark = (value) => isString(value) && MARK_PATTERN.test(value) && (value.length < MAX_MARK_DIGITS || value <= MAX_MARK);
const encoder = new TextEncoder();
// A page may close with 1000 or 3000 to 4999 only; any other code throws and leaves the line open.
const isAddress = (address) =>
  isString(address) &&
  address[0] === "/" &&
  encoder.encode(address).length <= MAX_ADDRESS_BYTES &&
  !CONTROL_CHAR_PATTERN.test(address);
const mapHeld = (list) => new Map(list.map((entry) => [entry.at, entry.mark]));
const packHeld = (list) => [...new Map(list.filter((entry) => isObject(entry) && isAddress(entry.at) && isLineMark(entry.mark))
  .map((entry) => [entry.at, entry.mark]))].slice(0, MAX_HELD_PAGES).map(([at, mark]) => ({ at, mark }));

function liveUrl(location) {
  if (!isObject(location) || !isString(location.host) || !location.host || BAD_HOST_PATTERN.test(location.host)) return "";
  if (location.protocol === "https:") return `wss://${location.host}/live`;
  if (location.protocol === "http:") return `ws://${location.host}/live`;
  return "";
}

function isValidUpdate(message, hasChanged, hasGone, hasAlive) {
  if (hasChanged && (!isStringArray(message.changed) || !isLineMark(message.mark))) return false;
  if (hasGone && !isStringArray(message.gone)) return false;
  if (hasAlive && (message.alive !== true || (hasOwn(message, "mark") && !isLineMark(message.mark)))) return false;
  return true;
}

export function makeLine({
  open,
  now,
  after,
  random = () => 0,
  location,
  onChanged = doNothing,
  onGone = doNothing,
  onOver = doNothing,
  onState = doNothing,
  onTold = doNothing,
  onChecked = doNothing,
  isOther = doNothing,
}) {
  const address = liveUrl(location);
  const sentTimes = [], timers = {};
  let socket = null, lastSeenAt = null, greetedAt = null, dialedAt = null, lastHeldAt = null;
  let socketNumber = 0, backoffStep = 0, nextSequence = 0;
  let mode = "idle", lastMark = "0", patienceMs = 0, askedAt = 0, quickWords = 0;
  let wantedHeld = [], serverHeld = new Map(), confirmed = serverHeld; // What was sent before the server last spoke.
  let listNumber = 0, isProving = false, knowsLists = false;

  const isOpen = () => mode === "open", isDone = () => mode === "stop" || mode === "block";

  function clearTimer(key) {
    timers[key]?.();
    delete timers[key];
  }

  function setTimer(key, ms, action) {
    clearTimer(key);
    const cancel = after(ms > 0 ? ms : 0, () => {
      if (timers[key] !== cancel) return;
      delete timers[key];
      action();
    });
    timers[key] = cancel;
  }

  function sendWaitMs(limit, time) {
    while (sentTimes.length && time - sentTimes[0] > WINDOW_MS) sentTimes.shift();
    if (sentTimes.length < limit) return 0;
    return WINDOW_MS + 1 - (time - sentTimes[sentTimes.length - limit]);
  }

  function addJitter(baseMs) {
    const sample = Number(random());
    const bounded = Number.isFinite(sample) ? Math.min(Math.max(sample, 0), 1) : 0;
    return baseMs + Math.round(baseMs * JITTER_RATIO * bounded);
  }

  function resetBackoffIfStable() {
    if (greetedAt !== null && now() - greetedAt >= STABLE_MS) backoffStep = 0;
  }

  function nextRetryDelay() {
    const delay = RETRY_WAITS_MS[backoffStep];
    if (backoffStep < RETRY_WAITS_MS.length - 1) backoffStep++;
    return delay;
  }

  function heldMatchesServer() {
    return wantedHeld.length === serverHeld.size && wantedHeld.every((entry) => serverHeld.get(entry.at) === entry.mark);
  }

  function detachSocket(oldSocket, code) {
    if (!oldSocket) return;
    oldSocket.onopen = null;
    oldSocket.onmessage = null;
    oldSocket.onclose = null;
    oldSocket.onerror = null;
    try {
      oldSocket.close(code);
    } catch {}
  }

  function closeSocket(code, nextMode) {
    const oldSocket = socket, wasOpen = isOpen();
    socket = null;
    socketNumber++;
    lastSeenAt = greetedAt = dialedAt = lastHeldAt = null;
    nextSequence = 0;
    isProving = knowsLists = false;
    mode = nextMode;
    for (const key in timers) clearTimer(key);
    detachSocket(oldSocket, code);
    if (wasOpen) onState(false);
  }

  function waitToConnect(ms) {
    if (isDone()) return;
    mode = "wait";
    setTimer("wait", ms, connect);
  }

  function failSocket(code, baseMs) {
    resetBackoffIfStable();
    const waitMs = addJitter(baseMs ?? nextRetryDelay());
    closeSocket(code, "wait");
    setTimer("wait", waitMs, connect);
  }

  function renewSocket() {
    if (isDone()) return;
    resetBackoffIfStable();
    closeSocket(CLOSE_NORMAL, "idle");
    connect();
  }

  function blockLine(reason) {
    if (isDone()) return;
    closeSocket(CLOSE_NORMAL, "block");
    onOver(reason);
  }

  function sendJson(data, limit) {
    const time = now();
    if (!socket || sendWaitMs(limit, time)) return false;
    try {
      socket.send(JSON.stringify(data));
    } catch {
      failSocket(CLOSE_NORMAL);
      return null;
    }
    sentTimes.push(time);
    return true;
  }

  // Any word of the server, also a late one, proves the line. After one that missed its time the network may only be slow: more patience, until words come quickly again.
  // At waking the socket is dead, not slow.
  function expectWord(ms, isWaking) {
    if (timers.ask) return;
    askedAt = now();
    setTimer("ask", isWaking ? ms : Math.max(ms, patienceMs), () => {
      if (isWaking) return renewSocket();
      patienceMs = PATIENT_MS;
      quickWords = 0;
      failSocket(CLOSE_NORMAL);
    });
  }

  function noteWord(time) {
    if (!timers.ask) return;
    clearTimer("ask");
    quickWords = time - askedAt <= ASK_TIMEOUT_MS ? quickWords + 1 : 0;
    if (quickWords >= QUICK_WORDS) patienceMs = 0;
  }

  function askAlive(isWaking) {
    if (isOpen() && !timers.ask && sendJson({ ask: true }, MAX_SENT_PER_MINUTE) === true) expectWord(ASK_TIMEOUT_MS, isWaking);
  }

  function sendHeld(isForced) {
    if (!isOpen() || (!isForced && heldMatchesServer())) return clearTimer("held");
    const time = now();
    const heldWaitMs = isForced || lastHeldAt === null ? 0 : HELD_GAP_MS - (time - lastHeldAt);
    const waitMs = Math.max(heldWaitMs, sendWaitMs(MAX_HELD_PER_MINUTE, time)); // Leave 9 slots under 59/min.
    if (waitMs > 0) return timers.held || setTimer("held", waitMs, sendHeld);
    clearTimer("held");
    if (sendJson({ held: wantedHeld, ask: true, ...(isProving && { list: ++listNumber }) }, MAX_HELD_PER_MINUTE) === true) {
      lastHeldAt = time;
      serverHeld = mapHeld(wantedHeld);
      expectWord(GREET_TIMEOUT_MS);
    }
  }

  function readHello(message, time) {
    const hello = message.hello;
    if (!isObject(hello) || hello.v !== PROTOCOL_VERSION || !isLineMark(hello.mark) || (hasOwn(hello, "every") && !isPositiveInt(hello.every))) {
      return failSocket(CLOSE_BAD_MESSAGE);
    }
    if (isOther(hello)) return closeSocket(CLOSE_NORMAL, "wait");
    clearTimer("greet");
    mode = "open";
    greetedAt = time;
    lastSeenAt = time;
    nextSequence = FIRST_UPDATE_SEQUENCE;
    setTimer("quiet", QUIET_TIMEOUT_MS, renewSocket);
    onState(true);
    onTold();
    return sendHeld();
  }

  function readUpdate(message, time) {
    if (hasOwn(message, "hello")) return failSocket(CLOSE_BAD_MESSAGE);
    const hasChanged = hasOwn(message, "changed");
    const hasGone = hasOwn(message, "gone");
    const hasAlive = hasOwn(message, "alive");
    if (!isValidUpdate(message, hasChanged, hasGone, hasAlive)) return failSocket(CLOSE_BAD_MESSAGE);
    nextSequence = message.n + 1;
    lastSeenAt = time;
    setTimer("quiet", QUIET_TIMEOUT_MS, renewSocket);
    if (hasAlive && !timers.ask && !message.checked) sendJson({ alive: message.n }, MAX_SENT_PER_MINUTE); // An answer that was asked for needs none.
    noteWord(time);
    const gone = hasGone ? [...new Set(message.gone)] : [];
    if (gone.length && isOpen()) {
      gone.forEach((goneAt) => serverHeld.delete(goneAt));
      onGone(gone);
    }
    if (hasChanged && isOpen()) { // Leave server marks alone so unrefetched holds do not loop.
      const held = mapHeld(wantedHeld);
      const hits = [...new Set(message.changed)].filter((changedAt) => held.has(changedAt) && !gone.includes(changedAt));
      if (hits.length) onChanged(hits, message.mark);
    }
    if (hasAlive && isOpen()) readChecked(message);
  }

  // A server of before answers an ask at once and knows no lists: its word proves nothing.
  function readChecked({ checked, list }) {
    knowsLists ||= checked === true;
    if (!isProving || (checked ? list !== listNumber : knowsLists)) return;
    isProving = false;
    onChecked(checked ? serverHeld : null);
  }

  function readMessage(raw) {
    if ((mode !== "greet" && !isOpen()) || !isString(raw)) return failSocket(CLOSE_BAD_MESSAGE);
    let message;
    try {
      message = JSON.parse(raw);
    } catch {
      return failSocket(CLOSE_BAD_MESSAGE);
    }
    if (!isObject(message) || !hasOwn(message, "n") || !isPositiveInt(message.n)) return failSocket(CLOSE_BAD_MESSAGE);
    if (message.n !== nextSequence) return failSocket(CLOSE_BAD_ORDER);
    if (hasOwn(message, "over")) return isString(message.over) ? blockLine(message.over) : failSocket(CLOSE_BAD_MESSAGE); // May arrive before hello.
    const time = now();
    confirmed = serverHeld;
    if (mode === "greet") return readHello(message, time);
    readUpdate(message, time);
    onTold();
  }

  function attachSocket(nextSocket, isCurrent) {
    nextSocket.onopen = () => {
      if (!isCurrent() || mode !== "dial") return;
      mode = "greet";
      const held = wantedHeld;
      const didSend = sendJson({ v: PROTOCOL_VERSION, hello: { mark: lastMark, held } }, MAX_SENT_PER_MINUTE);
      if (didSend === true) serverHeld = mapHeld(held);
      else if (didSend === false) {
        const left = sendWaitMs(MAX_SENT_PER_MINUTE, now());
        closeSocket(CLOSE_NORMAL, "wait");
        setTimer("wait", left || addJitter(nextRetryDelay()), connect);
      }
    };
    nextSocket.onmessage = (event) => isCurrent() && readMessage(event?.data);
    nextSocket.onclose = (event) => {
      if (!isCurrent()) return;
      const closeCode = event?.code;
      if (closeCode === CLOSE_POLICY) return blockLine("");
      if (closeCode === CLOSE_PLACE_TAKEN) return closeSocket(CLOSE_NORMAL, "wait"); // No timer: woke() tries again.
      const retryMs = closeCode === CLOSE_GOING_AWAY ? GOING_AWAY_RETRY_MS : closeCode === CLOSE_TRY_AGAIN ? TRY_AGAIN_RETRY_MS : undefined;
      failSocket(CLOSE_NORMAL, retryMs);
    };
    nextSocket.onerror = doNothing;
  }

  function connect() {
    if (isDone() || !address || socket) return;
    clearTimer("wait");
    const waitMs = sendWaitMs(MAX_SENT_PER_MINUTE, now());
    if (waitMs > 0) return waitToConnect(waitMs);
    let nextSocket;
    try {
      nextSocket = open(address);
    } catch {
      return waitToConnect(addJitter(nextRetryDelay()));
    }
    if (!nextSocket) return waitToConnect(addJitter(nextRetryDelay()));
    const ticket = ++socketNumber, isCurrent = () => mode !== "stop" && ticket === socketNumber && socket === nextSocket;
    socket = nextSocket;
    dialedAt = now();
    mode = "dial";
    nextSequence = 1;
    setTimer("greet", GREET_TIMEOUT_MS, () => isCurrent() && failSocket(CLOSE_NORMAL));
    attachSocket(nextSocket, isCurrent);
  }

  function setMark(nextMark) {
    if (isLineMark(nextMark)) lastMark = nextMark;
  }

  return {
    start(nextMark) {
      setMark(nextMark);
      if (!isDone() && mode === "idle") connect();
    },
    stop() {
      if (mode !== "stop") closeSocket(CLOSE_NORMAL, "stop");
    },
    again(nextMark) {
      setMark(nextMark);
      if (mode === "block") {
        mode = "idle";
        backoffStep = 0;
        connect();
      }
    },
    woke() {
      if (isDone()) return;
      if (mode === "wait") return connect();
      if (mode === "dial" || mode === "greet") return dialedAt !== null && now() - dialedAt >= GREET_TIMEOUT_MS && renewSocket();
      if (isOpen()) return lastSeenAt !== null && now() - lastSeenAt > WOKE_RENEW_MS ? renewSocket() : askAlive(true);
    },
    doubt() {
      if (isOpen() && lastSeenAt !== null && now() - lastSeenAt > DOUBT_ASK_MS) askAlive();
    },
    hold(list, nextMark) {
      setMark(nextMark);
      if (mode !== "stop" && Array.isArray(list)) {
        wantedHeld = packHeld(list);
        sendHeld();
      }
    },
    // The list anew, at once: `onChecked` tells when the server has compared it since now. False: that word will not come.
    prove(list, nextMark) {
      setMark(nextMark);
      wantedHeld = packHeld(list);
      if (!isOpen() || sendWaitMs(MAX_HELD_PER_MINUTE, now())) return false;
      isProving = true;
      sendHeld(true);
      return isOpen();
    },
    state: isOpen,
    told: (at, mark) => isOpen() && serverHeld.get(at) === mark,
    sure: (at, mark) => confirmed.get(at) === mark && now() - lastSeenAt <= SURE_MS,
  };
}
