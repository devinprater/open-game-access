import Foundation

/// The accessibility commands a game's native reader understands.
///
/// ⛔ THE RAW VALUES ARE THE C ABI. They are the numeric ids documented on
/// `poke_command` in Sources/CPokeCore/include/pokecore.h and defined by
/// `oga::Command` in Core/adapter.h. They must stay in lockstep with that enum —
/// reordering it there without changing this file would make a button silently
/// trigger a DIFFERENT command, which is worse than not working at all.
///
/// Why an enum instead of raw ints at the call sites: the compiler then catches a
/// typo, and the one place that knows the numbers is this file.
enum AdapterCommand: Int32, CaseIterable {
    /// Reads the current place and the player's coordinates.
    case whereAmI = 0
    /// Moves to the next party member and reads them.
    case nextAlly = 1
    /// Moves to the previous party member and reads them.
    case prevAlly = 2
    /// Moves to the next enemy and reads it.
    case nextEnemy = 3
    /// Moves to the previous enemy and reads it.
    case prevEnemy = 4
    /// Jumps to the next party member who has not acted yet.
    case nextUnactedAlly = 5
    /// Writes the reader's current state to the debug log, for reporting bugs.
    case dumpState = 6
    /// Logs which menu is live ("MENU main" etc.) for the host's menu tracker.
    /// Host-programmatic: never shown as a player button.
    case menuState = 7
    /// Moves the tracked menu cursor down one row and reads it. Adapters that
    /// are not on a tracked menu ignore it silently.
    case menuNext = 8
    /// Moves up one row on a tracked menu and reads it.
    case menuPrev = 9
    /// Previous value on a tracked options row.
    case menuLeft = 10
    /// Next value on a tracked options row.
    case menuRight = 11
    /// Tracks the Dissidia story-map Customize menu (no RAM signature, so the
    /// player taps on entry and on exit; the adapter tracks rows from Next /
    /// Previous item). Toggles tracking and reads the current row.
    case custToggle = 12
    case charToggle = 13
    /// Dissidia battle Quickmove marker. Detector-driven (app sends these
    /// when the yellow marker appears/vanishes); never a player button,
    /// so they stay out of supported(adapterID:).
    case quickOn = 14
    case quickOff = 15
    case exReady = 16
    case exSpent = 17
    case exActive = 18
    case exEnded = 19
    case exBurstGo = 20
    case exQteUp = 21
    case exQteDown = 22
    case exQteLeft = 23
    case exQteRight = 24
    case exQteCircle = 25
    case exQteSquare = 26
    case exQteTriangle = 27
    case exQteCross = 28
    case exBurstGoMash = 29
    case exBurstLevel = 30
    /// Universal PPSSPP OSK reader. OskToggle is a player button (tap on OSK
    /// entry and exit, like custToggle); the rest are auto-forwarded by the
    /// host on game-pad down-edges and stay out of supported(adapterID:).
    case oskToggle = 31
    case oskType = 32
    case oskDelete = 33
    case oskSpace = 34
    case oskShift = 35
    case oskFinish = 36
    /// Player stop key. Sent by the Stop-speech button, never shown as a
    /// button: it clears the announcement queue and stops the platform voice.
    /// Append-only: raw values are the C ABI shared with the core.
    case stopSpeech = 37

    /// Spoken-history walk. CORE-INTERNAL like stopSpeech: the core intercepts them
    /// before adapter dispatch, so they work on any game — the Lua script, or a game
    /// with no adapter — because the history lives in the announcement queue.
    /// Append-only: raw values are the C ABI shared with the core.
    case repeatNewest = 38
    case repeatOlder = 39
    /// Health, magic and money. Appended at 40; the raw value is the C ABI.
    case status = 40
    /// Guidance: cycles the named landmarks and reads the compass direction and
    /// rough screen distance to the one selected. A bearing, never a walkable
    /// route. Appended at 41; the raw value is the C ABI.
    case guide = 41
    /// The current story objective, read from the game's progress bytes, plus
    /// the bearing to the place it happens at. Appended at 42.
    case objective = 42
    /// The fight's enemy roster: how many foes there are, and for each its
    /// name (when proven), distance and bearing. Appended at 43.
    case enemies = 43
    /// Auto walk: with a current Guide route, start walking it; pressed again,
    /// stop (docs/design/auto-walk.md). Gated by the game's own per-game
    /// auto-walk setting. Appended at 44. No adapter lists it in supported()
    /// yet: the design opts ALttP in only once its bench proof passes.
    case walkToggle = 44
    /// L and R on the name-entry keyboard: the previous and next keyboard
    /// language. Auto-forwarded on pad down-edges like oskShift, and kept out
    /// of supported(adapterID:). Appended at 45 and 46.
    case oskPrevLang = 45
    case oskNextLang = 46

