// flood.mjs BOX NAME ASKS DOORS [HELD]: through the socket in BOX, ASKS requests for a closed path on one connection, then DOORS connections that
// say no greeting; then HELD connections that say nothing: it writes their number and keeps them until it is ended.
import { once } from "node:events";
import { readFileSync } from "node:fs";
import { connect } from "node:net";
import { connect as greet } from "node:tls";

const [box, name, ...counts] = process.argv.slice(2);
const [asks, doors, held] = [0, 1, 2].map((at) => Number(counts[at] ?? 0));
const place = `${box}/out.sock`;

if (asks > 0) {
  const line = greet({ path: place, servername: name, ca: readFileSync(`${box}/ca.crt`) });
  await once(line, "secureConnect");
  line.setTimeout(20000, () => line.destroy(new Error("no answer for 20 s")));
  const parts = line[Symbol.asyncIterator]();
  let got = Buffer.alloc(0);
  const until = async (whole) => {
    while (!whole()) {
      const { value, done } = await parts.next();
      if (done) return false;
      got = Buffer.concat([got, value]);
    }
    return true;
  };
  for (let turn = 0; turn < asks; turn++) {
    line.write(`GET /flood HTTP/1.1\r\nHost: ${name}\r\n\r\n`);
    if (!(await until(() => got.includes("\r\n\r\n")))) throw new Error(`the connection ended after ${turn} answers`);
    const at = got.indexOf("\r\n\r\n") + 4, length = /\r\ncontent-length: *([0-9]+)/i.exec(got.subarray(0, at).toString("latin1"));
    const end = at + Number(length?.[1] ?? 0);
    await until(() => got.length >= end);
    got = got.subarray(end);
  }
  line.destroy();
}
for (let turn = 0; turn < doors; turn++) {
  const door = connect(place).on("error", () => {});
  door.setTimeout(20000, () => door.destroy());
  door.write("no greeting\n");
  door.once("data", () => door.destroy());
  await new Promise((over) => { door.once("close", over); });
}
if (held > 0) {
  for (let turn = 0; turn < held; turn++) await once(connect(place), "connect");
  console.log(held);
}
