#!/usr/bin/env node
// psp-tt-grid.mjs -- read character-select grid cursor + walk it, capturing a nameplate shot per cell.
// Read-only: presses buttons (player input) and reads RAM. No writes.
import { writeFileSync, existsSync, unlinkSync, readFileSync, mkdirSync, appendFileSync } from "node:fs";
const PORT = Number(process.env.PSP_DEBUG_PORT || 12345);
const URL = ;
const SHOTDIR = "C:/Users/Public/shots";
const REQ = "C:/Users/Public/tt-shot-req", DONE = "C:/Users/Public/tt-shot-done";
const sock = new WebSocket(URL, "debugger.ppsspp.org");
let ticket = 1; const pending = new Map();
sock.addEventListener("message", (ev) => {
  let m; try { m = JSON.parse(typeof ev.data === "string" ? ev.data : String(ev.data)); } catch { return; }
  if (m.ticket && pending.has(m.ticket)) { const p = pending.get(m.ticket); pending.delete(m.ticket); if (m.event === "error") p.reject(new Error(m.message)); else p.resolve(m); }
});
function req(event, extra = {}, timeout = 15000) {
  return new Promise((resolve, reject) => {
    const t = String(ticket++); pending.set(t, { resolve, reject });
    setTimeout(() => { if (pending.delete(t)) reject(new Error("timeout " + event)); }, timeout);
    sock.send(JSON.stringify({ event, ticket: t, ...extra }));
  });
}
const sleep = (ms) => new Promise(r => setTimeout(r, ms));
const hex = (n) => "0x" + (n >>> 0).toString(16).toUpperCase().padStart(8, "0");
async function rd(a) { const r = await req("memory.read_u32", { address: hex(a) }); const v = r.value !== undefined ? r.value : r.data; return typeof v === "number" ? v >>> 0 : parseInt(String(v), 16) >>> 0; }
async function press(b, frames = 12) { await req("input.buttons.press", { button: b, duration: frames }); await sleep(220); }
async function shot(name) {
  try { mkdirSync(SHOTDIR, { recursive: true }); } catch {}
  const out = ;
  try { unlinkSync(DONE); } catch {}
  writeFileSync(REQ, out.replace(/\//g, "\\"));
  for (let i = 0; i < 100; i++) { await sleep(80); if (existsSync(DONE)) { readFileSync(DONE, "utf8"); return out; } }
  return null;
}
const IDX = 0x095A0590, F1 = 0x08E33C28, F2 = 0x08E33C2C;
async function main() {
  await new Promise((res, rej) => { sock.addEventListener("open", res, { once: true }); sock.addEventListener("error", () => rej(new Error("connect")), { once: true }); });
  await req("version", { name: "tt-grid", version: "1" });
  const [cmd, ...rest] = process.argv.slice(2);
  if (cmd === "read") {
    console.log(JSON.stringify({ idx: await rd(IDX), f1: await rd(F1), f2: await rd(F2), c: await rd(0x08E33C38) }));
  } else if (cmd === "grid") {
    // walk: start at current; go to (0,0) via repeated up/left
    const out = rest[0] || "C:/Users/Public/tt-grid.jsonl";
    const rows = Number(rest[1] || 6), cols = Number(rest[2] || 4);
    for (let i = 0; i < 6; i++) await press("up");
    for (let i = 0; i < 4; i++) await press("left");
    writeFileSync(out, "");
    for (let r = 0; r < rows; r++) {
      for (let c = 0; c < cols; c++) {
        const rec = { r, c, idx: await rd(IDX), f1: await rd(F1), f2: await rd(F2) };
        rec.shot = await shot();
        appendFileSync(out, JSON.stringify(rec) + "\n");
        console.log(JSON.stringify(rec));
        if (c < cols - 1) await press("right");
      }
      if (r < rows - 1) { await press("left"); await press("left"); await press("left"); await press("down"); }
    }
  }
  sock.close();
}
main().catch(e => { console.error("ERROR " + e.message); process.exit(1); });