    /// The label a player hears and sees. Kept here rather than in the view so the
    /// command and its wording cannot drift apart.
    var title: String {
        switch self {
        case .whereAmI:        return "Where am I"
        case .nextAlly:        return "Next ally"
        case .prevAlly:        return "Previous ally"
        case .nextEnemy:       return "Next enemy"
        case .prevEnemy:       return "Previous enemy"
        case .nextUnactedAlly: return "Next waiting ally"
        case .dumpState:       return "Copy state to log"
        case .menuState:       return "Menu status"
        case .menuNext:        return "Next item"
        case .menuPrev:        return "Previous item"
        case .menuLeft:        return "Previous value"
        case .menuRight:       return "Next value"
        case .custToggle:      return "Customize row"
        case .charToggle:       return "Character"
        case .quickOn:          return "Quickmove available"
        case .quickOff:         return "Quickmove gone"
        case .exReady: return "EX ready"
        case .exSpent: return "EX spent"
        case .exActive: return "EX Mode on"
        case .exEnded: return "EX Mode over"
        case .exBurstGo: return "EX Burst go"
        case .exQteUp: return "QTE up"
        case .exQteDown: return "QTE down"
        case .exQteLeft: return "QTE left"
        case .exQteRight: return "QTE right"
        case .exQteCircle: return "QTE Circle"
        case .exQteSquare: return "QTE Square"
        case .exQteTriangle: return "QTE Triangle"
        case .exQteCross: return "QTE Cross"
        case .exBurstGoMash: return "Mash Burst Go"
        case .exBurstLevel: return "Burst Level"
        case .oskToggle: return "Name entry"
        case .oskType: return "OSK type"
        case .oskDelete: return "OSK delete"
        case .oskSpace: return "OSK space"
        case .oskShift: return "OSK shift"
        case .oskFinish: return "OSK finish"
        case .stopSpeech: return "Stop speech"
        case .repeatNewest: return "Repeat"
        case .repeatOlder:  return "Repeat older"
        case .status:       return "Status"
        case .guide:        return "Guide"
        case .objective:    return "Objective"
        case .enemies:      return "Enemies"
        case .walkToggle:   return "Auto walk"
        case .oskPrevLang:  return "OSK previous language"
        case .oskNextLang:  return "OSK next language"
        }
    }

