package com.devin.opengameaccess.ui

import android.app.Activity
import android.content.pm.ActivityInfo
import android.net.Uri
import androidx.activity.compose.BackHandler
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.gestures.detectTapGestures
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
// ⛔ MATERIAL 2, NOT MATERIAL 3. The frontend's `libs.compose.material3` points at
// `androidx.compose.material3.adaptive:adaptive` (adaptive layouts), NOT the
// component library; the app's toolkit is `androidx.compose.material` (Material 2).
// Importing material3.* does not resolve and the module fails to compile.
import androidx.compose.material.Button
import androidx.compose.material.ButtonDefaults
import androidx.compose.material.MaterialTheme
import androidx.compose.material.OutlinedButton
import androidx.compose.material.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.semantics.CustomAccessibilityAction
import androidx.compose.ui.semantics.LiveRegionMode
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.customActions
import androidx.compose.ui.semantics.heading
import androidx.compose.ui.semantics.isTraversalGroup
import androidx.compose.ui.semantics.liveRegion
import androidx.compose.ui.semantics.onClick
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.devin.opengameaccess.AdapterCommandTitles
import com.devin.opengameaccess.AdapterGameInfo
import com.devin.opengameaccess.AdapterLibraryData
import com.devin.opengameaccess.DsAdapterCommands
import com.devin.opengameaccess.DsGameSession
import com.devin.opengameaccess.DsKeys
import com.devin.opengameaccess.MesenAdapterCommands
import com.devin.opengameaccess.MesenGameSession
import com.devin.opengameaccess.MesenKeys
import com.devin.opengameaccess.ControllerInput
import com.devin.opengameaccess.TouchControls
import com.devin.opengameaccess.GbGameSession
import com.devin.opengameaccess.GbKeys
import com.devin.opengameaccess.GenesisGameSession
import com.devin.opengameaccess.GenesisKeys
import com.devin.opengameaccess.N64GameSession
import com.devin.opengameaccess.N64Keys
import com.devin.opengameaccess.Ps1AdapterCommands
import com.devin.opengameaccess.Ps1GameSession
import com.devin.opengameaccess.Ps1Keys
import com.devin.opengameaccess.Ps2GameSession
import com.devin.opengameaccess.Ps2Keys
import com.devin.opengameaccess.PspAdapterCommands
import com.devin.opengameaccess.PspGameSession
import com.devin.opengameaccess.PspKeys
import com.devin.opengameaccess.SeparatorActions
import com.devin.opengameaccess.rememberDsFrameClock
import com.devin.opengameaccess.rememberMesenFrameClock
import com.devin.opengameaccess.rememberFrameClock
import com.devin.opengameaccess.rememberGenesisFrameClock
import com.devin.opengameaccess.rememberPs1FrameClock
import com.devin.opengameaccess.rememberPs2FrameClock
import com.devin.opengameaccess.rememberPspFrameClock
import me.magnum.melonds.accessibility.SystemRegistry

/**
 * The launcher, mirroring the iOS RootView.
 *
 * ⛔ PARITY IS THE POINT, AND THE GROUPING IS THE USEFUL PART. iOS regroups the
 * controls by WHAT THE PLAYER IS DOING rather than by which keys exist, because a
 * flat grid of fifteen buttons makes every one equally far away when you navigate
 * by swipe. Each group is a labelled container so a screen reader announces the
 * group name on entry. That shape is reproduced here, with `heading()` on each
 * group label so the groups are reachable by heading navigation as well.
 *
 * ⛔ WHY THIS REPLACED A WEBVIEW. The launcher was `assets/index.html` in a WebView,
 * which was a SECOND TextToSpeech client (its status line used QUEUE_FLUSH and cut
 * the reader off mid-sentence), and whose `setAnnouncementView` hand-off the old
 * Activity never made -- so the screen reader and TTS fought over one output.
 */
