#!/usr/bin/env node
// psp-tt-drive.mjs -- drive the running Tag Team emulator over PPSSPP's debugger:
// button presses, waits, framebuffer screenshots (via the session-1 watcher), RAM reads.
//
// Steps are positional tokens:
//   press:cross[:frames]   input.buttons.press (default 12 frames ~200ms)
//   wait:ms                sleep
//   shot:name              capture to C:\Users\Public\shots\<name>.png
//   hp                     read the four fighter slots (cur/max/gauge/gaugeMax)
//   stats                  read the battle stats block
//   dump                   read slots + a window of struct words
//   analog:x:y:ms          send left stick at 20 Hz for ms
//
// Usage: node scripts/psp-tt-drive.mjs press:cross wait:1500 shot:boot1 hp
import { writeFileSync, existsSync, unlinkSync, readFileSync, mkdirSync } from "node:fs";
const PORT = Number(process.env.PSP_DEBUG_PORT || 12345);
const URL = `ws://127.0.0.1:${PORT}/debugger`;
const SHOTDIR = "C:/Users/Public/shots";
const REQ = "C:/Users/Public/tt-shot-req";
const DONE = "C:/Users/Public/tt-shot-done";
const sock = new WebSocket(URL, "debugger.ppsspp.org");
let ticket = 1; const pending = new Map(); const events = [];
sock.addEventListener("message", (ev) => {
  let m; try { m = JSON.parse(typeof ev.data === "string" ? ev.data : String(ev.data)); } catch { return; }
  if (m.event && !m.ticket) events.push(m.event);
  if (m.ticket && pending.has(m.ticket)) {
    const { resolve, reject } = pending.get(m.ticket); pending.delete(m.ticket);
    if (m.event === "error") reject(new Error(m.message)); else resolve(m);
  }
});
function req(event, extra = {}, timeout = 15000) {
  return new Promise((resolve, reject) => {
    const t = String(ticket++); pending.set(t, { resolve, reject });
    setTimeout(() => { if (pending.delete(t)) reject(new Error("timeout on " + event)); }, timeout);
    sock.send(JSON.stringify({ event, ticket: t, ...extra }));
  });
}
const sleep = (ms) => new Promise(r => setTimeout(r, ms));
const hex = (n) => "0x" + (n >>> 0).toString(16).toUpperCase().padStart(8, "0");
async function rd(a) {
  const r = await req("memory.read_u32", { address: hex(a) });
  const v = r.value !== undefined ? r.value : r.data;
  if (v === undefined || v === null) return null;
  return typeof v === "number" ? v >>> 0 : (parseInt(String(v), 16) >>> 0);
}
async function rd8(a) {
  const r = await req("memory.read_u8", { address: hex(a) });
  const v = r.value !== undefined ? r.value : r.data;
  return typeof v === "number" ? v : parseInt(String(v), 16);
}
const FBASE = 0x0973CEE0, FSTRIDE = 0x1A90, STATS = 0x08B49000;
const RBASE = 0x08800000, RSIZE = 0x01800000, CHUNK = 0x100000;
// The fighter array is heap-allocated and MOVES between battle entries, so locate it
// by its measured layout each time (same filter as psp-tt-scan.mjs).
async function scanBase() {
  const buf = Buffer.alloc(RSIZE);
  for (let o = 0; o < RSIZE; o += CHUNK) {
    const r = await req("memory.read", { address: hex(RBASE + o), size: CHUNK }, 30000);
    const b = Buffer.from(r.base64 || r.data, "base64");
    b.copy(buf, o, 0, Math.min(b.length, RSIZE - o));
  }
  const u32 = (off) => buf.readUInt32LE(off);
  const ok = (off) => {
    if (off < 0 || off + 0x24 >= buf.length) return null;
    const cur = u32(off + 0x14), max = u32(off + 0x18), g = u32(off + 0x20), gm = u32(off + 0x24);
    if (!(max >= 1000 && max <= 200000 && cur <= max)) return null;
    if (!(gm >= 50000 && gm <= 200000 && g <= gm)) return null;
    const pv = u32(off + 0x08); if (!(pv >= RBASE && pv < RBASE + RSIZE)) return null;
    return { cur, max, g, gm };
  };
  for (let off = 0; off + 4 * FSTRIDE <= buf.length; off += 4) {
    if (!ok(off)) continue;
    if (ok(off - FSTRIDE)) continue;
    const t1 = u32(off - FSTRIDE + 0x80), t2 = u32(off - FSTRIDE + 0x84);
    if (t1 !== t2 || t1 >= 0x100) continue;
    let cnt = 0;
    for (let k = 0; k < 4; k++) { if (ok(off + k * FSTRIDE)) cnt++; else break; }
    if (cnt < 2) continue;
    let pop = 0;
    for (let k = 0; k < 4; k++) { const v = ok(off + k * FSTRIDE); if (v && v.cur > 0) pop++; }
    if (pop < 1) continue;
    return RBASE + off;
  }
  return 0;
}
let SCANNED = 0;
async function slots() {
  const base = SCANNED || await scanBase();
  if (!base) return [];
  const out = [];
  for (let i = 0; i < 4; i++) {
    const b = base + i * FSTRIDE;
    out.push({
      i,
      cur: await rd(b + 0x14), max: await rd(b + 0x18),
      g: await rd(b + 0x20), gm: await rd(b + 0x24),
      w1c: await rd(b + 0x1C), w28: await rd(b + 0x28), w2c: await rd(b + 0x2C),
    });
  }
  return out;
}
function fmtSlots(s) {
  return s.map(x => `s${x.i}[${String(x.cur).padStart(6)}/${String(x.max).padStart(5)} g${String(x.g).padStart(6)}/${String(x.gm).padStart(6)} 1c=${String(x.w1c).padStart(4)} 28=${String(x.w28).padStart(4)} 2c=${String(x.w2c).padStart(4)}]`).join("  ");
}
async function shot(name) {
  try { mkdirSync(SHOTDIR, { recursive: true }); } catch {}
  const out = `${SHOTDIR}/${name}.png`;
  try { unlinkSync(DONE); } catch {}
  writeFileSync(REQ, out.replace(/\//g, "\\"));
  for (let i = 0; i < 100; i++) {
    await sleep(100);
    if (existsSync(DONE)) {
      const r = readFileSync(DONE, "utf8");
      console.log(`# shot ${name}: ${r}`);
      return r.startsWith("OK") ? out : null;
    }
  }
  console.log(`# shot ${name}: TIMEOUT`);
  return null;
}
async function main() {
  await new Promise((res, rej) => {
    sock.addEventListener("open", res, { once: true });
    sock.addEventListener("error", () => rej(new Error("cannot connect " + URL)), { once: true });
  });
  await req("version", { name: "tt-drive", version: "1" });
  const steps = process.argv.slice(2);
  for (const st of steps) {
    const p = st.split(":");
    try {
      if (p[0] === "press") {
        const frames = p[2] ? Number(p[2]) : 12;
        await req("input.buttons.press", { button: p[1], duration: frames });
        console.log(`# press ${p[1]} (${frames}f)`);
      } else if (p[0] === "wait") {
        await sleep(Number(p[1] || 1000));
      } else if (p[0] === "shot") {
        await shot(p[1] || ("shot-" + Date.now()));
      } else if (p[0] === "scan") {
        SCANNED = await scanBase();
        console.log("# SCAN base " + (SCANNED ? hex(SCANNED) : "none"));
      } else if (p[0] === "slots" || p[0] === "hp") {
        const s = await slots();
        console.log("# HP " + (SCANNED ? hex(SCANNED) + " " : "") + fmtSlots(s));
      } else if (p[0] === "stats") {
        console.log(`# STATS maxDamage=${await rd(STATS + 0x44)} maxHit=${await rd(STATS + 0x54)}`);
      } else if (p[0] === "dump") {
        const s = await slots();
        console.log("# HP " + fmtSlots(s));
        console.log(`# STATS maxDamage=${await rd(STATS + 0x44)} maxHit=${await rd(STATS + 0x54)}`);
      } else if (p[0] === "analog") {
        const [x, y, ms] = [Number(p[1]), Number(p[2]), Number(p[3] || 1000)];
        const t0 = Date.now();
        while (Date.now() - t0 < ms) {
          await req("input.analog.send", { stick: "left", x, y });
          await sleep(50);
        }
        console.log(`# analog ${x},${y} for ${ms}ms`);
      } else { console.log("# unknown step " + st); }
    } catch (e) { console.log(`# ERROR step ${st}: ${e.message}`); }
  }
  sock.close();
}
main().catch(e => { console.error("ERROR: " + e.message); process.exit(1); });
