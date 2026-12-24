# DBZ Another Road — runtime hook attempt: the API map, and why the target was wrong

I was asked to hook the VM to track story lines. **The hook instrument works now; the target was
wrong.** Both halves are recorded here — the API map is reusable, and the wrong turn is worth
not repeating.

## ✅ The PPSSPP debugger API map (measured, this build)

This is the valuable part. All measured against the running emulator, not guessed.

### Breakpoints — two DIFFERENT things that look alike

| call | what it actually is |
|---|---|
| `memory.breakpoint.add {address, size, type:"read"/"write"/"change", log}` | a **DATA** breakpoint. ⛔ `type:"execute"` is **accepted but is still a data breakpoint** — the list reports `read/write/change` flags and it never fires on execution. Arming it on a code address gives 0 hits and reads like "the function is never called". **That is a false conclusion** — do not draw it. |
| `cpu.breakpoint.add {address, log, logFormat}` | the **EXECUTION** breakpoint. The list echoes the disassembled instruction (`"addiu sp,sp,-0x20"`), which is how you confirm the address is right. |

`cpu.breakpoint.list` / `memory.breakpoint.list` / `cpu.breakpoint.remove {address}` /
`memory.breakpoint.remove {address}` all work. `core.breakpoint.*` and `debugger.breakpoint.*`
do **not** exist ("unknown event").

### Registers and control

| call | result |
|---|---|
| `cpu.getAllRegs` | `{categories:[{id, name, registerNames[35], uintValues[35], floatValues[35]}]}` — GPR names include `zero…ra, pc, hi, lo`. **Index by name**, not position: `uintValues[registerNames.indexOf("a0")]` |
| `cpu.getReg {name:"a0"}` | works, but ⛔ returns **`0xdeadbeef` (3735928559)** when the register is unavailable — that sentinel means "no value", never a real value |
| `cpu.status` | `{stepping, paused, pc, ticks}` — the cheapest way to tell "is the CPU running at all" |
| `cpu.stepping` | resume. It **does not reply until the CPU halts again**, so it looks like a timeout on a running game |
| `cpu.resume`, `core.resume`, `debugger.resume` | do not exist ("unknown event"). `cpu.stepping` is the resume call |

### Unsolicited pushes

The debugger pushes state without being asked — chiefly `input.buttons` (the full button
bitfield every change) and `input.analog`. A client must handle messages with no matching
`ticket`, or it will mistake input traffic for breakpoint hits.

### Two real gotchas

- ⛔ **Arming before the game boots fails** with `CPU not started` and `pc=0`. Wait for
  `cpu.status.pc !== 0` before arming anything.
- ⛔ **A halted CPU makes ordinary input calls time out** (`!! input.buttons.press timed out`).
  That timeout is a *symptom of a halt*, and can look like a broken input API when it is
  actually the breakpoint working.

## ❌ Why the target was wrong

The hook was aimed at `FUN_000d9bdc` at RAM `0x88DDBDC`, on the theory that

```c
FUN_000d9bdc(id, container)  ->  *(u32*)(container->texts + (id & 0xffff)*4)
```

was "give me the text for message id". It is a real lookup — but **not the story line path**:

- its **only two callers** are `FUN_000cf9d8` and `FUN_000a5860`, and `FUN_000a5860` is the
  font/texture preload (`"[FIX] WAIT FONT %dP"`, loading 4 entries into `0xa0ab0`);
- a **logging** execution breakpoint on it armed successfully and **never fired** while the
  story narration advanced — no `cpu.breakpoint` hit was pushed, and the only pushes were
  `input.*`.

So the function is called during **font loading**, not during story text drawing. Conclusion:
**⛔ `FUN_000d9bdc` is the font-preload lookup, not the line path. Do not hook it for line
tracking.**

## The other, independent negatives (still true)

| test | result |
|---|---|
| any RAM word equal to a line's TEXT pointer | none (outside the container's own arrays) |
| any RAM word equal to a NAME pointer | none |
| any RAM word equal to an **array-entry** address (`p14 + k*4` / `p18 + k*4`) | only the container's own header words — nothing advances |
| a small counter beside the container pointer | no change over 8 guarded advances |
| `0x8AB7C10` as a line counter | dead (see `dbzar-line-index-negative.md`) |

## Where the line tracking actually has to come from

Not from a message-list index and not from `FUN_000d9bdc`. The two remaining honest routes:

1. **Find the text DRAW path.** Something eventually consumes a text pointer and renders it; its
   caller holds whichever line is current. The container's text pointers are the inputs, so a
   **read** breakpoint on the container's text-pointer array is the cheapest next instrument
   (data breakpoints DO work) — it fires when the engine fetches a line.
