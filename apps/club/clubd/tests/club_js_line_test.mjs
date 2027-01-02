import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";

import { makeLine } from "../page/line.js";

const LINE_SOURCE = fs.readFileSync(path.resolve(process.cwd(), "apps/club/clubd/page/line.js"), "utf8");
const DEFAULT_LOCATION = { protocol: "https:", host: "club.example.org" };
const MAX_MARK = "18446744073709551615";
const BIG_BASE = 9007199254740992n;

// What a browser does: a page may name 1000 or 3000 to 4999, any other number throws and the socket stays open.
function checkCloseCode(code) {
  if (code !== undefined && code !== 1000 && !(code >= 3000 && code <= 4999)) throw new Error(`InvalidAccessError: close(${code})`);
}

function makeClock(start = 0) {
  let current = start;
  let nextId = 1;
  const timers = new Map();

  function takeNext(limit) {
    let best = null;
    for (const timer of timers.values()) {
      if (timer.at > limit) continue;
      if (!best || timer.at < best.at || (timer.at === best.at && timer.id < best.id)) best = timer;
    }
    if (best) timers.delete(best.id);
    return best;
  }

  return {
    now: () => current,
    after(ms, fn) {
      const id = nextId++;
      const delay = Math.max(0, ms);
      timers.set(id, { id, at: current + delay, fn });
      return () => { timers.delete(id); };
    },
    advance(ms) {
      assert.ok(ms >= 0);
      const target = current + ms;
      let fired = 0;
      for (;;) {
        const next = takeNext(target);
        if (!next) break;
        current = next.at;
        next.fn();
        fired++;
        assert.ok(fired < 200000, "timer loop guard tripped");
      }
      current = target;
    },
    activeCount: () => timers.size,
  };
}

function makeRandom(seed) {
  let state = seed >>> 0;
  return () => {
    state = (state + 0x6d2b79f5) >>> 0;
    let mixed = Math.imul(state ^ (state >>> 15), 1 | state);
    mixed = (mixed + Math.imul(mixed ^ (mixed >>> 7), 61 | mixed)) ^ mixed;
    return ((mixed ^ (mixed >>> 14)) >>> 0) / 4294967296;
  };
}

function makeRig(options = {}) {
  const clock = makeClock(options.start ?? 0);
  const sockets = [];
  const changed = [];
  const gone = [];
  const over = [];
  const states = [];
  let randomFn = options.random ?? (() => 0);

  const line = makeLine({
    open(address) {
      if (options.onOpen) return options.onOpen(address, sockets, clock);
      const socket = {
        address,
        sent: [],
        closed: false,
        closeCodes: [],
        onopen: null,
        onmessage: null,
        onclose: null,
        onerror: null,
        send(text) {
          if (options.onSend) options.onSend(text, socket);
          this.sent.push(text);
        },
        close(code) {
          checkCloseCode(code);
          this.closed = true;
          this.closeCodes.push(code);
        },
        fireOpen() { this.onopen?.(); },
        fireMessage(data) { this.onmessage?.({ data }); },
        fireJson(value) { this.fireMessage(JSON.stringify(value)); },
        fireClose(code = 1000) { this.closed = true; this.onclose?.({ code }); },
        fireError() { this.onerror?.({}); },
      };
      sockets.push(socket);
      return socket;
    },
    now: clock.now,
    after: clock.after,
    random: () => randomFn(),
    location: options.location ?? DEFAULT_LOCATION,
    onChanged: (list, mark) => changed.push({ list, mark, at: clock.now() }),
    onGone: (list) => gone.push({ list, at: clock.now() }),
    onOver: (reason) => over.push({ reason, at: clock.now() }),
    onState: (value) => states.push({ value, at: clock.now() }),
    ...(options.isOther ? { isOther: options.isOther } : {}),
  });

  function connectAndGreet(mark = "10", extra = {}) {
    const socket = sockets.at(-1);
    socket.fireOpen();
    socket.fireJson({ n: 1, hello: { v: 1, mark, every: 20, ...extra } });
    return socket;
  }

  return {
    clock,
    line,
    sockets,
    changed,
    gone,
    over,
    states,
    setRandom: (fn) => { randomFn = fn; },
    connectAndGreet,
  };
}

function makeRepeatUtf8(prefix, targetBytes) {
  let out = prefix;
  while (Buffer.byteLength(out, "utf8") + 2 <= targetBytes) out += "\u00e9";
  if (Buffer.byteLength(out, "utf8") < targetBytes) out += "a";
  return out;
}

function rule1_addressAndHelloAndTimeout() {
  const httpsRig = makeRig({ location: { protocol: "https:", host: "club.example.org" } });
  const exact128 = makeRepeatUtf8("/u/", 128);
  const over129 = makeRepeatUtf8("/v/", 129);
  assert.equal(Buffer.byteLength(exact128, "utf8"), 128);
  assert.equal(Buffer.byteLength(over129, "utf8"), 129);

  const list = [
    { at: exact128, mark: "1" },
    { at: over129, mark: "2" },
    { at: "relative", mark: "3" },
    { at: "/bad\nline", mark: "4" },
    { at: "/dup", mark: "5" },
    { at: "/dup", mark: "6" },
  ];
  for (let index = 0; index < 14; index++) list.push({ at: `/p${index}`, mark: String(index + 10) });
  httpsRig.line.hold(list, "99");
  assert.equal(httpsRig.sockets.length, 0);
  httpsRig.line.start();
  assert.equal(httpsRig.sockets.length, 1);
  assert.equal(httpsRig.sockets[0].address, "wss://club.example.org/live");
  assert.equal(httpsRig.line.state(), false);
  httpsRig.sockets[0].fireOpen();
  assert.equal(httpsRig.sockets[0].sent.length, 1);
  const hello = JSON.parse(httpsRig.sockets[0].sent[0]);
  assert.equal(hello.v, 1);
  assert.equal(hello.hello.mark, "99");
  assert.equal(hello.hello.held.length, 12);
  assert.equal(hello.hello.held[0].at, exact128);
  assert.equal(hello.hello.held[1].at, "/dup");
  assert.equal(hello.hello.held[1].mark, "6");
  assert.ok(hello.hello.held.every((entry) => entry.at !== over129 && entry.at !== "relative" && !entry.at.includes("\n")));

  httpsRig.clock.advance(4999);
  assert.equal(httpsRig.sockets[0].closed, false);
  assert.equal(httpsRig.sockets.length, 1);
  httpsRig.clock.advance(1);
  assert.equal(httpsRig.sockets[0].closed, true);
  assert.equal(httpsRig.sockets.length, 1);
  httpsRig.clock.advance(249);
  assert.equal(httpsRig.sockets.length, 1);
  httpsRig.clock.advance(1);
  assert.equal(httpsRig.sockets.length, 2);

  // Never firing onopen still times out at exactly 5000 ms after open().
  httpsRig.clock.advance(4999);
  assert.equal(httpsRig.sockets[1].closed, false);
  httpsRig.clock.advance(1);
  assert.equal(httpsRig.sockets[1].closed, true);

  const httpRig = makeRig({ location: { protocol: "http:", host: "localhost:8080" } });
  httpRig.line.start("5");
  assert.equal(httpRig.sockets[0].address, "ws://localhost:8080/live");
  httpRig.line.stop();
  httpsRig.line.stop();

  for (const badLocation of [
    { protocol: "ftp:", host: "club.example.org" },
    { protocol: "https:", host: "" },
    { protocol: "https:", host: "club.example.org/path" },
  ]) {
    const badRig = makeRig({ location: badLocation });
    badRig.line.start("1");
    assert.equal(badRig.sockets.length, 0);
    assert.equal(badRig.line.state(), false);
    badRig.line.stop();
  }
}