@Composable
fun LauncherScreen(
    session: GbGameSession,
    dsLoadRequest: AdapterGameInfo?,
    onDsLoadRequestConsumed: () -> Unit,
    showPicture: Boolean,
    touchControlsEnabled: Boolean = false,
    onOpenTouchOptions: () -> Unit = {},
    announce: (String, Boolean) -> Unit,
    announceControl: (String) -> Unit,
    onOpenSettings: () -> Unit,
    onOpenGames: () -> Unit,
    pendingRom: Uri?,
    onPendingRomHandled: () -> Unit,
    modifier: Modifier = Modifier,
) {
    val context = LocalContext.current

    // ⛔ CAPABILITY IS ASKED, NEVER ASSUMED. The page once hardcoded "not compiled
    // into this test build" and kept saying it for weeks after the core landed.
    // Asked PER CORE since stage 3: the two cores share one build but not one
    // fate (a build can carry the GB host without the PSP subset).
    val gbAvailable = remember { GbGameSession.coreAvailable(context) }
    val pspAvailable = remember { PspGameSession.coreAvailable(context) }
    val dsAvailable = remember { DsGameSession.coreAvailable(context) }
    val mesenAvailable = remember { MesenGameSession.coreAvailable(context) }
    val genesisAvailable = remember { GenesisGameSession.coreAvailable(context) }
    val ps1Available = remember { Ps1GameSession.coreAvailable(context) }
    val ps2Available = remember { Ps2GameSession.coreAvailable(context) }
    val n64Available = remember { N64GameSession.coreAvailable(context) }
    val available = gbAvailable || pspAvailable || dsAvailable || mesenAvailable || genesisAvailable || ps1Available || ps2Available || n64Available

    fun isSystemCoreAvailable(sysId: Int): Boolean = when (sysId) {
        SystemRegistry.SYS_GB, SystemRegistry.SYS_GBA -> gbAvailable
        SystemRegistry.SYS_PSP -> pspAvailable
        SystemRegistry.SYS_DS -> dsAvailable
        SystemRegistry.SYS_NES, SystemRegistry.SYS_SNES -> mesenAvailable
        SystemRegistry.SYS_GENESIS -> genesisAvailable
        SystemRegistry.SYS_PS1 -> ps1Available
        SystemRegistry.SYS_PS2 -> ps2Available
        SystemRegistry.SYS_N64 -> n64Available
        else -> false
    }

    var pickedUri by remember { mutableStateOf<Uri?>(null) }
    var pickedName by remember { mutableStateOf("") }
    // The console Core/systems.cpp (via SystemRegistry) resolved for pickedUri,
    // or SYS_UNKNOWN when nothing playable is selected. Replaces the seven
    // overlapping pickedIs* flags and stops unrecognised files from falling
    // through to Game Boy.
    var pickedSystemId by remember { mutableStateOf(SystemRegistry.SYS_UNKNOWN) }
    // ⛔ SEEDED FROM THE SESSIONS, NOT FROM FALSE. This screen leaves the
    // composition entirely when Settings or the games list opens, while
    // the session objects (singletons) keep the game running. Starting
    // these flags at false would resurrect the launcher as an idle
    // screen over a live game — control groups gone, and the Back
    // handlers below disabled, so the next Back would exit the Activity
    // instead of quitting the game. The sessions are the source of
    // truth; the flags below only track what THIS screen started.
    var running by remember { mutableStateOf(GbGameSession.isRunning) }
    var pspRunning by remember { mutableStateOf(PspGameSession.isRunning) }
    // ⛔ THE DS FLAG IS NOT EVEN LOCAL: it is read from the session on
    // every composition (DsGameSession's running state is Compose-
    // observable), so a session that ends ITSELF — a frame failure
    // stops it — takes its controls and its frame clock down with it,
    // instead of leaving a live-looking screen over a dead core that
    // only navigation would ever correct, in the wrong direction.
    val dsRunning = DsGameSession.isRunning
    // The Mesen flag is read from its session the same way, for the
    // same reason: a session that ends itself takes its controls down
    // with it.
    val mesenRunning = MesenGameSession.isRunning
    // The Genesis flag is read from its session the same way, for the
    // same reason (see the DS note above).
    val genesisRunning = GenesisGameSession.isRunning
    // The PlayStation flag, read from its session for the same reason.
    val ps1Running = Ps1GameSession.isRunning
    // The PlayStation 2 flag, read from its session for the same reason.
    val ps2Running = Ps2GameSession.isRunning
    // The Nintendo 64 flag, read from its session for the same reason
    // (a frame failure on its worker thread ends the session itself).
    val n64Running = N64GameSession.isRunning
    var starting by remember { mutableStateOf(false) }
    var status by remember { mutableStateOf("") }
    var problem by remember { mutableStateOf("") }
    var liveMode by remember { mutableStateOf(LiveRegionMode.Polite) }

    // One running flag for the parts of the screen that only care THAT a
    // game is up (the header, the status line); the control groups below
    // still branch on which session it is.
    val anyRunning = running || pspRunning || dsRunning || mesenRunning || genesisRunning || ps1Running || ps2Running || n64Running

    // The touch pads' per-game movement mapping: the left pad drives the
    // D-pad or the analog stick per the foundation card's hook (Dissidia's
    // D-pad is camera, so it gets the stick). Resolved when a game starts or
    // stops so a mapping change follows the running title.
    val touchMovementInput = remember(touchControlsEnabled, anyRunning) {
        TouchControls.movementInput(
            context,
            TouchControls.currentAdapterId(),
            TouchControls.currentSystemId(),
        )
    }

    // The separator strip's width preset (Settings > Touch controls), read
    // while the overlay is composed so a preset change follows the game.
    val touchSeparatorWidth = remember(touchControlsEnabled, anyRunning) {
        TouchControls.separatorWidth(context)
    }

    // The frame clocks: one emulated frame per Compose frame while a
    // game runs, one clock per session. iOS drives its frames from a
    // CADisplayLink the session starts in start() (GameSession's
    // startDisplayLink); the Android shape composes the clock beside
    // the session instead, which is what the PSP clock has always done
    // here. The GB clock joins it (parity stage 3): without it
    // GbGameSession.runFrame was never called, so the GB reader's
    // per-frame resume never ran and frame-driven reader lines could
    // not happen — only load-time and hotkey-driven speech could.
    // Both clocks are composed HERE at the screen's top level —
    // outside the game picture's switch gate, so turning the picture
    // off never stops a game advancing.
    rememberPspFrameClock(pspRunning)
    rememberFrameClock(running)

    // ⛔ BACK IN A SESSION IS QUIT, NEVER AN EXIT (input parity, stage 1).
    // iOS leaves a game through an explicit Quit with a VoiceOver escape
    // action; the Android system Back is the same gesture wearing system
    // clothes, so it performs the same leave-game flow the Quit buttons
    // below perform — session stop, flag cleared, launcher state back —
    // instead of Android's default, which finished the whole Activity
    // mid-game. The two handlers are mutually exclusive (a GB and a PSP
    // session never run at once). MainActivity's handler covers the
    // Settings / games-list level; at the idle launcher nothing here is
    // enabled, so Back still leaves the app from the front door.
    BackHandler(enabled = running) {
        session.stop()
        running = false
    }
    BackHandler(enabled = pspRunning) {
        PspGameSession.stop()
        pspRunning = false
    }
    // The DS session joins the Back chain with the DS stage's merge:
    // without it, Back during a DS game fell through every handler to
    // the system default and finished the Activity mid-game — the
    // exact failure stage 1 fixed for the other two sessions. No
    // local flag to clear: the controls read the session directly.
    BackHandler(enabled = dsRunning) {
        DsGameSession.stop()
    }
    // The Mesen session joins the Back chain with this stage: Back
    // during a NES or SNES game quits the game, the same flow the
    // Quit button below performs — never the Activity default.
    BackHandler(enabled = mesenRunning) {
        MesenGameSession.stop()
    }
    // The Genesis session joins the Back chain the same way: Back
    // during a Genesis game quits the game (the session's stop
    // flushes the battery save on the way down), never the Activity.
    BackHandler(enabled = genesisRunning) {
        GenesisGameSession.stop()
    }
    // The PlayStation session joins it too: Back quits the game (the
    // session's stop writes the memory card on the way down).
    BackHandler(enabled = ps1Running) {
        Ps1GameSession.stop()
    }
    // The PlayStation 2 session joins it too: Back quits the game.
    BackHandler(enabled = ps2Running) {
        Ps2GameSession.stop()
    }
    // And the Nintendo 64 session: Back quits the game (the session's
    // stop writes the battery save on the way down).
    BackHandler(enabled = n64Running) {
        N64GameSession.stop()
    }

    // ⛔ CONTROLLER CONNECT / DISCONNECT IS SPOKEN (input parity, stage 1).
    // iOS publishes the connected controller's name and the player hears
    // the change; here the name lives on ControllerInput (Compose state,
    // written by its InputManager listener) and this effect turns a
    // CHANGE into a status line — which is the launcher's voice, live
    // region and bridge fallback both. The remembered previous value
    // starts at whatever is already connected, so a pad paired before
    // the app opened is not "announced" at first composition; a pad
    // that arrives or leaves mid-session is.
    val controllerName = ControllerInput.connectedName
    val controllerConnected = controllerName != null
    var previousControllerName by remember { mutableStateOf(controllerName) }

    // The DS frame clock, the PSP one's twin.
    rememberDsFrameClock(dsRunning)

    // The Mesen frame clock, paced to the NTSC consoles it drives.
    rememberMesenFrameClock(mesenRunning)
    // The Genesis frame clock, paced to the console like the others.
    rememberGenesisFrameClock(genesisRunning)
    // The PlayStation frame clock, paced to the console (59.94 Hz).
    rememberPs1FrameClock(ps1Running)
    // The PlayStation 2 frame clock, paced to the console like it.
    rememberPs2FrameClock(ps2Running)
    // No Nintendo 64 frame clock here: its frames run on the session's
    // own thread (see N64GameSession), too slow for the main thread.

    fun say(message: String, interrupt: Boolean = false) {
        status = message
        liveMode = if (interrupt) LiveRegionMode.Assertive else LiveRegionMode.Polite
        announce(message, interrupt)
    }

    // Repeat-walk refusals ("Nothing to repeat." and kin) are spoken
    // through the bridge's control channel, NOT through say(): a
    // refusal is feedback about the spoken history, and if it were
    // recorded into that history it would stand the walk back on the
    // newest line and leave the refusal itself in the reading log
    // (see AccessibilitySpeech.speakControl). The status line still
    // carries the line, the same fallback every say() keeps.
    fun sayControl(message: String) {
        status = message
        liveMode = LiveRegionMode.Assertive
        announceControl(message)
    }

    // A picked file becomes the pending game: the name the screen
    // shows, and which session it belongs to. Shared by the Select
    // Game picker below and by a library page's Load button (the
    // pendingRom hand-off further down): one routing, one set of
    // spoken answers, whichever door the file came through.
    fun acceptPickedRom(uri: Uri) {
        pickedUri = uri
        // The provider's display name, not the URI's last segment:
        // an opaque SAF id (msf:42) carries no extension to route
        // by, so a PSP image behind one would fall through to the
        // GB session and be refused there.
        pickedName = displayName(context, uri)
        problem = ""
        // Routing asks the shared C++ system registry (Core/systems.cpp via
        // SystemRegistry) after BIOS checks and disc-header sniffing, so
        // Android and iOS agree on every console and refuse unrecognised files
        // honestly instead of falling through to Game Boy.
        val extension = pickedName.substringAfterLast('.', "").lowercase()
        // ⛔ A PLAYSTATION BIOS IS NOT A GAME. Picked through the same
        // picker (scph5501.bin and its kin), it is kept for every later
        // PlayStation disc, said aloud, and never becomes the pending
        // game -- checked before routing, because Genesis claims .bin.
        if (Ps2GameSession.isBiosName(pickedName)) {
            pickedUri = null
            pickedSystemId = SystemRegistry.SYS_UNKNOWN
            say(Ps2GameSession.importBios(context, uri, pickedName))
            pickedName = ""
            return
        }
        if (Ps1GameSession.isBiosName(pickedName)) {
            pickedUri = null
            pickedSystemId = SystemRegistry.SYS_UNKNOWN
            say(Ps1GameSession.importBios(context, uri, pickedName))
            pickedName = ""
            return
        }
        // ⛔ A SHARED NAME IS READ, NOT TRUSTED (Core/systems.cpp's rule).
        // A .iso/.pbp is the PSP's by name and a .bin the Genesis's, but a
        // PlayStation or PlayStation 2 disc saved under one of them is
        // identified by its first bytes before the by-name registry lookup.
        val sniffedPs1 = (ps1Available && Ps1GameSession.isPs1Disc(context, uri, extension))
        val sniffedPs2 = !sniffedPs1 && ps2Available && Ps2GameSession.isPs2Disc(context, uri, extension)
        val sysId = when {
            sniffedPs1 -> SystemRegistry.SYS_PS1
            sniffedPs2 -> SystemRegistry.SYS_PS2
            else -> SystemRegistry.systemIdForExtension(extension)
        }
        // ⛔ NEVER DEFAULT AN UNRECOGNISED FILE TO GAME BOY. Ask Core/systems.cpp
        // for the honest refusal (names the console when known, or the extension
        // otherwise) and clear the pending pick.
        if (sysId == SystemRegistry.SYS_UNKNOWN || !SystemRegistry.isRunnable(sysId)) {
            pickedUri = null
            pickedSystemId = SystemRegistry.SYS_UNKNOWN
            say(SystemRegistry.unsupportedReason(pickedName))
            return
        }
        pickedSystemId = sysId
        if (!isSystemCoreAvailable(sysId)) {
            val consoleName = SystemRegistry.systemName(sysId)
            say("$pickedName selected. That is a $consoleName game, and this build has no $consoleName core.")
            return
        }
        when (sysId) {
            SystemRegistry.SYS_PS1 -> say("$pickedName selected. That is a PlayStation disc. Press Start Game.")
            SystemRegistry.SYS_PS2 -> say("$pickedName selected. That is a PlayStation 2 disc. Press Start Game.")
            else -> say("$pickedName selected. Press Start Game.")
        }
    }

    // The speaking half of the controller watch above (kept below say's
    // declaration — a local fun is only visible from where it is
    // declared, and the compiler enforces it).
    LaunchedEffect(controllerName) {
        val previous = previousControllerName
        previousControllerName = controllerName
        if (previous == controllerName) return@LaunchedEffect
        // ⛔ A CONNECTED CONTROLLER HIDES THE TOUCH CONTROLS, SO SAY IT.
        // The overlay only composes while the switch is on, a game runs and
        // no physical controller is connected. Hiding it silently left a
        // blind player with a switch that is on and no way to tell why
        // nothing appeared; the connection line now names the consequence.
        val hidesTouch = touchControlsEnabled && anyRunning
        if (controllerName != null) {
            say(
                if (hidesTouch) "Controller connected: $controllerName. Touch controls hidden."
                else "Controller connected: $controllerName"
            )
        } else {
            say(
                if (hidesTouch) "Controller disconnected. Touch controls shown."
                else "Controller disconnected."
            )
        }
    }

    // ⛔ THE MAGIC-TAP EQUIVALENT (input parity, stage 1). On iOS a
    // VoiceOver magic tap on the game screen asks the reader where the
    // player is (GameSession.performMagicTap, answered only by readers
    // that support it). TalkBack has no magic tap, so the game-screen
    // element below carries the same query as a custom action. It asks
    // exactly what the on-screen routes ask: on PSP the adapter's Where
    // am I, with the reader group's own refusal lines; on Game Boy the
    // script hotkey this screen's own Where am I button taps. A game
    // whose reader does not answer it says so, in the controller
    // layer's line, rather than the action going silent.
    fun whereAmI() {
        when {
            pspRunning -> {
                val commands = AdapterLibraryData.games
                    .firstOrNull { it.id == PspGameSession.adapterId }?.commands
                    ?: emptyList()
                if (PspAdapterCommands.WHERE_AM_I in commands) {
                    if (!PspGameSession.sendAdapterCommand(PspAdapterCommands.WHERE_AM_I)) {
                        say(
                            if (PspGameSession.adapterName.isNotEmpty()) {
                                "Not ready yet."
                            } else {
                                "No reader."
                            }
                        )
                    }
                } else {
                    say("No reader command there for this game.")
                }
            }
            mesenRunning -> {
                val commands = AdapterLibraryData.games
                    .firstOrNull { it.id == MesenGameSession.adapterId }?.commands
                    ?: emptyList()
                if (MesenAdapterCommands.WHERE_AM_I in commands) {
                    if (!MesenGameSession.sendAdapterCommand(MesenAdapterCommands.WHERE_AM_I)) {
                        say(
                            if (MesenGameSession.adapterName.isNotEmpty()) {
                                "Not ready yet."
                            } else {
                                "No reader."
                            }
                        )
                    }
                } else {
                    say("No reader command there for this game.")
                }
            }
            running -> session.tapHotkey('E')
            genesisRunning -> {
                // No Genesis reader exists to answer the query; the
                // controller layer's honest line, said rather than
                // the action going silent.
                say("No reader command there for this game.")
            }
            ps1Running -> {
                val commands = AdapterLibraryData.games
                    .firstOrNull { it.id == Ps1GameSession.adapterId }?.commands
                    ?: emptyList()
                if (Ps1AdapterCommands.WHERE_AM_I in commands) {
                    if (!Ps1GameSession.sendAdapterCommand(Ps1AdapterCommands.WHERE_AM_I)) {
                        say(
                            if (Ps1GameSession.adapterName.isNotEmpty()) {
                                "Not ready yet."
                            } else {
                                "No reader."
                            }
                        )
                    }
                } else {
                    say("No reader command there for this game.")
                }
            }
            ps2Running -> {
                // Nor a PlayStation 2 reader: the same honest line.
                say("No reader command there for this game.")
            }
            n64Running -> {
                // Nor a Nintendo 64 reader yet: the same honest line.
                say("No reader command there for this game.")
            }
            else -> Unit
        }
    }

    val pickRom = rememberLauncherForActivityResult(
        ActivityResultContracts.OpenDocument()
    ) { uri: Uri? ->
        if (uri == null) {
            // A cancel is SPOKEN rather than left silent, the same contract the
            // WebView page had.
            say("No game selected.")
            return@rememberLauncherForActivityResult
        }
        acceptPickedRom(uri)
    }

    // A DS library page's Load button (the DS half of the parity
    // program's Stage 2 load flow): the page named the game, so open
    // the picker for its ROM. The pick routes by extension like any
    // other, which lands a .nds file in the DS session. The request is
    // consumed the moment it is seen — it is a doorbell, not state.
    LaunchedEffect(dsLoadRequest) {
        val request = dsLoadRequest ?: return@LaunchedEffect
        onDsLoadRequestConsumed()
        say("Choose the game file for ${request.name}.")
        pickRom.launch(arrayOf("*/*"))
    }

    // ⛔ A CUE SHEET'S TRACKS NEED THEIR FOLDER. The game picker grants
    // the one file picked; a .cue, .m3u or .ccd names others beside it.
    // When the session reports that (Ps1GameSession.needsFolder), the
    // player is asked for the folder once; the grant is kept, so every
    // later disc in it starts without asking, and the start runs again.
    var ps1RetryAfterFolder by remember { mutableStateOf(false) }
    val pickPs1Folder = rememberLauncherForActivityResult(
        ActivityResultContracts.OpenDocumentTree()
    ) { tree: Uri? ->
        if (tree == null) {
            say("No folder chosen. That disc needs the files it lists.")
            return@rememberLauncherForActivityResult
        }
        if (!Ps1GameSession.rememberFolder(context, tree)) {
            say("That folder could not be opened.")
            return@rememberLauncherForActivityResult
        }
        ps1RetryAfterFolder = true
    }

    // Start the pending game: the Start Game button's whole behaviour,
    // extracted so a game loaded from its own library page starts
    // exactly the way a game picked here starts — same routing, same
    // spoken lines. The availability guards below duplicate the Start
    // button's enabled state because the hand-off calls this directly;
    // on the button's own path they can never fire (the button is
    // disabled in those states), so nothing about it changes.
    fun startPickedGame() {
        val uri = pickedUri
        if (uri == null) {
            say("Select a game first.")
            return
        }
        if (starting) {
            // A load is already in flight (its button is disabled for
            // the same reason); the session's generation counter would
            // supersede it, but the in-flight load's own spoken result
            // is the answer the player is waiting for.
            return
        }
        val activity = context as? Activity
        if (activity == null) {
            say("That game could not be started.")
            return
        }
        if (pickedSystemId == SystemRegistry.SYS_NES || pickedSystemId == SystemRegistry.SYS_SNES) {
            if (!mesenAvailable) {
                // acceptPickedRom already said this at pick time.
                return
            }
            // ⛔ ASYNCHRONOUS, LIKE THE DS START BELOW: the resolver
            // may copy a large ROM and the host's load parses it, so
            // Start says so and the session calls back; `starting`
            // keeps a second press from racing the first load. No
            // flag is set on success: the session's own running state
            // (read directly, see the declarations) brings the Mesen
            // controls up.
            starting = true
            say("Loading $pickedName.")
            MesenGameSession.start(activity, uri) { error ->
                starting = false
                if (error != null) {
                    problem = error
                    say(
                        "That game could not be started. $error",
                        interrupt = true,
                    )
                } else {
                    problem = ""
                    say("Game started.")
                }
            }
            return
        }
        if (pickedSystemId == SystemRegistry.SYS_DS) {
            if (!dsAvailable) {
                // acceptPickedRom already said this at pick time.
                return
            }
            // ⛔ ASYNCHRONOUS, LIKE THE PSP START BELOW: a DS ROM can
            // take a while to copy and load, so Start says so and the
            // session calls back; `starting` keeps a second press from
            // racing the first load. No flag is set on success: the
            // session's own running state (read directly, see the
            // declarations) brings the DS controls up.
            starting = true
            say(
                "Loading $pickedName. A large DS game can " +
                    "take a while to copy."
            )
            DsGameSession.start(activity, uri) { error ->
                starting = false
                if (error != null) {
                    problem = error
                    say(
                        "That game could not be started. $error",
                        interrupt = true,
                    )
                } else {
                    problem = ""
                    say("Game started.")
                }
            }
            return
        }
        if (pickedSystemId == SystemRegistry.SYS_N64) {
            if (!n64Available) {
                // acceptPickedRom already said this at pick time.
                return
            }
            // Asynchronous, like the PlayStation start below: the
            // resolver may copy the cartridge first, so Start says so
            // and the session calls back.
            starting = true
            say("Loading $pickedName.")
            N64GameSession.start(activity, uri) { error ->
                starting = false
                if (error != null) {
                    problem = error
                    say(
                        "That game could not be started. $error",
                        interrupt = true,
                    )
                } else {
                    problem = ""
                    say("Game started. Nintendo 64 games run slowly on most phones for now.")
                }
            }
            return
        }
        if (pickedSystemId == SystemRegistry.SYS_PS1) {
            if (!ps1Available) {
                // acceptPickedRom already said this at pick time.
                return
            }
            // Asynchronous, like the Genesis start below: the resolver
            // may copy the disc image first, which takes a while for a
            // whole .chd, so Start says so and the session calls back.
            starting = true
            say("Loading $pickedName. A disc image can take a while to copy.")
            Ps1GameSession.start(activity, uri) { error ->
                starting = false
                if (error != null && Ps1GameSession.needsFolder) {
                    problem = error
                    say(error, interrupt = true)
                    pickPs1Folder.launch(null)
                } else if (error != null) {
                    problem = error
                    say(
                        "That game could not be started. $error",
                        interrupt = true,
                    )
                } else {
                    problem = ""
                    say("Game started.")
                }
            }
            return
        }
        if (pickedSystemId == SystemRegistry.SYS_PS2) {
            if (!ps2Available) {
                // acceptPickedRom already said this at pick time.
                return
            }
            // Asynchronous, like the PlayStation start above: the
            // resolver may copy the disc image first, which takes a
            // while for a whole DVD, so Start says so and the session
            // calls back.
            starting = true
            say("Loading $pickedName. A disc image can take a while to copy.")
            Ps2GameSession.start(activity, uri) { error ->
                starting = false
                if (error != null) {
                    problem = error
                    say(
                        "That game could not be started. $error",
                        interrupt = true,
                    )
                } else {
                    problem = ""
                    say("Game started.")
                }
            }
            return
        }
        if (pickedSystemId == SystemRegistry.SYS_GENESIS) {
            if (!genesisAvailable) {
                // acceptPickedRom already said this at pick time.
                return
            }
            // ⛔ ASYNCHRONOUS, LIKE THE DS START ABOVE: the resolver
            // may have to copy the cartridge before the load can parse
            // it, so Start says so and the session calls back;
            // `starting` keeps a second press from racing the first
            // load. No flag is set on success: the session's own
            // running state (read directly, see the declarations)
            // brings the Genesis controls up.
            starting = true
            say("Loading $pickedName.")
            GenesisGameSession.start(activity, uri) { error ->
                starting = false
                if (error != null) {
                    problem = error
                    say(
                        "That game could not be started. $error",
                        interrupt = true,
                    )
                } else {
                    problem = ""
                    say("Game started.")
                }
            }
            return
        }
        if (pickedSystemId == SystemRegistry.SYS_PSP) {
            if (!pspAvailable) {
                // acceptPickedRom already said this at pick time.
                return
            }
            // ⛔ ASYNCHRONOUS, UNLIKE THE GB START BELOW. A disc image
            // can take a while to copy and load (PspGameSession's doc
            // has the numbers), so Start says so and the session calls
            // back; `starting` keeps a second press from racing the
            // first load.
            starting = true
            say(
                "Loading $pickedName. PSP games are large, " +
                    "so this can take a while."
            )
            PspGameSession.start(activity, uri) { error ->
                starting = false
                if (error != null) {
                    problem = error
                    say(
                        "That game could not be started. $error",
                        interrupt = true,
                    )
                } else {
                    pspRunning = true
                    problem = ""
                    say("Game started.")
                }
            }
            return
        }
        if (pickedSystemId == SystemRegistry.SYS_GB || pickedSystemId == SystemRegistry.SYS_GBA) {
            if (!gbAvailable) {
                say("That is a Game Boy game, and this build has no Game Boy core.")
                return
            }
            val error = session.start(activity, uri)
            if (error != null) {
                problem = error
                say("That game could not be started. $error", interrupt = true)
                return
            }
            running = true
            problem = ""
            say(
                "Game started. The reader will speak one startup line, " +
                    "then only game content."
            )
            return
        }
        say(SystemRegistry.unsupportedReason(pickedName))
    }

    // ⛔ A LIBRARY PAGE'S LOAD LANDS HERE. The game page's Load button
    // opens its own console-filtered picker; a pick is handed up to
    // the Activity (pendingRom) and the games screen closes, which
    // composes this screen with the hand-off waiting. It is consumed
    // once, then run through the SAME accept + start path as a file
    // picked here — so the routing, the core checks and the spoken
    // answers are this screen's own, and a game started from its page
    // is indistinguishable from one started from this screen. While a
    // game is already running the pick only becomes the pending
    // selection (the player quits first, as on iOS, where the library
    // sits behind the running game too); idle, it starts at once —
    // that is the page's whole promise.
    LaunchedEffect(pendingRom) {
        val uri = pendingRom ?: return@LaunchedEffect
        onPendingRomHandled()
        acceptPickedRom(uri)
        // ⛔ THE START DECISION ASKS THE SESSIONS, NOT THIS SCREEN'S
        // FLAGS. The flags are seeded from the sessions at first
        // composition, but the hand-off is consumed in that same
        // first composition; the sessions are the source of truth, so
        // a pick handed up while a game runs can never start a second
        // session over the live one — it stays the pending selection
        // until the player quits, exactly as the comment above says.
        if (!GbGameSession.isRunning && !PspGameSession.isRunning && !DsGameSession.isRunning && !MesenGameSession.isRunning && !GenesisGameSession.isRunning && !Ps1GameSession.isRunning && !Ps2GameSession.isRunning && !N64GameSession.isRunning) {
            startPickedGame()
        }
    }

    // The status line, said once when the screen comes up. iOS's StatusBar is read
    // first on focus and always reflects state. Returning from Settings
    // or the games list mid-game recomposes this screen; the ready line
    // is for the idle launcher only, never spoken over a running game.
    remember(available) {
        if (GbGameSession.isRunning || PspGameSession.isRunning || DsGameSession.isRunning || MesenGameSession.isRunning || GenesisGameSession.isRunning || Ps1GameSession.isRunning || Ps2GameSession.isRunning || N64GameSession.isRunning) {
            // A game is already running (see the seeded flags above).
        } else if (available) {
            say("Open Game Access ready. Press Select Game to choose a game.", interrupt = true)
        } else {
            say(
                "This build has no game core compiled in, so games cannot be loaded.",
                interrupt = true,
            )
        }
        true
    }

    // The folder picker's answer (above): the grant is kept, so start the
    // same disc again now that its tracks can be copied.
    LaunchedEffect(ps1RetryAfterFolder) {
        if (!ps1RetryAfterFolder) return@LaunchedEffect
        ps1RetryAfterFolder = false
        say("Folder saved. Loading the disc again.")
        startPickedGame()
    }

    val extensions = remember(available) {
        val parts = LinkedHashSet<String>()
        fun addSystemExts(sysId: Int, fallback: () -> Collection<String>) {
            val fromRegistry = SystemRegistry.extensionsForSystem(sysId)
            if (fromRegistry.isNotEmpty()) {
                parts += fromRegistry
            } else {
                parts += fallback()
            }
        }
        if (gbAvailable) {
            val fromRegistry = SystemRegistry.extensionsForSystem(SystemRegistry.SYS_GB) +
                SystemRegistry.extensionsForSystem(SystemRegistry.SYS_GBA)
            if (fromRegistry.isNotEmpty()) {
                parts += fromRegistry
            } else {
                parts += GbGameSession.romExtensions()
            }
        }
        if (pspAvailable) addSystemExts(SystemRegistry.SYS_PSP) { PspGameSession.romExtensions() }
        if (dsAvailable) addSystemExts(SystemRegistry.SYS_DS) { DsGameSession.romExtensions() }
        if (mesenAvailable) {
            val fromRegistry = SystemRegistry.extensionsForSystem(SystemRegistry.SYS_NES) +
                SystemRegistry.extensionsForSystem(SystemRegistry.SYS_SNES)
            if (fromRegistry.isNotEmpty()) {
                parts += fromRegistry
            } else {
                parts += MesenGameSession.romExtensions()
            }
        }
        if (genesisAvailable) addSystemExts(SystemRegistry.SYS_GENESIS) { GenesisGameSession.romExtensions() }
        if (ps1Available) addSystemExts(SystemRegistry.SYS_PS1) { Ps1GameSession.romExtensions() }
        if (ps2Available) addSystemExts(SystemRegistry.SYS_PS2) { Ps2GameSession.romExtensions() }
        if (n64Available) addSystemExts(SystemRegistry.SYS_N64) { N64GameSession.romExtensions() }
        if (parts.isEmpty()) {
            "Game Boy, Game Boy Color, Game Boy Advance, PSP, Nintendo DS, " +
                "Nintendo Entertainment System, Super Nintendo, Sega Genesis, PlayStation, PlayStation 2, Nintendo 64"
        } else {
            parts.joinToString(", ") { it.uppercase() }
        }
    }

    // What the status line says about the session, in iOS's shape: an honest
    // one-liner rather than a restatement of the last announcement.
    val statusLine = when {
        anyRunning && pickedName.isNotEmpty() -> "Playing $pickedName"
        pickedUri != null && pickedName.isNotEmpty() -> "Ready: $pickedName"
        problem.isNotEmpty() -> "Problem: $problem"
        else -> "No game loaded"
    }

    // The touch overlay's separator status line (cards 2–4 will add the
    // latch state beside this). It names the movement input the left pad
    // is mapped to for the running game.
    val touchStatus = if (anyRunning) {
        val mapping = TouchControls.movementInput(
            context,
            TouchControls.currentAdapterId(),
            TouchControls.currentSystemId(),
        )
        "Movement: " + if (mapping == TouchControls.MovementInput.ANALOG) "analog." else "D-pad."
    } else {
        ""
    }

    // The current adapter's separator actions (Devin, 2026-12-25): asked of
    // the shell's registration surface by the running adapter's id, so no
    // adapter-specific action is named here. An adapter with no provider
    // returns an empty list and the strip keeps only its default double-tap.
    val separatorActions = if (anyRunning) {
        SeparatorActions.actionsFor(TouchControls.currentAdapterId())
    } else {
        emptyList()
    }

    Box(modifier = modifier.fillMaxSize()) {
    Column(
        modifier = Modifier
            .fillMaxSize()
            .verticalScroll(rememberScrollState()),
    ) {
        // The game screen. ⛔ ONE LABELLED ELEMENT, NOT A STOP PER PIXEL -- iOS
        // deliberately makes its screen a single element with a value describing
        // state, because the picture is described by the reader, and making it
        // focusable per-detail just adds stops to every swipe.
        Text(
            text = if (anyRunning) "Game screen" else "Choose a game to begin",
            fontSize = 14.sp,
            color = MaterialTheme.colors.onSurface.copy(alpha = 0.7f),
            modifier = Modifier
                .fillMaxWidth()
                .padding(horizontal = 24.dp, vertical = 12.dp)
                .semantics {
                    contentDescription = "Game screen. $statusLine" +
                        when {
                            touchControlsEnabled && anyRunning && controllerConnected ->
                                " Touch controls hidden while a controller is connected."
                            touchControlsEnabled && anyRunning ->
                                " Touch controls on."
                            touchControlsEnabled ->
                                " Touch controls on, shown once a game starts."
                            else -> ""
                        }
                    // The magic-tap equivalent (see whereAmI above):
                    // offered only while a game runs, as on iOS, where
                    // the gesture exists only on the game screen.
                    if (anyRunning) {
                        customActions = listOf(
                            CustomAccessibilityAction(label = "Where am I") {
                                whereAmI()
                                true
                            },
                        )
                    }
                },
        )

        // The status line: a live region, so the running screen reader announces it
        // (see the note in MainActivity about who owns the voice).
        Text(
            text = statusLine,
            fontSize = 14.sp,
            color = MaterialTheme.colors.onSurface.copy(alpha = 0.7f),
            modifier = Modifier
                .fillMaxWidth()
                .padding(horizontal = 24.dp, vertical = 4.dp)
                .semantics {
                    liveRegion = liveMode
                    contentDescription = statusLine
                },
        )

        // The transient line: the last thing say() was given. The status
        // line above only ever shows the derived session state, so a
        // one-off message (a controller connecting at the idle launcher,
        // where MainActivity's bridge fallback stays silent because no
        // session is running) would otherwise be written to state and
        // never heard. This region observes that state, so the message
        // is announced when it lands.
        if (status.isNotEmpty()) {
            Text(
                text = status,
                fontSize = 14.sp,
                color = MaterialTheme.colors.onSurface.copy(alpha = 0.7f),
                modifier = Modifier
                    .fillMaxWidth()
                    .padding(horizontal = 24.dp, vertical = 4.dp)
                    .semantics {
                        liveRegion = liveMode
                        contentDescription = status
                    },
            )
        }

        // The game picture: iOS's FrameImage, sitting where its ScreenView
        // sits — under the screen's spoken description, above the controls.
        // ⛔ COMPOSED ONLY WHILE A GAME RUNS AND THE SWITCH IS ON. Off, the
        // composable does not exist, so no frame is ever copied: iOS keeps
        // the picture out of its frame path the same way when its switch is
        // off. The image itself is decorative (GamePicture says why); the
        // "Game screen" element above remains the one spoken stop.
        if (anyRunning && showPicture) {
            GamePicture(
                fetchFrame = {
                    if (N64GameSession.isRunning) {
                        N64GameSession.currentFrame()
                    } else if (Ps1GameSession.isRunning) {
                        Ps1GameSession.currentFrame()
                    } else if (Ps2GameSession.isRunning) {
                        Ps2GameSession.currentFrame()
                    } else if (GenesisGameSession.isRunning) {
                        GenesisGameSession.currentFrame()
                    } else if (PspGameSession.isRunning) {
                        PspGameSession.currentFrame()
                    } else if (MesenGameSession.isRunning) {
                        MesenGameSession.currentFrame()
                    } else {
                        GbGameSession.currentFrame()
                    }
                },
                modifier = Modifier.padding(horizontal = 24.dp, vertical = 8.dp),
            )
        }

        Column(
            modifier = Modifier.padding(24.dp),
            verticalArrangement = Arrangement.spacedBy(12.dp),
        ) {
            // Idle launcher furniture. ⛔ WHILE A GAME RUNS IT LEAVES THE
            // SCREEN: the running screen keeps its header, status, picture,
            // console controls and Quit. Settings stays reachable from the
            // touch separator's game options menu during play, and quitting
            // returns to the launcher where both buttons live.
            if (!anyRunning) {
                Text(
                    text = "Open Game Access",
                    fontSize = 28.sp,
                    fontWeight = FontWeight.Bold,
                    modifier = Modifier.semantics { heading() },
                )

                Text(
                    text = "Load a $extensions game. The reader speaks the game's own content.",
                    fontSize = 16.sp,
                    color = MaterialTheme.colors.onSurface.copy(alpha = 0.8f),
                )

                Button(
                    onClick = { onOpenSettings() },
                    modifier = Modifier.fillMaxWidth(),
                ) {
                    Text("Settings", fontSize = 18.sp)
                }

                // The library: every game that has a reader, with its notes.
                // Mirrors iOS, whose home screen IS this list (AdapterLibraryView);
                // here it sits one tap off the launcher because the launcher also
                // carries the running game's controls.
                Button(
                    onClick = { onOpenGames() },
                    modifier = Modifier.fillMaxWidth(),
                ) {
                    Text("Games with readers", fontSize = 18.sp)
                }

            }

            if (!running && !pspRunning && !dsRunning && !mesenRunning && !genesisRunning && !ps1Running && !ps2Running && !n64Running) {
                // Idle: pick, then start -- in the order they are needed.
                Button(
                    onClick = {
                        say("Choose a game.")
                        pickRom.launch(arrayOf("*/*"))
                    },
                    enabled = available,
                    modifier = Modifier.fillMaxWidth(),
                ) {
                    Text("Select Game", fontSize = 18.sp)
                }

                Button(
                    onClick = { startPickedGame() },
                    enabled = available && pickedUri != null && !starting &&
                        isSystemCoreAvailable(pickedSystemId),
                    modifier = Modifier.fillMaxWidth(),
                ) {
                    Text("Start Game", fontSize = 18.sp)
                }

                if (problem.isNotEmpty()) {
                    Text(
                        text = problem,
                        fontSize = 14.sp,
                        color = Color(0xFFFF6B6B),
                        modifier = Modifier.semantics { contentDescription = "Error: $problem" },
                    )
                }
            } else if (mesenRunning) {
                // Running a NES or SNES game: the pad the RUNNING
                // console actually has — the session's backend id
                // decides, not the picked file (a NES pad has no X/Y
                // and no shoulders; the SNES pad has both) — the
                // reader commands the running game's adapter supports,
                // speech controls, and, for SNES only, the whole-core
                // savestates the core implements (the NES core refuses
                // states out loud in the shared core itself, so it gets
                // no buttons that would lie). The on-screen pad hides
                // while a controller is connected, as on the other
                // sessions; the reader, speech, state and quit groups
                // stay.
                if (!controllerConnected) {
                    MesenDirectionalPad(MesenGameSession)
                    MesenActionButtons(MesenGameSession)
                    MesenSystemButtons(MesenGameSession)
                }
                MesenReaderGroup(MesenGameSession) { message -> say(message) }
                MesenSpeechGroup(MesenGameSession)
                if (MesenGameSession.backendId == "snes") {
                    MesenStateGroup(MesenGameSession) { message -> say(message) }
                }
                QuitMesenGame(MesenGameSession)
            } else if (dsRunning) {
                // Running a DS game: the pad the console actually has
                // (shoulders always, X/Y beside A/B), the reader
                // commands the running game's adapter supports, and —
                // for Pokémon Black/White only — the Lua script's own
                // hotkey groups, the full DS set iOS shows (path,
                // reading, speech), not the GB subset. The touch group
                // offers coarse taps in the bottom screen's own
                // coordinates; see DsGameSession's touch note for what
                // that honestly is and is not.
                if (!controllerConnected) {
                    DsDirectionalPad(DsGameSession)
                    DsActionButtons(DsGameSession)
                    DsSystemButtons(DsGameSession)
                }
                DsReaderGroup(DsGameSession) { message -> say(message) }
                if (DsGameSession.isPokemonGame) {
                    DsPathGroup(DsGameSession)
                    DsReadingGroup(DsGameSession)
                    DsScriptSpeechGroup(DsGameSession)
                } else {
                    DsSpeechGroup(DsGameSession)
                }
                DsTouchGroup(DsGameSession)
                DsStateGroup(DsGameSession) { message -> say(message) }
                QuitDsGame(DsGameSession)
            } else if (genesisRunning) {
                // Running a Genesis game: the pad (both layouts — the
                // core picks the 3-button or 6-button pad per game,
                // and a 3-button game simply never reads X/Y/Z/Mode),
                // the speech controls, the whole-core savestates, and
                // quit-with-save. NO reader group, deliberately:
                // Genesis has no reader in this build, so there are
                // no reader commands to offer (see GenesisGameSession).
                if (!controllerConnected) {
                    GenesisDirectionalPad(GenesisGameSession)
                    GenesisActionButtons(GenesisGameSession)
                    GenesisSystemButtons(GenesisGameSession)
                }
                GenesisSpeechGroup(GenesisGameSession, say = { message -> say(message) },
                    sayControl = { message -> sayControl(message) })
                GenesisStateGroup(GenesisGameSession) { message -> say(message) }
                QuitGenesisGame(GenesisGameSession, { message -> say(message) })
            } else if (ps1Running) {
                // Running a PlayStation game: the digital pad, the game's
                // reader commands (when its adapter exposes any), the
                // speech controls, the whole-core savestates and quit-with-save.
                if (!controllerConnected) {
                    Ps1DirectionalPad(Ps1GameSession)
                    Ps1ActionButtons(Ps1GameSession)
                    Ps1ShoulderButtons(Ps1GameSession)
                    Ps1SystemButtons(Ps1GameSession)
                }
                Ps1ReaderGroup(Ps1GameSession) { message -> say(message) }
                Ps1SpeechGroup(Ps1GameSession, sayControl = { message -> sayControl(message) })
                Ps1StateGroup(Ps1GameSession) { message -> say(message) }
                QuitPs1Game(Ps1GameSession, { message -> say(message) })
            } else if (ps2Running) {
                // Running a PlayStation 2 game: the DualShock 2 pad,
                // the speech controls, the whole-core savestates and
                // quit. NO reader group: PlayStation 2 has no reader
                // in this build (see Ps2GameSession).
                if (!controllerConnected) {
                    Ps2DirectionalPad(Ps2GameSession)
                    Ps2ActionButtons(Ps2GameSession)
                    Ps2ShoulderButtons(Ps2GameSession)
                    Ps2SystemButtons(Ps2GameSession)
                }
                Ps2SpeechGroup(Ps2GameSession, sayControl = { message -> sayControl(message) })
                Ps2StateGroup(Ps2GameSession) { message -> say(message) }
                QuitPs2Game(Ps2GameSession, { message -> say(message) })
            } else if (n64Running) {
                // Running a Nintendo 64 game: the stick, the d-pad, the
                // buttons, the speech controls, the whole-core
                // savestates and quit-with-save. NO reader group: the
                // Nintendo 64 has no reader in this build (see
                // N64GameSession).
                if (!controllerConnected) {
                    N64StickButtons(N64GameSession)
                    N64DirectionalPad(N64GameSession)
                    N64ActionButtons(N64GameSession)
                    N64CButtons(N64GameSession)
                    N64TriggerButtons(N64GameSession)
                }
                N64SpeechGroup(N64GameSession, sayControl = { message -> sayControl(message) })
                N64StateGroup(N64GameSession) { message -> say(message) }
                QuitN64Game(N64GameSession, { message -> say(message) })
            } else if (pspRunning) {
                // Running a PSP game: the pad the console actually has,
                // the reader commands the running game's adapter
                // supports (the group renders nothing for a game with
                // no adapter, or an adapter with an empty command set),
                // speech controls, and the whole-core savestates the
                // psp_* ABI exposes directly.
                // The on-screen pad hides while a controller is connected
                // (iOS does the same): the physical pad replaces it, and
                // the reader / speech / state / quit groups stay.
                if (!controllerConnected) {
                    PspDirectionalPad(PspGameSession)
                    PspActionButtons(PspGameSession)
                    PspSystemButtons(PspGameSession)
                }
                PspReaderGroup(PspGameSession) { message -> say(message) }
                PspSpeechGroup(PspGameSession, say = { message -> say(message) },
                    sayControl = { message -> sayControl(message) })
                PspStateGroup(PspGameSession) { message -> say(message) }
                QuitPspGame(PspGameSession, { message -> say(message) }) { pspRunning = false }
            } else {
                // Running: the controls, grouped by what the player is doing.
                // The pad groups hide while a controller is connected, as
                // on iOS; the reader groups below are not the pad and stay.
                if (!controllerConnected) {
                    DirectionalPad(session)
                    ActionButtons(session, pickedName)
                    SystemButtons(session, pickedName)
                }
                PathFindingGroup(session)
                ReadingGroup(session)
                SpeechGroup(session, say = { message -> say(message) },
                    sayControl = { message -> sayControl(message) })
                QuitGame(session) { running = false }
            }
        }
    }

    // The accessible touch controls overlay (foundation card): the
    // three-zone skeleton while a game runs and the Settings switch is
    // on. It hides while a physical controller is connected, the same
    // rule the on-screen accessible pad groups follow. Disposing it —
    // toggle off, game quit, controller connected — releases anything
    // the touch layer was holding.
    if (touchControlsEnabled && anyRunning && !controllerConnected) {
        // Touch controls run in landscape (Devin, 2026-12-25): the three-zone
        // layout is designed for it — left half movement, right half face
        // buttons, center separator. Restore the Activity's previous
        // orientation when the overlay goes away (toggle off, quit, controller).
        val touchActivity = context as? Activity
        DisposableEffect(touchActivity) {
            val previousOrientation = touchActivity?.requestedOrientation
            try {
                touchActivity?.requestedOrientation = ActivityInfo.SCREEN_ORIENTATION_SENSOR_LANDSCAPE
            } catch (_: Throwable) {
                // A refused orientation request must never cost the game.
            }
            onDispose {
                try {
                    if (previousOrientation != null) touchActivity?.requestedOrientation = previousOrientation
                } catch (_: Throwable) {
                }
            }
        }
        TouchControlsOverlay(
            status = touchStatus,
            onOpenOptions = onOpenTouchOptions,
            movementInput = touchMovementInput,
            separatorWidth = touchSeparatorWidth,
            adapterActions = separatorActions,
            onAdapterAction = { action -> action.perform { line -> say(line) } },
            onAnnounce = { line -> say(line) },
            modifier = Modifier.fillMaxSize(),
        )
        DisposableEffect(Unit) {
            onDispose { TouchControls.releaseAll() }
        }
    }
    }
}

