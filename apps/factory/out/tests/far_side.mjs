// far_side.mjs CERTIFICATE LOG: stands for the real servers on 127.0.0.1:9443 and writes every request it gets, byte for byte, as one JSON line.
// It offers HTTP/2 first, as the real ones do, and speaks only HTTP/1.1.
import { appendFileSync, readFileSync } from "node:fs";
import { createServer } from "node:tls";

const [certificate, log] = process.argv.slice(2);
const pem = readFileSync(certificate);

function note(line, head, body) {
  const words = { name: line.servername || null, speaks: line.alpnProtocol || null, head: head.toString("latin1"), body: body.subarray(0, 200).toString("latin1"), size: body.length };
  appendFileSync(log, `${JSON.stringify(words)}\n`);
}

async function talk(line) {
  const parts = line[Symbol.asyncIterator]();
  const more = async () => {
    const { value, done } = await parts.next();
    if (done) throw new Error("the other side is gone");
    return value;
  };
  let got = Buffer.alloc(0);
  while (!got.includes("\r\n\r\n")) got = Buffer.concat([got, await more()]);
  const at = got.indexOf("\r\n\r\n"), head = got.subarray(0, at), pieces = [got.subarray(at + 4)];
  const path = head.toString("latin1").split(" ")[1];
  let size = pieces[0].length;
  const body = () => Buffer.concat(pieces);
  const read = async () => { const piece = await more(); pieces.push(piece); size += piece.length; };
  const last = (text) => { note(line, head, body()); line.write(text, () => line.end(() => line.destroy())); };
  if (path.endsWith("userinfo")) {
    note(line, head, body());
    line.write("HTTP/1.1 101 Switching Protocols\r\nConnection: Upgrade\r\nUpgrade: x\r\n\r\n");
    note(line, await more(), Buffer.alloc(0));
    line.end("HTTP/1.1 200 OK\r\nContent-Length: 0\r\n\r\n");
    return;
  }
  if (path.endsWith("fetchAdminControls")) await new Promise((done) => process.once("SIGUSR2", done)); // the test says when
  if (path.endsWith("countTokens")) return last("HTTP/1.1 403 Forbidden\r\nContent-Length: 6\r\nConnection: close\r\n\r\nearly\n");
  const low = head.toString("latin1").toLowerCase(), length = /content-length: *([0-9]+)/.exec(low);
  if (length) while (size < Number(length[1])) await read();
  else if (low.includes("chunked")) while (!body().subarray(-5).equals(Buffer.from("0\r\n\r\n"))) await read();
  const said = body().subarray(0, 200).toString("latin1");
  if (path === "/token" && said.startsWith("answer=")) return last(`HTTP/1.1 ${Number(said.slice(7, 10))} Said\r\nContent-Length: 0\r\nConnection: close\r\n\r\n`);
  if (path === "/token" && said === "silent") await new Promise(() => {});
  if (path.endsWith("streamGenerateContent")) {
    note(line, head, body());
    line.write("HTTP/1.1 200 OK\r\nConnection: close\r\n\r\ndata: 0\n");
    return more(); // nothing more is said before the other side goes, so a way out that holds the first part back gives none
  }
  last("HTTP/1.1 200 OK\r\nContent-Length: 3\r\nConnection: close\r\n\r\nyes");
}

createServer({ cert: pem, key: pem, ALPNProtocols: ["h2", "http/1.1"], allowHalfOpen: true }, (line) => {
  line.on("error", () => {});
  talk(line).catch(() => line.destroy());
}).on("tlsClientError", (_, line) => line.destroy()).listen({ port: 9443, host: "127.0.0.1", backlog: 128 });
