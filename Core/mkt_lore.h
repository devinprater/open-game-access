/*
 * mkt_lore.h — words for Mortal Kombat Trilogy's fighters and finishing moves.
 *
 * Included by mkt_adapter.cpp only (data, no code to link). Two tables:
 *
 *   - a short description of each fighter, said after the name when Where Am I is pressed on
 *     character select;
 *   - each fighter's two fatalities and friendship: the move's name, the presses that do it,
 *     and a one-line description of what happens on screen.
 *
 * WHERE THE WORDS COME FROM. The move names and their presses follow the MKKomplete finishers
 * list for the PlayStation version (icemantraveler.github.io/mkksg/mkt/finishers.htm). Each
 * description was written after performing the move on the owner's disc in the PS1 harness
 * and watching the frames (docs/reverse-engineering/mortal-kombat-trilogy.md lists which).
 * A move that did not trigger in the harness has its name but no description (nullptr): the
 * reader then says only the name, never a guess at what it looks like.
 *
 * "{foe}" in a description is replaced with the loser's name when it is spoken.
 *
 * PRESSES ("input"). Space-separated tokens, in the order the game records them: HP LP HK LK
 * BL RN U D, and F / B for toward and away from the foe. "+X" is a press that is held and
 * "-X" its release (the release is not recorded as a press, so it is skipped when matching);
 * "A&B" is two at once; "wN" is a pause (skipped). The reader tells a fighter's two
 * fatalities apart by which of these lists the game's own record of recent presses ends with.
 */
#pragma once