function rule2_backoffJitterResetAndCloseCodes() {
  const rig = makeRig();
  rig.line.start("1");
  const expected = [250, 1000, 3000, 5000, 15000, 15000];
  for (const wait of expected) {
    const count = rig.sockets.length;
    rig.sockets.at(-1).fireClose(1006);
    rig.clock.advance(wait - 1);
    assert.equal(rig.sockets.length, count, `should wait ${wait} ms`);
    rig.clock.advance(1);
    assert.equal(rig.sockets.length, count + 1, `should open at ${wait} ms`);
  }

  // Good for 29,999 ms does not reset the backoff row.
  rig.connectAndGreet("2");
  rig.clock.advance(29999);
  rig.sockets.at(-1).fireClose(1006);
  const countBefore29 = rig.sockets.length;
  rig.clock.advance(14999);
  assert.equal(rig.sockets.length, countBefore29);
  rig.clock.advance(1);
  assert.equal(rig.sockets.length, countBefore29 + 1);

  // Good for 30,000 ms resets back to 250 ms.
  rig.connectAndGreet("3");
  rig.clock.advance(30000);
  rig.sockets.at(-1).fireClose(1006);
  const countBefore30 = rig.sockets.length;
  rig.clock.advance(249);
  assert.equal(rig.sockets.length, countBefore30);
  rig.clock.advance(1);
  assert.equal(rig.sockets.length, countBefore30 + 1);

  // Close 1001 waits 250 ms and close 1013 waits 15,000 ms (both with up to 20% jitter).
  rig.setRandom(() => 0.5);
  const before1001 = rig.sockets.length;
  rig.sockets.at(-1).fireClose(1001);
  rig.clock.advance(274);
  assert.equal(rig.sockets.length, before1001);
  rig.clock.advance(1);
  assert.equal(rig.sockets.length, before1001 + 1);

  rig.setRandom(() => 1);
  const before1013 = rig.sockets.length;
  rig.sockets.at(-1).fireClose(1013);
  rig.clock.advance(17999);
  assert.equal(rig.sockets.length, before1013);
  rig.clock.advance(1);
  assert.equal(rig.sockets.length, before1013 + 1);

  // Jitter clamping for out-of-range random values.
  rig.setRandom(() => -5);
  const beforeNeg = rig.sockets.length;
  rig.sockets.at(-1).fireClose(1001);
  rig.clock.advance(249);
  assert.equal(rig.sockets.length, beforeNeg);
  rig.clock.advance(1);
  assert.equal(rig.sockets.length, beforeNeg + 1);

  rig.setRandom(() => NaN);
  const beforeNan = rig.sockets.length;
  rig.sockets.at(-1).fireClose(1001);
  rig.clock.advance(249);
  assert.equal(rig.sockets.length, beforeNan);
  rig.clock.advance(1);
  assert.equal(rig.sockets.length, beforeNan + 1);

  // again() while not blocked does not bypass backoff.
  rig.sockets.at(-1).fireClose(1006);
  const beforeAgain = rig.sockets.length;
  rig.line.again("5");
  assert.equal(rig.sockets.length, beforeAgain);
  rig.clock.advance(1000);
  assert.equal(rig.sockets.length, beforeAgain + 1);

  // over message while open stops reconnect until again().
  const sockOver = rig.connectAndGreet("6");
  sockOver.fireJson({ n: 2, over: "sign-in" });
  assert.equal(rig.line.state(), false);
  assert.equal(rig.over.length, 1);
  assert.equal(rig.over[0].reason, "sign-in");
  const overCount = rig.sockets.length;
  rig.line.woke();
  rig.line.start();
  rig.line.hold([{ at: "/a", mark: "6" }]);
  rig.clock.advance(120000);
  assert.equal(rig.sockets.length, overCount);
  rig.line.again("7");
  assert.equal(rig.sockets.length, overCount + 1);

  // over as n:1 before hello also stops reconnect until again().
  const sockPreOver = rig.sockets.at(-1);
  sockPreOver.fireOpen();
  sockPreOver.fireJson({ n: 1, over: "sign-in" });
  assert.equal(rig.over.length, 2);
  assert.equal(rig.line.state(), false);
  const preOverCount = rig.sockets.length;
  rig.clock.advance(60000);
  assert.equal(rig.sockets.length, preOverCount);
  rig.line.again("8");
  assert.equal(rig.sockets.length, preOverCount + 1);

  // Bare close 1008 stops reconnect until again().
  rig.sockets.at(-1).fireClose(1008);
  assert.equal(rig.over.length, 3);
  const c1008Count = rig.sockets.length;
  rig.clock.advance(60000);
  assert.equal(rig.sockets.length, c1008Count);
  rig.line.stop();
}

// Close 4001: another line of the person took the place. Only woke() asks for it back.
function rule11_placeTaken() {
  for (const isGreeted of [true, false]) {
    const rig = makeRig();
    rig.line.start("1");
    if (isGreeted) rig.connectAndGreet("1");
    rig.sockets.at(-1).fireClose(4001);
    assert.deepEqual([rig.over.length, rig.clock.activeCount()], [0, 0]);
    rig.clock.advance(3600000);
    rig.line.start("2");
    rig.line.again("2");
    rig.line.doubt();
    rig.line.hold([{ at: "/a", mark: "2" }], "2");
    assert.equal(rig.sockets.length, 1, "no try by itself");
    assert.deepEqual(rig.states.map((one) => one.value), isGreeted ? [true, false] : []);
    rig.line.woke();
    assert.equal(rig.sockets.length, 2);
    rig.connectAndGreet("2");
    assert.equal(rig.line.state(), true);
    rig.line.stop();
  }
}

