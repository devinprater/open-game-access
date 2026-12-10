import Foundation
import SwiftUI
import UniformTypeIdentifiers
import CPokeCore

/// The pad buttons, named as the player thinks of them.
///
/// The raw values are the shared pad indices (POKE_BTN_*, melonDS bit order);
/// the C core maps them per backend (A confirms everywhere — Cross on PSP),
/// so one enum serves every console and only the UI labels change per system.
enum GamePadButton {
    case a, b, x, y, start, select, up, down, left, right, l, r
    /// The PlayStation's extra four (POKE_BTN_L2...R3, past the shared twelve).
    case l2, r2, l3, r3

    /// melonDS's own key bit order (NDS::SetKeyMask): A,B,Select,Start,Right,
    /// Left,Up,Down,R,L,X,Y.
    var rawValue: Int32 {
        switch self {
        case .a: return POKE_BTN_A
        case .b: return POKE_BTN_B
        case .select: return POKE_BTN_SELECT
        case .start: return POKE_BTN_START
        case .right: return POKE_BTN_RIGHT
        case .left: return POKE_BTN_LEFT
        case .up: return POKE_BTN_UP
        case .down: return POKE_BTN_DOWN
        case .r: return POKE_BTN_R
        case .l: return POKE_BTN_L
        case .x: return POKE_BTN_X
        case .y: return POKE_BTN_Y
        case .l2: return POKE_BTN_L2
        case .r2: return POKE_BTN_R2
        case .l3: return POKE_BTN_L3
        case .r3: return POKE_BTN_R3
        }
    }
}

/// InputBridge is the single path from the UI into the core's input state.
///
/// It holds one `GameSession`-owned reference so the button views do not each
/// need the core pointer, and it keeps the held-button state so a button view
/// disappearing mid-press (the controls hide when the game stops) cannot leave
/// a key stuck down in the emulated console.
@MainActor
enum InputBridge {
    private static var session: GameSession?
    private static var held: Set<Int32> = []
    private static var heldHotkeys: Set<String> = []

    static func connect(_ session: GameSession) {
        self.session = session
    }

    /// Press a button for a few EMULATED FRAMES, then release it.
    ///
    /// ⛔ NOT A WALL-CLOCK DELAY. The release is scheduled inside the core, counted in frames, so
    /// a throttled or slow frame cannot swallow the press. On a warm phone the old 0.12 s timer
    /// could expire between two frames and the console never saw the button -- which is why
    /// "START does nothing" appeared on the device and never on the host.
    ///
    /// The hold must be at least 2 frames because the console samples input once per frame.
    static func tapButton(_ button: GamePadButton, frames: Int32 = 4) {
        session?.tapButton(button.rawValue, frames: frames)
        echoPadCommand(button)
    }

    static func setButton(_ button: GamePadButton, down: Bool) {
        let raw = button.rawValue
        if down { held.insert(raw) } else { held.remove(raw) }
        session?.setButton(raw, down: down)
        // Universal OSK echo: the pad button the game also received is echoed
        // to the reader on the down-edge. Pad ids are console-mapped by the
        // core (A confirms everywhere — Cross on PSP), so one mapping serves
        // every system; adapters without a live OSK ignore these silently.
        if down { echoPadCommand(button) }
    }

    /// The down-edge echo to the reader: the game received this button, so the reader's own
    /// cursor follows it. Shared by setButton and tapButton so the two paths cannot drift.
    private static func echoPadCommand(_ button: GamePadButton) {
        switch button {
            case .a: session?.forwardPadCommand(.oskType)
            case .b: session?.forwardPadCommand(.oskDelete)
            case .x: session?.forwardPadCommand(.oskSpace)
            case .start: session?.forwardPadCommand(.oskFinish)
            case .select: session?.forwardPadCommand(.oskShift)
            case .l: session?.forwardPadCommand(.oskPrevLang)
            case .r: session?.forwardPadCommand(.oskNextLang)
            // Tracked-menu echo: the game also received this D-pad edge, so the
            // reader moves its own cursor alongside it (the MenuNext/Prev/Left/
            // Right contract in Core/adapter.h). Silent: adapters with no tracked
            // menu ignore these; RAM-gated menus just re-announce the settled row.
            case .up: session?.forwardPadCommand(.menuPrev)
            case .down: session?.forwardPadCommand(.menuNext)
            case .left: session?.forwardPadCommand(.menuLeft)
            case .right: session?.forwardPadCommand(.menuRight)
            default: break
        }
    }