    /// The VoiceOver hint. Says what the command does AND that it is the game's own
    /// reader, because a player needs to know these buttons are not the Lua script's
    /// hotkeys and follow different rules.
    var hint: String {
        switch self {
        case .whereAmI:
            return "Reads your location from the game itself, not from the picture."
        case .nextAlly:
            return "Reads the next party member's name and health."
        case .prevAlly:
            return "Reads the previous party member's name and health."
        case .nextEnemy:
            return "Reads the next enemy."
        case .prevEnemy:
            return "Reads the previous enemy."
        case .nextUnactedAlly:
            return "Reads the next party member who has not acted yet."
        case .dumpState:
            return "Writes the reader's current state to the debug log."
        case .menuState:
            return "Reports which menu is live, for the host's menu tracker."
        case .menuNext:
            return "Next row on a menu, or the next target on a field map. Reads it."
        case .menuPrev:
            return "Previous row on a menu, or the previous target on a field map. Reads it."
        case .menuLeft:
            return "Previous value on this options row."
        case .menuRight:
            return "Next value on this options row."
        case .custToggle:
            return "Tracks the Customize menu. Tap when opening it and when leaving it."
        case .charToggle:
            return "Tracks character select. Tap when opening it and when leaving it."
        case .quickOn:
            return "Sent by the marker detector when Quickmove appears."
        case .quickOff:
            return "Sent by the marker detector when Quickmove vanishes."
        case .exReady:
            return "Detector: EX gauge turned yellow (full)."
        case .exSpent:
            return "Detector: EX gauge no longer full."
        case .exActive:
            return "Sent after the player presses R+Square."
        case .exEnded:
            return "EX gauge drained or Burst finished."
        case .exBurstGo:
            return "HP attack landed in EX Mode; Square prompt live."
        case .exQteUp:
            return "Burst minigame prompt: d-pad up."
        case .exQteDown:
            return "Burst minigame prompt: d-pad down."
        case .exQteLeft:
            return "Burst minigame prompt: d-pad left."
        case .exQteRight:
            return "Burst minigame prompt: d-pad right."
        case .exQteCircle:
            return "Burst minigame prompt: Circle."
        case .exQteSquare:
            return "Burst minigame prompt: Square."
        case .exQteTriangle:
            return "Burst minigame prompt: Triangle."
        case .exQteCross:
            return "Burst minigame prompt: Cross."
        case .exBurstGoMash:
            return "Mash-type Burst started: mash the button."
        case .exBurstLevel:
            return "Mash-type Burst power level up."
        case .oskToggle:
            return "Tracks the system name-entry keyboard. Tap when it opens and when leaving it."
        case .oskType:
            return "Sent when the player presses Cross on the name-entry keyboard."
        case .oskDelete:
            return "Sent when the player presses Circle on the name-entry keyboard."
        case .oskSpace:
            return "Sent when the player presses Square on the name-entry keyboard."
        case .oskShift:
            return "Sent when the player presses Select on the name-entry keyboard."
        case .oskFinish:
            return "Sent when the player presses Start on the name-entry keyboard."
        case .stopSpeech:
            return "Sent by the Stop-speech button; clears queued announcements."
        case .repeatNewest:
            return "Speaks the last announcement again, whatever the game."
        case .repeatOlder:
            return "Steps one announcement further back and speaks it."
        case .status:
            return "Reads your hearts, magic and rupees from the game itself."
        case .guide:
            return "Cycles nearby landmarks and reads the direction and rough distance to each. A bearing, not a walking route."
        case .objective:
            return "Reads the current story goal from the game and the direction to the place it happens."
        case .enemies:
            return "Reads how many enemies are in the fight and, for each, its name, distance and direction."
        case .walkToggle:
            return "Starts walking the current Guide route, and stops when pressed again. Only works when auto walk is turned on for this game."
        case .oskPrevLang:
            return "Sent when the player presses L on the name-entry keyboard."
        case .oskNextLang:
            return "Sent when the player presses R on the name-entry keyboard."
        }
    }

    /// A short symbol for the button face.
    var symbol: String {
        switch self {
        case .whereAmI:        return "location.circle"
        case .nextAlly:        return "person.crop.circle.badge.plus"
        case .prevAlly:        return "person.crop.circle.badge.minus"
        case .nextEnemy:       return "exclamationmark.triangle"
        case .prevEnemy:       return "exclamationmark.triangle.fill"
        case .nextUnactedAlly: return "hourglass"
        case .dumpState:       return "doc.text.magnifyingglass"
        case .menuState:       return "list.bullet.rectangle"
        case .menuNext:        return "chevron.down"
        case .menuPrev:        return "chevron.up"
        case .menuLeft:        return "chevron.left"
        case .menuRight:       return "chevron.right"
        case .custToggle:       return "slider.horizontal.3"
        case .charToggle:        return "person"
        case .quickOn:          return "bolt"
        case .quickOff:         return "bolt.slash"
        case .exReady: return "bolt.fill"
        case .exSpent: return "bolt"
        case .exActive: return "flame.fill"
        case .exEnded: return "flame"
        case .exBurstGo: return "exclamationmark.triangle.fill"
        case .exQteUp: return "arrow.up"
        case .exQteDown: return "arrow.down"
        case .exQteLeft: return "arrow.left"
        case .exQteRight: return "arrow.right"
        case .exQteCircle: return "circle"
        case .exQteSquare: return "square"
        case .exQteTriangle: return "triangle"
        case .exQteCross: return "xmark"
        case .exBurstGoMash: return "repeat"
        case .exBurstLevel: return "arrow.up"
        case .oskToggle: return "keyboard"
        case .oskType: return "character"
        case .oskDelete: return "delete.left"
        case .oskSpace: return "space"
        case .oskShift: return "shift"
        case .oskFinish: return "checkmark"
        case .stopSpeech: return "stop.fill"
        case .repeatNewest: return "arrow.counterclockwise"
        case .repeatOlder:  return "arrow.uturn.backward"
        case .status:       return "heart.text.square"
        case .guide:        return "location.north.line"
        case .objective:    return "target"
        case .enemies:      return "person.3"
        case .walkToggle:   return "figure.walk"
        case .oskPrevLang:  return "globe"
        case .oskNextLang:  return "globe"
        }
    }