// A greeting for another person does not open the line.
function rule12_anotherPerson() {
  const heard = [];
  const rig = makeRig({ isOther: (hello) => { heard.push(hello.me); return hello.me === "bob"; } });
  rig.line.start("1");
  rig.connectAndGreet("1", { me: "alice" });
  assert.equal(rig.line.state(), true);
  rig.sockets.at(-1).fireClose(1001);
  rig.clock.advance(300);
  rig.connectAndGreet("1", { me: "bob" });
  rig.clock.advance(3600000);
  assert.deepEqual([heard, rig.sockets.length, rig.clock.activeCount()], [["alice", "bob"], 2, 0]);
  assert.deepEqual(rig.states.map((one) => one.value), [true, false]);
  rig.line.woke();
  rig.connectAndGreet("1", { me: "alice" });
  assert.deepEqual([rig.sockets.length, rig.line.state()], [3, true], "tried again when the tab comes into sight");
  rig.line.stop();
}

function rule3_aliveAndSilence() {
  const rig = makeRig();
  rig.line.start("1");
  const first = rig.connectAndGreet("1");
  assert.equal(rig.line.state(), true);
  rig.clock.advance(20000);
  first.fireJson({ n: 2, alive: true, mark: "1" });
  assert.equal(JSON.parse(first.sent.at(-1)).alive, 2);

  // Unknown message counts as sign of life and resets 45 s timer.
  rig.clock.advance(30000);
  first.fireJson({ n: 3, notice: "future" });
  rig.clock.advance(44999);
  assert.equal(rig.sockets.length, 1);
  assert.equal(rig.line.state(), true);
  rig.clock.advance(1);
  assert.equal(rig.sockets.length, 2);
  assert.equal(rig.line.state(), false);
  assert.equal(first.closed, true);
  rig.line.stop();
}

function rule4_wokeAndDoubtAndSingleAsk() {
  const rig = makeRig();
  rig.line.start("1");
  const first = rig.connectAndGreet("1");

  // doubt() at exactly 20,000 ms does nothing; at 20,001 ms asks once.
  rig.clock.advance(20000);
  rig.line.doubt();
  assert.equal(first.sent.length, 1);
  rig.clock.advance(1);
  rig.line.doubt();
  assert.equal(first.sent.length, 2);
  assert.deepEqual(JSON.parse(first.sent[1]), { ask: true });

  // Second doubt() or woke() while ask is in flight sends nothing extra.
  rig.line.doubt();
  rig.line.woke();
  assert.equal(first.sent.length, 2);

  // Any valid message before 2000 ms cancels the ask timer.
  rig.clock.advance(1999);
  first.fireJson({ n: 2, ignored: true });
  rig.clock.advance(500);
  assert.equal(rig.sockets.length, 1);
  assert.equal(rig.line.state(), true);

  // woke() at exactly 40,000 ms asks and times out at exactly 2,000 ms.
  rig.clock.advance(39500);
  rig.line.woke();
  assert.equal(first.sent.length, 3);
  assert.deepEqual(JSON.parse(first.sent[2]), { ask: true });
  rig.clock.advance(1999);
  assert.equal(rig.line.state(), true);
  rig.clock.advance(1);
  assert.equal(rig.line.state(), false);
  rig.clock.advance(250);
  assert.equal(rig.sockets.length, 2);

  // woke() at 40,001 ms reconnects at once without sending ask.
  const second = rig.connectAndGreet("2");
  rig.clock.advance(40001);
  const sentBefore = second.sent.length;
  rig.line.woke();
  assert.equal(second.sent.length, sentBefore);
  assert.equal(rig.sockets.length, 3);

  // woke() during retry backoff connects at once.
  rig.sockets.at(-1).fireClose(1006);
  const beforeWokeRetry = rig.sockets.length;
  rig.line.woke();
  assert.equal(rig.sockets.length, beforeWokeRetry + 1);

  // doubt() while not open does nothing.
  const sentNotOpen = rig.sockets.at(-1).sent.length;
  rig.line.doubt();
  assert.equal(rig.sockets.at(-1).sent.length, sentNotOpen);
  rig.line.stop();
}

function rule5_holdCoalesceDiffAndRateLimit() {
  const rig = makeRig();
  rig.line.hold([{ at: "/a", mark: "1" }], "1");
  rig.line.start();
  const sock = rig.connectAndGreet("1");
  assert.equal(sock.sent.length, 1);

  // Same list in different order does not resend.
  rig.line.hold([{ at: "/a", mark: "1" }]);
  assert.equal(sock.sent.length, 1);

  // First diff sends immediately; burst within 250 ms coalesces to newest list.
  rig.line.hold([{ at: "/a", mark: "1" }, { at: "/b", mark: "2" }]);
  assert.equal(sock.sent.length, 2);
  assert.deepEqual(JSON.parse(sock.sent[1]), { held: [{ at: "/a", mark: "1" }, { at: "/b", mark: "2" }], ask: true });

  rig.clock.advance(50);
  rig.line.hold([{ at: "/b", mark: "3" }]);
  rig.clock.advance(50);
  rig.line.hold([{ at: "/c", mark: "4" }]);
  rig.clock.advance(149);
  assert.equal(sock.sent.length, 2);
  rig.clock.advance(1);
  assert.equal(sock.sent.length, 3);
  assert.deepEqual(JSON.parse(sock.sent[2]), { held: [{ at: "/c", mark: "4" }], ask: true });

  // Flipping away and back within 250 ms sends nothing.
  rig.clock.advance(10);
  rig.line.hold([{ at: "/tmp", mark: "5" }]);
  rig.line.hold([{ at: "/c", mark: "4" }]);
  rig.clock.advance(300);
  assert.equal(sock.sent.length, 3);

  // Rate limit: spam hold every 10 ms for 2 minutes; never reach 60 in any 60,000 ms window.
  const stamps = [];
  let nextN = 2, rateSock = null;
  const answer = () => rateSock.fireJson({ n: nextN++, alive: true, mark: "1" });
  const rateRig = makeRig({ onSend: (text) => { stamps.push(rateRig.clock.now()); if (JSON.parse(text).ask) rateRig.clock.after(5, answer); } });
  rateRig.line.start("1");
  rateSock = rateRig.connectAndGreet("1");
  for (let tick = 0; tick < 12000; tick++) {
    rateRig.line.hold([{ at: `/p${tick % 10}`, mark: String(tick) }]);
    if (tick > 0 && tick % 2000 === 0) rateSock.fireJson({ n: nextN++, alive: true, mark: String(tick) });
    rateRig.clock.advance(10);
  }
  for (let index = 0; index < stamps.length; index++) {
    let count = 0;
    for (let look = index; look < stamps.length && stamps[look] - stamps[index] <= 60000; look++) count++;
    assert.ok(count < 60, `sent ${count} messages in 60 s window`);
  }
  // Soft cap keeps headroom so alive responses still go out.
  const aliveReplies = rateSock.sent.filter((text) => Object.hasOwn(JSON.parse(text), "alive"));
  assert.equal(aliveReplies.length, 5);
  rig.line.stop();
  rateRig.line.stop();
}