// ---- groups ------------------------------------------------------------------

/** Move up / left / right / down. */
@Composable
private fun DirectionalPad(session: GbGameSession) {
    GroupLabel("Directional pad")
    HoldButton("Up", session, GbKeys.UP)
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        HoldButton("Left", session, GbKeys.LEFT, Modifier.weight(1f))
        HoldButton("Right", session, GbKeys.RIGHT, Modifier.weight(1f))
    }
    HoldButton("Down", session, GbKeys.DOWN)
}

/** The face buttons. Game Boy answers A/B; GBA adds nothing here (L/R are shoulders). */
@Composable
private fun ActionButtons(session: GbGameSession, romName: String) {
    GroupLabel("Action buttons")
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        HoldButton("A", session, GbKeys.A, Modifier.weight(1f))
        HoldButton("B", session, GbKeys.B, Modifier.weight(1f))
    }
}

/**
 * Start, Select, and the shoulders.
 *
 * ⛔ THE SHOULDERS ARE HIDDEN WHEN THE CONSOLE HAS NONE. The original Game Boy and
 * the Game Boy Color have no L/R, so showing them there would be controls that do
 * nothing -- iOS keys the same decision on `system.hasShoulders`. The extension is
 * the only signal the launcher has, so it is used and stated.
 */