    /// Hotkeys are edge-triggered by the script: send down, then up a frame or
    /// two later so the script's per-frame edge detector sees exactly one press.
    static func tapHotkey(_ key: String) {
        guard !heldHotkeys.contains(key) else { return }
        heldHotkeys.insert(key)
        session?.setHotkey(key, down: true)
        DispatchQueue.main.asyncAfter(deadline: .now() + 0.08) {
            heldHotkeys.remove(key)
            session?.setHotkey(key, down: false)
        }
    }

    /// Release everything — called when the game stops or the app backgrounds.
    static func releaseAll() {
        for raw in held { session?.setButton(raw, down: false) }
        held.removeAll()
        for key in heldHotkeys { session?.setHotkey(key, down: false) }
        heldHotkeys.removeAll()
    }
}

/// ROMStore keeps games and saves inside the app container.
///
/// The DS needs the ROM as a real file it can seek in, and it writes saves
/// beside it, so picker results are copied in rather than referenced.
enum ROMStore {
    static var allowedTypes: [UTType] {
        // .nds has no system type; declare it locally so the picker can filter.
        var types: [UTType] = []
        if let nds = UTType(filenameExtension: "nds") { types.append(nds) }
        // Game Boy ROMs run in the mGBA core (see Core/gba_core.cpp).
        if let gba = UTType(filenameExtension: "gba") { types.append(gba) }
        if let gbc = UTType(filenameExtension: "gbc") { types.append(gbc) }
        if let gb = UTType(filenameExtension: "gb") { types.append(gb) }
        // NES-family ROMs run in the Mesen NES core (see Core/mesen_core.cpp).
        // .fds (Famicom Disk System) and .unf (UNIF) are the same console's other formats.
        for ext in ["nes", "fds", "unf"] {
            if let t = UTType(filenameExtension: ext) { types.append(t) }
        }
        // Super Nintendo ROMs run in the Mesen SNES core (see Core/snes_core.cpp).
        // .smc/.fig/.swc are the same console under different dumper names.
        for ext in ["sfc", "smc", "fig", "swc"] {
            if let t = UTType(filenameExtension: ext) { types.append(t) }
        }
        // Genesis ROMs run in the Genesis Plus GX core (see Core/genesis_core.cpp).
        // .bin is the raw-dump extension much of the Genesis library uses; the core
        // refuses a .bin that is not really a Genesis ROM, in words, at load.
        for ext in ["md", "gen", "smd", "bin"] {
            if let t = UTType(filenameExtension: ext) { types.append(t) }
        }
        // PlayStation discs run in the PCSX ReARMed core (see Core/ps1_core.cpp).
        // .chd is one file per disc; a .cue needs its .bin track files imported
        // beside it (the core reads them from the same Games folder). A single
        // .iso, .pbp or .bin PlayStation disc is picked under the PSP and
        // Genesis names below and routed by its header (oga_system_for_file).
        for ext in ["cue", "chd", "m3u", "ccd"] {
            if let t = UTType(filenameExtension: ext) { types.append(t) }
        }
        // PSP images run in the PPSSPP core (see Core/psp_core.cpp).
        if let iso = UTType(filenameExtension: "iso") { types.append(iso) }
        if let cso = UTType(filenameExtension: "cso") { types.append(cso) }
        if let pbp = UTType(filenameExtension: "pbp") { types.append(pbp) }
        types.append(.data)
        return types
    }

    static var romDirectory: URL {
        let base = FileManager.default.urls(for: .documentDirectory, in: .userDomainMask)[0]
        let dir = base.appendingPathComponent("Games", isDirectory: true)
        try? FileManager.default.createDirectory(at: dir, withIntermediateDirectories: true)
        return dir
    }

    static var stateDirectory: URL {
        let base = FileManager.default.urls(for: .documentDirectory, in: .userDomainMask)[0]
        let dir = base.appendingPathComponent("States", isDirectory: true)
        try? FileManager.default.createDirectory(at: dir, withIntermediateDirectories: true)
        return dir
    }

    static func importROM(from url: URL) throws -> URL {
        let destination = romDirectory.appendingPathComponent(url.lastPathComponent)
        if FileManager.default.fileExists(atPath: destination.path) {
            // Re-selecting the same game should not re-copy a 128 MB ROM.
            return destination
        }
        try FileManager.default.copyItem(at: url, to: destination)
        return destination
    }