function rule6_changedGoneAndSequenceNumber() {
  const rig = makeRig();
  rig.line.hold([{ at: "/a", mark: "1" }, { at: "/b", mark: "1" }], "1");
  rig.line.start();
  const first = rig.connectAndGreet("1");

  // Unheld page filtered out; duplicate held page deduplicated.
  first.fireJson({ n: 2, changed: ["/secret"], mark: "2" });
  assert.equal(rig.changed.length, 0);
  first.fireJson({ n: 3, changed: ["/a", "/secret", "/a"], mark: "3" });
  assert.equal(rig.changed.length, 1);
  assert.deepEqual(rig.changed[0].list, ["/a"]);
  assert.equal(rig.changed[0].mark, "3");

  // gone removes from serverHeld so dropping /b does not emit a redundant held message.
  first.fireJson({ n: 4, gone: ["/b"] });
  assert.deepEqual(rig.gone[0].list, ["/b"]);
  const sentBefore = first.sent.length;
  rig.line.hold([{ at: "/a", mark: "1" }]);
  assert.equal(first.sent.length, sentBefore);

  // Wrong n closes line and retries by rule 2.
  first.fireJson({ n: 6, changed: ["/a"], mark: "4" });
  assert.equal(rig.changed.length, 1);
  assert.equal(first.closed, true);
  assert.equal(rig.line.state(), false);
  rig.clock.advance(249);
  assert.equal(rig.sockets.length, 1);
  rig.clock.advance(1);
  assert.equal(rig.sockets.length, 2);
  // Reconnect carries worker's last mark ("1") until worker updates it.
  rig.sockets[1].fireOpen();
  assert.equal(JSON.parse(rig.sockets[1].sent[0]).hello.mark, "1");
  rig.line.stop();
}

function rule7_marks64Bit() {
  const nextBig = (BIG_BASE + 1n).toString();
  const rig = makeRig();
  rig.line.hold([
    { at: "/big", mark: nextBig },
    { at: "/max", mark: MAX_MARK },
    { at: "/too-big", mark: "18446744073709551616" },
    { at: "/lead-zero", mark: "01" },
    { at: "/num", mark: 12 },
  ], nextBig);
  rig.line.start();
  const sock = rig.connectAndGreet(MAX_MARK);
  const hello = JSON.parse(sock.sent[0]);
  assert.equal(hello.hello.mark, nextBig);
  assert.deepEqual(hello.hello.held, [
    { at: "/big", mark: nextBig },
    { at: "/max", mark: MAX_MARK },
  ]);
  sock.fireJson({ n: 2, changed: ["/big"], mark: MAX_MARK });
  assert.equal(rig.changed[0].mark, MAX_MARK);
  assert.equal(typeof rig.changed[0].mark, "string");
  sock.fireJson({ n: 3, changed: ["/big"], mark: "18446744073709551616" });
  assert.equal(sock.closed, true);
  assert.deepEqual(sock.closeCodes, [4007]);
  rig.line.stop();
}

// Its own sending confirms nothing: the server must have spoken after it, and not too long ago.
function rule9_sureOnlyOfWhatTheServerConfirmed() {
  const rig = makeRig();
  rig.line.hold([{ at: "/a", mark: "1" }], "1");
  rig.line.start();
  const sock = rig.connectAndGreet("1");
  const says = (at, mark) => [rig.line.told(at, mark), rig.line.sure(at, mark)];
  assert.deepEqual(says("/a", "1"), [true, true], "the greeting confirms what the phone's own greeting named");
  rig.line.hold([{ at: "/a", mark: "1" }, { at: "/b", mark: "2" }]);
  assert.deepEqual([says("/a", "1"), says("/b", "2")], [[true, true], [true, false]], "sent, and not confirmed");
  rig.clock.advance(4000);
  sock.fireJson({ n: 2, alive: true, mark: "2" });
  assert.deepEqual(says("/b", "2"), [true, true], "an answer after four seconds is soon enough");
  assert.equal(sock.sent.length, 2, "and needs no answer");
  assert.deepEqual([says("/b", "1")[1], says("/c", "1")[1]], [false, false], "another mark, another page");
  rig.clock.advance(22000);
  assert.equal(says("/b", "2")[1], true);
  rig.clock.advance(1);
  assert.deepEqual(says("/b", "2"), [true, false], "a silent line is not believed");
  rig.line.hold([{ at: "/b", mark: "3" }]);
  rig.clock.advance(5000);
  assert.equal(rig.line.state(), false, "no answer in five seconds: the line is closed");
  rig.clock.advance(250);
  assert.equal(rig.sockets.length, 2, "and a new one is asked for after the first wait");
  const second = rig.connectAndGreet("3");
  rig.line.hold([{ at: "/b", mark: "4" }]);
  rig.clock.advance(14999);
  second.fireJson({ n: 2, alive: true, mark: "4" });
  rig.clock.advance(5000);
  assert.deepEqual([rig.line.state(), rig.sockets.length], [true, 2], "the next may be slow, and a late answer proves it");
  rig.line.hold([{ at: "/b", mark: "5" }]);
  rig.clock.advance(15000);
  assert.equal(rig.line.state(), false, "a dead one is still found");
  rig.line.stop();
}

function rule8_staleSocketAndStop() {
  const rig = makeRig();
  rig.line.start("1");
  const old = rig.connectAndGreet("1");
  const saved = { open: old.onopen, message: old.onmessage, close: old.onclose, error: old.onerror };
  rig.clock.advance(45000);
  assert.equal(rig.sockets.length, 2);
  const current = rig.connectAndGreet("2");
  const stateCount = rig.states.length;
  const sentCount = current.sent.length;
  saved.open?.();
  saved.message?.({ data: JSON.stringify({ n: 2, alive: true, mark: "9" }) });
  saved.error?.({});
  saved.close?.({ code: 1008 });
  assert.equal(rig.states.length, stateCount);
  assert.equal(rig.sockets.length, 2);
  assert.equal(current.sent.length, sentCount);
  assert.equal(rig.over.length, 0);

  // stop() leaves zero timers in open, retry, greeting, and connecting phases.
  rig.line.hold([{ at: "/a", mark: "1" }]);
  rig.line.hold([{ at: "/b", mark: "2" }]);
  rig.clock.advance(250);
  current.fireJson({ n: 2, alive: true, mark: "2" });
  rig.clock.advance(20001);
  rig.line.doubt();
  assert.ok(rig.clock.activeCount() >= 2);
  rig.line.stop();
  assert.equal(rig.clock.activeCount(), 0);
  assert.equal(rig.line.state(), false);
  rig.line.woke();
  rig.line.doubt();
  rig.line.again("5");
  rig.line.start("5");
  rig.line.hold([{ at: "/c", mark: "3" }]);
  rig.clock.advance(120000);
  assert.equal(rig.clock.activeCount(), 0);
  assert.equal(rig.sockets.length, 2);

  // stop() during retry leaves zero timers.
  const retryRig = makeRig();
  retryRig.line.start("1");
  retryRig.sockets[0].fireClose(1006);
  assert.equal(retryRig.clock.activeCount(), 1);
  retryRig.line.stop();
  assert.equal(retryRig.clock.activeCount(), 0);
}