@Composable
private fun SystemButtons(session: GbGameSession, romName: String) {
    GroupLabel("System buttons")
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        HoldButton("Start", session, GbKeys.START, Modifier.weight(1f))
        HoldButton("Select", session, GbKeys.SELECT, Modifier.weight(1f))
        if (romName.lowercase().endsWith(".gba")) {
            HoldButton("L", session, GbKeys.L, Modifier.weight(1f))
            HoldButton("R", session, GbKeys.R, Modifier.weight(1f))
        }
    }
}

/** Choosing a destination and being guided to it. Game Boy answers P and E. */
@Composable
private fun PathFindingGroup(session: GbGameSession) {
    GroupLabel("Path finding and map")
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        HotkeyButton("Find path", 'P', session, Modifier.weight(1f))
        HotkeyButton("Where am I", 'E', session, Modifier.weight(1f))
    }
}

/** Reading a list: items on the map, or options on a menu. Game Boy answers K/J/L. */
@Composable
private fun ReadingGroup(session: GbGameSession) {
    GroupLabel("Reading items and lists")
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        HotkeyButton("Read item", 'K', session, Modifier.weight(1f))
        HotkeyButton("Previous", 'J', session, Modifier.weight(1f))
        HotkeyButton("Next", 'L', session, Modifier.weight(1f))
    }
}

/**
 * The controls that act on speech itself.
 *
 * ⛔ ON GAME BOY THERE IS NO SCRIPT KEY THAT STOPS SPEECH -- R moves the camera --
 * so this stops at the engine and drops background lines until the player asks for
 * something. iOS makes exactly this distinction (`system.hasDirectSpeechStop`),
 * because a two-finger tap only ends the current utterance while the script keeps
 * producing lines.
 *
 * Repeat and Repeat older walk the shared bridge's spoken history
 * (iOS's RepeatNewest / RepeatOlder). iOS reaches them from Settings
 * and from controller chords; Android has neither surface in the
 * session, so they live here beside Stop speech, and in Settings.
 * A refused repeat is answered aloud -- "Nothing to repeat." is
 * iOS's own line for it -- because a silent button reads as broken.
 */
@Composable
private fun SpeechGroup(
    session: GbGameSession,
    say: (String) -> Unit,
    sayControl: (String) -> Unit,
) {
    GroupLabel("Speech controls")
    OutlinedButton(
        onClick = { session.stopSpeech() },
        modifier = Modifier
            .fillMaxWidth()
            .height(56.dp)
            .semantics {
                contentDescription = "Stop speech"
            },
    ) {
        Text("Stop speech", fontSize = 16.sp)
    }
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        OutlinedButton(
            onClick = {
                if (!session.repeatLastSpeech()) sayControl("Nothing to repeat.")
            },
            modifier = Modifier
                .weight(1f)
                .height(56.dp)
                .semantics { contentDescription = "Repeat last speech" },
        ) {
            Text("Repeat", fontSize = 14.sp)
        }
        OutlinedButton(
            onClick = {
                if (!session.repeatOlderSpeech()) sayControl("Nothing older to repeat.")
            },
            modifier = Modifier
                .weight(1f)
                .height(56.dp)
                .semantics { contentDescription = "Repeat older speech" },
        ) {
            Text("Repeat older", fontSize = 14.sp)
        }
    }
}

@Composable
private fun QuitGame(session: GbGameSession, onQuit: () -> Unit) {
    OutlinedButton(
        onClick = {
            session.stop()
            onQuit()
        },
        modifier = Modifier
            .fillMaxWidth()
            .height(56.dp)
            .semantics { contentDescription = "Quit game" },
    ) {
        Text("Quit game", fontSize = 16.sp)
    }
}

// ---- the PSP pad -------------------------------------------------------------
//
// The same grouping-by-activity as the GB pad above, with the buttons the
// PSP actually has. The reader group below renders the running game's
// adapter commands; a game without an adapter gets the pad, the speech
// controls and the savestates only.

/** Move up / left / right / down. */
@Composable
private fun PspDirectionalPad(session: PspGameSession) {
    GroupLabel("Directional pad")
    PspHoldButton("Up", session, PspKeys.UP)
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        PspHoldButton("Left", session, PspKeys.LEFT, Modifier.weight(1f))
        PspHoldButton("Right", session, PspKeys.RIGHT, Modifier.weight(1f))
    }
    PspHoldButton("Down", session, PspKeys.DOWN)
}

/** The face buttons, named as the console names them. */
@Composable
private fun PspActionButtons(session: PspGameSession) {
    GroupLabel("Action buttons")
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        PspHoldButton("Cross", session, PspKeys.CROSS, Modifier.weight(1f))
        PspHoldButton("Circle", session, PspKeys.CIRCLE, Modifier.weight(1f))
    }
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        PspHoldButton("Triangle", session, PspKeys.TRIANGLE, Modifier.weight(1f))
        PspHoldButton("Square", session, PspKeys.SQUARE, Modifier.weight(1f))
    }
}

/** Start, Select, and the shoulders — the PSP always has shoulders. */
@Composable
private fun PspSystemButtons(session: PspGameSession) {
    GroupLabel("System buttons")
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        PspHoldButton("Start", session, PspKeys.START, Modifier.weight(1f))
        PspHoldButton("Select", session, PspKeys.SELECT, Modifier.weight(1f))
        PspHoldButton("L", session, PspKeys.L, Modifier.weight(1f))
        PspHoldButton("R", session, PspKeys.R, Modifier.weight(1f))
    }
}

/**
 * Whole-core savestates, one slot per game. PSP-only on this screen: the
 * psp_* ABI exposes states directly, where the GB path's ride its reader
 * script instead. The spoken result says which of the two things happened
 * rather than leaving the press unanswered.
 */
@Composable
private fun PspStateGroup(session: PspGameSession, say: (String) -> Unit) {
    val context = LocalContext.current
    GroupLabel("Save states")
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        Button(
            onClick = {
                say(
                    if (session.saveState(context)) {
                        "State saved."
                    } else {
                        "That state could not be saved."
                    }
                )
            },
            colors = ButtonDefaults.outlinedButtonColors(),
            modifier = Modifier
                .weight(1f)
                .height(56.dp)
                .semantics { contentDescription = "Save state" },
        ) {
            Text("Save state", fontSize = 14.sp)
        }
        Button(
            onClick = {
                say(
                    if (session.loadState(context)) {
                        "State loaded."
                    } else {
                        "There is no saved state for this game yet."
                    }
                )
            },
            colors = ButtonDefaults.outlinedButtonColors(),
            modifier = Modifier
                .weight(1f)
                .height(56.dp)
                .semantics { contentDescription = "Load state" },
        ) {
            Text("Load state", fontSize = 14.sp)
        }
    }
}

/**
 * The reader's command buttons for the running PSP game: exactly the
 * commands its adapter supports on iOS (AdapterCommand.supported,
 * carried into AdapterLibraryData by the library generator), titled as
 * iOS titles them, and nothing else — a command an adapter does not
 * support is not invented here, and one it does is not dropped. A game
 * with no adapter, or an adapter whose supported set is empty, renders
 * no group at all.
 *
 * A refused command speaks the refusal — iOS's two lines, chosen the
 * way iOS chooses them (an adapter exists but is not ready, versus
 * there is no reader for this game). The adapter's own answer to a
 * taken command arrives through the speech bridge, not through [say].
 */
@Composable
private fun PspReaderGroup(session: PspGameSession, say: (String) -> Unit) {
    val game = AdapterLibraryData.games.firstOrNull { it.id == session.adapterId }
    val commands = game?.commands ?: emptyList()
    if (commands.isEmpty()) return
    GroupLabel("Reader")
    commands.chunked(2).forEach { rowCommands ->
        Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            for (command in rowCommands) {
                val title = AdapterCommandTitles.byId[command] ?: continue
                Button(
                    onClick = {
                        if (!session.sendAdapterCommand(command)) {
                            say(
                                if (session.adapterName.isNotEmpty()) {
                                    "Not ready yet."
                                } else {
                                    "No reader."
                                }
                            )
                        }
                    },
                    colors = ButtonDefaults.outlinedButtonColors(),
                    modifier = Modifier
                        .weight(1f)
                        .height(56.dp)
                        .semantics { contentDescription = title },
                ) {
                    Text(title, fontSize = 14.sp)
                }
            }
            if (rowCommands.size == 1) {
                Spacer(Modifier.weight(1f))
            }
        }
    }
}