    /// melonDS writes the .sav next to the ROM it was given.
    static func savePath(for rom: URL) -> URL {
        rom.deletingPathExtension().appendingPathExtension("sav")
    }

    static var statePath: URL {
        stateDirectory.appendingPathComponent("quicksave.state")
    }

    /// Games already imported, newest first, for the "recent games" list.
    static func recentROMs() -> [URL] {
        let contents = (try? FileManager.default.contentsOfDirectory(
            at: romDirectory,
            includingPropertiesForKeys: [.contentModificationDateKey],
            options: [.skipsHiddenFiles]
        )) ?? []
        return contents
            // ⛔ KEEP THIS IN STEP WITH allowedTypes ABOVE. It was missing the NES
            // family, so a .nes the picker happily accepted never appeared in the
            // recent-games list afterwards -- reachable to import, invisible after.
            .filter { ["nds", "gba", "gbc", "gb", "nes", "fds", "unf",
                       "iso", "cso", "pbp",
                       "sfc", "smc", "fig", "swc",
                       "md", "gen", "smd", "bin",
                       "cue", "chd", "m3u", "ccd"].contains($0.pathExtension.lowercased()) }
            .sorted { a, b in
                let da = (try? a.resourceValues(forKeys: [.contentModificationDateKey]).contentModificationDate) ?? .distantPast
                let db = (try? b.resourceValues(forKeys: [.contentModificationDateKey]).contentModificationDate) ?? .distantPast
                return da > db
            }
    }
}

/// Bundle resources live in a copied folder, so look them up by name+extension
/// rather than by subdirectory.
enum BundleResources {
    static func text(named name: String, ext: String) -> String? {
        let url = Bundle.main.url(forResource: name, withExtension: ext)
            ?? Bundle.module.url(forResource: name, withExtension: ext)
        guard let url, let data = try? Data(contentsOf: url) else { return nil }
        return String(data: data, encoding: .utf8)
    }

    /// Filesystem path of the bundled Pokémon Access reader set (gba-lua/),
    /// handed to poke_set_script_dir for Game Boy ROMs. Nil when the resource
    /// is missing — the core then fails loudly at start, it does not boot a
    /// game with no reader.
    /// Filesystem path of the bundled PPSSPP runtime assets (ppsspp-assets/).
    /// Two homes, checked in order: the bundle root (put there by
    /// scripts/package-sim-app.sh or a manual stage), then the SwiftPM
    /// resource bundle (Sources/OpenGameAccess/Resources/ppsspp-assets,
    /// vendored from the pinned PPSSPP — this is what the xtool device
    /// build carries, since its packager re-assembles the .app and wipes
    /// anything staged post-hoc). Nil when both are missing — the PSP core
    /// then fails loudly at load, it does not boot a game with no compat
    /// tables.
    static var ppssppAssetDir: String? {
        let fm = FileManager.default
        let atRoot = Bundle.main.bundleURL.appendingPathComponent("ppsspp-assets", isDirectory: true)
        if fm.fileExists(atPath: atRoot.path) { return atRoot.path }
        if let base = Bundle.module.resourceURL?.appendingPathComponent("ppsspp-assets", isDirectory: true),
           fm.fileExists(atPath: base.path) { return base.path }
        return nil
    }

    /// Human-readable account of where the PSP assets were looked for, for
    /// the load-failure message. The core's own error only names the dir it
    /// got (often the unset relative fallback), which cannot tell a stale
    /// install from a wrong resource path — this can.
    static var ppssppAssetDiagnosis: String {
        let atRoot = Bundle.main.bundleURL.appendingPathComponent("ppsspp-assets", isDirectory: true).path
        let modBase = Bundle.module.resourceURL?.appendingPathComponent("Resources/ppsspp-assets", isDirectory: true).path
        let fm = FileManager.default
        let modList = (try? fm.contentsOfDirectory(atPath: Bundle.module.resourceURL?.path ?? "")) ?? []
        return "bundle-root: \(atRoot) (\(fm.fileExists(atPath: atRoot) ? "present" : "absent")); " +
            "module: \(modBase ?? "nil") (\(modBase != nil && fm.fileExists(atPath: modBase!) ? "present" : "absent")); " +
            "bundle contents: \(modList.joined(separator: ","))"
    }

    static var gbaScriptDir: String? {
        // .copy("Resources") flattens: the bundle holds gba-lua/ at top level,
        // not under Resources/ (proven by on-device bundle listing 2026-09-27).
        let base = Bundle.module.resourceURL ?? Bundle.main.resourceURL
        let url = base?.appendingPathComponent("gba-lua", isDirectory: true)
        guard let url, FileManager.default.fileExists(atPath: url.path) else { return nil }
        return url.path
    }