    /// ⛔ NOT EVERY ADAPTER IMPLEMENTS EVERY COMMAND, AND SOME IMPLEMENT IT AS A REFUSAL.
    /// Attack of the Saiyans has a full command switch, but its enemy cases answer
    /// "not applicable" (no enemy structure was ever located) and its next-unacted
    /// case is an alias for next-ally. Showing those buttons would give a blind player
    /// a control that either refuses or lies.
    ///
    /// So the list below is what each adapter REALLY does today, not what its switch
    /// compiles. Keep it in step with the adapters: if one gains a real implementation,
    /// add it here, and if one is refactored to a stub, remove it — a dead button is
    /// worse than a missing one, because the player cannot tell it from a bug.
    ///
    /// Keyed on the adapter id from `poke_adapter_id`, which is the stable identifier
    /// (`fe11`, `dbz-saiyans`, `gba`). The ROM game code is not used because the core
    /// does not expose it to Swift, and the adapter id already encodes the selection.
    static func supported(adapterID: String?) -> [AdapterCommand] {
        guard let id = adapterID, !id.isEmpty else { return [] }
        switch id {
        case "fe11":
            // Fire Emblem: map, units, and enemy navigation are all real.
            return [.whereAmI, .nextAlly, .prevAlly, .nextEnemy, .prevEnemy,
                    .nextUnactedAlly, .dumpState]

        case "dbz-saiyans":
            // Party and location are real. Enemy navigation is NOT: the adapter
            // answers "Not applicable in this game", and next-unacted is an alias for
            // next-ally rather than a real waiting-list query.
            return [.whereAmI, .nextAlly, .prevAlly, .dumpState]

        case "gba":
            // The GBA reader exists, but its player-facing interaction is the Lua
            // script's own hotkeys, which are already on screen. Exposing a second,
            // parallel set of controls would be confusing rather than helpful.
            return []

        case "alttp":
            // A Link to the Past: location, status, guidance, objective,
            // auto walk (gated by its per-game setting), and the debug dump
            // are real. Menu and dialogue commands arrive with their own tasks.
            return [.whereAmI, .status, .guide, .objective, .walkToggle, .dumpState]

        case "ct":
            // Chrono Trigger (SNES). Places and the naming screen speak
            // automatically; Where Am I reads the place and its exits, Guide
            // walks the exits with where they lead, Status and the ally steps
            // read the party.
            return [.whereAmI, .guide, .status, .nextAlly, .prevAlly, .dumpState]

        case "dissidia":
            // Dissidia PSP: location, menu-row navigation, Customize tracking,
            // name-entry tracking, and debug dump are real. menuState is
            // host-programmatic (menu tracker), not a button.
            return [.whereAmI, .menuNext, .menuPrev, .menuLeft, .menuRight,
                    .custToggle, .charToggle, .oskToggle, .dumpState]

        case "khbbs":
            // Kingdom Hearts: Birth by Sleep. Menus, camp screens and the
            // Command Deck speak automatically as the player moves (the input
            // bridge forwards the menu echoes to every adapter); these are the
            // on-demand field and battle queries. Enemies answers in the field
            // with the fight's foe count and roster. Guide answers only in the
            // Mirage Arena Hub (its landmark table); everywhere else the
            // adapter stays silent by design.
            return [.whereAmI, .menuState, .nextAlly, .nextEnemy, .enemies, .guide, .status, .dumpState]

        case "mku":
            // Mortal Kombat: Unchained. Menu rows and Konquest lines speak
            // automatically; Where Am I and the menu status are the on-demand
            // reads. Guide answers only in Konquest free-roam in the
            // Earthrealm village (its landmark table); everywhere else the
            // adapter stays silent by design. The other navigation commands
            // are not mapped.
            return [.whereAmI, .menuState, .guide, .dumpState]

        case "mkt":
            // Mortal Kombat Trilogy (PlayStation). Menus, character select and the fight
            // (round, health, closeness, pause) speak automatically; Where Am I, the menu
            // status and the status line are the on-demand reads. Nothing to cycle.
            return [.whereAmI, .menuState, .status, .dumpState]

        case "pokestadium":
            // Pokémon Stadium (N64, Rev 2). The lineup, battle prompts, the game's own
            // battle text and turn events speak automatically; Where Am I reads both
            // Pokémon on the field (or the lineup), Status gives the long form (every
            // move with PP, stat stages), and the ally and enemy steps walk the teams.
            return [.whereAmI, .status, .nextAlly, .prevAlly, .nextEnemy, .prevEnemy, .dumpState]
        case "cc":
            // Chrono Cross (PlayStation, Disc 1 SLUS-01041). Screens, Name Entry,
            // Field dialogue, Deep Camp and Battle menus/damage speak automatically;
            // on-demand commands read location, menu/element descriptions, party/gold/star
            // status, allies, enemies, camera-relative nearby scanner, objective/victory
            // summary, and debug state.
            return [.whereAmI, .menuState, .status, .nextAlly, .prevAlly,
                    .nextEnemy, .prevEnemy, .enemies, .guide, .objective, .dumpState]

        case "dbzar":
            // Dragon Ball Z: Shin Budokai — Another Road. Every query the reader
            // answers is here: Where Am I and Status read the current screen
            // (field summary, menu row, story line, battle summary, pause row or
            // result); the item and value keys step the field target ring and
            // preview story lines, or move a tracked menu; Next Enemy reads the
            // city list, menu item list or battle opponent, Previous Enemy reads
            // your status or your fighter, and Next Waiting Ally re-reads the
            // current target or line. The pad echoes reach the same commands, so
            // these buttons are the keyboard/switch equivalent too. Guide is
            // the R3 selection: it steps the field beacon's focus through the
            // enemies, cities and allies (see dbzar-r3-beacon-select.md). It is
            // in this list WITHOUT menuState on purpose: the pad layer falls
            // R3 through from Menu state to Guide for adapters that have Guide
            // but no Menu state, which is what makes R3 the selector here.
            return [.whereAmI, .menuNext, .menuPrev, .menuLeft, .menuRight,
                    .status, .guide, .nextEnemy, .prevEnemy, .nextUnactedAlly, .dumpState]

        case "dissidia012":
            // Dissidia 012: title, setup and main menus speak automatically;
            // Where Am I is the on-demand read -- field position on the world
            // map, current disc and its neighbours on a gateway board, battle
            // HP/Bravery/gauges, and the current screen. Guide is the R3
            // selection: it steps the field beacon's focus through gateways,
            // light orbs and a talk-prompt NPC with an on-foot route. It is in
            // this list WITHOUT menuState on purpose, as for Another Road:
            // the pad layer falls R3 through from Menu state to Guide for
            // adapters that have Guide but no Menu state, and the adapter
            // answers Menu state exactly like Where Am I, so nothing is lost.
            // Next Ally and Next Enemy are the fight's foe query (distance,
            // camera-relative side and height); they are silent off a fight.
            return [.whereAmI, .guide, .nextAlly, .nextEnemy]

        case "dbztt":
            // Dragon Ball Z: Tenkaichi Tag Team. Where Am I and Status read the
            // current screen: battle summary or full fighter health and ki, the
            // Dragon Walker position and heading plus mission, a story line or a
            // tutorial page, a tracked menu row, or the win/lose result. Next and
            // Previous item re-read a tracked menu row and preview adjacent story
            // lines (Left/Right do the same preview in a cutscene); Previous and
            // Next value re-read a tracked menu row; Next Waiting Ally is the
            // re-read key (current line, page, or screen); Copy state writes the
            // debug log. Name entry (game toggle 3) re-reads the player-name keyboard
            // screen and its current key without moving the echoed cursor. No Menu
            // status: the reader has no menuState command and tracks menus from RAM
            // directly.
            return [.whereAmI, .menuNext, .menuPrev, .menuLeft, .menuRight,
                    .status, .nextUnactedAlly, .oskToggle, .dumpState]

        case "dq9":
            // Dragon Quest IX: Sentinels of the Starry Skies. The adapter
            // implements its whole command switch: Where Am I (map code and
            // position), Menu status (the live menu read, same as the cursor
            // watch), the party steps (Next/Previous ally; Next Waiting Ally is
            // the forward step), the nearby scan (Next/Previous enemy), and the
            // debug dump. Found by the dbztt allowlist sweep: the adapter had
            // these commands all along with no case here.
            return [.whereAmI, .menuState, .nextAlly, .prevAlly,
                    .nextEnemy, .prevEnemy, .nextUnactedAlly, .dumpState]

        default:
            return []
        }
    }
}
