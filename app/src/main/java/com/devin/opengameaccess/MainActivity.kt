package com.devin.opengameaccess

import android.net.Uri
import android.os.Bundle
import android.view.KeyEvent
import android.view.MotionEvent
import androidx.activity.ComponentActivity
import androidx.activity.compose.BackHandler
import androidx.activity.compose.setContent
import androidx.compose.material.MaterialTheme
import androidx.compose.material.Surface
import androidx.compose.material.darkColors
import androidx.compose.runtime.Composable
import androidx.compose.ui.platform.LocalContext
import androidx.compose.runtime.setValue
import androidx.compose.runtime.remember
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.getValue
import androidx.compose.runtime.SideEffect
import androidx.compose.ui.platform.LocalView
import com.devin.opengameaccess.adapters.AdapterActionProviders
import com.devin.opengameaccess.ui.AdapterGamesScreen
import com.devin.opengameaccess.ui.GameOptionsScreen
import com.devin.opengameaccess.ui.LauncherScreen
import com.devin.opengameaccess.ui.ReadingLogScreen
import com.devin.opengameaccess.ui.SettingsScreen
import me.magnum.melonds.accessibility.AccessibilityScript

/**
 * The launcher, as a Compose Activity.
 *
 * ⛔ WHAT THIS REPLACES. This was a `WebView` hosting `assets/index.html` over
 * `WebViewAssetLoader`, with a `@JavascriptInterface` bridge for the picker and the
 * native calls. That had three costs, one of them audible:
 *
 *  1. The page's status line spoke through its own `hermes_tts` TTS client with
 *     QUEUE_FLUSH, so a launcher message interrupted the game reader mid-sentence.
 *  2. `AccessibilitySpeech`'s live-region path — the one that hands announcements to
 *     the running screen reader instead of putting a second voice on the same
 *     output — needs `setAnnouncementView`, which the old Activity never called, so
 *     the guard silently degraded to TTS. Now wired in [Launcher].
 *  3. Bridging JS to Kotlin was a name-matching problem across two languages, which
 *     is why a sabotage test existed to police it. Compose removes the seam.
 *
 * The picker is no longer `onActivityResult`: Compose's
 * `ActivityResultContracts.OpenDocument` owns it, so there is no request code and no
 * manual result routing to get wrong.
 */
