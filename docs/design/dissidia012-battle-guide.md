# Dissidia 012 — a blind player's battle guide

This is what the reader tells you in a fight and how to use it. It assumes the reader is running in Open Game Access with Dissidia 012 (ULUS10566) and the battle cues switched on (Options, Battle Style etc. are read aloud in the Options menu).

## Before the fight

- The VS screen reads both fighters and their levels, then the stage ("Lightning, level 31, versus Idle Sky Pirate, level 19. Stage: Dream's End. Cross for next.").
- Opponent Info reads the foe's HP, CP, Bravery, Attack, Defense, Luck, Equipment and Accessories, and their effects. Use it to see if the foe is built around Bravery, HP or speed.
- In the Epilogue's fixed fights both sides have no accessories beyond gear, and the foe's level is printed on the VS line. If a fight feels too hard, the game lets you leave the gateway (Start, Exit Gateway) and come back after leveling; gateway boards reset on re-entry and pay EXP every run.

## The readout you hear during a fight

- Every hit beeps. The beep is panned: you on the left, the foe on the right. A higher, faster beep means that side has less health left. Spoken milestones (75, 50, 25 percent, nearly gone) name the side and the fraction.
- After a hit the reader also speaks the state that changed: "Foe BREAK!" when the foe's Bravery reaches 0, "BREAK!" when yours does, "EX gauge full." / "Foe EX gauge full." when a gauge fills, "Assist ready." / "Foe Assist ready." when a gauge gets its first block, "Assist gauge full." / "Foe Assist gauge full." when it has two, "Foe EX Mode." when the foe transforms.
- The game's own message line at the top of the screen is read: the tutorial hints ("L and Circle: Use Assist"), the foe's Paradigm change ("Foe Commando"), "Snooze and Lose activated!", "EX Core in play", and so on.
- Lightning's Paradigm, Cecil's form, Vaan's held weapon and stage messages are spoken when they change.
- The lock-on beacon is a centred pulse that quickens as your locked foe gets nearer. It is off when nothing is locked. It is not panned, because the game turns you toward your lock for you.

## The commands

The app exposes four reader commands during a fight:

- **Where Am I** — the full status readout: "Your Lightning HP 10519, Bravery 6832, EX gauge 0 percent, Assist Kain, gauge 39 percent. Foe Fleeting Flash HP 1727, Bravery 171, EX gauge 0 percent. Stage Bravery 1172. Paradigm Commando. Foe Paradigm Commando." It also names the fighters: the foe in a story or gateway fight is named by the battle's own manikin name when it is a manikin ("Foe Fleeting Flash", not "Lightning").
- **Guide (R3)** — the field command: it walks the field's gateways, orbs and NPCs with their on-foot routes. Use it on the field to find your way to the next gateway.
- **Next Ally / Next Enemy** — the foe query: distance, which side of your view the foe is on (left, right, ahead, behind) and above or below. This is what you use to close distance when you cannot see.

The start menu's Status and help pages give the same numbers in more detail.

## The game's controls you will use most

From the game's own tutorial pages (Options, Battle Tutorial):

- **Circle — Bravery attack.** Steals the foe's Bravery. It does no HP damage.
- **Square — HP attack.** Deals HP damage equal to your Bravery, then your Bravery drops to 0 and slowly restores to its base value. While it restores, your Bravery is at its most vulnerable: a Break is possible. Your Bravery attacks always score a critical hit while it is restoring, so attack with Circle right after a Square.
- **R — Block.** Successful blocks stagger the foe.
- **R + Cross — Dodge.** With the analog stick: up jumps over, left or right rolls, down backsteps. The dodge direction is chosen on the ground only.
- **R + Triangle — Free Air Dash.** Rushes you toward the foe. This is the main way to close a gap.
- **Triangle — Quickmove** when the Quickmove indicator shows; then Triangle again air-dashes at the foe.
- **L — lock-on** cycles targets: the foe, the foe's assist, an EX Core, then free camera.
- **L + Circle — Bravery Assist Attack** (needs one Assist block); **L + Square — HP Assist Attack** (needs two blocks). The Assist gauge fills as you land Bravery attacks and drains slowly over time.
- **R + Square — EX Mode** when the EX gauge is full; in EX Mode, a Square HP attack that lands opens EX Burst (then press Square). If you are caught in a foe's EX Burst, tap Circle repeatedly to fill the defense gauge, but not too far.
- **Cross while being chased — dodge** the chase; **Cross to chase** when you knock the foe away.
- **Chase and Wall Rush:** Circle knocks the foe away and Cross chases; analog up or down plus Circle changes direction; Square deals the HP damage during a chase.

## How to actually win a fight without sight

1. Ask Where Am I to hear both HP and Bravery numbers and the stage Bravery. Note whose Bravery is higher.
2. Ask Next Ally / Next Enemy. If the distance is big, chain R + Triangle (Free Air Dash) until the distance is small. If the foe is above, jump first with Cross.
3. At close range, Circle twice to steal Bravery. When your Bravery is clearly higher than the foe's, press Square for the HP damage.
4. After your Square, hold R (guard) for a few moments. Your Bravery is 0 while it restores, and a foe's hit then is a Break, which refills the foe's Bravery. Guarding is safer than attacking in that window; when Where Am I reads your Bravery back near base, attack again.
5. When the foe's Bravery gets very high, do not trade HP hits. Break their Bravery with Circle attacks instead (they can only be broken when they are not guarding), or guard until their HP attack whiffs.
6. When Where Am I says the Assist gauge has a block, L + Circle adds a Bravery assist attack; with two blocks, L + Square adds an HP assist attack.
7. When the EX gauge is full, R + Square enters EX Mode; land a Square HP attack and the game will prompt for Square to finish an EX Burst.

## What the reader does not know

- It does not know the foe's next move. Distance and height come from the foe query; the rest of the fight is the game's timing, and no reader can read the foe's intended attack before the game starts it.
- It does not see the stage's hazards (spikes, Magitek steam, gears, crystals, banish traps) except as the game's own message line. The tutorial pages in Options describe each stage.
- A fight the game makes very hard for its story level (the Epilogue's fixed fights, where you cannot change party or gear) may need extra levels first. The gateway cycle (floors 1 and 2, then exit and re-enter) gives every party member a level or so per run and is the game's own way to prepare.