function rule9_malformedAndThrown() {
  const badMessages = [
    "{not json",
    "",
    "[]",
    "null",
    "42",
    JSON.stringify({ hello: { v: 1, mark: "1" } }),
    JSON.stringify({ n: 0, alive: true }),
    JSON.stringify({ n: 1.5, alive: true }),
    JSON.stringify({ n: "2", alive: true }),
    JSON.stringify({ n: 2, hello: { v: 1, mark: "1" } }),
    JSON.stringify({ n: 2, changed: "/a", mark: "1" }),
    JSON.stringify({ n: 2, changed: [123], mark: "1" }),
    JSON.stringify({ n: 2, changed: ["/a"], mark: "bad" }),
    JSON.stringify({ n: 2, changed: ["/a"] }),
    JSON.stringify({ n: 2, gone: "nope" }),
    JSON.stringify({ n: 2, gone: [""] }),
    JSON.stringify({ n: 2, alive: "yes" }),
    JSON.stringify({ n: 2, alive: false }),
    JSON.stringify({ n: 2, alive: true, mark: "01" }),
    JSON.stringify({ n: 2, over: 123 }),
    JSON.stringify({ n: 2, changed: ["/a"], mark: "5", alive: false }),
    new Uint8Array([1, 2, 3]),
  ];
  for (const payload of badMessages) {
    const rig = makeRig();
    rig.line.hold([{ at: "/a", mark: "1" }], "1");
    rig.line.start();
    const sock = rig.connectAndGreet("1");
    sock.fireMessage(payload);
    assert.equal(sock.closed, true, `expected close for ${String(payload)}`);
    assert.deepEqual(sock.closeCodes, [4007], `expected 4007 for ${String(payload)}`);
    assert.equal(rig.changed.length, 0, `no callback on bad message ${String(payload)}`);
    rig.clock.advance(250);
    assert.equal(rig.sockets.length, 2);
    rig.line.stop();
  }

  for (const badHello of [
    JSON.stringify({ n: 1, changed: ["/a"], mark: "1" }),
    JSON.stringify({ n: 1, hello: { v: 2, mark: "1" } }),
    JSON.stringify({ n: 1, hello: { v: 1, mark: "1", every: 0 } }),
    JSON.stringify({ n: 1, hello: { v: 1, mark: "bad" } }),
  ]) {
    const rig = makeRig();
    rig.line.start("1");
    const sock = rig.sockets[0];
    sock.fireOpen();
    sock.fireMessage(badHello);
    assert.deepEqual(sock.closeCodes, [4007]);
    rig.line.stop();
  }

  // Synchronous throws from open() and send() are caught and retried.
  let throwOpen = true;
  const openThrowRig = makeRig({
    onOpen(address, sockets) {
      if (throwOpen) {
        throwOpen = false;
        throw new Error("boom open");
      }
      const sock = { address, sent: [], closed: false, closeCodes: [], onopen: null, onmessage: null, onclose: null, onerror: null,
        send(text) { this.sent.push(text); }, close(code) { checkCloseCode(code); this.closed = true; this.closeCodes.push(code); } };
      sockets.push(sock);
      return sock;
    },
  });
  openThrowRig.line.start("1");
  openThrowRig.clock.advance(250);
  assert.equal(openThrowRig.sockets.length, 1);
  openThrowRig.line.stop();

  let throwSend = true;
  const sendThrowRig = makeRig({ onSend() { if (throwSend) { throwSend = false; throw new Error("boom send"); } } });
  sendThrowRig.line.start("1");
  sendThrowRig.sockets[0].fireOpen();
  assert.equal(sendThrowRig.sockets[0].closed, true);
  sendThrowRig.clock.advance(250);
  assert.equal(sendThrowRig.sockets.length, 2);
  sendThrowRig.line.stop();
}

function rule10_stateTransitions() {
  const rig = makeRig();
  assert.equal(rig.line.state(), false);
  rig.line.start("1");
  assert.equal(rig.line.state(), false);
  const first = rig.connectAndGreet("1");
  assert.equal(rig.line.state(), true);
  first.fireClose(1006);
  assert.equal(rig.line.state(), false);
  rig.clock.advance(250);
  rig.connectAndGreet("2");
  assert.equal(rig.line.state(), true);
  rig.line.stop();
  assert.equal(rig.line.state(), false);
  const seq = rig.states.map((item) => item.value);
  assert.deepEqual(seq, [true, false, true, false]);
}

function checkUtf8Bytes(text) {
  return Buffer.byteLength(text, "utf8");
}

function isServerMark(text) {
  return typeof text === "string" && /^(?:0|[1-9][0-9]{0,19})$/.test(text) && (text.length < 20 || text <= MAX_MARK);
}

function checkServerHeld(list) {
  if (!Array.isArray(list) || list.length > 12) return false;
  for (const item of list) {
    if (!item || typeof item !== "object" || Array.isArray(item)) return false;
    if (typeof item.at !== "string" || !item.at.startsWith("/") || checkUtf8Bytes(item.at) > 128) return false;
    if (!isServerMark(item.mark)) return false;
  }
  return true;
}