2. **The script VM.** `ev_*.spx` scripts drive the narration, so the line follows a bytecode PC.
   Tracking the PC gives the scene position, though not cleanly a "line" number.

## Status

The story reader (`psp-ar-story-reader.mjs`) is unaffected and still works: it reports the active
container and every line's full text. Only "which line is showing right now" is open, and this
document exists so the next attempt starts from the API map above instead of rediscovering it.

## Tooling (all in the scripts dir)

| script | purpose |
|---|---|
| `psp-ar-vmhook.mjs` | first probe: verified the address, discovered the breakpoint API |
| `psp-ar-vmhook2.mjs` | data-vs-exec breakpoint proof; armed both |
| `psp-ar-vmhook3.mjs` | register/status/stepping API discovery |
| `psp-ar-vmhook4.mjs` | hook loop (failed: armed before boot) |
| `psp-ar-vmhook5.mjs` | corrected hook loop (registers unavailable at the halt) |
| `psp-ar-loghook.mjs` | **the logging breakpoint test that produced the negative** |
| `psp-ar-arrayptr.mjs` | array-entry pointer scan (negative) |
| `DisLookup.java` | found the lookup's only callers → `lookup.txt` |


## Measured 2026-12-24: the read breakpoint lead WAS executed

- `memory.breakpoint.add {address: container + 0x18 (text-pointer array), size: count * 4,
  type: "read"}` **fires** once per line advance. At the halt (PC inside `FUN_000d9c54`):
  `s3` = container base, `s0` = the wanted line's name string, `s1` = entry INDEX,
  `s4` = index * 4, `a0` = `p18 + s4`. Read the NAME array (`+0x14`) too: that fires first
  while the lookup strcmp-walks the names, with the same `s0`.
- The caller of `FUN_000d9c54` is `FUN_000cf870` (return address RAM `0x088D38D4`), a script
  VM string opcode; its caller is the VM dispatch at RAM `0x08949C20` (`jalr a2`, `a1` = VM
  context). The opcode computes the name as `[ctx + 0x20] + *([ctx + 0x2C])`, resolves it via
  `FUN_000d9c54(name, NULL)`, then calls `FUN_00136C04(0, 0, textPtr)` and caches the returned
  render object at `0x08AB7B14` (index byte) / `0x08AB7B20` (two 8-byte slots).
- The VM context is heap and transient: at the halt `ctx` was `0x09AEC040` with
  `+0x20 = 0x08BA13E4` (string pool) and `+0x2C` -> offset cell giving the name; between lines
  the same fields are idle (`+0x2C` zeroed). A word for the VM context existed at `0x09AF26A4`
  and on the stack, but no static global pointer was found, and no RAM word outside the
  container points at the current line's name or text (full-RAM scan).

### API corrections measured this pass

- `memory.breakpoint.remove` requires `size` as well as `address` ("Missing 'size' parameter").
- `cpu.breakpoint.add` replies `{"event":"cpu.breakpoint.add"}` and its list has NO `hits`
  field — detect the halt with `cpu.status`: `stepping: true` and `pc` at the armed address.
- `cpu.resume` DOES exist on this build and resumes a breakpoint halt (the earlier map said it
  did not).
- A data read breakpoint halts the CPU on hit, so `input.buttons.press` times out while halted
  — that is the breakpoint working, not a dead input API.
- EBOOT source for offline disassembly: `~/dbz-elf/PSP_GAME/SYSDIR/EBOOT.BIN.dec`
  (vaddr + 0x74 = file offset). `~/psp-out/EBOOT.dec` is a DIFFERENT title's dump and must
  not be used for DBZAR addresses.


## The story line counter — the live-tracking source (measured 2026-12-24)

- `0x08B4B6AC` (static `0x0C7B5C` + relocation `0x08A83B50`) is a static pointer word; while
  chapter 1 scene `001_04` ran its value was `0x09AF0080`, and `R32(0x09AF0080)` was the
  current line index (0 at start and re-entry, 1, 21, 22, 23 ... matching the on-screen
  dialogue boxes; 27 = container count after the last line; reset to 0 on Stage Select
  re-entry). The read-breakpoint index `s1` agreed with this word at lines 21/22.
- In the engine these statics are the script/task register-bank base pointers
  (`0x0C7B58..0x0C7B6C`, set around `0x1458F0` and read by the VM). Read the pointer, check it
  is in RAM, read the word, accept it only inside `0..count`; otherwise fall back.
- Proof: `scripts/dbzar-story-proof.cpp` runs the real adapter on live RAM dumps;
  dumpA (counter 21) speaks line 21's on-screen text, dumpB (counter 22) speaks line 22's.
