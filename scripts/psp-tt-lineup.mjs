#!/usr/bin/env node
// psp-tt-lineup.mjs — read-only fighter-identity probe for DBZ: Tenkaichi Tag Team.
//
// Walks the game's own character -> name chain (docs/research/dbztt-identity.md):
//   static 0x08B61178[i] -> battle-character def {+4=0x101, +8=charId, +0xC=slot}
//   static 0x08A69720[charId] -> variant (255 = none)
//   static 0x08A72100[variant] -> message id (69 entries)
//   static 0x08A78EF8[0] -> loaded message table (header +2 min, +4 max,
//                           +8+lang*4 base, +0x48 offsets; lang at 0x08A78F38)
//
// Read-only: it never writes emulated memory. Two inputs:
//   node scripts/psp-tt-lineup.mjs                    # live over PPSSPP's debugger
//   node scripts/psp-tt-lineup.mjs --dump FILE.bin    # a 24 MiB main-RAM dump
//
// Usage from Windows against the live emulator: run with any Node >= 18 (the
// debugger is on ws://127.0.0.1:12345/debugger by default; PSP_DEBUGGER overrides).

import { readFileSync } from "node:fs";

const RAM_BASE = 0x08800000;
const RAM_SIZE = 0x01800000;
const DEF_TABLE = 0x08B61178, DEF_MARKER = 0x04, DEF_CHARID = 0x08, DEF_SLOT = 0x0C;
const CHID_VARIANT = 0x08A69720, CHID_TABLE_LEN = 161;
const VAR_MSG = 0x08A72100, VAR_COUNT = 69;
const MSG_TABLES = 0x08A78EF8, MSG_LANG = 0x08A78F38, MSG_HDR = 0x48;

const hex = (n) => "0x" + (n >>> 0).toString(16).toUpperCase().padStart(8, "0");

async function liveReader() {
  const url = process.env.PSP_DEBUGGER || "ws://127.0.0.1:12345/debugger";
  const sock = new WebSocket(url, "debugger.ppsspp.org");
  let ticket = 1;
  const pending = new Map();
  sock.addEventListener("message", (ev) => {
    let m;
    try { m = JSON.parse(typeof ev.data === "string" ? ev.data : String(ev.data)); } catch { return; }
    if (m.ticket && pending.has(m.ticket)) {
      const p = pending.get(m.ticket);
      pending.delete(m.ticket);
      if (m.event === "error") p.reject(new Error(m.message)); else p.resolve(m);
    }
  });
  const req = (event, extra = {}, timeout = 15000) =>
    new Promise((resolve, reject) => {
      const t = String(ticket++);
      const h = setTimeout(() => { if (pending.delete(t)) reject(new Error("timeout " + event)); }, timeout);
      pending.set(t, {
        resolve: (v) => { clearTimeout(h); resolve(v); },
        reject: (e) => { clearTimeout(h); reject(e); },
      });
      sock.send(JSON.stringify({ event, ticket: t, ...extra }));
    });
  await new Promise((res, rej) => {
    sock.addEventListener("open", res, { once: true });
    sock.addEventListener("error", () => rej(new Error("cannot connect to " + url)), { once: true });
  });
  await req("version", { name: "tt-lineup", version: "1" });
  const bytes = async (addr, len) => {
    const r = await req("memory.read", { address: hex(addr), size: len });
    return Buffer.from(r.base64 || r.data, "base64");
  };
  return {
    close: () => sock.close(),
    u8: async (a) => (await bytes(a, 1))[0],
    u16: async (a) => (await bytes(a, 2)).readUInt16LE(0),
    u32: async (a) => (await bytes(a, 4)).readUInt32LE(0),
    str16: async (a, max = 40) => {
      const b = await bytes(a, max * 2);
      let out = "";
      for (let i = 0; i + 2 <= b.length; i += 2) {
        const c = b.readUInt16LE(i);
        if (!c) break;
        out += String.fromCharCode(c);
      }
      return out;
    },
  };
}