function runSimulation(lineFactory, seedCount, options = {}) {
  const addresses = Array.from({ length: 12 }, (_, index) => (index === 0 ? "/caf\u00e9" : `/p${index}`));
  const violations = [];
  const fail = (law, detail) => { violations.push({ law, detail }); };

  for (let seed = 1; seed <= seedCount; seed++) {
    const rng = makeRandom(seed);
    const clock = makeClock(1000);
    const startMark = seed % 5 === 0 ? BIG_BASE : 1n;
    let serverMark = startMark;
    const serverPages = new Map();
    const workerPages = new Map();
    const notifiedMarks = new Map();
    const revokedPages = new Set();
    for (let index = 0; index < 4; index++) {
      const at = addresses[index];
      serverPages.set(at, startMark);
      workerPages.set(at, startMark.toString());
      notifiedMarks.set(at, startMark);
    }

    let signedIn = true;
    let goodMode = false;
    let liveSockets = 0;
    let stateIsOpen = false;
    const sentTimes = [];
    const serverSlots = [];
    const lineTimers = new Set();
    let nextLineTimer = 1;
    let workerBlocked = false;
    let line = null;
    let thrown = null;

    const lineAfter = (ms, fn) => {
      const id = nextLineTimer++;
      lineTimers.add(id);
      const cancel = clock.after(ms, () => {
        lineTimers.delete(id);
        fn();
      });
      return () => {
        lineTimers.delete(id);
        cancel();
      };
    };

    const recordPhoneSend = (text) => {
      const at = clock.now();
      sentTimes.push(at);
      let count = 0;
      for (let index = sentTimes.length - 1; index >= 0 && at - sentTimes[index] <= 60000; index--) count++;
      if (count >= 60) fail("rate_over_60", `seed ${seed}: ${count} messages in 60 s`);
      assert.ok(checkUtf8Bytes(text) <= 16384, `seed ${seed}: outgoing message > 16 KiB`);
    };

    const scheduleDelivery = (delay, run) => { clock.after(delay, run); };

    function serverSend(slot, value, rawOverride) {
      if (slot.closedByServer || slot.clientClosed) return;
      const raw = rawOverride ?? JSON.stringify(value);
      assert.ok(checkUtf8Bytes(raw) <= 4096, `seed ${seed}: server message > 4 KiB`);
      slot.lastSentAt = clock.now();
      if (slot.blackhole) return;
      const delay = goodMode ? 10 + Math.floor(rng() * 50) : 5 + Math.floor(rng() * 450);
      scheduleDelivery(delay, () => {
        if (slot.blackhole || slot.clientClosed) return;
        try { slot.socket.onmessage?.({ data: raw }); } catch (error) { thrown ??= error; }
      });
    }

    function serverClose(slot, code) {
      if (slot.closedByServer) return;
      slot.closedByServer = true;
      slot.cancelTimers();
      if (slot.counted) { slot.counted = false; liveSockets--; }
      if (slot.blackhole) return;
      const delay = goodMode ? 10 : 5 + Math.floor(rng() * 120);
      scheduleDelivery(delay, () => {
        if (slot.clientClosed) return;
        slot.clientClosed = true;
        try { slot.socket.onclose?.({ code }); } catch (error) { thrown ??= error; }
      });
    }

    function serverSendOver(slot) {
      slot.nextN++;
      serverSend(slot, { n: slot.nextN, over: "sign-in" });
      serverClose(slot, 1008);
    }

    function armServerTimers(slot) {
      const greetCancel = clock.after(5000, () => {
        if (!slot.greeted && !slot.closedByServer) serverClose(slot, 1000);
      });
      const pollLoop = () => {
        if (slot.closedByServer || slot.clientClosed) return;
        slot.pollCancel = clock.after(250, pollLoop);
        if (!slot.greeted) return;
        if (!signedIn) { serverSendOver(slot); return; }
        if (clock.now() - slot.lastHeardAt >= 60000) { serverClose(slot, 1000); return; }
        const goneNow = [];
        const changedNow = [];
        for (const [at, since] of slot.held) {
          if (revokedPages.has(at)) goneNow.push(at);
          else if ((serverPages.get(at) ?? 0n) > since) changedNow.push(at);
        }
        if (goneNow.length > 0) {
          for (const at of goneNow) slot.held.delete(at);
          slot.nextN++;
          serverSend(slot, { n: slot.nextN, gone: goneNow });
        } else if (changedNow.length > 0) {
          for (const at of changedNow) slot.held.set(at, serverPages.get(at));
          slot.nextN++;
          serverSend(slot, { n: slot.nextN, changed: changedNow, mark: serverMark.toString() });
        } else if (slot.owedAlive || clock.now() - slot.lastSentAt >= 20000) {
          slot.owedAlive = false;
          slot.nextN++;
          serverSend(slot, { n: slot.nextN, alive: true, mark: serverMark.toString() });
        }
      };
      slot.greetCancel = greetCancel;
      slot.pollCancel = clock.after(250, pollLoop);
    }

    function handlePhoneMessage(slot, raw) {
      if (slot.closedByServer) return;
      const at = clock.now();
      slot.rate.push(at);
      while (slot.rate.length > 0 && at - slot.rate[0] >= 60000) slot.rate.shift();
      if (slot.rate.length > 120) {
        fail("rate_over_60", `seed ${seed}: server saw > 120 messages in 60 s`);
        serverClose(slot, 1008);
        return;
      }
      let msg;
      try { msg = JSON.parse(raw); } catch { serverClose(slot, 1007); return; }
      slot.lastHeardAt = at;
      if (!slot.greeted) {
        const validHello = msg?.v === 1 && msg.hello && isServerMark(msg.hello.mark)
          && (msg.hello.held === undefined || checkServerHeld(msg.hello.held))
          && !Object.hasOwn(msg, "held") && !Object.hasOwn(msg, "alive") && !Object.hasOwn(msg, "ask");
        if (!validHello) { serverClose(slot, 1007); return; }
        if (!signedIn) { serverSendOver(slot); return; }
        slot.greeted = true;
        slot.held.clear();
        for (const entry of msg.hello.held ?? []) slot.held.set(entry.at, BigInt(entry.mark));
        slot.nextN = 1;
        serverSend(slot, { n: 1, hello: { v: 1, mark: serverMark.toString(), every: 20 } });
        return;
      }
      if (Object.hasOwn(msg, "held")) {
        if (!checkServerHeld(msg.held)) { serverClose(slot, 1007); return; }
        slot.held.clear();
        for (const entry of msg.held) slot.held.set(entry.at, BigInt(entry.mark));
      }
      if (msg.ask === true) {
        slot.owedAlive = true;
        if (!signedIn) { serverSendOver(slot); return; }
        slot.owedAlive = false;
        slot.nextN++;
        serverSend(slot, { n: slot.nextN, alive: true, mark: serverMark.toString() });
      }
    }

    function openSocket(address) {
      if (address !== "wss://club.example.org/live") fail("bad_address", address);
      if (liveSockets >= 1) fail("two_open_lines", `seed ${seed}: ${liveSockets + 1} live sockets at once`);
      const slot = {
        socket: null,
        counted: true,
        clientClosed: false,
        closedByServer: false,
        blackhole: false,
        greeted: false,
        owedAlive: false,
        held: new Map(),
        rate: [],
        nextN: 0,
        lastHeardAt: clock.now(),
        lastSentAt: clock.now(),
        greetCancel: null,
        pollCancel: null,
        cancelTimers() { this.greetCancel?.(); this.pollCancel?.(); },
      };
      liveSockets++;
      const socket = {
        address,
        onopen: null,
        onmessage: null,
        onclose: null,
        onerror: null,
        send(text) {
          recordPhoneSend(text);
          if (slot.blackhole || slot.closedByServer) return;
          const delay = goodMode ? 10 + Math.floor(rng() * 30) : 5 + Math.floor(rng() * 250);
          scheduleDelivery(delay, () => handlePhoneMessage(slot, text));
        },
        close(code) {
          checkCloseCode(code);
          if (slot.clientClosed) return;
          slot.clientClosed = true;
          slot.closedByServer = true;
          slot.cancelTimers();
          if (slot.counted) { slot.counted = false; liveSockets--; }
        },
      };
      slot.socket = socket;
      serverSlots.push(slot);
      armServerTimers(slot);
      const openDelay = goodMode ? 10 + Math.floor(rng() * 30) : 10 + Math.floor(rng() * 350);
      if (!goodMode && rng() < 0.08) {
        slot.blackhole = true;
        return socket;
      }
      scheduleDelivery(openDelay, () => {
        if (slot.clientClosed || slot.blackhole) return;
        try { socket.onopen?.(); } catch (error) { thrown ??= error; }
      });
      return socket;
    }

    try {
      line = lineFactory({
        open: openSocket,
        now: clock.now,
        after: lineAfter,
        random: rng,
        location: DEFAULT_LOCATION,
        onChanged(list, mark) {
          const parsed = BigInt(mark);
          for (const at of list) {
            if (!workerPages.has(at)) fail("unheld_changed", `seed ${seed}: ${at}`);
            const prev = notifiedMarks.get(at) ?? 0n;
            if (parsed > prev) notifiedMarks.set(at, parsed);
            if (rng() < 0.5 && workerPages.has(at)) {
              const target = at;
              const fetchedMark = serverPages.get(target) ?? parsed;
              clock.after(40, () => {
                if (!workerPages.has(target)) return;
                workerPages.set(target, fetchedMark.toString());
                const listNow = [...workerPages].map(([page, m]) => ({ at: page, mark: m }));
                line.hold(listNow, serverMark.toString());
              });
            }
          }
        },
        onGone(list) {
          for (const at of list) workerPages.delete(at);
          line.hold([...workerPages].map(([page, m]) => ({ at: page, mark: m })));
        },
        onOver() {
          workerBlocked = true;
          if (goodMode || rng() < 0.7) {
            clock.after(goodMode ? 100 : 500 + Math.floor(rng() * 2000), () => {
              signedIn = true;
              workerBlocked = false;
              line.again(serverMark.toString());
            });
          }
        },
        onState(value) {
          if (value === stateIsOpen) fail("two_open_lines", `seed ${seed}: duplicate onState(${value})`);
          stateIsOpen = value;
        },
      });
      line.hold([...workerPages].map(([at, mark]) => ({ at, mark })), startMark.toString());
      line.start();

      // Chaos phase: cuts, hangs, delays, bad frames, wakes, doubts, hold bursts.
      const chaosSteps = options.chaosSteps ?? 90;
      for (let step = 0; step < chaosSteps; step++) {
        const dt = 20 + Math.floor(rng() * 1400);
        clock.advance(dt);
        if (thrown) break;
        const action = rng();
        const activeSlot = serverSlots.at(-1);
        if (action < 0.14) {
          serverMark += 1n;
          const at = addresses[Math.floor(rng() * addresses.length)];
          if (!revokedPages.has(at)) serverPages.set(at, serverMark);
        } else if (action < 0.28) {
          const at = addresses[Math.floor(rng() * addresses.length)];
          if (revokedPages.has(at)) continue;
          if (workerPages.has(at)) workerPages.delete(at);
          else workerPages.set(at, (serverPages.get(at) ?? startMark).toString());
          line.hold([...workerPages].map(([page, m]) => ({ at: page, mark: m })));
        } else if (action < 0.36) {
          line.woke();
        } else if (action < 0.44) {
          line.doubt();
        } else if (action < 0.50 && activeSlot && !activeSlot.closedByServer) {
          const codes = [1000, 1001, 1006, 1013];
          serverClose(activeSlot, codes[Math.floor(rng() * codes.length)]);
        } else if (action < 0.54 && activeSlot && !activeSlot.closedByServer) {
          activeSlot.blackhole = true;
        } else if (action < 0.58 && activeSlot && activeSlot.greeted && !activeSlot.closedByServer) {
          const corrupt = rng();
          if (corrupt < 0.4) serverSend(activeSlot, null, "{corrupt");
          else if (corrupt < 0.7) serverSend(activeSlot, { n: activeSlot.nextN + 5, alive: true, mark: serverMark.toString() });
          else {
            activeSlot.nextN++;
            serverSend(activeSlot, { n: activeSlot.nextN, future: 1, extra: "ok" });
          }
        } else if (action < 0.62) {
          signedIn = false;
          if (activeSlot && !activeSlot.closedByServer && activeSlot.greeted) serverSendOver(activeSlot);
          clock.after(300, () => { signedIn = true; });
        } else if (action < 0.66) {
          const at = addresses[Math.floor(rng() * addresses.length)];
          if (workerPages.size > 1 && at !== "/caf\u00e9") revokedPages.add(at);
        } else if (action < 0.72) {
          for (let burst = 0; burst < 6; burst++) {
            const at = addresses[Math.floor(rng() * addresses.length)];
            if (!revokedPages.has(at)) workerPages.set(at, (serverPages.get(at) ?? startMark).toString());
            line.hold([...workerPages].map(([page, m]) => ({ at: page, mark: m })));
          }
        } else if (action < 0.75) {
          for (let burst = 0; burst < 65; burst++) {
            serverMark += 1n;
            const at = addresses[burst % 3];
            if (!revokedPages.has(at)) {
              serverPages.set(at, serverMark);
              workerPages.set(at, serverMark.toString());
              line.hold([...workerPages].map(([page, m]) => ({ at: page, mark: m })));
            }
            clock.advance(260);
          }
        }
      }

      // Good phase: network healthy for 60 s; every outdated held page must be told.
      goodMode = true;
      signedIn = true;
      if (workerBlocked) {
        workerBlocked = false;
        line.again(serverMark.toString());
      }
      serverMark += 1n;
      for (const at of workerPages.keys()) {
        if (!revokedPages.has(at)) serverPages.set(at, serverMark);
      }
      clock.advance(60000);
      if (!thrown) {
        for (const [at, heldMarkText] of workerPages) {
          if (revokedPages.has(at)) continue;
          const wanted = serverPages.get(at) ?? 0n;
          const heldMark = BigInt(heldMarkText);
          const told = notifiedMarks.get(at) ?? 0n;
          if (wanted > heldMark && told < wanted) {
            fail("missed_change", `seed ${seed}: ${at} held=${heldMark} told=${told} server=${wanted} open=${line.state()}`);
            break;
          }
        }
      }

      // Stop phase: zero line timers may remain.
      line.stop();
      if (lineTimers.size !== 0) {
        fail("timer_after_stop", `seed ${seed}: ${lineTimers.size} timers left after stop()`);
      }
      for (const slot of serverSlots) slot.cancelTimers();
      if (thrown) fail("thrown", `seed ${seed}: ${thrown.message}`);
    } catch (error) {
      fail("thrown", `seed ${seed}: ${error.message}`);
    }
    if (violations.length >= 3) break;
  }

  return violations;
}

