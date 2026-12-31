#!/usr/local/bin/node
// Stands for the inner HAProxy of a box: port 443, and an answer to our own question as the files beside its settings say:
// `shut` nobody is answered, `late` not the first five, `full` 429 instead of 403, `signin` the counts of the sign-ins, a line for each question
// (`gone`: it ends).
const { existsSync, readFileSync } = require("node:fs"), { createServer } = require("node:net"), { TLSSocket } = require("node:tls");
const way = "/run/factory/out/";
const words = ["--library-path", `${way}haproxy`, `${way}haproxy/haproxy`, "-db", "-f", `${way}bridge.cfg`];
if (JSON.stringify(process.argv.slice(2)) !== JSON.stringify(words)) process.exit(1);
const cert = readFileSync(`${way}ca.crt`), key = readFileSync(`${way}made.key`);
let early = existsSync(`${way}late`) ? 5 : 0, turns = 0;
function answer(line, asked) {
  if (!asked.toString("latin1").startsWith("GET /own-check ")) return line.end("HTTP/1.1 404 Said\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
  let told = "";
  if (existsSync(`${way}signin`)) {
    const counts = readFileSync(`${way}signin`, "latin1").split("\n")[turns++];
    if (counts === undefined || counts === "gone") process.exit(0);
    told = `x-factory-signin: ${counts}\r\n`;
  }
  line.end(`HTTP/1.1 ${existsSync(`${way}full`) ? 429 : 403} Said\r\n${told}Content-Length: 0\r\nConnection: close\r\n\r\n`);
}
createServer((caller) => {
  caller.on("error", () => {});
  if (existsSync(`${way}shut`) || early > 0) { early--; return caller.destroy(); }
  const line = new TLSSocket(caller, { isServer: true, cert, key });
  line.on("error", () => caller.destroy());
  line.once("data", (asked) => answer(line, asked));
}).listen(443, "127.0.0.1");
