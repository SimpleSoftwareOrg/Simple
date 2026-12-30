const AGAIN_MS = 60000;
const IDLE_MS = 200;

let tries = 0;
let last = 0;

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

function idle() {
  return new Promise((resolve) => (typeof requestIdleCallback === "function" ? requestIdleCallback(resolve) : setTimeout(resolve, IDLE_MS)));
}

let byId = null;

function rolled(event) {
  const screen = byId("screen").getBoundingClientRect();
  if (!event.isTrusted || event.ctrlKey || byId("stage").contains(event.target)) return;
  const clientX = screen.x + screen.width / 2;
  const clientY = screen.y + screen.height / 2;
  const { deltaX, deltaY, deltaMode } = event;
  document.elementFromPoint(clientX, clientY)?.dispatchEvent(new WheelEvent("wheel", { deltaX, deltaY, deltaMode, clientX, clientY, bubbles: true, cancelable: true }));
}

export function roll(find) {
  byId = find;
  addEventListener("wheel", rolled, { passive: true });
}

export async function probe(request, base) {
  const now = performance.now();
  if (tries >= 3 || (tries > 0 && now - last < AGAIN_MS)) return null;
  tries++;
  last = now;
  const answer = await request(`${base}js/signs.js`, new AbortController(), true);
  if (!answer.ok || answer.text.length === 0) return null;
  await idle();
  return colours();
}