function checkStopLeavesNoTimers(lineFactory, seedCount) {
  const violations = [];
  for (let seed = 1; seed <= seedCount; seed++) {
    const rng = makeRandom(seed + 10000);
    const clock = makeClock(0);
    const sockets = [];
    let thrown = null;
    try {
      const line = lineFactory({
        open(address) {
          const sock = {
            address,
            sent: [],
            onopen: null,
            onmessage: null,
            onclose: null,
            onerror: null,
            send(text) { this.sent.push(text); },
            close: checkCloseCode,
          };
          sockets.push(sock);
          return sock;
        },
        now: clock.now,
        after: clock.after,
        random: rng,
        location: DEFAULT_LOCATION,
      });
      line.start("1");
      const mode = seed % 4;
      if (mode === 1) sockets[0].onopen?.();
      else if (mode === 2) {
        sockets[0].onopen?.();
        sockets[0].onmessage?.({ data: JSON.stringify({ n: 1, hello: { v: 1, mark: "1", every: 20 } }) });
        clock.advance(20001);
        line.doubt();
        line.hold([{ at: "/a", mark: "2" }]);
        line.hold([{ at: "/b", mark: "3" }]);
      } else if (mode === 3) {
        sockets[0].onclose?.({ code: 1006 });
      }
      line.stop();
      if (clock.activeCount() !== 0) violations.push({ law: "timer_after_stop", detail: `seed ${seed} mode ${mode}: ${clock.activeCount()} timers left` });
      clock.advance(60000);
      if (thrown) violations.push({ law: "thrown", detail: thrown.message });
    } catch (error) {
      violations.push({ law: "thrown", detail: error.message });
    }
    if (violations.length > 0) break;
  }
  return violations;
}

