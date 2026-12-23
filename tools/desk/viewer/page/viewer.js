// The page around the picture. Only the picture and the keys come from noVNC.
import RFB from '/novnc/core/rfb.js';
import keysyms from '/novnc/core/input/keysymdef.js';

const part = name => document.getElementById(name);
const KEYS = {Enter: 0xff0d, Tab: 0xff09, Escape: 0xff1b, ArrowLeft: 0xff51, ArrowUp: 0xff52, ArrowRight: 0xff53, ArrowDown: 0xff54};
const FILLER = '........';  // so that a phone's delete key has something to delete
const token = location.hash.slice(1);
let turn, rfb, socket, ends, quiet, before = '';  // before: what stood in the phone's text field before the last change

history.replaceState(null, '', '/');  // the link's secret does not stay in the address

function show(name) {
  for (const each of ['before', 'during', 'after']) part(each).hidden = each !== name;
}

function over(title, text) {
  part('result').textContent = document.title = title;
  part('next').textContent = text;
  show('after');
}

async function start() {
  const answer = token && await fetch('/turn', {method: 'POST', body: token}).catch(() => null);
  if (!answer || !answer.ok) return over('This link does not work', 'It works once and for ten minutes. Ask for a new one.');
  turn = await answer.json();
  if (turn.locked) return over('The desktop is locked', 'Somebody is using it, or the last visit was cut off. On the host: viewer.sh unlock');
  document.title = 'Your turn: ' + turn.site;
  part('site').textContent = part('where').textContent = turn.site;
  part('reason').textContent = turn.reason;
  part('minutes').textContent = Math.round(turn.seconds / 60);
  show('before');
  part('open').focus();
}

function open() {
  show('during');
  socket = new WebSocket(location.origin.replace('http', 'ws') + '/screen', ['binary', 'desk.' + token]);
  socket.addEventListener('message', event => {  // words from the viewer itself; noVNC gets only the picture
    if (typeof event.data !== 'string') return;
    event.stopImmediatePropagation();
    const {dropped} = JSON.parse(event.data);
    note(dropped ? `A letter was left out: this keyboard has only English letters, digits and signs. Left out so far: ${dropped}.`
      : 'The desktop was too busy and lost a key or a click. Empty the field and type it again.');
  });
  socket.addEventListener('close', event => {
    const why = event.reason && event.reason !== 'finished' ? `It ended because ${event.reason}. ` : '';
    if (ends) over('Handed back', why + 'Simple goes on with the work. You can close this page.');
    else over('The desktop did not open', 'The link is used up or the desktop is not running. Ask for a new link.');
    clearInterval(ends);
  });
  rfb = new RFB(part('screen'), socket);
  rfb.scaleViewport = true;
  rfb.addEventListener('connect', () => {
    const last = Date.now() + turn.seconds * 1000;
    ends = setInterval(() => { part('left').textContent = Math.max(0, Math.ceil((last - Date.now()) / 60000)) + ' min left'; }, 1000);
    rfb.focus();
  });
}

function note(text) {
  part('note').textContent = text;
  part('note').hidden = false;
  clearTimeout(quiet);
  quiet = setTimeout(() => { part('note').hidden = true; }, 8000);
}

// A phone shows its keyboard only for a text field. The field is a password field, so that the phone neither learns nor corrects the words.
function reset() {
  part('typing').value = before = FILLER;
  part('typing').setSelectionRange(FILLER.length, FILLER.length);
}

function typed() {
  const text = part('typing').value;
  let kept = 0;
  while (kept < before.length && text[kept] === before[kept]) kept++;
  for (let count = kept; count < before.length; count++) rfb.sendKey(0xff08);
  for (const letter of text.slice(kept)) rfb.sendKey(keysyms.lookup(letter.codePointAt(0)));
  reset();
}

function pressed(event) {
  if (!KEYS[event.key]) return;
  event.preventDefault();
  rfb.sendKey(KEYS[event.key]);
}

part('open').onclick = open;
part('finish').onclick = () => rfb.disconnect();
part('keyboard').onclick = () => { reset(); part('typing').focus(); };
part('typing').oninput = typed;
part('typing').onkeydown = pressed;
part('typing').onblur = () => { part('typing').value = before = ''; };
// A new link opened in this same tab changes only the part after "#": the browser does not load the page again by itself.
addEventListener('hashchange', () => { if (part('during').hidden) location.reload(); else history.replaceState(null, '', '/'); });
start();