    /// Filesystem path of the bundled NES reader sets (`nes-lua/`), each holding one
    /// game's reader (`Zelda1Access/`, `DragonWarriorAccess/`). Nil when the resource
    /// is missing — the core then runs the console with no reader, it does not boot a
    /// game with no narration.
    ///
    /// ⛔ THIS DIRECTORY IS READ-ONLY AND MUST NOT BE HANDED TO THE CORE. The NES
    /// readers WRITE into their own tree (speech text, saved settings, waypoint and
    /// visited-room progress), and an app bundle cannot be written to. `ReaderStore`
    /// copies the set into the container first; this only says where the source is.
    static var nesReaderRoot: String? {
        let base = Bundle.module.resourceURL ?? Bundle.main.resourceURL
        let url = base?.appendingPathComponent("nes-lua", isDirectory: true)
        guard let url, FileManager.default.fileExists(atPath: url.path) else { return nil }
        return url.path
    }
}

/// A writable copy of a bundled reader set, under the app's Documents.
///
/// ⛔ WHY A COPY AND NOT THE BUNDLE PATH. The NES readers are ordinary Lua mods
/// written for a desktop emulator: they open files for WRITING in their own `Data/`
/// directory — the speech text they emit, their saved settings, waypoint and
/// visited-room progress. An app bundle is read-only, so pointing the core at the
/// bundled path would compile, boot, and then hit `io.open(..., "w") == nil` for
/// every one of those. The readers guard those writes (they log and continue), so
/// the failure is quiet: narration works and nothing is ever saved.
///
/// The copy overwrites the SHIPPED files only. Runtime output is deliberately not
/// shipped (see the staging rules in Core/mesen_core.cpp's neighbours), so a copy
/// that replaces reader code on every app update still cannot clobber a player's
/// saved settings or progress — those files are not in the source list.
enum ReaderStore {
    static var root: URL {
        let base = FileManager.default.urls(for: .documentDirectory, in: .userDomainMask)[0]
        let dir = base.appendingPathComponent("Readers", isDirectory: true)
        try? FileManager.default.createDirectory(at: dir, withIntermediateDirectories: true)
        return dir
    }

    /// Stage the named bundled reader set and return the writable directory to hand to
    /// `poke_set_script_dir`, or nil when the set is not in this build.
    ///
    /// `set` comes from the core (`poke_reader_set`), which knows it from the ROM's
    /// own CRC32 — never from a filename.
    static func stage(_ set: String) -> URL? {
        guard !set.isEmpty else { return nil }
        // One path component, from the core's own table. Reject anything else rather
        // than trusting a name that a future caller might build from a ROM's filename.
        guard !set.contains("/"), !set.contains("..") else { return nil }
        guard let srcRoot = BundleResources.nesReaderRoot else { return nil }

        let src = URL(fileURLWithPath: srcRoot).appendingPathComponent(set, isDirectory: true)
        let dst = root.appendingPathComponent(set, isDirectory: true)
        let fm = FileManager.default
        guard fm.fileExists(atPath: src.path) else { return nil }
        try? fm.createDirectory(at: dst, withIntermediateDirectories: true)

        // Walk the bundled set and copy every file. Subdirectories keep their names
        // (`Data/` is where the readers look), which is why this is a recursive walk
        // rather than a single copyItem -- copyItem on the directory as a whole would
        // refuse when the destination already exists, which is every launch after the
        // first.
        let keys: [URLResourceKey] = [.isDirectoryKey]
        guard let walker = fm.enumerator(at: src, includingPropertiesForKeys: keys) else { return nil }
        for case let item as URL in walker {
            let rel = item.path.dropFirst(src.path.count).drop(while: { $0 == "/" })
            guard !rel.isEmpty else { continue }
            let target = dst.appendingPathComponent(String(rel))
            let isDir = (try? item.resourceValues(forKeys: Set(keys)).isDirectory) ?? false
            if isDir {
                try? fm.createDirectory(at: target, withIntermediateDirectories: true)
            } else {
                try? fm.createDirectory(at: target.deletingLastPathComponent(),
                                        withIntermediateDirectories: true)
                if fm.fileExists(atPath: target.path) { try? fm.removeItem(at: target) }
                try? fm.copyItem(at: item, to: target)
            }
        }
        return dst
    }
}
