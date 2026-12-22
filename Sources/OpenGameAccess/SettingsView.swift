import SwiftUI
import CPokeCore

struct SettingsView: View {
    @EnvironmentObject private var session: GameSession
    @EnvironmentObject private var speech: SpeechEngine

    var body: some View {
        Form {
            // Only the two-screen consoles show this picker; for every other
            // console it would offer a choice that changes nothing.
            //
            // ⛔ KEYED ON SCREEN COUNT, NOT ON "is it a DS". The registry already
            // knows how many panels each console has (the DS and the 3DS have
            // two), so keying on the count means a second two-screen console
            // gets this picker for free and a one-screen one never does.
            if (session.system ?? GameSystem.DSDefault).screenCount > 1 {
            Section {
                Picker("Screen shown", selection: $session.focusScreen) {
                    Text("Bottom screen").tag(Int32(POKE_SCREEN_BOTTOM))
                    Text("Top screen").tag(Int32(POKE_SCREEN_TOP))
                }
                .accessibilityHint("Which of the two DS screens is shown. Both are always read by the script.")
            } header: {
                Text("Display")
            } footer: {
                Text("The reading commands work on both screens regardless of which one is shown.")
            }
            }

            Section {
                Toggle("Show game picture", isOn: $session.showPicture)
                    .accessibilityHint("Off omits the picture from the app's frame path. The game still runs; the screen shows nothing.")
            } header: {
                Text("Performance")
            }

            Section {
                Toggle("Game sound", isOn: $session.audioEnabled)
                    .accessibilityHint("Plays the game's own audio. Speech is never turned off.")
                // The lock-on cue. A separate switch from game sound on purpose: a player
                // may want the cue with the music muted, or the music without a tone over
                // it. The change is spoken by the setting itself, because with no screen
                // an unspoken change is an invisible one.
                Toggle("Lock cue", isOn: $session.cueBeaconEnabled)
                    .accessibilityHint("A beep that quickens as the locked target gets closer. Different sounds for the enemy and the energy core. Silent when nothing is locked.")
                // The gauge-full cues mode, for games whose reader has
                // HUD gauges (today Kingdom Hearts: Birth by Sleep).
                // This is the app default; the game can override it in
                // its Per Game Settings on its library page.
                Toggle("Gauge-full cues", isOn: $session.hudGaugeCuesSound)
                    .accessibilityHint("On: a short sound when the Focus or D-Link gauge fills. Off: a spoken line instead. Applies to Kingdom Hearts: Birth by Sleep.")
                // Battle speech verbosity, for readers that have a brief
                // mode (today Pokémon Stadium). An app default, like the two above.
                Toggle("Brief battle speech", isOn: $session.stadiumBriefSpeech)
                    .accessibilityHint("On: health only when it falls below half or a quarter, moves without PP, and the game's own battle text without extra lines. Off: every health change. Applies to Pokémon Stadium.")
                // Directional auto walk, for readers that implement it (today
                // A Link to the Past). Off by default, per docs/design/auto-walk.md §4.
                Toggle("Auto walk", isOn: $session.alttpAutoWalk)
                    .accessibilityHint("On: Auto walk steers Link along the Guide's route using directional input only, stopping for dialogue, menus, damage, ledges, or your own pad. Off: Auto walk explains itself instead. Applies to A Link to the Past.")
            } header: {
                Text("Sound")
            } footer: {
                Text("The lock cue plays only for games whose reader reports a locked target. It never changes what the game does. The switches here are app defaults: a game can override them for itself from Per Game Settings on its library page.")
            }

            // The app's own voice. Only heard with VoiceOver off — with
            // VoiceOver on, everything goes through VoiceOver's voice —
            // which is exactly why it needs a setting: a player who is
            // not running VoiceOver has no other way to change it.
            Section {
                Picker("Voice", selection: $speech.voiceIdentifier) {
                    Text("Automatic").tag(String?.none)
                    ForEach(SpeechEngine.englishVoices, id: \.identifier) { voice in
                        Text(voice.name).tag(String?.some(voice.identifier))
                    }
                }
                .accessibilityHint("The voice the app itself speaks with when VoiceOver is off.")

                HStack {
                    Text("Speech rate")
                    Slider(value: $speech.rateMultiplier, in: 0.5...2.0, step: 0.1)
                        .accessibilityLabel("Speech rate")
                        .accessibilityValue("\(Int((speech.rateMultiplier * 100).rounded())) percent of the system default speed")
                }
            } header: {
                Text("Speech")
            } footer: {
                Text("These set the app's own speech, used when VoiceOver is off. With VoiceOver on, VoiceOver's voice speaks everything instead.")
            }

            Section {
                Button("Save state") { session.saveState() }
                Button("Load state") { session.loadState() }
                Button("Repeat last speech") { speech.speak(speech.lastSpoken, interrupt: true) }
                    .disabled(speech.lastSpoken.isEmpty)
            } header: {
                Text("Game state")
            }

            Section {
                NavigationLink("Reading log") {
                    ReadingLogView()
                }
                .accessibilityHint("Shows the text the accessibility script has produced, for troubleshooting.")
            } header: {
                Text("Troubleshooting")
            }

            Section {
                Text("Open Game Access reads a running game's own memory and speaks what is there — dialogue, menus, the map, characters and their health — instead of guessing from the screen. Which game it can describe depends on the reader script loaded for it.")
                    .font(.footnote)
            } header: {
                Text("About")
            }
        }
        .navigationTitle("Settings")
    }
}

/// The script writes a silent developer trail to the Lua console. Those lines
/// are kept here: they are the only way to see what the reader is doing when a
/// screen is not being announced as expected.
struct ReadingLogView: View {
    @EnvironmentObject private var session: GameSession
    @State private var command = ""

    var body: some View {
        List {
            // The in-game debug channel's typed half: the same commands a cmd.txt in
            // Documents/oga-debug takes (help lists them). Replies land below with "DBG".
            Section {
                TextField("Debug command, for example peek 0x02000000", text: $command)
                    .font(.system(.body, design: .monospaced))
                    .textInputAutocapitalization(.never)
                    .autocorrectionDisabled()
                    .submitLabel(.send)
                    .onSubmit(runCommand)
                    .accessibilityLabel("Debug command")
                Button("Run command", action: runCommand)
                    .disabled(command.trimmingCharacters(in: .whitespaces).isEmpty)
            } header: {
                Text("Debug channel")
            }

            if session.debugLines.isEmpty {
                Text("Nothing yet. Start a game and this fills with the script's own log.")
                    .foregroundStyle(.secondary)
            } else {
                ForEach(Array(session.debugLines.enumerated()), id: \.offset) { _, line in
                    Text(line)
                        .font(.system(.footnote, design: .monospaced))
                        .textSelection(.enabled)
                }
            }
        }
        .navigationTitle("Reading log")
        .toolbar {
            ToolbarItem(placement: .topBarTrailing) {
                ShareLink(item: session.debugLines.joined(separator: "\n")) {
                    Label("Share", systemImage: "square.and.arrow.up")
                }
                .accessibilityLabel("Share the log")
            }
        }
    }

    private func runCommand() {
        let text = command.trimmingCharacters(in: .whitespaces)
        guard !text.isEmpty else { return }
        session.debugCommand(text)
        command = ""
    }
}
