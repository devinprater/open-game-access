#!/usr/bin/env node
// psp-tt-scan.mjs -- locate the LIVE four-fighter array (it is heap-allocated, so its
// address moves between sessions/boots) by scanning main RAM for the measured layout:
//   base + N*0x1A90  with  +0x14 HP cur, +0x18 HP max, +0x20 gauge cur, +0x24 gauge max
// Reports candidate chains: address, populated slot count, and per-slot values.
// Usage: node scripts/psp-tt-scan.mjs [--json]
const PORT = Number(process.env.PSP_DEBUG_PORT || 12345);
const URL = `ws://127.0.0.1:${PORT}/debugger`;
const RBASE = 0x08800000, RSIZE = 0x01800000, CHUNK = 0x100000;
const sock = new WebSocket(URL, "debugger.ppsspp.org");
let ticket = 1; const pending = new Map();
sock.addEventListener("message", (ev) => {
  let m; try { m = JSON.parse(ev.data); } catch { return; }
  if (m.ticket && pending.has(m.ticket)) {
    const { resolve, reject } = pending.get(m.ticket); pending.delete(m.ticket);
    m.event === "error" ? reject(new Error(m.message)) : resolve(m);
  }
});
function req(event, extra = {}, timeout = 20000) {
  return new Promise((resolve, reject) => {
    const t = String(ticket++); pending.set(t, { resolve, reject });
    setTimeout(() => { if (pending.delete(t)) reject(new Error("timeout " + event)); }, timeout);
    sock.send(JSON.stringify({ event, ticket: t, ...extra }));
  });
}
const hex = n => "0x" + (n >>> 0).toString(16).toUpperCase().padStart(8, "0");
await new Promise((res, rej) => {
  sock.addEventListener("open", res, { once: true });
  sock.addEventListener("error", () => rej(new Error("connect " + URL)), { once: true });
});
await req("version", { name: "tt-scan", version: "1" });
const buf = Buffer.alloc(RSIZE);
for (let o = 0; o < RSIZE; o += CHUNK) {
  const r = await req("memory.read", { address: hex(RBASE + o), size: CHUNK });
  const b64 = r.base64 || r.data;
  const b = Buffer.from(b64, "base64");
  b.copy(buf, o, 0, Math.min(b.length, RSIZE - o));
}
const STRIDE = 0x1A90;
const u32 = (off) => buf.readUInt32LE(off);
const plausible = (off) => {
  if (off < 0 || off + 0x24 >= buf.length) return null;
  const cur = u32(off + 0x14), max = u32(off + 0x18), g = u32(off + 0x20), gm = u32(off + 0x24);
  if (!(max >= 1000 && max <= 200000 && cur <= max)) return null;
  if (!(gm >= 50000 && gm <= 200000 && g <= gm)) return null;
  // structural back-link: asset pointer at +0x08 points into main RAM.
  // (No position-triple check: the 4P slot's +0xB0 is not a float triple.)
  const pv = u32(off + 0x08);
  if (!(pv >= RBASE && pv < RBASE + RSIZE)) return null;
  return { cur, max, g, gm };
};
const starts = [];
for (let off = 0; off + 4 * STRIDE <= buf.length; off += 4) {
  const a = plausible(off);
  if (!a) continue;
  const prev = plausible(off - STRIDE);
  if (prev) continue; // not the start of a chain
  const t1 = u32(off - STRIDE + 0x80), t2 = u32(off - STRIDE + 0x84);
  if (t1 !== t2 || t1 >= 0x100) continue;   // manager lock-target pair
  let cnt = 0; const slots = [];
  for (let k = 0; k < 4; k++) {
    const v = plausible(off + k * STRIDE);
    slots.push(v); if (v) cnt++;
    else break;
  }
  if (cnt < 2) continue;
  const populated = slots.filter(v => v && v.max > 0 && v.cur > 0).length;
  if (populated < 1) continue;
  starts.push({ addr: RBASE + off, off, cnt, slots });
}
if (process.argv.includes("--json")) {
  console.log(JSON.stringify(starts.map(s => ({ addr: s.addr, cnt: s.cnt, slots: s.slots }))));
} else {
  console.log(`chains: ${starts.length}`);
  for (const s of starts.slice(0, 20)) {
    console.log(`base ${hex(s.addr)} slots=${s.cnt} ` + s.slots.map((v, i) => `s${i}:${v ? `${v.cur}/${v.max} g${v.g}/${v.gm}` : '-'}`).join(" "));
  }
}
sock.close();