/**
 * The controls that act on speech itself. PSP stops directly — the
 * bridge's stop plus the adapter queue's own stop (the session performs
 * both halves) — where the GB group above can only stop at its engine.
 *
 * Repeat and Repeat older are the GB group's twins over the same
 * shared history — adapter lines and launcher lines alike, since the
 * adapter host speaks through the same bridge.
 */
@Composable
private fun PspSpeechGroup(
    session: PspGameSession,
    say: (String) -> Unit,
    sayControl: (String) -> Unit,
) {
    val context = LocalContext.current
    GroupLabel("Speech controls")
    OutlinedButton(
        onClick = { session.stopSpeech(context) },
        modifier = Modifier
            .fillMaxWidth()
            .height(56.dp)
            .semantics {
                contentDescription = "Stop speech"
            },
    ) {
        Text("Stop speech", fontSize = 16.sp)
    }
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        OutlinedButton(
            onClick = {
                if (!session.repeatLastSpeech()) sayControl("Nothing to repeat.")
            },
            modifier = Modifier
                .weight(1f)
                .height(56.dp)
                .semantics { contentDescription = "Repeat last speech" },
        ) {
            Text("Repeat", fontSize = 14.sp)
        }
        OutlinedButton(
            onClick = {
                if (!session.repeatOlderSpeech()) sayControl("Nothing older to repeat.")
            },
            modifier = Modifier
                .weight(1f)
                .height(56.dp)
                .semantics { contentDescription = "Repeat older speech" },
        ) {
            Text("Repeat older", fontSize = 14.sp)
        }
    }
}

/**
 * Quit the PSP game — saving first, and saying so.
 *
 * iOS's quit (GameSession.quit) auto-saves a state to the same slot
 * the manual Save state control uses and announces the outcome,
 * because closing the game is one gesture away at all times and an
 * unsaved quit would silently discard whatever the player just did.
 * The save runs BEFORE stop: it is a whole-core state and needs the
 * core alive. The two lines are iOS's own, combined into one
 * announcement so the quit does not produce two overlapping ones.
 *
 * Game Boy's QuitGame above does NOT do this: the GB native surface
 * (GbAccessibilityScript / GbSessionJNI.cpp) exports no save-state
 * call at all, so there is nothing honest to call — see the stage 3
 * notes in the PR. A GB game's own battery save is unaffected: mGBA
 * writes it to the save path as the game itself saves.
 */
@Composable
private fun QuitPspGame(
    session: PspGameSession,
    say: (String) -> Unit,
    onQuit: () -> Unit,
) {
    val context = LocalContext.current
    OutlinedButton(
        onClick = {
            val saved = session.saveState(context)
            // ⛔ THE LINE IS SPOKEN BEFORE THE STOP, NOT AFTER. The
            // Activity's bridge only forwards while a session is
            // running, so a say() after stop() — which clears the
            // session's running flag — is dropped by the guard and
            // the player hears nothing at all. Spoken first, the
            // line is already in the bridge's hands; stop() does not
            // cancel bridge speech (its speech stop is a separate,
            // explicit control), so the line still lands.
            say(
                if (saved) {
                    "Game closed. Progress saved."
                } else {
                    "Game closed. Could not save."
                }
            )
            session.stop()
            onQuit()
        },
        modifier = Modifier
            .fillMaxWidth()
            .height(56.dp)
            .semantics { contentDescription = "Quit game" },
    ) {
        Text("Quit game", fontSize = 16.sp)
    }
}

// ---- primitives --------------------------------------------------------------

/**
 * A group's name, as a heading.
 *
 * ⛔ A HEADING, NOT DECORATION. iOS wraps each group in a labelled accessibility
 * container so the name is announced on entry; on Android a `heading()` gives the
 * same orientation plus heading navigation, so a player can jump group to group
 * instead of swiping through every button in order.
 */
@Composable
private fun GroupLabel(text: String) {
    Text(
        text = text,
        fontSize = 18.sp,
        fontWeight = FontWeight.Bold,
        modifier = Modifier
            .fillMaxWidth()
            .padding(top = 8.dp)
            .semantics {
                heading()
                isTraversalGroup = true
            },
    )
}

/**
 * A game button: held while the finger is down, and ACTIVATABLE BY A SCREEN READER.
 *
 * ⛔ THE TWO PATHS ARE NOT REDUNDANT, AND THE SECOND WAS MISSING BEFORE.
 *  - `pointerInput` + `detectTapGestures(onPress=...)` keeps the button down for as
 *    long as the finger is, because these games read held directions every frame --
 *    a tap-only button cannot walk.
 *  - `semantics { onClick { ... } }` is the CLICK action, which is the ONLY thing a
 *    screen reader can invoke. With an empty `onClick` and only the gesture, every
 *    pad button did NOTHING under TalkBack. A screen reader cannot express "hold",
 *    so the click path does a short press-then-release -- exactly what iOS's
 *    `.accessibilityAction { tap() }` does with its 0.12 s release.
 *
 * ⛔ NOT A REAL OutlinedButton (stage 4 proof find, fixed here with the
 * stages 1–4 integration, 2026-10-23). This used to wrap the gesture in
 * an OutlinedButton whose own internal clickable consumed every touch
 * before the outer pointerInput detector could see an unconsumed press,
 * so the touch path NEVER fired: physical and injected taps did nothing
 * at all, and only the semantics click below (the screen-reader path)
 * ever reached the core. The defect was found on the PSP twin
 * ([PspHoldButton], same shape) during the stage-4 proof; the button is
 * therefore drawn by hand (a bordered Box) so the gesture detector owns
 * the touch, exactly as there. The semantics block is byte-for-byte the
 * one the OutlinedButton version carried — screen-reader activation
 * behaviour is unchanged; this only gives the touch path its presses.
 */
@Composable
private fun HoldButton(
    label: String,
    session: GbGameSession,
    bit: Int,
    modifier: Modifier = Modifier,
) {
    var held by remember { mutableStateOf(false) }

    Box(
        modifier = modifier
            .fillMaxWidth()
            .height(56.dp)
            .border(
                1.dp,
                MaterialTheme.colors.onSurface.copy(alpha = 0.12f),
                RoundedCornerShape(4.dp),
            )
            .clip(RoundedCornerShape(4.dp))
            .background(
                if (held) MaterialTheme.colors.primary.copy(alpha = 0.12f)
                else MaterialTheme.colors.surface
            )
            .pointerInput(bit) {
                detectTapGestures(
                    onPress = {
                        held = true
                        session.pressKey(bit)
                        try {
                            tryAwaitRelease()
                        } finally {
                            // Finally, not sequence: if this composable
                            // is removed mid-press (the pad hides when a
                            // controller connects), the await is cancelled
                            // and without the finally the emulated button
                            // would stay down in the running game.
                            held = false
                            session.releaseKey(bit)
                        }
                    },
                )
            }
            .semantics {
                contentDescription = label
                onClick(label = "press") {
                    // Short press then release: the core sees the press on the next
                    // frame, and a screen reader has no way to hold.
                    session.pressKey(bit)
                    session.releaseKeySoon(bit)
                    true
                }
            },
        contentAlignment = Alignment.Center,
    ) {
        Text(if (held) "$label (held)" else label, fontSize = 16.sp)
    }
}

/**
 * A PSP game button: [HoldButton]'s twin, typed to the PSP session.
 *
 * The two are separate functions rather than one generic one for the
 * reason the sessions are separate objects: the GB pad pushes a whole
 * key mask, the PSP pad latches one button per call, and merging the
 * primitives would blur exactly the difference that matters. The
 * interaction contract is identical — hold under a finger, short press
 * on the screen-reader click (see HoldButton's note for why both paths
 * exist).
 *
 * ⛔ NOT A REAL OutlinedButton (stage 4 proof find, 2026-10-23). This
 * used to wrap the gesture in an OutlinedButton whose own internal
 * clickable consumed every touch before the outer pointerInput
 * detector could see an unconsumed press, so the touch path NEVER
 * fired: physical and injected taps did nothing at all, and only the
 * semantics click below (the screen-reader path) ever reached the
 * core. Two games sat at their title screens through a whole proof
 * session before a held-press UI dump — the label never flipped to
 * "(held)" — isolated it. The button is therefore drawn by hand (a
 * bordered Box) so the gesture detector owns the touch. The GB
 * [HoldButton] had the same latent defect; it was given this same
 * shape with the stages 1–4 integration (2026-10-23) — see its own
 * note. The twins are the same shape again, deliberately.
 */
@Composable
private fun PspHoldButton(
    label: String,
    session: PspGameSession,
    button: Int,
    modifier: Modifier = Modifier,
) {
    var held by remember { mutableStateOf(false) }

    Box(
        modifier = modifier
            .fillMaxWidth()
            .height(56.dp)
            .border(
                1.dp,
                MaterialTheme.colors.onSurface.copy(alpha = 0.12f),
                RoundedCornerShape(4.dp),
            )
            .clip(RoundedCornerShape(4.dp))
            .background(
                if (held) MaterialTheme.colors.primary.copy(alpha = 0.12f)
                else MaterialTheme.colors.surface
            )
            .pointerInput(button) {
                detectTapGestures(
                    onPress = {
                        held = true
                        session.pressButton(button)
                        try {
                            tryAwaitRelease()
                        } finally {
                            // Finally, not sequence — see HoldButton: a
                            // mid-press removal cancels the await, and the
                            // button must still come up in the game.
                            held = false
                            session.releaseButton(button)
                        }
                    },
                )
            }
            .semantics {
                contentDescription = label
                onClick(label = "press") {
                    session.pressButton(button)
                    session.releaseButtonSoon(button)
                    true
                }
            },
        contentAlignment = Alignment.Center,
    ) {
        Text(if (held) "$label (held)" else label, fontSize = 16.sp)
    }
}

/** A script hotkey. Edge-triggered: the script wants the frame the key went down. */
@Composable
private fun HotkeyButton(
    label: String,
    key: Char,
    session: GbGameSession,
    modifier: Modifier = Modifier,
) {
    Button(
        onClick = { session.tapHotkey(key) },
        colors = ButtonDefaults.outlinedButtonColors(),
        modifier = modifier
            .fillMaxWidth()
            .height(56.dp)
            .semantics { contentDescription = label },
    ) {
        Text(label, fontSize = 14.sp)
    }
}

// ---- the DS pad --------------------------------------------------------------
//
// The same grouping-by-activity as the GB and PSP pads above, with the
// buttons the Nintendo DS actually has: A/B/X/Y, shoulders that always
// exist, and a touch screen. Two reader surfaces sit below the pad: the
// native adapters' command group (the registry set, like PSP's), and —
// for Pokémon Black/White only — the Lua script's hotkey groups, which
// are the script's letters rather than the console's buttons.

/** Move up / left / right / down. */
@Composable
private fun DsDirectionalPad(session: DsGameSession) {
    GroupLabel("Directional pad")
    DsHoldButton("Up", session, DsKeys.UP)
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        DsHoldButton("Left", session, DsKeys.LEFT, Modifier.weight(1f))
        DsHoldButton("Right", session, DsKeys.RIGHT, Modifier.weight(1f))
    }
    DsHoldButton("Down", session, DsKeys.DOWN)
}

/** The face buttons, named as the console names them. */
@Composable
private fun DsActionButtons(session: DsGameSession) {
    GroupLabel("Action buttons")
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        DsHoldButton("A", session, DsKeys.A, Modifier.weight(1f))
        DsHoldButton("B", session, DsKeys.B, Modifier.weight(1f))
    }
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        DsHoldButton("X", session, DsKeys.X, Modifier.weight(1f))
        DsHoldButton("Y", session, DsKeys.Y, Modifier.weight(1f))
    }
}

/** Start, Select, and the shoulders — the DS always has shoulders. */
@Composable
private fun DsSystemButtons(session: DsGameSession) {
    GroupLabel("System buttons")
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        DsHoldButton("Start", session, DsKeys.START, Modifier.weight(1f))
        DsHoldButton("Select", session, DsKeys.SELECT, Modifier.weight(1f))
        DsHoldButton("L", session, DsKeys.L, Modifier.weight(1f))
        DsHoldButton("R", session, DsKeys.R, Modifier.weight(1f))
    }
}

/**
 * The reader's command buttons for the running DS game: exactly the
 * commands its adapter supports on iOS (AdapterCommand.supported,
 * carried into AdapterLibraryData by the library generator), titled as
 * iOS titles them, and nothing else. A game with no adapter, or an
 * adapter whose supported set is empty (Dragon Quest IX speaks on its
 * own and answers through play), renders no group at all. A refused
 * command speaks the refusal — iOS's two lines, chosen the way iOS
 * chooses them. [PspReaderGroup]'s twin.
 */
@Composable
private fun DsReaderGroup(session: DsGameSession, say: (String) -> Unit) {
    val game = AdapterLibraryData.games.firstOrNull { it.id == session.adapterId }
    val commands = game?.commands ?: emptyList()
    if (commands.isEmpty()) return
    GroupLabel("Reader")
    commands.chunked(2).forEach { rowCommands ->
        Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            for (command in rowCommands) {
                val title = AdapterCommandTitles.byId[command] ?: continue
                Button(
                    onClick = {
                        if (!session.sendAdapterCommand(command)) {
                            say(
                                if (session.adapterName.isNotEmpty()) {
                                    "Not ready yet."
                                } else {
                                    "No reader."
                                }
                            )
                        }
                    },
                    colors = ButtonDefaults.outlinedButtonColors(),
                    modifier = Modifier
                        .weight(1f)
                        .height(56.dp)
                        .semantics { contentDescription = title },
                ) {
                    Text(title, fontSize = 14.sp)
                }
            }
            if (rowCommands.size == 1) {
                Spacer(Modifier.weight(1f))
            }
        }
    }
}

/**
 * Choosing a destination and being guided to it — the Pokémon script's
 * path keys (GameSystem's DS set): P finds a path, C answers Where
 * Am I, E shows the tiles. Shown only for the script's games.
 */
@Composable
private fun DsPathGroup(session: DsGameSession) {
    GroupLabel("Path finding and map")
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        DsHotkeyButton("Find path", 'P', session, Modifier.weight(1f))
        DsHotkeyButton("Where am I", 'C', session, Modifier.weight(1f))
        DsHotkeyButton("Tiles", 'E', session, Modifier.weight(1f))
    }
}

/**
 * Reading a list in the Pokémon script: K reads the current item, J/L
 * step items, I/O step groups — the full DS reading set, not the GB
 * subset (which has no groups and answers Where Am I with a path key).
 */
@Composable
private fun DsReadingGroup(session: DsGameSession) {
    GroupLabel("Reading items and lists")
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        DsHotkeyButton("Read item", 'K', session, Modifier.weight(1f))
        DsHotkeyButton("Previous", 'J', session, Modifier.weight(1f))
        DsHotkeyButton("Next", 'L', session, Modifier.weight(1f))
    }
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        DsHotkeyButton("Previous group", 'I', session, Modifier.weight(1f))
        DsHotkeyButton("Next group", 'O', session, Modifier.weight(1f))
    }
}

/**
 * Speech in the Pokémon script is the script's own: R stops it (the DS
 * has no direct engine stop for script speech — iOS marks
 * hasDirectSpeechStop false for DS), U repeats the last line.
 */
@Composable
private fun DsScriptSpeechGroup(session: DsGameSession) {
    GroupLabel("Speech controls")
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        DsHotkeyButton("Stop speech", 'R', session, Modifier.weight(1f))
        DsHotkeyButton("Repeat", 'U', session, Modifier.weight(1f))
    }
}