function dumpReader(file) {
  const buf = readFileSync(file);
  const off = (a) => {
    const o = a - RAM_BASE;
    if (o < 0 || o >= buf.length) throw new Error("address outside dump: " + hex(a));
    return o;
  };
  return {
    close: () => {},
    u8: async (a) => buf[off(a)],
    u16: async (a) => buf.readUInt16LE(off(a)),
    u32: async (a) => buf.readUInt32LE(off(a)),
    str16: async (a, max = 40) => {
      const s = off(a);
      let out = "";
      for (let i = 0; i < max; i++) {
        const c = buf.readUInt16LE(s + i * 2);
        if (!c) break;
        out += String.fromCharCode(c);
      }
      return out;
    },
  };
}

async function main() {
  const args = process.argv.slice(2);
  const dumpAt = args.indexOf("--dump");
  const R = dumpAt >= 0 ? dumpReader(args[dumpAt + 1]) : await liveReader();
  try {
    const t = await R.u32(MSG_TABLES);
    const lang = await R.u32(MSG_LANG);
    let minId = 0, maxId = 0, baseIdx = 0;
    if (t >= RAM_BASE && t < RAM_BASE + RAM_SIZE) {
      minId = await R.u16(t + 2);
      maxId = await R.u16(t + 4);
      baseIdx = lang <= 15 ? await R.u16(t + 8 + lang * 4) : 0;
    }
    console.log(`msgTable=${hex(t)} lang=${lang} ids=${minId}..${maxId} base=${baseIdx}`);

    const resolve = async (id) => {
      if (!(t >= RAM_BASE && t < RAM_BASE + RAM_SIZE)) return { name: null, why: "message table pointer outside RAM" };
      if (lang > 15) return { name: null, why: "bad language index" };
      if (id < minId || id > maxId) return { name: null, why: `id ${id} out of range` };
      const idx = baseIdx + (id - minId);
      const sAddr = t + (await R.u32(t + MSG_HDR + idx * 4));
      if (sAddr < RAM_BASE || sAddr >= RAM_BASE + RAM_SIZE) return { name: null, why: "string pointer outside RAM" };
      const name = await R.str16(sAddr, 32);
      if (!name || !/^[\x20-\x7e]+$/.test(name)) return { name: null, why: "unprintable/empty string" };
      return { name, why: null };
    };

    let named = 0;
    for (let i = 0; i < 8; i++) {
      const p = await R.u32(DEF_TABLE + i * 4);
      if (!p) continue;                                   // empty table slot
      if (p < RAM_BASE || p + 0x10 >= RAM_BASE + RAM_SIZE) {
        console.log(`[${i}] ptr ${hex(p)}  REFUSED (outside RAM)`);
        continue;
      }
      const marker = await R.u32(p + DEF_MARKER);
      if (marker !== 0x101) {
        console.log(`[${i}] ptr ${hex(p)}  REFUSED (marker ${hex(marker)} != 0x101: menu/pool object)`);
        continue;
      }
      const charId = await R.u32(p + DEF_CHARID);
      const slot = await R.u32(p + DEF_SLOT);
      if (slot >= 4) { console.log(`[${i}] ptr ${hex(p)} slot ${slot} REFUSED`); continue; }
      if (charId >= CHID_TABLE_LEN) { console.log(`[${i}] slot ${slot} charId ${charId} REFUSED (out of table)`); continue; }
      const variant = await R.u8(CHID_VARIANT + charId);
      if (variant >= VAR_COUNT) { console.log(`[${i}] slot ${slot} charId ${charId} variant ${variant} REFUSED (no character)`); continue; }
      const msgId = await R.u32(VAR_MSG + variant * 4);
      const r = await resolve(msgId);
      if (r.name) {
        named++;
        console.log(`[${i}] slot ${slot} charId ${charId} variant ${variant} msgId ${msgId} name "${r.name}"`);
      } else {
        console.log(`[${i}] slot ${slot} charId ${charId} variant ${variant} msgId ${msgId} REFUSED (${r.why})`);
      }
    }
    if (!named) console.log("no live battle-character definitions (not in a battle/result, or stale pool objects)");
  } finally {
    R.close();
  }
}

main().catch((e) => { console.error("ERROR " + e.message); process.exit(1); });