class MainActivity : ComponentActivity() {

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)

        // ⛔ STAGE 2 DEBUG HARNESS (PPSSPP boot proof): inert unless the launch
        // intent carries PspProbe's ROM extra, which only an `adb shell am
        // start --es ...` sets — with no extra the launcher is unchanged.
        // This is NOT the speech bridge (see the warning below): the probe
        // loads the frontend library itself, on its own background thread.
        PspProbe.maybeStart(this, intent)

        // ⛔ IN-APP PROOF HARNESS (PlayStation 2 boot proof): the same
        // pattern, one console over — inert unless the launch intent
        // carries Ps2Probe's ROM extra. Unlike the PSP probe it drives
        // the real Ps2GameSession, so a proof through it is a proof of
        // the session itself (and of the JavaVM hand-off Play! needs).
        Ps2Probe.maybeStart(this, intent)
        Ps1Probe.maybeStart(this, intent)

        // The controller watch (input parity, stage 1). Safe here, unlike
        // the speech bridge below: it registers an InputManager listener
        // and scans InputDevices — platform calls only, no JNI, no native
        // library. Connection state lands on ControllerInput.connectedName,
        // which the launcher observes to announce changes and to hide the
        // on-screen pad while a pad is connected.
        ControllerInput.start(this)

        // Install each adapter's published separator actions into the
        // shell's registration surface (Devin, 2026-12-25). Inert until a
        // game with an adapter runs; platform calls only, no native library.
        AdapterActionProviders.install()

        // ⛔ DO NOT INITIALISE THE SPEECH BRIDGE HERE.
        // `AccessibilityScript.initialize()` reaches a JNI method (`setSpeechBridge`),
        // and the native library is NOT loaded until a ROM loads. Calling it in
        // onCreate therefore kills the app with:
        //
        //     UnsatisfiedLinkError: No implementation found for void
        //     me.magnum.melonds.accessibility.AccessibilityScript.setSpeechBridge(...)
        //
        // Measured on the device, not theorised. The bridge is built on demand when a
        // game starts (`GbAccessibilityScript.start` -> `AccessibilityScript.speechBridge`),
        // and the launcher's own lines are announced by the SCREEN READER through the
        // status view's live region, which needs no native code at all.

        setContent {
            // ⛔ MATERIAL 2, to match the host app (see LauncherScreen's note):
            // the frontend's `libs.compose.material3` is material3.adaptive, not
            // the component library, so material3.MaterialTheme does not resolve.
            // darkColors() keeps the #111-on-#eee look the WebView page had.
            MaterialTheme(colors = darkColors()) {
                Surface {
                    Launcher()
                }
            }
        }
    }

    /**
     * Wires the announcement view.
     *
     * ⛔ IT DOES NOT OWN A FRAME CLOCK, whatever this docstring used to
     * say (checked and corrected in stage 4): the clocks are
     * rememberPspFrameClock and rememberFrameClock, composed by
     * LauncherScreen beside their sessions. The GB clock long had NO
     * call site, so GbGameSession.runFrame was never called and the GB
     * reader's per-frame resume (runGbFrame → the native runner) never
     * ran on Android — GB speech came only from the reader's load-time
     * run and from hotkey events, and frame-driven reader lines could
     * not happen. Parity stage 3 composed the GB clock in
     * LauncherScreen next to its PSP twin, the way the PSP clock has
     * always been driven; iOS drives the same cadence from the
     * session's own CADisplayLink (GameSession.startDisplayLink).
     *
     * ⛔ THE ANNOUNCEMENT VIEW IS NOT OPTIONAL, AND IT MUST BE AN ATTACHED VIEW.
     * `AccessibilitySpeech` announces by mutating a view's live region when a screen
     * reader is running; with no view it falls back to TextToSpeech and the player
     * gets two voices. The view is only announceable once it is in the window, hence
     * [SideEffect] rather than a plain assignment during composition.
     */
    @Composable
    private fun Launcher() {
        val view = LocalView.current
        val context = LocalContext.current

        SideEffect {
            // Kept so the view is handed over as soon as the bridge EXISTS; attaching
            // it before then forwards to a null bridge and does nothing (see
            // GbGameSession.attachAnnouncementView, which also re-forwards on start).
            // Both sessions store the same view and forward to the same bridge;
            // whichever starts a game re-forwards it then.
            GbGameSession.attachAnnouncementView(view)
            PspGameSession.attachAnnouncementView(view)
            DsGameSession.attachAnnouncementView(view)
            MesenGameSession.attachAnnouncementView(view)
            GenesisGameSession.attachAnnouncementView(view)
            Ps1GameSession.attachAnnouncementView(view)
            Ps2GameSession.attachAnnouncementView(view)
            N64GameSession.attachAnnouncementView(view)
        }

        // ⛔ RE-ATTACH ON RESUME, not only on recomposition. The SideEffect
        // above refreshes the stored view when Launcher recomposes, but a
        // background/foreground cycle does not guarantee a recomposition --
        // and a session relaunched after one announces through whatever
        // view was stored before it. Measured on device (2026-11-11): a
        // game relaunched inside the warm app spoke every menu line into
        // the stored view and the player heard none of them. Re-handing
        // the CURRENT view to every session on every resume means the
        // stored view is never older than the last foregrounding.
        val lifecycleOwner = androidx.lifecycle.compose.LocalLifecycleOwner.current
        androidx.compose.runtime.DisposableEffect(lifecycleOwner, view) {
            val observer = androidx.lifecycle.LifecycleEventObserver { _, event ->
                if (event == androidx.lifecycle.Lifecycle.Event.ON_RESUME) {
                    GbGameSession.attachAnnouncementView(view)
                    PspGameSession.attachAnnouncementView(view)
                    DsGameSession.attachAnnouncementView(view)
                    MesenGameSession.attachAnnouncementView(view)
                    GenesisGameSession.attachAnnouncementView(view)
                    Ps1GameSession.attachAnnouncementView(view)
                    Ps2GameSession.attachAnnouncementView(view)
                    N64GameSession.attachAnnouncementView(view)
                }
            }
            lifecycleOwner.lifecycle.addObserver(observer)
            onDispose { lifecycleOwner.lifecycle.removeObserver(observer) }
        }

        // Ask the display for its fastest mode. Every host's frame clock
        // in this app is vsync-driven, so a high-refresh panel lets each
        // clock hit its console's frame slot with less tick jitter.
        // Best-effort and guarded: a single-mode panel, or a device that
        // refuses the request, simply changes nothing -- each clock
        // accumulates wall time and paces to the console, not the panel.
        androidx.compose.runtime.LaunchedEffect(Unit) {
            try {
                val window = (context as? android.app.Activity)?.window
                val display = view.display
                if (window != null && display != null) {
                    val fastest = display.supportedModes
                        .filter {
                            it.physicalWidth == display.mode.physicalWidth &&
                                it.physicalHeight == display.mode.physicalHeight
                        }
                        .maxByOrNull { it.refreshRate }
                    if (fastest != null && fastest.modeId != display.mode.modeId) {
                        val attrs = window.attributes
                        attrs.preferredDisplayModeId = fastest.modeId
                        window.attributes = attrs
                    }
                }
            } catch (t: Throwable) {
                // A refused display mode must never cost the launcher.
            }
        }

        // ⛔ THE APP'S VOICE FOR ITS OWN LINES, SHARED BY EVERY SCREEN.
        // The settings screens speak their changes through this too
        // (parity stage 3): iOS announces every settings and per-game
        // change aloud, because with no screen an unspoken change is
        // an invisible one.
        //
        // The bridge only exists once a game has started, so calling it
        // earlier is both a crash (no native library) and unnecessary.
        // Guarded rather than removed: with a game running, this is the
        // same bridge the reader uses, so an app line during play queues
        // behind the reader's speech instead of opening a second TTS
        // client. Either session's game counts: the bridge is shared,
        // and a PSP session builds it at start the same way the GB
        // session does. Before any game, the screens' own live regions
        // carry their lines to the screen reader instead (the launcher
        // status line below is the first of those).
        val announceLine: (String, Boolean) -> Unit = { text, interrupt ->
            // ⛔ ONE LINE, ON PURPOSE: the launcher contract test checks
            // line by line that every AccessibilityScript call in this
            // Activity is guarded by a running game on the same line.
            if (GbGameSession.isRunning || PspGameSession.isRunning || DsGameSession.isRunning || MesenGameSession.isRunning || GenesisGameSession.isRunning || Ps1GameSession.isRunning || Ps2GameSession.isRunning || N64GameSession.isRunning) AccessibilityScript.speak(text, interrupt)
        }

        // The repeat walk's refusal channel: feedback ABOUT the spoken
        // history, spoken through the bridge WITHOUT being recorded
        // into that history (a recorded refusal would reset the walk
        // and fill the reading log with refusals — see
        // AccessibilitySpeech.speakControl). Same guard, same line
        // shape, for the same contract test.
        val announceControlLine: (String) -> Unit = { text ->
            if (GbGameSession.isRunning || PspGameSession.isRunning || DsGameSession.isRunning || MesenGameSession.isRunning || GenesisGameSession.isRunning || Ps1GameSession.isRunning || Ps2GameSession.isRunning || N64GameSession.isRunning) AccessibilityScript.speakControl(text)
        }

        var showSettings by remember { mutableStateOf(false) }
        var showGames by remember { mutableStateOf(false) }
        // The touch separator's double-tap target: the running game's spoken
        // options menu (card 4). Opened from the play surface, never a game
        // control; Back or "Back to game" returns to the launcher, and the
        // game keeps running behind it.
        var showGameOptions by remember { mutableStateOf(false) }
        // A DS library page's Load button (the DS half of the parity
        // program's Stage 2 load flow): the page names the game, the
        // launcher opens its picker for the game's ROM, and the pick
        // routes into the DS session by extension like any other pick.
        // The request is consumed (and cleared) by LauncherScreen.
        var dsLoadRequest by remember { mutableStateOf<AdapterGameInfo?>(null) }
        var showReadingLog by remember { mutableStateOf(false) }

        if (showReadingLog) {
            // Pushed from Settings' Troubleshooting section; Back
            // returns there, the way iOS's navigation stack returns
            // from its Reading log to Settings.
            ReadingLogScreen(onBack = { showReadingLog = false })
            return
        }
        // A game file picked on a library page (AdapterGamesScreen's
        // Load button), waiting for the launcher to run it through its
        // own accept + start path. Set with the pick, cleared by the
        // launcher as it consumes it — see LauncherScreen's hand-off.
        var pendingRom by remember { mutableStateOf<Uri?>(null) }
        var battleCues by remember { mutableStateOf(CueSettings.battleCuesEnabled(context)) }
        var hudGaugeCuesSound by remember {
            mutableStateOf(GameSettings.globalDefault(context, GameSettings.Setting.HUD_GAUGE_CUES))
        }
        var stadiumBriefSpeech by remember {
            mutableStateOf(GameSettings.globalDefault(context, GameSettings.Setting.STADIUM_BRIEF_SPEECH))
        }
        var alttpAutoWalk by remember {
            mutableStateOf(GameSettings.globalDefault(context, GameSettings.Setting.ALTTP_AUTO_WALK))
        }
        var gameSound by remember { mutableStateOf(GameSoundSettings.gameSoundEnabled(context)) }
        var showPicture by remember { mutableStateOf(DisplaySettings.showPicture(context)) }
        var touchControls by remember { mutableStateOf(TouchControls.enabled(context)) }
        var separatorWidth by remember { mutableStateOf(TouchControls.separatorWidth(context)) }
        var speechVoice by remember { mutableStateOf(SpeechSettings.voice(context)) }

        // ⛔ THE SYSTEM BACK BUTTON ENDS HERE FIRST (input parity, stage 1).
        // Until now nothing in the app touched the OnBackPressedDispatcher,
        // so Android's default callback finished the Activity from ANY
        // screen — the 2026-11-08 logcat caught it doing exactly that
        // mid-game. BackHandler IS the dispatcher's Compose face: while
        // Settings or the games list is up, Back walks back to the launcher
        // (the same lambdas the screens' own Back buttons call); deeper
        // levels register their own handlers (the games list's pages, a
        // running session in LauncherScreen) and, being composed later,
        // are asked first. At the launcher itself nothing is enabled, the
        // dispatcher falls through, and Back leaves the app — the one
        // place that is the right answer.
        BackHandler(enabled = showSettings || showGames || showGameOptions) {
            when {
                showGameOptions -> showGameOptions = false
                showSettings -> showSettings = false
                else -> showGames = false
            }
        }

        if (showGameOptions) {
            GameOptionsScreen(
                onBack = { showGameOptions = false },
                onOpenSettings = {
                    showGameOptions = false
                    showSettings = true
                },
                announce = { text -> announceLine(text, true) },
            )
            return
        }

        if (showSettings) {
            SettingsScreen(
                coreAvailable = GbGameSession.coreAvailable(context),
                battleCuesEnabled = battleCues,
                onBattleCuesChanged = { enabled ->
                    battleCues = enabled
                    CueSettings.setBattleCuesEnabled(context, enabled)
                },
                hudGaugeCuesSound = hudGaugeCuesSound,
                onHudGaugeCuesChanged = { useSound ->
                    hudGaugeCuesSound = useSound
                    GameSettings.setGlobalHudGaugeCuesSound(context, useSound)
                },
                stadiumBriefSpeech = stadiumBriefSpeech,
                onStadiumBriefSpeechChanged = { brief ->
                    stadiumBriefSpeech = brief
                    GameSettings.setGlobalStadiumBriefSpeech(context, brief)
                },
                alttpAutoWalk = alttpAutoWalk,
                onAlttpAutoWalkChanged = { enabled ->
                    alttpAutoWalk = enabled
                    GameSettings.setGlobalAlttpAutoWalk(context, enabled)
                },
                gameSoundEnabled = gameSound,
                onGameSoundChanged = { enabled ->
                    gameSound = enabled
                    GameSoundSettings.setGameSoundEnabled(context, enabled)
                },
                pspRunning = PspGameSession.isRunning,
                onSaveState = { PspGameSession.saveState(context) },
                onLoadState = { PspGameSession.loadState(context) },
                hasSavedState = { PspGameSession.hasSavedState(context) },
                // Through the session, not the bridge class directly:
                // the launcher contract keeps every AccessibilityScript
                // call in this Activity behind the running-game guard
                // above, and the sessions own bridge access elsewhere.
                onRepeatSpeech = { PspGameSession.repeatLastSpeech() },
                onOpenReadingLog = { showReadingLog = true },
                announce = { text -> announceLine(text, true) },
                showPicture = showPicture,
                onShowPictureChanged = { show ->
                    showPicture = show
                    DisplaySettings.setShowPicture(context, show)
                },
                touchControlsEnabled = touchControls,
                onTouchControlsChanged = { enabled ->
                    touchControls = enabled
                    TouchControls.setEnabled(context, enabled)
                },
                separatorWidth = separatorWidth,
                onSeparatorWidthChanged = { width ->
                    separatorWidth = width
                    TouchControls.setSeparatorWidth(context, width)
                },
                speechVoice = speechVoice,
                onSpeechVoiceChanged = { voice ->
                    speechVoice = voice
                    SpeechSettings.setVoice(context, voice)
                },
                onBack = { showSettings = false },
            )
            return
        }

        if (showGames) {
            AdapterGamesScreen(
                onBack = { showGames = false },
                announce = { text -> announceLine(text, true) },
                onLoadGame = { game ->
                    dsLoadRequest = game
                    showGames = false
                },
                onLoadRom = { uri ->
                    pendingRom = uri
                    showGames = false
                },
            )
            return
        }

        LauncherScreen(
            session = GbGameSession,
            dsLoadRequest = dsLoadRequest,
            onDsLoadRequestConsumed = { dsLoadRequest = null },
            showPicture = showPicture,
            touchControlsEnabled = touchControls,
            // The overlay's separator double-tap: the running game's spoken
            // options menu (card 4), a real spoken screen that keeps the
            // game running.
            onOpenTouchOptions = { showGameOptions = true },
            pendingRom = pendingRom,
            onPendingRomHandled = { pendingRom = null },
            onOpenSettings = { showSettings = true },
            onOpenGames = { showGames = true },
            // ⛔ THE STATUS LIVE REGION IS THE VOICE; THIS IS ONLY A FALLBACK.
            // The status Text carries a liveRegion and its contentDescription is
            // this same string, so a running screen reader announces it -- that is
            // how the WebView-era bug was fixed (the screen reader should be the
            // only voice). announceLine above owns the bridge half.
            announce = announceLine,
            announceControl = announceControlLine,
        )
    }

    /**
     * The single input funnel for controllers and keyboards (input parity,
     * stage 1): gamepad-sourced key and motion events are offered to
     * [ControllerInput] first, which consumes the ones a running session
     * maps and declines the rest — so volume keys, TalkBack's keys and
     * every launcher key keep their normal path, and nothing outside a
     * game is ever eaten.
     */
    override fun dispatchKeyEvent(event: KeyEvent): Boolean {
        if (ControllerInput.handleKeyEvent(event)) return true
        return super.dispatchKeyEvent(event)
    }

    override fun onGenericMotionEvent(event: MotionEvent): Boolean {
        if (ControllerInput.handleMotionEvent(event)) return true
        return super.onGenericMotionEvent(event)
    }

    override fun onDestroy() {
        // Release any held controller buttons BEFORE the sessions stop,
        // so the releases reach live sessions (their own stops clear
        // held state anyway — this is the same belt and braces, kept in
        // the order that makes the releases real).
        ControllerInput.stop()
        // Stop the sessions before the process goes away, or an emulator
        // thread outlives the Activity that owns the views it announces
        // through. The PSP stop is safe with no PSP game running (and on
        // builds with no PSP core), so it is unconditional, like the GB one.
        GbGameSession.stop()
        PspGameSession.stop()
        DsGameSession.stop()
        MesenGameSession.stop()
        GenesisGameSession.stop()
        Ps1GameSession.stop()
        Ps2GameSession.stop()
        N64GameSession.stop()
        super.onDestroy()
    }
}