/**
 * The controls that act on speech itself, for a native-adapter DS
 * game: stop (the bridge stop plus the host queue's own — the session
 * performs both halves), and repeat, which is the host's own command.
 */
@Composable
private fun DsSpeechGroup(session: DsGameSession) {
    val context = LocalContext.current
    GroupLabel("Speech controls")
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        OutlinedButton(
            onClick = { session.stopSpeech(context) },
            modifier = Modifier
                .weight(1f)
                .height(56.dp)
                .semantics {
                    contentDescription = "Stop speech"
                },
        ) {
            Text("Stop speech", fontSize = 16.sp)
        }
        OutlinedButton(
            onClick = { session.sendAdapterCommand(DsAdapterCommands.REPEAT_NEWEST) },
            modifier = Modifier
                .weight(1f)
                .height(56.dp)
                .semantics {
                    contentDescription = "Repeat last speech"
                },
        ) {
            Text("Repeat", fontSize = 16.sp)
        }
    }
}

/**
 * The bottom screen as nine coarse tap targets, in its own 256x192
 * coordinates (the cell centres). ⛔ THIS IS NOT A PICTURE: there is no
 * DS frame surface in the Android UI in this stage, so a blind player
 * cannot explore the screen by finger — the grid answers "tap roughly
 * here" for the menus and prompts that only need a tap somewhere
 * sensible, and does not pretend to more. See DsGameSession's touch
 * note.
 */
@Composable
private fun DsTouchGroup(session: DsGameSession) {
    GroupLabel("Touch screen")
    val rows = listOf(
        listOf("Top left" to (42 to 32), "Top centre" to (128 to 32), "Top right" to (213 to 32)),
        listOf("Middle left" to (42 to 96), "Centre" to (128 to 96), "Middle right" to (213 to 96)),
        listOf("Bottom left" to (42 to 160), "Bottom centre" to (128 to 160), "Bottom right" to (213 to 160)),
    )
    for (row in rows) {
        Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            for ((label, point) in row) {
                Button(
                    onClick = { session.tapTouch(point.first, point.second) },
                    colors = ButtonDefaults.outlinedButtonColors(),
                    modifier = Modifier
                        .weight(1f)
                        .height(56.dp)
                        .semantics { contentDescription = "Touch $label" },
                ) {
                    Text(label, fontSize = 14.sp)
                }
            }
        }
    }
}

/** Whole-core savestates, one slot per game. [PspStateGroup]'s twin. */
@Composable
private fun DsStateGroup(session: DsGameSession, say: (String) -> Unit) {
    val context = LocalContext.current
    GroupLabel("Save states")
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        Button(
            onClick = {
                say(
                    if (session.saveState(context)) {
                        "State saved."
                    } else {
                        "That state could not be saved."
                    }
                )
            },
            colors = ButtonDefaults.outlinedButtonColors(),
            modifier = Modifier
                .weight(1f)
                .height(56.dp)
                .semantics { contentDescription = "Save state" },
        ) {
            Text("Save state", fontSize = 14.sp)
        }
        Button(
            onClick = {
                say(
                    if (session.loadState(context)) {
                        "State loaded."
                    } else {
                        "There is no saved state for this game yet."
                    }
                )
            },
            colors = ButtonDefaults.outlinedButtonColors(),
            modifier = Modifier
                .weight(1f)
                .height(56.dp)
                .semantics { contentDescription = "Load state" },
        ) {
            Text("Load state", fontSize = 14.sp)
        }
    }
}

@Composable
private fun QuitDsGame(session: DsGameSession) {
    OutlinedButton(
        onClick = {
            // No onQuit callback: the launcher reads the session's
            // running state directly, so stopping is the whole job —
            // the controls come down with the session.
            session.stop()
        },
        modifier = Modifier
            .fillMaxWidth()
            .height(56.dp)
            .semantics { contentDescription = "Quit game" },
    ) {
        Text("Quit game", fontSize = 16.sp)
    }
}

/**
 * A DS game button: [PspHoldButton]'s twin, typed to the DS session —
 * hold under a finger, short press on the screen-reader click, drawn
 * by hand so the gesture detector owns the touch (see PspHoldButton's
 * note for the defect that taught the shape).
 */
@Composable
private fun DsHoldButton(
    label: String,
    session: DsGameSession,
    button: Int,
    modifier: Modifier = Modifier,
) {
    var held by remember { mutableStateOf(false) }

    Box(
        modifier = modifier
            .fillMaxWidth()
            .height(56.dp)
            .border(
                1.dp,
                MaterialTheme.colors.onSurface.copy(alpha = 0.12f),
                RoundedCornerShape(4.dp),
            )
            .clip(RoundedCornerShape(4.dp))
            .background(
                if (held) MaterialTheme.colors.primary.copy(alpha = 0.12f)
                else MaterialTheme.colors.surface
            )
            .pointerInput(button) {
                detectTapGestures(
                    onPress = {
                        held = true
                        session.pressButton(button)
                        tryAwaitRelease()
                        held = false
                        session.releaseButton(button)
                    },
                )
            }
            .semantics {
                contentDescription = label
                onClick(label = "press") {
                    // The core's own frame-counted tap (poke_tap_button
                    // via the session): the press is held across frame
                    // boundaries by the core, so the game samples it
                    // however busy the device is — a press/release pair
                    // timed by the wall clock can both land between two
                    // frames and never be seen.
                    session.tapButton(button)
                    true
                }
            },
        contentAlignment = Alignment.Center,
    ) {
        Text(if (held) "$label (held)" else label, fontSize = 16.sp)
    }
}

/** A DS script hotkey. Edge-triggered: the script wants the frame the key went down. */
@Composable
private fun DsHotkeyButton(
    label: String,
    key: Char,
    session: DsGameSession,
    modifier: Modifier = Modifier,
) {
    Button(
        onClick = { session.tapHotkey(key) },
        colors = ButtonDefaults.outlinedButtonColors(),
        modifier = modifier
            .fillMaxWidth()
            .height(56.dp)
            .semantics { contentDescription = label },
    ) {
        Text(label, fontSize = 14.sp)
    }
}

// ---- the NES / SNES pad ------------------------------------------------------
//
// The same grouping-by-activity as the DS pad above, with the buttons
// the RUNNING console actually has: the session's backend id shapes the
// groups (a NES pad is A/B, Start, Select and a D-pad — no X/Y, no
// shoulders; the SNES pad is the full set), because buttons a console
// does not have would be controls that do nothing. Two reader surfaces
// sit below the pad: the native adapter's command group (the registry
// set, like the DS and PSP groups) — which is how the SNES A Link to
// the Past reader is driven, and which renders nothing for a NES game,
// whose readers are autonomous Lua mods with no command list — and the
// speech controls every adapter game gets.

/** Move up / left / right / down. */
@Composable
private fun MesenDirectionalPad(session: MesenGameSession) {
    GroupLabel("Directional pad")
    MesenHoldButton("Up", session, MesenKeys.UP)
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        MesenHoldButton("Left", session, MesenKeys.LEFT, Modifier.weight(1f))
        MesenHoldButton("Right", session, MesenKeys.RIGHT, Modifier.weight(1f))
    }
    MesenHoldButton("Down", session, MesenKeys.DOWN)
}

/** The face buttons, shaped by the console: NES is A/B; SNES adds X/Y. */
@Composable
private fun MesenActionButtons(session: MesenGameSession) {
    GroupLabel("Action buttons")
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        MesenHoldButton("A", session, MesenKeys.A, Modifier.weight(1f))
        MesenHoldButton("B", session, MesenKeys.B, Modifier.weight(1f))
    }
    if (session.backendId == "snes") {
        Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            MesenHoldButton("X", session, MesenKeys.X, Modifier.weight(1f))
            MesenHoldButton("Y", session, MesenKeys.Y, Modifier.weight(1f))
        }
    }
}

/** Start and Select; the shoulders exist only on the SNES pad. */
@Composable
private fun MesenSystemButtons(session: MesenGameSession) {
    GroupLabel("System buttons")
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        MesenHoldButton("Start", session, MesenKeys.START, Modifier.weight(1f))
        MesenHoldButton("Select", session, MesenKeys.SELECT, Modifier.weight(1f))
        if (session.backendId == "snes") {
            MesenHoldButton("L", session, MesenKeys.L, Modifier.weight(1f))
            MesenHoldButton("R", session, MesenKeys.R, Modifier.weight(1f))
        }
    }
}

/**
 * The reader's command buttons for the running game: exactly the
 * commands its adapter supports on iOS (AdapterCommand.supported,
 * carried into AdapterLibraryData by the library generator), titled as
 * iOS titles them, and nothing else. A game with no adapter — every
 * NES game, whose readers are Lua mods that speak on their own — or an
 * adapter whose supported set is empty renders no group at all. A
 * refused command speaks the refusal — iOS's two lines, chosen the way
 * iOS chooses them. [DsReaderGroup]'s twin.
 */
@Composable
private fun Ps1ReaderGroup(session: Ps1GameSession, say: (String) -> Unit) {
    val game = AdapterLibraryData.games.firstOrNull { it.id == session.adapterId }
    val commands = game?.commands ?: emptyList()
    if (commands.isEmpty()) return
    GroupLabel("Reader")
    commands.chunked(2).forEach { rowCommands ->
        Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            for (command in rowCommands) {
                val title = AdapterCommandTitles.byId[command] ?: continue
                Button(
                    onClick = {
                        if (!session.sendAdapterCommand(command)) {
                            say(
                                if (session.adapterName.isNotEmpty()) {
                                    "Not ready yet."
                                } else {
                                    "No reader."
                                }
                            )
                        }
                    },
                    colors = ButtonDefaults.outlinedButtonColors(),
                    modifier = Modifier
                        .weight(1f)
                        .height(56.dp)
                        .semantics { contentDescription = title },
                ) {
                    Text(title, fontSize = 14.sp)
                }
            }
            if (rowCommands.size == 1) {
                Spacer(Modifier.weight(1f))
            }
        }
    }
}

@Composable
private fun MesenReaderGroup(session: MesenGameSession, say: (String) -> Unit) {
    val game = AdapterLibraryData.games.firstOrNull { it.id == session.adapterId }
    val commands = game?.commands ?: emptyList()
    if (commands.isEmpty()) return
    GroupLabel("Reader")
    commands.chunked(2).forEach { rowCommands ->
        Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            for (command in rowCommands) {
                val title = AdapterCommandTitles.byId[command] ?: continue
                Button(
                    onClick = {
                        if (!session.sendAdapterCommand(command)) {
                            say(
                                if (session.adapterName.isNotEmpty()) {
                                    "Not ready yet."
                                } else {
                                    "No reader."
                                }
                            )
                        }
                    },
                    colors = ButtonDefaults.outlinedButtonColors(),
                    modifier = Modifier
                        .weight(1f)
                        .height(56.dp)
                        .semantics { contentDescription = title },
                ) {
                    Text(title, fontSize = 14.sp)
                }
            }
            if (rowCommands.size == 1) {
                Spacer(Modifier.weight(1f))
            }
        }
    }
}

/**
 * The controls that act on speech itself: stop (the bridge stop plus
 * the host queue's own — the session performs both halves), and repeat,
 * which is the host's own command. [DsSpeechGroup]'s twin.
 */
@Composable
private fun MesenSpeechGroup(session: MesenGameSession) {
    val context = LocalContext.current
    GroupLabel("Speech controls")
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        OutlinedButton(
            onClick = { session.stopSpeech(context) },
            modifier = Modifier
                .weight(1f)
                .height(56.dp)
                .semantics {
                    contentDescription = "Stop speech"
                },
        ) {
            Text("Stop speech", fontSize = 16.sp)
        }
        OutlinedButton(
            onClick = { session.sendAdapterCommand(MesenAdapterCommands.REPEAT_NEWEST) },
            modifier = Modifier
                .weight(1f)
                .height(56.dp)
                .semantics {
                    contentDescription = "Repeat last speech"
                },
        ) {
            Text("Repeat", fontSize = 16.sp)
        }
    }
}

/**
 * Whole-core savestates, one slot per game. [DsStateGroup]'s twin —
 * shown only for SNES games (see the in-session branch): the NES core
 * refuses states in the shared core itself, so a NES session gets no
 * buttons that would fail every press.
 */
@Composable
private fun MesenStateGroup(session: MesenGameSession, say: (String) -> Unit) {
    val context = LocalContext.current
    GroupLabel("Save states")
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        Button(
            onClick = {
                say(
                    if (session.saveState(context)) {
                        "State saved."
                    } else {
                        "That state could not be saved."
                    }
                )
            },
            colors = ButtonDefaults.outlinedButtonColors(),
            modifier = Modifier
                .weight(1f)
                .height(56.dp)
                .semantics { contentDescription = "Save state" },
        ) {
            Text("Save state", fontSize = 14.sp)
        }
        Button(
            onClick = {
                say(
                    if (session.loadState(context)) {
                        "State loaded."
                    } else {
                        "There is no saved state for this game yet."
                    }
                )
            },
            colors = ButtonDefaults.outlinedButtonColors(),
            modifier = Modifier
                .weight(1f)
                .height(56.dp)
                .semantics { contentDescription = "Load state" },
        ) {
            Text("Load state", fontSize = 14.sp)
        }
    }
}

@Composable
private fun QuitMesenGame(session: MesenGameSession) {
    OutlinedButton(
        onClick = {
            // No onQuit callback: the launcher reads the session's
            // running state directly, so stopping is the whole job —
            // the controls come down with the session.
            session.stop()
        },
        modifier = Modifier
            .fillMaxWidth()
            .height(56.dp)
            .semantics { contentDescription = "Quit game" },
    ) {
        Text("Quit game", fontSize = 16.sp)
    }
}

/**
 * A NES/SNES game button: [DsHoldButton]'s twin, typed to the Mesen
 * session — hold under a finger, short press on the screen-reader
 * click, drawn by hand so the gesture detector owns the touch (see
 * PspHoldButton's note for the defect that taught the shape).
 */
@Composable
private fun MesenHoldButton(
    label: String,
    session: MesenGameSession,
    button: Int,
    modifier: Modifier = Modifier,
) {
    var held by remember { mutableStateOf(false) }

    Box(
        modifier = modifier
            .fillMaxWidth()
            .height(56.dp)
            .border(
                1.dp,
                MaterialTheme.colors.onSurface.copy(alpha = 0.12f),
                RoundedCornerShape(4.dp),
            )
            .clip(RoundedCornerShape(4.dp))
            .background(
                if (held) MaterialTheme.colors.primary.copy(alpha = 0.12f)
                else MaterialTheme.colors.surface
            )
            .pointerInput(button) {
                detectTapGestures(
                    onPress = {
                        held = true
                        session.pressButton(button)
                        tryAwaitRelease()
                        held = false
                        session.releaseButton(button)
                    },
                )
            }
            .semantics {
                contentDescription = label
                onClick(label = "press") {
                    // The core's own frame-counted tap (poke_tap_button
                    // via the session): the press is held across frame
                    // boundaries by the core, so the game samples it
                    // however busy the device is.
                    session.tapButton(button)
                    true
                }
            },
        contentAlignment = Alignment.Center,
    ) {
        Text(if (held) "$label (held)" else label, fontSize = 16.sp)
    }
}