async function loadMutated(replacements) {
  let code = LINE_SOURCE;
  for (const [find, replace] of replacements) {
    assert.ok(code.includes(find), `mutation target missing: ${find}`);
    code = code.replace(find, replace);
  }
  const encoded = Buffer.from(code, "utf8").toString("base64");
  const mod = await import(`data:text/javascript;base64,${encoded}`);
  return mod.makeLine;
}

async function verifyPlantedFaultsCatchEveryLaw() {
  const cases = [
    {
      law: "two_open_lines",
      run: async () => {
        const mutated = await loadMutated([
          ["if (isDone() || !address || socket) return;", "if (isDone() || !address) return;"],
          ["try {\n      oldSocket.close(code);\n    } catch {}", ""],
        ]);
        return runSimulation(mutated, 80);
      },
    },
    {
      law: "rate_over_60",
      run: async () => {
        const mutated = await loadMutated([
          ["sendWaitMs(MAX_HELD_PER_MINUTE, time)", "sendWaitMs(999, time)"],
          ["HELD_GAP_MS = 250", "HELD_GAP_MS = 25"],
          ["sendJson({ held: wantedHeld, ask: true }, MAX_HELD_PER_MINUTE)", "sendJson({ held: wantedHeld, ask: true }, 999)"],
          ["sendJson({ ask: true }, MAX_SENT_PER_MINUTE)", "sendJson({ ask: true }, 999)"],
          ["sendJson({ alive: message.n }, MAX_SENT_PER_MINUTE)", "sendJson({ alive: message.n }, 999)"],
          ["sendWaitMs(MAX_SENT_PER_MINUTE, now())", "sendWaitMs(999, now())"],
          [
            "sendJson({ v: PROTOCOL_VERSION, hello: { mark: lastMark, held } }, MAX_SENT_PER_MINUTE)",
            "sendJson({ v: PROTOCOL_VERSION, hello: { mark: lastMark, held } }, 999)",
          ],
        ]);
        return runSimulation(mutated, 80, { chaosSteps: 160 });
      },
    },
    {
      law: "missed_change",
      run: async () => {
        const mutated = await loadMutated([
          ["if (hits.length) onChanged(hits, message.mark);", ""],
        ]);
        return runSimulation(mutated, 20);
      },
    },
    {
      law: "timer_after_stop",
      run: async () => {
        const mutated = await loadMutated([
          ["for (const key in timers) clearTimer(key);", "for (const key in timers) if (key !== \"wait\") clearTimer(key);"],
        ]);
        return checkStopLeavesNoTimers(mutated, 20);
      },
    },
    {
      law: "thrown",
      run: async () => {
        const mutated = await loadMutated([
          ["try {\n      message = JSON.parse(raw);\n    } catch {\n      return failSocket(CLOSE_BAD_MESSAGE);\n    }", "message = JSON.parse(raw);"],
        ]);
        return runSimulation(mutated, 80);
      },
    },
  ];
  for (const item of cases) {
    const found = await item.run();
    assert.ok(found.some((entry) => entry.law === item.law), `planted fault ${item.law} not caught (got ${JSON.stringify(found)})`);
  }
}

const seedArg = process.argv.find((arg) => /^\d+$/.test(arg) || arg.startsWith("--seeds="));
const seedCount = seedArg ? Number(seedArg.replace("--seeds=", "")) : 200;
assert.ok(Number.isSafeInteger(seedCount) && seedCount > 0, "seed count must be a positive integer");

const checks = [
  rule1_addressAndHelloAndTimeout,
  rule2_backoffJitterResetAndCloseCodes,
  rule3_aliveAndSilence,
  rule4_wokeAndDoubtAndSingleAsk,
  rule5_holdCoalesceDiffAndRateLimit,
  rule6_changedGoneAndSequenceNumber,
  rule7_marks64Bit,
  rule8_staleSocketAndStop,
  rule9_sureOnlyOfWhatTheServerConfirmed,
  rule9_malformedAndThrown,
  rule10_stateTransitions,
  rule11_placeTaken,
  rule12_anotherPerson,
];

for (const check of checks) check();
assert.deepEqual(runSimulation(makeLine, seedCount), []);
assert.deepEqual(checkStopLeavesNoTimers(makeLine, seedCount), []);
await verifyPlantedFaultsCatchEveryLaw();

console.log(`club_js_line_test: all ${checks.length} checks, ${seedCount} seeds, and 5 planted faults passed`);
