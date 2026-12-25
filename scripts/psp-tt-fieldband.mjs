#!/usr/bin/env node
// psp-tt-fieldband.mjs -- phase-gated FIXED world-triple scan on the Dragon Walker field.
//
// WHY: the old objective search (psp-tt-objective.py) reported 0 fixed triples on one run and
// 10 on another; the difference was the game PHASE. This tool refuses to run off the field
// and then classifies every world-like float triple in a region as MOVING or FIXED across
// four stick legs (held ~2.2 s, then settled), reporting the fixed ones with their distance
// from the final player position.
//
// LIVE RESULT (clean field run, region 0x08B69000-0x08B6C000, 4 legs, player moved 63-105
// units per leg): 63 world triples, 8 "fixed", ALL EIGHT the Q7 camera-basis constant
// (-512, -32, -128). No stationary entity triple exists in that band: it holds the player
// position copies plus camera constants.
//
// Whole-heap variant (lo=0x08F00000 hi=0x0A000000): 28,027 world triples, 25,461 "fixed"
// across the legs (geometry, HUD, scene data), i.e. the constancy filter is hopeless there.
//
// Usage: node scripts/psp-tt-fieldband.mjs [lo] [hi] [legs]
//      defaults: 0x08B69000 0x08B6C000 4
const URL = `ws://127.0.0.1:${Number(process.env.PSP_DEBUG_PORT || 12345)}/debugger`;
const sock = new WebSocket(URL, 'debugger.ppsspp.org');
let ticket = 1; const pending = new Map();
sock.addEventListener('message', (ev) => {
  let m; try { m = JSON.parse(String(ev.data)); } catch { return; }
  if (m.ticket && pending.has(m.ticket)) {
    const { resolve, reject } = pending.get(m.ticket); pending.delete(m.ticket);
    m.event === 'error' ? reject(new Error(m.message)) : resolve(m);
  }
});
function req(event, extra = {}, timeout = 20000) {
  return new Promise((resolve, reject) => {
    const t = String(ticket++); pending.set(t, { resolve, reject });
    setTimeout(() => { if (pending.delete(t)) reject(new Error('timeout on ' + event)); }, timeout);
    sock.send(JSON.stringify({ event, ticket: t, ...extra }));
  });
}
const sleep = (ms) => new Promise(r => setTimeout(r, ms));
const hex = (n) => '0x' + (n >>> 0).toString(16).toUpperCase().padStart(8, '0');
await new Promise((res, rej) => {
  sock.addEventListener('open', res, { once: true });
  sock.addEventListener('error', () => rej(new Error('cannot connect ' + URL)), { once: true });
});
await req('version', { name: 'psp-tt-fieldband', version: '1' });

async function read(addr, size) {
  const out = [];
  for (let o = 0; o < size; o += 0x100000) {
    const n = Math.min(0x100000, size - o);
    const r = await req('memory.read', { address: (addr + o) >>> 0, size: n, replacements: false });
    out.push(Buffer.from(r.base64 || '', 'base64'));
  }
  return Buffer.concat(out);
}
async function hold(x, y, ms) {
  const t0 = Date.now();
  while (Date.now() - t0 < ms) { await req('input.analog.send', { x, y }); await sleep(50); }
  await req('input.analog.send', { x: 0, y: 0 });
}
const f32 = (b, o) => b.readFloatLE(o);
// The player triple's OWN bounds (the field world: x/z hundreds to low thousands, y small).
function isWorld(a, b, c) {
  if (![a, b, c].every(v => Number.isFinite(v) && Math.abs(v) <= 20000 && Math.abs(v) < 1e6)) return false;
  if (Math.abs(b) > 1000 || Math.abs(a) < 1 || Math.abs(c) < 1) return false;
  if (Math.abs(a + 512) < 0.5 && Math.abs(b + 32) < 0.5 && Math.abs(c + 128) < 0.5) return false;
  return true;
}
const lo = parseInt(process.argv[2] || '0x08B69000', 16);
const hi = parseInt(process.argv[3] || '0x08B6C000', 16);
const legs = Number(process.argv[4] || 4);
const POS = 0x08B6A08C;
async function snap() {
  const buf = await read(lo, hi - lo);
  const p = await read(POS, 12);
  return { buf, px: f32(p, 0), py: f32(p, 4), pz: f32(p, 8) };
}
const dirs = [[0, -1], [1, 0], [0, 1], [-1, 0]];
const snaps = [await snap()];
if (!isWorld(snaps[0].px, snaps[0].py, snaps[0].pz)) {
  console.error(`REFUSING: player triple at ${hex(POS)} reads (${snaps[0].px}, ${snaps[0].py}, ${snaps[0].pz}) -- NOT on the flying field.`);
  process.exit(1);
}
console.log('start player', snaps[0].px.toFixed(1), snaps[0].py.toFixed(1), snaps[0].pz.toFixed(1));
for (let L = 0; L < legs; L++) {
  const [x, y] = dirs[L % 4];
  await hold(x, y, 2200);
  await sleep(900);
  const s = await snap();
  const prev = snaps[snaps.length - 1];
  if (!isWorld(s.px, s.py, s.pz)) { console.log(`leg ${L}: position unreadable (streaming?) -- aborting`); process.exit(1); }
  console.log(`leg ${L} (${x},${y}) player ${s.px.toFixed(1)} ${s.py.toFixed(1)} ${s.pz.toFixed(1)} moved ${Math.hypot(s.px - prev.px, s.pz - prev.pz).toFixed(1)}`);
  snaps.push(s);
}
const base = snaps[0].buf;
let cands = 0, fixed = [];
for (let o = 0; o + 12 <= base.length; o += 4) {
  if (!isWorld(f32(base, o), f32(base, o + 4), f32(base, o + 8))) continue;
  cands++;
  let maxd = 0;
  for (let k = 1; k < snaps.length; k++) for (let j = 0; j < 3; j++)
    maxd = Math.max(maxd, Math.abs(f32(snaps[k].buf, o + j * 4) - f32(base, o + j * 4)));
  if (maxd < 0.5) {
    const x = f32(base, o), y = f32(base, o + 4), z = f32(base, o + 8);
    const last = snaps[snaps.length - 1];
    fixed.push({ addr: lo + o, x, y, z, dist: Math.hypot(x - last.px, z - last.pz) });
  }
}
console.log('world triples', cands, 'fixed', fixed.length);
fixed.sort((a, b) => a.dist - b.dist);
for (const c of fixed.slice(0, 40))
  console.log(hex(c.addr), c.x.toFixed(1), c.y.toFixed(1), c.z.toFixed(1), 'dist', c.dist.toFixed(0));
sock.close(); process.exit(0);