// ---- the Genesis pad ---------------------------------------------------------
//
// The same grouping-by-activity as the other pads above, with the
// buttons the Genesis actually has — BOTH pads' worth: the core
// auto-selects the 3-button or 6-button controller per game (the
// cartridge's own peripheral flags), so the full set is always shown
// and a 3-button game simply never reads X, Y, Z or Mode. There is no
// reader group below the pad: Genesis has no reader in this build,
// and inventing one would be a lie on the screen (see
// GenesisGameSession's header). Speech, states and quit-with-save
// are the PSP shapes, because they are the same operations.

/** Move up / left / right / down. */
@Composable
private fun GenesisDirectionalPad(session: GenesisGameSession) {
    GroupLabel("Directional pad")
    GenesisHoldButton("Up", session, GenesisKeys.UP)
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        GenesisHoldButton("Left", session, GenesisKeys.LEFT, Modifier.weight(1f))
        GenesisHoldButton("Right", session, GenesisKeys.RIGHT, Modifier.weight(1f))
    }
    GenesisHoldButton("Down", session, GenesisKeys.DOWN)
}

/**
 * The face buttons, named as the console names them: A/B/C (the
 * 3-button pad), then X/Y/Z (the 6-button pad's second row).
 */
@Composable
private fun GenesisActionButtons(session: GenesisGameSession) {
    GroupLabel("Action buttons")
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        GenesisHoldButton("A", session, GenesisKeys.A, Modifier.weight(1f))
        GenesisHoldButton("B", session, GenesisKeys.B, Modifier.weight(1f))
        GenesisHoldButton("C", session, GenesisKeys.C, Modifier.weight(1f))
    }
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        GenesisHoldButton("X", session, GenesisKeys.X, Modifier.weight(1f))
        GenesisHoldButton("Y", session, GenesisKeys.Y, Modifier.weight(1f))
        GenesisHoldButton("Z", session, GenesisKeys.Z, Modifier.weight(1f))
    }
}

/** Start, and Mode — the 6-button pad's extra system button. */
@Composable
private fun GenesisSystemButtons(session: GenesisGameSession) {
    GroupLabel("System buttons")
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        GenesisHoldButton("Start", session, GenesisKeys.START, Modifier.weight(1f))
        GenesisHoldButton("Mode", session, GenesisKeys.MODE, Modifier.weight(1f))
    }
}

/**
 * The controls that act on speech itself. Stop speech stops the
 * platform voice — the whole of it here, since Genesis has no reader
 * queue behind the bridge (the DS/PSP groups' second half has no
 * counterpart). Repeat and Repeat older walk the shared bridge's
 * spoken history, the PSP group's twins; a refused repeat is
 * answered aloud, iOS's lines, because a silent button reads as
 * broken.
 */
@Composable
private fun GenesisSpeechGroup(
    session: GenesisGameSession,
    say: (String) -> Unit,
    sayControl: (String) -> Unit,
) {
    val context = LocalContext.current
    GroupLabel("Speech controls")
    OutlinedButton(
        onClick = { session.stopSpeech(context) },
        modifier = Modifier
            .fillMaxWidth()
            .height(56.dp)
            .semantics {
                contentDescription = "Stop speech"
            },
    ) {
        Text("Stop speech", fontSize = 16.sp)
    }
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        OutlinedButton(
            onClick = {
                if (!session.repeatLastSpeech()) sayControl("Nothing to repeat.")
            },
            modifier = Modifier
                .weight(1f)
                .height(56.dp)
                .semantics { contentDescription = "Repeat last speech" },
        ) {
            Text("Repeat", fontSize = 14.sp)
        }
        OutlinedButton(
            onClick = {
                if (!session.repeatOlderSpeech()) sayControl("Nothing older to repeat.")
            },
            modifier = Modifier
                .weight(1f)
                .height(56.dp)
                .semantics { contentDescription = "Repeat older speech" },
        ) {
            Text("Repeat older", fontSize = 14.sp)
        }
    }
}

/** Whole-core savestates, one slot per game. [DsStateGroup]'s twin. */
@Composable
private fun GenesisStateGroup(session: GenesisGameSession, say: (String) -> Unit) {
    val context = LocalContext.current
    GroupLabel("Save states")
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        Button(
            onClick = {
                say(
                    if (session.saveState(context)) {
                        "State saved."
                    } else {
                        "That state could not be saved."
                    }
                )
            },
            colors = ButtonDefaults.outlinedButtonColors(),
            modifier = Modifier
                .weight(1f)
                .height(56.dp)
                .semantics { contentDescription = "Save state" },
        ) {
            Text("Save state", fontSize = 14.sp)
        }
        Button(
            onClick = {
                say(
                    if (session.loadState(context)) {
                        "State loaded."
                    } else {
                        "There is no saved state for this game yet."
                    }
                )
            },
            colors = ButtonDefaults.outlinedButtonColors(),
            modifier = Modifier
                .weight(1f)
                .height(56.dp)
                .semantics { contentDescription = "Load state" },
        ) {
            Text("Load state", fontSize = 14.sp)
        }
    }
}

/**
 * Quit the Genesis game — saving first, and saying so.
 * [QuitPspGame]'s twin: the auto-save runs BEFORE stop (a whole-core
 * state needs the core alive), and the line is spoken before the
 * stop for the reason QuitPspGame's note gives — the Activity's
 * bridge only forwards while a session is running. The battery save
 * needs no line of its own: the session's stop flushes it to the
 * game's .sav on the way down, whether the state save worked or not.
 * No onQuit callback: the launcher reads the session's running state
 * directly, so stopping is the whole job — the controls come down
 * with the session (the DS quit's shape).
 */
@Composable
private fun QuitGenesisGame(
    session: GenesisGameSession,
    say: (String) -> Unit,
) {
    val context = LocalContext.current
    OutlinedButton(
        onClick = {
            val saved = session.saveState(context)
            say(
                if (saved) {
                    "Game closed. Progress saved."
                } else {
                    "Game closed. Could not save."
                }
            )
            session.stop()
        },
        modifier = Modifier
            .fillMaxWidth()
            .height(56.dp)
            .semantics { contentDescription = "Quit game" },
    ) {
        Text("Quit game", fontSize = 16.sp)
    }
}

/**
 * A Genesis game button: [PspHoldButton]'s twin, typed to the Genesis
 * session — hold under a finger, short press on the screen-reader
 * click, drawn by hand so the gesture detector owns the touch (see
 * PspHoldButton's note for the defect that taught the shape).
 */
@Composable
private fun GenesisHoldButton(
    label: String,
    session: GenesisGameSession,
    button: Int,
    modifier: Modifier = Modifier,
) {
    var held by remember { mutableStateOf(false) }

    Box(
        modifier = modifier
            .fillMaxWidth()
            .height(56.dp)
            .border(
                1.dp,
                MaterialTheme.colors.onSurface.copy(alpha = 0.12f),
                RoundedCornerShape(4.dp),
            )
            .clip(RoundedCornerShape(4.dp))
            .background(
                if (held) MaterialTheme.colors.primary.copy(alpha = 0.12f)
                else MaterialTheme.colors.surface
            )
            .pointerInput(button) {
                detectTapGestures(
                    onPress = {
                        held = true
                        session.pressButton(button)
                        try {
                            tryAwaitRelease()
                        } finally {
                            // Finally, not sequence — see HoldButton: a
                            // mid-press removal cancels the await, and the
                            // button must still come up in the game.
                            held = false
                            session.releaseButton(button)
                        }
                    },
                )
            }
            .semantics {
                contentDescription = label
                onClick(label = "press") {
                    // The core's own frame-counted tap (poke_tap_button
                    // via the session), the DS button's reasoning: the
                    // press is held across frame boundaries by the
                    // core, so the game samples it however busy the
                    // device is.
                    session.tapButton(button)
                    true
                }
            },
        contentAlignment = Alignment.Center,
    ) {
        Text(if (held) "$label (held)" else label, fontSize = 16.sp)
    }
}

// ---- the PlayStation pad -----------------------------------------------------
//
// The Genesis pad's shape with the buttons a DualShock has: the d-pad,
// the four face buttons by their names (Cross, Circle, Square,
// Triangle), L1/R1/L2/R2, the stick clicks L3/R3 and Select/Start
// (Ps1Keys; L2..R3 ride the shared host's extended slots). The sticks
// themselves come from a controller (see ControllerInput): a touch
// stick is no use to a player who cannot see it. No reader group
// below the pad, for Genesis's reason: PlayStation has no reader in
// this build.

/** Move up / left / right / down. */
@Composable
private fun Ps1DirectionalPad(session: Ps1GameSession) {
    GroupLabel("Directional pad")
    Ps1HoldButton("Up", session, Ps1Keys.UP)
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        Ps1HoldButton("Left", session, Ps1Keys.LEFT, Modifier.weight(1f))
        Ps1HoldButton("Right", session, Ps1Keys.RIGHT, Modifier.weight(1f))
    }
    Ps1HoldButton("Down", session, Ps1Keys.DOWN)
}

/** The face buttons, named as the console names them. */
@Composable
private fun Ps1ActionButtons(session: Ps1GameSession) {
    GroupLabel("Action buttons")
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        Ps1HoldButton("Cross", session, Ps1Keys.CROSS, Modifier.weight(1f))
        Ps1HoldButton("Circle", session, Ps1Keys.CIRCLE, Modifier.weight(1f))
    }
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        Ps1HoldButton("Square", session, Ps1Keys.SQUARE, Modifier.weight(1f))
        Ps1HoldButton("Triangle", session, Ps1Keys.TRIANGLE, Modifier.weight(1f))
    }
}

/** L1, R1, L2 and R2, then the stick clicks L3 and R3. */
@Composable
private fun Ps1ShoulderButtons(session: Ps1GameSession) {
    GroupLabel("Shoulder buttons")
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        Ps1HoldButton("L1", session, Ps1Keys.L1, Modifier.weight(1f))
        Ps1HoldButton("R1", session, Ps1Keys.R1, Modifier.weight(1f))
    }
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        Ps1HoldButton("L2", session, Ps1Keys.L2, Modifier.weight(1f))
        Ps1HoldButton("R2", session, Ps1Keys.R2, Modifier.weight(1f))
    }
    GroupLabel("Stick buttons")
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        Ps1HoldButton("L3", session, Ps1Keys.L3, Modifier.weight(1f))
        Ps1HoldButton("R3", session, Ps1Keys.R3, Modifier.weight(1f))
    }
}

/** Select and Start. */
@Composable
private fun Ps1SystemButtons(session: Ps1GameSession) {
    GroupLabel("System buttons")
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        Ps1HoldButton("Select", session, Ps1Keys.SELECT, Modifier.weight(1f))
        Ps1HoldButton("Start", session, Ps1Keys.START, Modifier.weight(1f))
    }
}

/**
 * Stop speech and the repeat walk: [GenesisSpeechGroup]'s twin, for
 * the same reason (no reader queue behind the bridge).
 */
@Composable
private fun Ps1SpeechGroup(
    session: Ps1GameSession,
    sayControl: (String) -> Unit,
) {
    val context = LocalContext.current
    GroupLabel("Speech controls")
    OutlinedButton(
        onClick = { session.stopSpeech(context) },
        modifier = Modifier
            .fillMaxWidth()
            .height(56.dp)
            .semantics {
                contentDescription = "Stop speech"
            },
    ) {
        Text("Stop speech", fontSize = 16.sp)
    }
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        OutlinedButton(
            onClick = {
                if (!session.repeatLastSpeech()) sayControl("Nothing to repeat.")
            },
            modifier = Modifier
                .weight(1f)
                .height(56.dp)
                .semantics { contentDescription = "Repeat last speech" },
        ) {
            Text("Repeat", fontSize = 14.sp)
        }
        OutlinedButton(
            onClick = {
                if (!session.repeatOlderSpeech()) sayControl("Nothing older to repeat.")
            },
            modifier = Modifier
                .weight(1f)
                .height(56.dp)
                .semantics { contentDescription = "Repeat older speech" },
        ) {
            Text("Repeat older", fontSize = 14.sp)
        }
    }
}

/** Whole-core savestates, one slot per disc. [GenesisStateGroup]'s twin. */
@Composable
private fun Ps1StateGroup(session: Ps1GameSession, say: (String) -> Unit) {
    val context = LocalContext.current
    GroupLabel("Save states")
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        Button(
            onClick = {
                say(
                    if (session.saveState(context)) {
                        "State saved."
                    } else {
                        "That state could not be saved."
                    }
                )
            },
            colors = ButtonDefaults.outlinedButtonColors(),
            modifier = Modifier
                .weight(1f)
                .height(56.dp)
                .semantics { contentDescription = "Save state" },
        ) {
            Text("Save state", fontSize = 14.sp)
        }
        Button(
            onClick = {
                say(
                    if (session.loadState(context)) {
                        "State loaded."
                    } else {
                        "There is no saved state for this game yet."
                    }
                )
            },
            colors = ButtonDefaults.outlinedButtonColors(),
            modifier = Modifier
                .weight(1f)
                .height(56.dp)
                .semantics { contentDescription = "Load state" },
        ) {
            Text("Load state", fontSize = 14.sp)
        }
    }
}

/**
 * Quit the PlayStation game, saving a state first and saying so:
 * [QuitGenesisGame]'s twin. The memory card needs no line of its own;
 * the session's stop writes it on the way down.
 */
@Composable
private fun QuitPs1Game(
    session: Ps1GameSession,
    say: (String) -> Unit,
) {
    val context = LocalContext.current
    OutlinedButton(
        onClick = {
            val saved = session.saveState(context)
            say(
                if (saved) {
                    "Game closed. Progress saved."
                } else {
                    "Game closed. Could not save."
                }
            )
            session.stop()
        },
        modifier = Modifier
            .fillMaxWidth()
            .height(56.dp)
            .semantics { contentDescription = "Quit game" },
    ) {
        Text("Quit game", fontSize = 16.sp)
    }
}

/**
 * A PlayStation game button: [GenesisHoldButton]'s twin, typed to the
 * PlayStation session (hold under a finger, a frame-counted tap on the
 * screen-reader click).
 */
@Composable
private fun Ps1HoldButton(
    label: String,
    session: Ps1GameSession,
    button: Int,
    modifier: Modifier = Modifier,
) {
    var held by remember { mutableStateOf(false) }

    Box(
        modifier = modifier
            .fillMaxWidth()
            .height(56.dp)
            .border(
                1.dp,
                MaterialTheme.colors.onSurface.copy(alpha = 0.12f),
                RoundedCornerShape(4.dp),
            )
            .clip(RoundedCornerShape(4.dp))
            .background(
                if (held) MaterialTheme.colors.primary.copy(alpha = 0.12f)
                else MaterialTheme.colors.surface
            )
            .pointerInput(button) {
                detectTapGestures(
                    onPress = {
                        held = true
                        session.pressButton(button)
                        try {
                            tryAwaitRelease()
                        } finally {
                            held = false
                            session.releaseButton(button)
                        }
                    },
                )
            }
            .semantics {
                contentDescription = label
                onClick(label = "press") {
                    session.tapButton(button)
                    true
                }
            },
        contentAlignment = Alignment.Center,
    ) {
        Text(if (held) "$label (held)" else label, fontSize = 16.sp)
    }
}