namespace oga {

struct MktMove {
    const char* name;     // as the move lists name it
    const char* input;    // tokens, see above; nullptr = not known
    const char* desc;     // what happens, seen on the disc; nullptr = not seen, say the name only
};

struct MktFighterLore {
    int id;               // the game's fighter id (the byte at p1_id_addr / p2_id_addr)
    const char* look;     // said after the name on character select's Where Am I
    MktMove fatality[2];
    MktMove friendship;
};

static const MktFighterLore kMktLore[] = {
    {0, "A mercenary with a metal plate over one eye that glows red. Fights with knives and rolls into foes like a cannonball.",
     {{"Skeleton Rip", "+LP F D D F -LP", nullptr},
      {"Eye Laser", "LP BL BL HK", nullptr}},
     {"Bubblegum", "LK RN RN HK", nullptr}},
    {1, "A Special Forces officer with a blonde ponytail. Throws rings of energy and grabs foes with her legs.",
     {{"Flame Kiss", "B F D D RN", "Sonya blows a kiss, and a fireball drifts over and burns {foe} down to a skeleton."},
      {"Purple Haze", "+BL&RN U U B D", "Sonya sends out rings of crackling purple energy that wrap {foe} and blast them to bones."}},
     {"Flowers", "B F B D&RN", nullptr}},
    {2, "Sonya's partner, a big shirtless soldier with steel bionic arms. A grappler who pounds the ground to knock foes down.",
     {{"Slice 'em Up", "+BL U D F U -BL", "Blades slide out of Jax's arms and he slices {foe} apart."},
      {"Giant Boot", "RN BL RN RN LK", "Jax grows to giant size and stomps {foe} flat under his boot."}},
     {"Jump Rope", "LK RN RN LK", nullptr}},
    {3, "A Native American shaman with a headband, a glowing bow and a tomahawk. Reflects projectiles back at foes.",
     {{"Spirit Light", "+BL U U B F -BL BL", "Nightwolf kneels, and a column of light falls from the sky and burns {foe} away to nothing."},
      {"Lightning Summon", "B B D HP", nullptr}},
     {"Raiden Transformation", "RN RN RN D", "Nightwolf turns into Rayden, and a caption reads: I've never seen a Kano transformation."}},
    {4, "Sub-Zero without his mask, in blue, with a scar over one eye. Freezes foes with ice blasts and makes ice clones.",
     {{"Overhead Ice Shatter", "BL BL RN BL RN", "Sub-Zero lifts the frozen {foe} over his head and shatters them into bloody chunks of ice."},
      {"Frosty!", "B B D B RN", "Sub-Zero breathes a freezing cloud, and the frozen {foe} crumbles into a pile of ice."}},
     {"Snowman", "LK RN RN U", nullptr}},
    {5, "A riot police officer in a blue cap and uniform. Swings a baton, lobs grenades and fires a gun.",
     {{"Explosives", "D F D F BL", "Stryker straps explosives to {foe} and leaps clear before they go off."},
      {"Taser", "F F F LK", "Stryker fires a taser across the arena, and the shock burns {foe} to ash."}},
     {"Crossing Guard", "LP RN RN LP", "Stryker holds up a stop sign while a line of other fighters walks across the arena."}},
    {6, "Outworld's queen, with long white hair and a purple outfit. Screams to stun foes, flies, and floats in the air.",
     {{"Split Ends", "RN RN BL RN BL", "Sindel wraps {foe} in her long hair and spins them until they are torn apart."},
      {"Banshee Screech", "RN BL BL BL&RN", "Sindel screams at {foe} until their flesh is stripped away to the bone."}},
     {"Field Goal", "RN RN RN RN RN U", "Sindel drops a football and punts it off the screen."}},
    {7, "A red Lin Kuei cyborg ninja. Fires missiles, including one that homes in, and teleports.",
     {{"Compactor", "LP RN RN BL", nullptr},
      {"Flamethrower", "F F F B BL", nullptr}},
     {"Hammer Time", "RN RN RN RN D", nullptr}},
    {8, "A yellow Lin Kuei cyborg ninja. Throws nets and bombs and teleports.",
     {{"Heli-Chopper", "+BL D D U D -BL HP", "A helicopter blade spins out of Cyrax's head; he flies up and comes down on {foe}, chopping them to pieces."},
      {"Self-Destruct", "+BL D D F U -BL RN", "Cyrax shows a range readout and sets off his self-destruct, blowing {foe} to pieces."}},
     {"The Charleston", "RN RN RN U", "Cyrax dances the Charleston."}},
    {9, "A Shaolin monk with a razor-edged hat he throws. Spins like a whirlwind and teleports.",
     {{"Hat Slice", "F F B D HP", "Kung Lao throws his razor-edged hat, and it slices {foe} in two."},
      {"Spin Cycle", "RN BL RN BL D", "Kung Lao spins into a whirlwind that pulls {foe} in and shreds them."}},
     {"Go Fetch", "RN LP RN LK", "Kung Lao throws his hat, and a little dog runs after it."}},
    {10, "A masked fighter with a breathing tube and hookswords. Dashes across the arena in a spin that leaves foes dizzy.",
     {{"Head Inflate", "D D B F BL", "Kabal pumps air through his breathing tube into {foe}'s head until it swells like a balloon and pops."},
      {"Heart Attack", "RN BL BL BL HK", nullptr}},
     {"Marshmallow", "RN LK RN RN U", nullptr}},
    {11, "A four-armed Shokan woman. Leaps high and stomps down on foes.",
     {{"Nail Driver", "F D D F LP", "Sheeva pounds {foe} down into the floor until only the head is left above it."},
      {"Skin Rip", "+HK B F F -HK", nullptr}},
     {"Spinning Plates", "F F D F w30 HP", nullptr}},
    {12, "A young sorcerer with a long black ponytail, bare-chested under black straps, in yellow trousers. Throws flaming skulls and turns into other fighters.",
     {{"Bed of Nails", "+LP D F F D -LP", nullptr},
      {"Soul Steal", "+LP RN BL RN BL -LP", nullptr}},
     {"Joust", "LK RN RN D", nullptr}},
    {13, "The Shaolin champion, shirtless with a headband. Throws fireballs and flies across the arena in a kick.",
     {{"Fire Chi", "F F D D LK", "Liu Kang sets {foe} ablaze, and they burn down to a charred skeleton."},
      {"Arcade Drop", "+BL U D U U -BL BL&RN", "A Mortal Kombat arcade cabinet drops from above and crushes {foe}."}},
     {"Shadow Puppet", "RN RN RN D&RN", "Liu Kang makes a dragon shadow puppet on a screen."}},
    {14, "A gray Lin Kuei cyborg ninja. Throws a harpoon, drops bombs and teleports.",
     {{"Armageddon", "+BL U U F D", "Bombs rain down all over the arena floor around {foe}."},
      {"Smoke Bomb", "+BL&RN D D F U", "Smoke sets off a bomb that blows {foe} apart."}},
     {"Foghorn", "RN RN RN HK", "A giant foghorn pops out of Smoke and blasts at {foe}."}},
    {15, "A princess of Edeen in blue, her face veiled. Fights with steel fans she throws and swings.",
     {{"Kiss of Death", "RN RN BL BL LK", nullptr},
      {"Fan Decap", "B D F F HK", nullptr}},
     {"Bubbles", "D B F F LP", nullptr}},
    {16, "Kitana's bodyguard in green, with a staff and a razor-sharp boomerang. Can let projectiles pass through her.",
     {{"Staff Shaker", "+BL U U D F -BL HP", nullptr},
      {"Staff Impale", "RN RN RN BL RN", nullptr}},
     {"Pogo Stick", "B D B B HK", nullptr}},
    {17, "Kitana's twin in magenta, with sharp teeth behind her veil. Fights with sais and rolls along the floor.",
     {{"Nail Spitter", "B B B F LK", nullptr},
      {"Man-Eater", "D F D F LP", nullptr}},
     {"Mirror", "D B F HP", nullptr}},
    {18, "A ninja in yellow, a spectre back from the dead. Spears foes on a rope and pulls them in, and teleports.",
     {{"Toasty!", "+BL D D U -BL HK", "Scorpion pulls off his mask to show a skull and breathes fire, burning {foe} down to a skeleton."},
      {"Hell Hand", "F F B LP", "A giant flaming hand rises out of the floor and drags {foe} under."}},
     {"Skull in the Box", "B F F B LK", "Scorpion holds out a box, and a skull springs out of it like a jack-in-the-box."}},
    {19, "A ninja in green, a lizard underneath. Spits acid, slides along the floor and turns invisible.",
     {{"Yummy!", "B F D BL", nullptr},
      {"Acid Puke", "+BL F F U U -BL HK", nullptr}},
     {"Snake in the Box", "D F F B HK", "Reptile holds out a box, and a snake springs out of it."}},
    {20, "A ninja in red, made of many souls. Throws foes around with his mind.",
     {{"Decap Uppercut", "RN BL RN RN HK", nullptr},
      {"Telekinetic Massacre", "+BL D U D D D -BL BL", "Ermac lifts {foe} with his mind and slams them down again and again until they burst apart."}},
     {"Magic Trick", "F F F HP", "Ermac floats {foe} in the air like a stage magician, then makes them vanish in a puff of smoke."}},
    {21, "The original Sub-Zero, a ninja in blue with his mask on. Freezes foes and slides along the floor.",
     {{"Spine Rip", "D D D F HP", nullptr},
      {"Ice Stalagmite", "D F F F HP", "Sub-Zero uppercuts {foe} onto a spike of ice that rises from the floor, leaving them impaled on top."}},
     {"Snowman in a Box", "HK RN RN U", "Sub-Zero holds out a box, and a snowman springs out of it."}},
    {22, "A ninja in gray, trailing smoke. Spears foes on a rope and teleports.",
     {{"Teleport Decap", "RN BL RN RN HK", "Smoke vanishes, reappears behind {foe} and kicks their head off."},
      {"Explosive Possession", "F F B RN", "Smoke turns into a cloud, drifts into {foe}'s body and makes them swell up to bursting."}},
     {"No Smoking Allowed", "D F F F RN", "A No Smoking Allowed sign pops up beside {foe}, and Smoke's smoke clears."}},
    {23, "A ninja in solid black, like a shadow. Throws dark orbs and teleports.",
     {{"Fireball Death", "B B F F HK", "Noob Saibot throws a dark spinning orb that swallows {foe} and blows them apart."},
      {"Teleport Slam Massacre", "+BL D D U -BL RN", "Noob Saibot's shadow grabs {foe} and slams them down over and over until they break apart."}},
     {"Bowling", "F F B HP", "Noob Saibot rolls a bowling ball into a set of pins that drop from above."}},
    {24, "A centaur, a man above and a horse below, with a scorpion's tail. One of the bosses.",
     {{nullptr, nullptr, nullptr}, {nullptr, nullptr, nullptr}}, {nullptr, nullptr, nullptr}},
    {25, "The emperor of Outworld, a huge warrior in a skull helmet who swings a hammer. The last boss.",
     {{nullptr, nullptr, nullptr}, {nullptr, nullptr, nullptr}}, {nullptr, nullptr, nullptr}},
    {26, "A ninja in purple. Calls down lightning and traps foes in a bubble of water.",
     {{"Upside-Down Uppercut", "F F D HP", "Rain uppercuts {foe} so hard they fly off the top of the screen and land head first, stuck upside down in the floor."},
      {"Lightning Storm", "D D B F HK", "Rain calls lightning down on {foe} again and again until they explode."}},
     {"Flowers", "F F F LP", "Rain brings down a shower, and flowers sprout at {foe}'s feet."}},
    {28, "The god of thunder, in a blue tunic over white robes and a wide straw hat. Throws lightning and flies across the arena.",
     {{"Electrocution", "+LK w200 -LK BL&LK BL&LK", nullptr},
      {"Explosive Uppercut", "+HP w500 -HP", nullptr}},
     {"Kid Thunder", "D B F HK", "A little Rayden appears beside him, and the screen reads Kid Thunder."}},
    {29, "A Tarkatan with a mouth full of sharp teeth and long blades that slide out of his arms.",
     {{"Blade Decap", "+BL B B B -BL HP", "Baraka swipes with his arm blades, and {foe}'s head drops to the floor."},
      {"Blade Impale", "B F D F LP", "Baraka impales {foe} on his blade and holds them high in the air."}},
     {"Present", "D F F HK", "Baraka holds out a wrapped present to {foe}."}},
    {30, "A four-armed Shokan with tiger stripes. One of the bosses.",
     {{nullptr, nullptr, nullptr}, {nullptr, nullptr, nullptr}}, {nullptr, nullptr, nullptr}},
    {31, "A movie star in sunglasses, shirtless. Throws green fireballs and does a shadow kick.",
     {{"Decap Uppercut", "D D F F LP", "Johnny Cage uppercuts {foe}'s head clean off."},
      {"Backbreaker", "D D F F LK", "Johnny Cage lifts {foe} overhead and breaks them over his knee, and they come apart."}},
     {"To My Best Fan", "D D D D LK", "Johnny Cage hands out a signed photo of himself, To my best fan."}},
    {32, "The four-armed Shokan prince. One of the bosses.",
     {{nullptr, nullptr, nullptr}, {nullptr, nullptr, nullptr}}, {nullptr, nullptr, nullptr}},
};

}  // namespace oga