//
// The Genesis pad's shape with the buttons a DualShock 2 has: the d-pad,
// the four face buttons by their names (Cross, Circle, Square,
// Triangle), L1/R1/L2/R2, the stick clicks L3/R3 and Select/Start
// (Ps2Keys; L2..R3 ride the shared host's extended slots). The sticks
// themselves come from a controller (see ControllerInput): a touch
// stick is no use to a player who cannot see it. No reader group
// below the pad, for Genesis's reason: PlayStation 2 has no reader in
// this build.

/** Move up / left / right / down. */
@Composable
private fun Ps2DirectionalPad(session: Ps2GameSession) {
    GroupLabel("Directional pad")
    Ps2HoldButton("Up", session, Ps2Keys.UP)
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        Ps2HoldButton("Left", session, Ps2Keys.LEFT, Modifier.weight(1f))
        Ps2HoldButton("Right", session, Ps2Keys.RIGHT, Modifier.weight(1f))
    }
    Ps2HoldButton("Down", session, Ps2Keys.DOWN)
}

/** The face buttons, named as the console names them. */
@Composable
private fun Ps2ActionButtons(session: Ps2GameSession) {
    GroupLabel("Action buttons")
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        Ps2HoldButton("Cross", session, Ps2Keys.CROSS, Modifier.weight(1f))
        Ps2HoldButton("Circle", session, Ps2Keys.CIRCLE, Modifier.weight(1f))
    }
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        Ps2HoldButton("Square", session, Ps2Keys.SQUARE, Modifier.weight(1f))
        Ps2HoldButton("Triangle", session, Ps2Keys.TRIANGLE, Modifier.weight(1f))
    }
}

/** L1, R1, L2 and R2, then the stick clicks L3 and R3. */
@Composable
private fun Ps2ShoulderButtons(session: Ps2GameSession) {
    GroupLabel("Shoulder buttons")
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        Ps2HoldButton("L1", session, Ps2Keys.L1, Modifier.weight(1f))
        Ps2HoldButton("R1", session, Ps2Keys.R1, Modifier.weight(1f))
    }
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        Ps2HoldButton("L2", session, Ps2Keys.L2, Modifier.weight(1f))
        Ps2HoldButton("R2", session, Ps2Keys.R2, Modifier.weight(1f))
    }
    GroupLabel("Stick buttons")
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        Ps2HoldButton("L3", session, Ps2Keys.L3, Modifier.weight(1f))
        Ps2HoldButton("R3", session, Ps2Keys.R3, Modifier.weight(1f))
    }
}

/** Select and Start. */
@Composable
private fun Ps2SystemButtons(session: Ps2GameSession) {
    GroupLabel("System buttons")
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        Ps2HoldButton("Select", session, Ps2Keys.SELECT, Modifier.weight(1f))
        Ps2HoldButton("Start", session, Ps2Keys.START, Modifier.weight(1f))
    }
}

/**
 * Stop speech and the repeat walk: [Ps1SpeechGroup]'s twin, for
 * the same reason (no reader queue behind the bridge).
 */
@Composable
private fun Ps2SpeechGroup(
    session: Ps2GameSession,
    sayControl: (String) -> Unit,
) {
    val context = LocalContext.current
    GroupLabel("Speech controls")
    OutlinedButton(
        onClick = { session.stopSpeech(context) },
        modifier = Modifier
            .fillMaxWidth()
            .height(56.dp)
            .semantics {
                contentDescription = "Stop speech"
            },
    ) {
        Text("Stop speech", fontSize = 16.sp)
    }
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        OutlinedButton(
            onClick = {
                if (!session.repeatLastSpeech()) sayControl("Nothing to repeat.")
            },
            modifier = Modifier
                .weight(1f)
                .height(56.dp)
                .semantics { contentDescription = "Repeat last speech" },
        ) {
            Text("Repeat", fontSize = 14.sp)
        }
        OutlinedButton(
            onClick = {
                if (!session.repeatOlderSpeech()) sayControl("Nothing older to repeat.")
            },
            modifier = Modifier
                .weight(1f)
                .height(56.dp)
                .semantics { contentDescription = "Repeat older speech" },
        ) {
            Text("Repeat older", fontSize = 14.sp)
        }
    }
}

/** Whole-core savestates, one slot per disc. [Ps1StateGroup]'s twin. */
@Composable
private fun Ps2StateGroup(session: Ps2GameSession, say: (String) -> Unit) {
    val context = LocalContext.current
    GroupLabel("Save states")
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        Button(
            onClick = {
                say(
                    if (session.saveState(context)) {
                        "State saved."
                    } else {
                        "That state could not be saved."
                    }
                )
            },
            colors = ButtonDefaults.outlinedButtonColors(),
            modifier = Modifier
                .weight(1f)
                .height(56.dp)
                .semantics { contentDescription = "Save state" },
        ) {
            Text("Save state", fontSize = 14.sp)
        }
        Button(
            onClick = {
                say(
                    if (session.loadState(context)) {
                        "State loaded."
                    } else {
                        "There is no saved state for this game yet."
                    }
                )
            },
            colors = ButtonDefaults.outlinedButtonColors(),
            modifier = Modifier
                .weight(1f)
                .height(56.dp)
                .semantics { contentDescription = "Load state" },
        ) {
            Text("Load state", fontSize = 14.sp)
        }
    }
}

/**
 * Quit the PlayStation 2 game, saving a state first and saying so:
 * [QuitPs1Game]'s twin. The memory cards need no line of their own;
 * they are the core's own files in the save folder.
 */
@Composable
private fun QuitPs2Game(
    session: Ps2GameSession,
    say: (String) -> Unit,
) {
    val context = LocalContext.current
    OutlinedButton(
        onClick = {
            val saved = session.saveState(context)
            say(
                if (saved) {
                    "Game closed. Progress saved."
                } else {
                    "Game closed. Could not save."
                }
            )
            session.stop()
        },
        modifier = Modifier
            .fillMaxWidth()
            .height(56.dp)
            .semantics { contentDescription = "Quit game" },
    ) {
        Text("Quit game", fontSize = 16.sp)
    }
}

/**
 * A PlayStation game button: [Ps1HoldButton]'s twin, typed to the
 * PlayStation session (hold under a finger, a frame-counted tap on the
 * screen-reader click).
 */
@Composable
private fun Ps2HoldButton(
    label: String,
    session: Ps2GameSession,
    button: Int,
    modifier: Modifier = Modifier,
) {
    var held by remember { mutableStateOf(false) }

    Box(
        modifier = modifier
            .fillMaxWidth()
            .height(56.dp)
            .border(
                1.dp,
                MaterialTheme.colors.onSurface.copy(alpha = 0.12f),
                RoundedCornerShape(4.dp),
            )
            .clip(RoundedCornerShape(4.dp))
            .background(
                if (held) MaterialTheme.colors.primary.copy(alpha = 0.12f)
                else MaterialTheme.colors.surface
            )
            .pointerInput(button) {
                detectTapGestures(
                    onPress = {
                        held = true
                        session.pressButton(button)
                        try {
                            tryAwaitRelease()
                        } finally {
                            held = false
                            session.releaseButton(button)
                        }
                    },
                )
            }
            .semantics {
                contentDescription = label
                onClick(label = "press") {
                    session.tapButton(button)
                    true
                }
            },
        contentAlignment = Alignment.Center,
    ) {
        Text(if (held) "$label (held)" else label, fontSize = 16.sp)
    }
}

// ---- the Nintendo 64 pad -----------------------------------------------------
//
// The PlayStation pad's shape with the Nintendo 64's buttons: the analog
// stick (as four push buttons: held, it pushes the stick fully that way;
// a screen-reader click pushes it for a quarter of a second of game
// time), the d-pad, A and B, three of the four C buttons, Z and R, and
// Start. C-up and the N64's own L button have no slot on the shared pad
// yet (see N64Keys). No reader group below the pad: the Nintendo 64 has
// no reader in this build.

/** The analog stick, pushed fully one way. Most N64 games move with it. */
@Composable
private fun N64StickButtons(session: N64GameSession) {
    GroupLabel("Control stick")
    N64HoldButton("Stick up", onPress = { session.setStick(0f, -1f) },
        onRelease = { session.setStick(0f, 0f) }, onTap = { session.tapStick(0f, -1f) })
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        N64HoldButton("Stick left", Modifier.weight(1f), onPress = { session.setStick(-1f, 0f) },
            onRelease = { session.setStick(0f, 0f) }, onTap = { session.tapStick(-1f, 0f) })
        N64HoldButton("Stick right", Modifier.weight(1f), onPress = { session.setStick(1f, 0f) },
            onRelease = { session.setStick(0f, 0f) }, onTap = { session.tapStick(1f, 0f) })
    }
    N64HoldButton("Stick down", onPress = { session.setStick(0f, 1f) },
        onRelease = { session.setStick(0f, 0f) }, onTap = { session.tapStick(0f, 1f) })
}

/** The d-pad: up / left / right / down. */
@Composable
private fun N64DirectionalPad(session: N64GameSession) {
    GroupLabel("Directional pad")
    N64PadButton("Up", session, N64Keys.UP)
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        N64PadButton("Left", session, N64Keys.LEFT, Modifier.weight(1f))
        N64PadButton("Right", session, N64Keys.RIGHT, Modifier.weight(1f))
    }
    N64PadButton("Down", session, N64Keys.DOWN)
}

/** A, B and Start. */
@Composable
private fun N64ActionButtons(session: N64GameSession) {
    GroupLabel("Action buttons")
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        N64PadButton("A", session, N64Keys.A, Modifier.weight(1f))
        N64PadButton("B", session, N64Keys.B, Modifier.weight(1f))
    }
    N64PadButton("Start", session, N64Keys.START)
}

/** The four C buttons, laid out as on the pad: up, left and right, down. */
@Composable
private fun N64CButtons(session: N64GameSession) {
    GroupLabel("C buttons")
    N64PadButton("C up", session, N64Keys.C_UP)
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        N64PadButton("C left", session, N64Keys.C_LEFT, Modifier.weight(1f))
        N64PadButton("C right", session, N64Keys.C_RIGHT, Modifier.weight(1f))
    }
    N64PadButton("C down", session, N64Keys.C_DOWN)
}

/** Z (the trigger under the pad), R, and the N64's own L (beside the d-pad). */
@Composable
private fun N64TriggerButtons(session: N64GameSession) {
    GroupLabel("Triggers")
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        N64PadButton("Z", session, N64Keys.Z, Modifier.weight(1f))
        N64PadButton("R", session, N64Keys.R, Modifier.weight(1f))
    }
    N64PadButton("L", session, N64Keys.L)
}

/** Stop speech and the repeat walk: [Ps1SpeechGroup]'s twin. */
@Composable
private fun N64SpeechGroup(
    session: N64GameSession,
    sayControl: (String) -> Unit,
) {
    val context = LocalContext.current
    GroupLabel("Speech controls")
    OutlinedButton(
        onClick = { session.stopSpeech(context) },
        modifier = Modifier
            .fillMaxWidth()
            .height(56.dp)
            .semantics {
                contentDescription = "Stop speech"
            },
    ) {
        Text("Stop speech", fontSize = 16.sp)
    }
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        OutlinedButton(
            onClick = {
                if (!session.repeatLastSpeech()) sayControl("Nothing to repeat.")
            },
            modifier = Modifier
                .weight(1f)
                .height(56.dp)
                .semantics { contentDescription = "Repeat last speech" },
        ) {
            Text("Repeat", fontSize = 14.sp)
        }
        OutlinedButton(
            onClick = {
                if (!session.repeatOlderSpeech()) sayControl("Nothing older to repeat.")
            },
            modifier = Modifier
                .weight(1f)
                .height(56.dp)
                .semantics { contentDescription = "Repeat older speech" },
        ) {
            Text("Repeat older", fontSize = 14.sp)
        }
    }
}

/** Whole-core savestates, one slot per cartridge. [Ps1StateGroup]'s twin. */
@Composable
private fun N64StateGroup(session: N64GameSession, say: (String) -> Unit) {
    val context = LocalContext.current
    GroupLabel("Save states")
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        Button(
            onClick = {
                say(
                    if (session.saveState(context)) {
                        "State saved."
                    } else {
                        "That state could not be saved."
                    }
                )
            },
            colors = ButtonDefaults.outlinedButtonColors(),
            modifier = Modifier
                .weight(1f)
                .height(56.dp)
                .semantics { contentDescription = "Save state" },
        ) {
            Text("Save state", fontSize = 14.sp)
        }
        Button(
            onClick = {
                say(
                    if (session.loadState(context)) {
                        "State loaded."
                    } else {
                        "There is no saved state for this game yet."
                    }
                )
            },
            colors = ButtonDefaults.outlinedButtonColors(),
            modifier = Modifier
                .weight(1f)
                .height(56.dp)
                .semantics { contentDescription = "Load state" },
        ) {
            Text("Load state", fontSize = 14.sp)
        }
    }
}

/**
 * Quit the Nintendo 64 game, saving a state first and saying so:
 * [QuitPs1Game]'s twin. The battery save needs no line of its own; the
 * session's stop writes it on the way down.
 */
@Composable
private fun QuitN64Game(
    session: N64GameSession,
    say: (String) -> Unit,
) {
    val context = LocalContext.current
    OutlinedButton(
        onClick = {
            val saved = session.saveState(context)
            say(
                if (saved) {
                    "Game closed. Progress saved."
                } else {
                    "Game closed. Could not save."
                }
            )
            session.stop()
        },
        modifier = Modifier
            .fillMaxWidth()
            .height(56.dp)
            .semantics { contentDescription = "Quit game" },
    ) {
        Text("Quit game", fontSize = 16.sp)
    }
}

/** A Nintendo 64 pad button: [N64HoldButton] bound to one pad slot. */
@Composable
private fun N64PadButton(
    label: String,
    session: N64GameSession,
    button: Int,
    modifier: Modifier = Modifier,
) {
    N64HoldButton(
        label,
        modifier,
        onPress = { session.pressButton(button) },
        onRelease = { session.releaseButton(button) },
        onTap = { session.tapButton(button) },
    )
}

/**
 * A Nintendo 64 control: [Ps1HoldButton]'s shape (held under a finger,
 * a game-time tap on the screen-reader click), with the three actions
 * passed in so the stick and the pad share it.
 */
@Composable
private fun N64HoldButton(
    label: String,
    modifier: Modifier = Modifier,
    onPress: () -> Unit,
    onRelease: () -> Unit,
    onTap: () -> Unit,
) {
    var held by remember { mutableStateOf(false) }

    Box(
        modifier = modifier
            .fillMaxWidth()
            .height(56.dp)
            .border(
                1.dp,
                MaterialTheme.colors.onSurface.copy(alpha = 0.12f),
                RoundedCornerShape(4.dp),
            )
            .clip(RoundedCornerShape(4.dp))
            .background(
                if (held) MaterialTheme.colors.primary.copy(alpha = 0.12f)
                else MaterialTheme.colors.surface
            )
            .pointerInput(label) {
                detectTapGestures(
                    onPress = {
                        held = true
                        onPress()
                        try {
                            tryAwaitRelease()
                        } finally {
                            held = false
                            onRelease()
                        }
                    },
                )
            }
            .semantics {
                contentDescription = label
                onClick(label = "press") {
                    onTap()
                    true
                }
            },
        contentAlignment = Alignment.Center,
    ) {
        Text(if (held) "$label (held)" else label, fontSize = 16.sp)
    }
}
