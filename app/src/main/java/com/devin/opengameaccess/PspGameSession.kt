package com.devin.opengameaccess

import android.app.Activity
import android.content.Context
import android.media.AudioAttributes
import android.media.AudioFormat
import android.media.AudioTrack
import android.net.Uri
import android.os.Handler
import android.os.Looper
import android.os.SystemClock
import android.util.Log
import android.view.View
import androidx.compose.runtime.Composable
import me.magnum.melonds.accessibility.AccessibilityScript
import me.magnum.melonds.accessibility.PspAccessibilityScript
import me.magnum.melonds.accessibility.PspRomResolver
import java.io.File

/**
 * The PlayStation Portable session, driven directly from Compose.
 *
 * ⛔ A SIBLING OF [GbGameSession], NOT A VARIANT. Same shape — an object
 * the screen calls, a running flag, a last error, held input, a Compose
 * frame clock — over a different core: PPSSPP through the psp_* ABI
 * (Core/psp_core.h), where GB drives mGBA through its Lua host. The GB
 * session's behavior is untouched by this file's existence; the launcher
 * keeps the two apart by the picked file's extension.
 *
 * ⛔ THE READER IS THE SHARED CORE'S, DRIVEN FROM HERE (stage 4, now
 * through pokecore). The PSP game adapters (Dissidia, Dissidia 012,
 * Birth by Sleep, Mortal Kombat: Unchained, DBZ: Another Road, DBZ:
 * Tenkaichi Tag Team) attach through the shared registry in
 * Core/adapters.cpp, selected by DISC_ID at load; this session's
 * part is the lifecycle around it: the shared speech bridge is
 * registered with the host when a session lands, readiness is polled
 * once a frame in [runFrame], pad presses are forwarded as adapter
 * echoes (see [pressButton]), and the reader buttons on the launcher
 * screen call [sendAdapterCommand]. A game with no adapter simply
 * never answers ready and shows no reader buttons. The LAUNCHER's own
 * lines during a PSP session ("Game started.", "State saved.") are a
 * different matter: they ride the shared speech bridge, built and
 * view-wired at start exactly as the GB session does (see
 * [attachAnnouncementView]), or they would be typed into a status
 * field nobody hears.
 *
 * ⛔ START IS ASYNCHRONOUS, AND GB'S IS NOT, BECAUSE DISC IMAGES ARE NOT
 * CARTRIDGES. GbGameSession.start resolves a few megabytes on the
 * caller's thread and returns. A PSP image is 0.5–2 GB: the resolver
 * may have to copy all of it (see PspRomResolver for the storage cost,
 * which is real and recorded), and psp_load_rom then parses it. Doing
 * that on the button's thread would freeze the launcher — and TalkBack
 * with it — for the whole copy, so the load runs on a worker thread and
 * the result arrives through the caller's callback on the main thread.
 * A generation counter keeps a stop (Quit, or the Activity being
 * destroyed) that lands mid-load from resurrecting a session nobody is
 * waiting for: the load still completes natively, then is torn down
 * instead of started.
 *
 * ⛔ AUDIO IS THE SESSION'S OWN THREAD. The core mixes at 32768 Hz into
 * a ring the frame loop fills (Core/psp_core.cpp resamples to the app's
 * rate, the contract psp_read_audio documents); this session drains the
 * ring into an AudioTrack from a thread that lives exactly as long as
 * the session — started when a load lands, stopped and joined in
 * [stop], before the core is destroyed, so the drain never reads a dead
 * core. Game Boy has no audio path on Android today (a standing TODO in
 * the GB session's world); PSP ships with one because the core already
 * mixes the game's sound and leaving it unplayed would make every PSP
 * game a silent movie. The drain is gated by Settings' Game sound
 * switch ([GameSoundSettings], parity stage 3 — iOS's audioEnabled):
 * with it off the drain still runs and the cue synth still mixes in,
 * but the game's own samples are silenced first, so the cues keep
 * sounding over a muted game exactly as they do on iOS.
 */
object PspGameSession {

    private const val TAG = "PspSession"

    /** The rate the core hands audio out at (Core/psp_core.h). */
    private const val AUDIO_RATE = 32768

    /** Bytes in one stereo s16 frame at [AUDIO_RATE]. */
    private const val AUDIO_FRAME_BYTES = 4

    /**
     * The AudioTrack's capacity, in frames (~62 ms at [AUDIO_RATE]).
     * Small on purpose: whatever the track can hold is latency between
     * a press and its sound (see [audioLoop]'s lead bound).
     */
    private const val AUDIO_BUFFER_FRAMES = 2048

    /**
     * The most the drain lets written audio run ahead of the track's
     * playback head, in frames (~50 ms at [AUDIO_RATE]). The bound
     * that keeps a press's sound a press's sound and not a late echo
     * of it: see [audioLoop]. Measured 3,200 frames (~98 ms) steady on
     * device 2026-12-25 with a ~0.5 s perceived lag on the phone
     * speakers; halved here beside the core ring cut in psp_core.cpp.
     */
    private const val AUDIO_MAX_LEAD_FRAMES = AUDIO_RATE / 20

    /** One drain read, in frames (~31 ms): the lead bound's granularity. */
    private const val AUDIO_CHUNK_FRAMES = 1024

    /**
     * The cushion the drain writes into the track BEFORE anything
     * plays it, in frames (~94 ms at [AUDIO_RATE]) — capped by the
     * track's real capacity in [audioLoop]. A track set playing empty
     * can underrun inside its startup window and be removed by
     * AudioFlinger before the drain's first chunks land; that removal
     * is half of the round-2 deadlock (see [audioLoop]). A cushion
     * already in the buffer gives playback something to consume from
     * the first instant.
     */
    private const val AUDIO_PRIME_FRAMES = 3072

    /**
     * How long the playback head may sit frozen while the lead gate
     * is holding writes before the drain treats the track as wedged
     * and revives it, in milliseconds. Keyed on TIME with a frozen
     * head, never on lead size: the round-2 gate capped the lead
     * itself, so a lead-keyed escape was unreachable by construction
     * (see [audioLoop]).
     */
    private const val AUDIO_HEAD_STALL_MS = 250L

    /**
     * The application context, kept from [start] so the per-frame cue
     * poll can read the battle-cues switch (see [pollCues]). An
     * application context outlives nothing it shouldn't; holding it is
     * the standard arrangement.
     */
    @Volatile
    private var appContext: Context? = null

    /** True once a disc image is loaded and the core is running. */
    @Volatile
    private var running = false

    /** The last failure, for the screen to speak instead of guessing. */
    @Volatile
    private var lastError: String = ""

    /** Bumped by every start and every stop; a stale load must not land. */
    @Volatile
    private var generation = 0

    /** The loaded game's DISC_ID (e.g. ULUS10437), once a load lands. */
    @Volatile
    private var gameCode: String = ""

    /** The adapter the native host selected for the loaded game, or "". */
    @Volatile
    private var selectedAdapterId: String = ""

    /** The selected adapter's display name, or "" when there is none. */
    @Volatile
    private var selectedAdapterName: String = ""

    /**
     * The adapter's latest readiness answer, refreshed once a frame by
     * [runFrame]. The command buttons and the pad echoes gate on this —
     * the same shape as iOS, where GameSession forwards pad echoes only
     * while its adapterReady flag stands.
     */
    @Volatile
    private var adapterReadyNow: Boolean = false

    fun romExtensions(): Set<String> = PspAccessibilityScript.ROM_EXTENSIONS

    fun handlesExtension(extension: String?): Boolean =
        PspAccessibilityScript.handlesExtension(extension)

    /**
     * True when this build can actually run PSP games.
     *
     * ⛔ ASK THE CORE, NOT THE PACKAGE. The GB probe reads the APK's own
     * entries, which works there because the frontend .so's presence is
     * the whole question. Here the cores SHARE that .so, so its presence
     * says nothing about PSP — the question is whether the PSP surface
     * was compiled into it, and the only honest witness is the JNI probe
     * that exists exactly when it was (see PspAccessibilityScript). On
     * armeabi-v7a the call throws UnsatisfiedLinkError; that throw is
     * the "no", caught here. Still fail-closed, like the GB probe.
     */
    fun coreAvailable(context: Context): Boolean {
        return try {
            PspAccessibilityScript.isCoreLinked()
        } catch (e: UnsatisfiedLinkError) {
            // The armeabi-v7a answer: the surface is not in the .so.
            Log.w(TAG, "PSP path unavailable: ${e.message}")
            false
        } catch (t: Throwable) {
            Log.w(TAG, "PSP path unavailable: ${t.message}")
            false
        }
    }

    /**
     * Point announcements at the live-region view.
     *
     * ⛔ THE SAME TWO-STEP AS GbGameSession, FOR THE SAME REASON. The
     * attach that happens during composition forwards to a speech bridge
     * that does not exist yet (it is built when a game starts) and is
     * silently a no-op; without the re-forward in [start] the view stays
     * null for the whole session and the bridge speaks through
     * TextToSpeech on top of the screen reader — two voices on one
     * output. MainActivity calls this from the same SideEffect as the GB
     * session's attach; both store the same view and forward to the same
     * AccessibilityScript, so the duplication is two lines, not two
     * mechanisms.
     */
    fun attachAnnouncementView(view: View) {
        storedAnnouncementView = view
        AccessibilityScript.setAnnouncementView(view)
    }

    @Volatile
    private var storedAnnouncementView: View? = null

    /**
     * Load a PSP disc image and start the core. [onResult] is called on
     * the main thread with null on success, or a player-facing message
     * on failure. See the class doc for why this is not
     * GbGameSession.start's synchronous shape.
     */
    fun start(activity: Activity, uri: Uri, onResult: (String?) -> Unit) {
        val gen = ++generation
        val app = activity.applicationContext
        appContext = app
        val main = Handler(Looper.getMainLooper())
        val worker = Thread {
            val error = loadOnWorker(app, uri)
            main.post {
                if (gen != generation) {
                    // Stopped (or superseded) while loading: the load's
                    // native core, if it got that far, is torn down
                    // rather than left running ownerless.
                    if (error == null) teardownNative()
                    return@post
                }
                if (error != null) {
                    lastError = error
                    onResult(error)
                    return@post
                }
                running = true
                lastHeartbeatFrame = 0L
                lastError = ""
                // The bridge exists now (built on demand, as the GB
                // session builds it when its reader starts), so the
                // stored view can actually be attached — the re-forward
                // described in attachAnnouncementView. The same bridge
                // is registered with the PSP adapter host: adapter
                // speech lands on this one instance, like every other
                // system's speech in the app.
                val bridge = AccessibilityScript.speechBridge(app)
                try {
                    PspAccessibilityScript.setSpeechBridge(bridge)
                } catch (t: Throwable) {
                    Log.w(TAG, "PSP speech bridge registration threw: ${t.message}")
                }
                selectedAdapterId = try {
                    PspAccessibilityScript.adapterId()
                } catch (t: Throwable) {
                    ""
                }
                selectedAdapterName = try {
                    PspAccessibilityScript.adapterName()
                } catch (t: Throwable) {
                    ""
                }
                // ⛔ PER-GAME SETTINGS APPLY AT START (docs/design/
                // per-game-settings.md). Birth by Sleep's gauge-cue
                // mode is adapter state, so its effective value — the
                // game's override when one exists, else the global
                // default — is pushed into the adapter now, before the
                // first frame. The battle-cues gate needs no push: it
                // is app state, and pollCues resolves it per frame
                // against this same adapter id. Guarded like every
                // native call here: a build without the surface must
                // not fail the session's start over a setting.
                if (selectedAdapterId == GameSettings.ID_KHBBS) {
                    try {
                        PspAccessibilityScript.setHudGaugeCues(
                            GameSettings.effectiveHudGaugeCuesSound(app, selectedAdapterId),
                        )
                    } catch (t: Throwable) {
                        Log.w(TAG, "HUD gauge-cue setting not applied: ${t.message}")
                    }
                }
                storedAnnouncementView?.let { AccessibilityScript.setAnnouncementView(it) }
                startAudio()
                Log.i(TAG, "PSP session running: $gameCode")
                Log.i(TAG, "PSP core: ${PspAccessibilityScript.coreMode()}")
                Log.i(TAG, "PSP speech: ${bridge.announcementState()}")
                onResult(null)
            }
        }
        worker.name = "psp-load"
        worker.start()
    }

    /** The worker-thread half of [start]: resolve, extract, load, start. */
    private fun loadOnWorker(context: Context, uri: Uri): String? {
        val romPath = PspRomResolver.resolve(context, uri)
            ?: return "Could not read that game file."
        val assetDir = PspAccessibilityScript.extractAssets(context)
            ?: return "The PSP core's files could not be prepared."
        // The memstick lives under filesDir, NOT beside the resolver's
        // cache copy: savedata must survive cache eviction.
        val memstick = File(context.filesDir, "ppsspp-memstick")
        if (!memstick.isDirectory && !memstick.mkdirs()) {
            return "The PSP save folder could not be created."
        }
        // The debug channel's folder goes in before the load too, so the
        // new core reads cmd.txt from its first frame. Never fatal: a
        // missing folder only means no file-driven commands.
        try {
            PspAccessibilityScript.setDebugDir(DebugChannel.dir(context))
        } catch (t: Throwable) {
            Log.w(TAG, "debug channel folder not set", t)
        }
        val loaded = try {
            PspAccessibilityScript.loadRom(romPath, memstick.absolutePath, assetDir)
        } catch (t: Throwable) {
            Log.e(TAG, "PSP load threw", t)
            return "The PSP core is not in this build."
        }
        if (!loaded) {
            val why = PspAccessibilityScript.lastError()
            return if (why.isNotEmpty()) {
                "That PSP game could not be loaded. $why"
            } else {
                "That PSP game could not be loaded."
            }
        }
        gameCode = PspAccessibilityScript.gameCode()
        if (!PspAccessibilityScript.startCore()) {
            val why = PspAccessibilityScript.lastError()
            teardownNative()
            return if (why.isNotEmpty()) {
                "That PSP game could not be started. $why"
            } else {
                "That PSP game could not be started."
            }
        }
        return null
    }

    /**
     * Stop the session: audio first (joined, so nothing is still
     * draining), then the core. Safe with nothing running — including on
     * builds with no PSP core, where the native stop's absence is
     * swallowed by [teardownNative]. MainActivity.onDestroy calls this
     * unconditionally, next to GbGameSession.stop().
     */
    fun stop() {
        generation++
        running = false
        heldButtons.clear()
        try {
            PspAccessibilityScript.setAnalog(0f, 0f)
        } catch (t: Throwable) {
            // No PSP surface in this build.
        }
        selectedAdapterId = ""
        selectedAdapterName = ""
        adapterReadyNow = false
        // Silence the cue as well as the game: a tone left running
        // after the session ends would outlive the game it described.
        PspCueSynth.silenceAll()
        stopAudio()
        teardownNative()
    }

    private fun teardownNative() {
        try {
            PspAccessibilityScript.setSpeechBridge(null)
        } catch (t: Throwable) {
            // No PSP surface in this build; nothing to clear.
        }
        try {
            PspAccessibilityScript.stopCore()
        } catch (t: Throwable) {
            Log.w(TAG, "PSP stop threw: ${t.message}")
        }
    }

    /** One emulated frame. Driven from the Compose frame clock, see [rememberPspFrameClock]. */
    fun runFrame() {
        if (!running) return
        val ok = try {
            PspAccessibilityScript.runFrame()
        } catch (t: Throwable) {
            false
        }
        if (!ok) {
            // The core stopped answering mid-session: end it the way
            // Quit would, rather than leaving a "running" screen over a
            // dead core.
            val why = try {
                PspAccessibilityScript.lastError()
            } catch (t: Throwable) {
                ""
            }
            Log.e(TAG, "PSP frame failed, ending the session: $why")
            stop()
            return
        }
        // The adapter's readiness is polled, not pushed: the native
        // host attaches lazily inside this call (its memory anchors
        // only exist once the game has booted), and the launcher's
        // reader buttons and pad echoes key off the answer.
        adapterReadyNow = try {
            PspAccessibilityScript.adapterReady()
        } catch (t: Throwable) {
            false
        }
        // The Game sound gate, resolved per frame like the cue gate
        // in pollCues: a flip in Settings lands on the next frame.
        appContext?.let { gameSoundOn = GameSoundSettings.gameSoundEnabled(it) }
        pollCues()
        val completed = try {
            PspAccessibilityScript.framesCompleted
        } catch (t: Throwable) {
            0L
        }
        if (completed >= lastHeartbeatFrame + 600L) {
            lastHeartbeatFrame = completed
            Log.i(TAG, "PSP running: frames=$completed audioFrames=$audioFramesWritten " +
                "audioHead=$audioHeadPosition audioLead=${audioFramesWritten - audioHeadPosition}")
        }
    }

    private var lastHeartbeatFrame = 0L

    /**
     * One frame of battle cues: the native host's single snapshot,
     * driven into [PspCueSynth] exactly the way iOS's refreshCue
     * drives its synth — the field answer wins over the lock answer,
     * the one-shots are voiced either way, and everything is gated by
     * the game's effective battle-cues value (its Per Game Settings
     * override, else the Settings switch; off by default). A null poll
     * (no adapter, or the reader not attached yet) silences the
     * beacon: the cue must never outlive the state that fed it.
     *
     * The poll costs one JNI call per frame and consumes the
     * adapter's one-frame events into that frame's snapshot — which
     * is why it lives here, once, and nowhere else: a second poller
     * would starve this one of beeps the adapter raises exactly once.
     */
    private fun pollCues() {
        val poll = try {
            PspAccessibilityScript.cuePoll()
        } catch (t: Throwable) {
            null
        }
        if (poll == null) {
            PspCueSynth.silenceAll()
            return
        }
        val ctx = appContext
        // The gate is the loaded game's EFFECTIVE battle-cues value —
        // its Per Game Settings override when one exists, else the
        // global switch — resolved per frame from the store (two cheap
        // reads against the in-memory prefs cache), so a change in
        // Settings or the panel takes hold on the next frame.
        val on = ctx != null && GameSettings.effectiveBattleCues(ctx, selectedAdapterId)
        if (poll.field) {
            PspCueSynth.silenceLockBeacon()
            PspCueSynth.updateFieldBeacon(
                poll.kind, poll.bearing, poll.fieldDist, poll.headingLive, poll.elevation, on,
            )
        } else {
            PspCueSynth.silenceFieldBeacon()
            PspCueSynth.updateBeacon(poll.state, poll.dist, on)
        }
        PspCueSynth.updateOneShots(
            poll.healthBits, poll.foeHz, poll.foePan, poll.ownHz, poll.ownPan, on,
        )
        // The Active Guard window (Attack of the Saiyans): a
        // continuous cue from the same snapshot — the rising sweep
        // is voiced every frame the window is open, so it rides this
        // same per-frame poll and the same gate, exactly as iOS's
        // refreshCue drives its guard poll beside the health poll.
        PspCueSynth.updateGuard(
            poll.guardActive, poll.guardFrac, poll.guardBeat, on,
        )
    }

    // ---- the emulated pad ---------------------------------------------------
    //
    // ⛔ PER-BUTTON, NOT A MASK. mGBA takes the whole pad state in one call
    // (GbGameSession pushes a mask); the psp_* ABI latches one button per
    // call (psp_set_button). So press and release forward as they happen,
    // and the held set is remembered only so stop() leaves nothing stuck —
    // the core is destroyed there anyway, this is belt and braces.

    private val heldButtons = mutableSetOf<Int>()

    fun pressButton(button: Int) {
        if (!running) return
        heldButtons.add(button)
        PspAccessibilityScript.setButton(button, true)
        forwardPadEcho(button)
    }

    fun releaseButton(button: Int) {
        heldButtons.remove(button)
        if (running) PspAccessibilityScript.setButton(button, false)
    }

    /**
     * Drive the PSP's analog stick: -1..1, +y down. The touch controls'
     * movement pad calls this for games whose movement is the stick
     * (Dissidia's D-pad is camera). Routed through the same core call the
     * physical pad's stick uses (poke_set_analog).
     */
    fun setStick(x: Float, y: Float) {
        if (!running) return
        try {
            PspAccessibilityScript.setAnalog(x, y)
        } catch (t: Throwable) {
            // No PSP surface in this build; nothing to move.
        }
    }

    /** Release a held button a moment later, for the screen-reader click path. */
    fun releaseButtonSoon(button: Int) {
        Handler(Looper.getMainLooper()).postDelayed(
            { releaseButton(button) },
            120L,
        )
    }

    // ---- savestates ---------------------------------------------------------
    //
    // Whole-core PPSSPP states (psp_save_state's contract, the same one iOS
    // exposes): one slot per game, named by DISC_ID, under filesDir —
    // states must survive cache eviction, like the memstick does.

    private fun stateFile(context: Context): File {
        val dir = File(context.filesDir, "ppsspp-states")
        if (!dir.isDirectory) dir.mkdirs()
        val name = if (gameCode.isNotEmpty()) gameCode else "psp"
        return File(dir, "$name.state")
    }

    fun saveState(context: Context): Boolean {
        if (!running) return false
        val ok = try {
            PspAccessibilityScript.saveState(stateFile(context).absolutePath)
        } catch (t: Throwable) {
            false
        }
        if (!ok) Log.w(TAG, "PSP save state failed")
        return ok
    }

    fun loadState(context: Context): Boolean {
        if (!running) return false
        val file = stateFile(context)
        if (!file.isFile) return false
        return try {
            PspAccessibilityScript.loadState(file.absolutePath)
        } catch (t: Throwable) {
            false
        }
    }

    /**
     * True when a saved state exists for the loaded game. Settings'
     * Load state button picks its spoken answer from this — "No
     * saved state yet." versus a load that failed — the distinction
     * iOS's loadState makes the same way.
     */
    fun hasSavedState(context: Context): Boolean = stateFile(context).isFile
    // ---- the picture ---------------------------------------------------------
    //
    // The session screen's game picture (the iOS app's FrameImage): the
    // core's current frame as RGBA8888 ints plus its size, or null when
    // no frame can be had. Guarded like every native call in this
    // session — on a build without the PSP surface the picture is
    // simply absent, never a crash in a UI poll. The caller confines
    // this to its picture composable's own cadence, NOT the frame
    // clock: the readback is a copy of a staged frame, and the player
    // who has the picture switched off never pays for it at all (the
    // composable is not composed then — see LauncherScreen).

    /** The current frame (pixels, width, height), or null. */
    fun currentFrame(): Triple<IntArray, Int, Int>? {
        if (!running) return null
        return try {
            PspAccessibilityScript.currentFrame()
        } catch (t: Throwable) {
            null
        }
    }

    // ---- the reader (stage 4) ----------------------------------------------
    //
    // The command surface the launcher's PSP screen drives. It mirrors
    // iOS's GameSession split: sendAdapterCommand returns the native
    // verdict and the SCREEN speaks a refusal (the two lines are iOS's),
    // while the pad echoes below are forwarded silently — exactly like
    // iOS's forwardPadCommand, a swallowed refusal makes directional
    // presses repeat "not ready" forever, which is worse than silence.

    /** The selected adapter's registry id, or "" when the game has no reader. */
    val adapterId: String get() = selectedAdapterId

    /** The selected adapter's display name, or "" when the game has no reader. */
    val adapterName: String get() = selectedAdapterName

    /** The adapter's latest readiness answer (see [runFrame]'s poll). */
    val isAdapterReady: Boolean get() = adapterReadyNow

    /**
     * Send one reader command (a [PspAdapterCommands] value). True when
     * the adapter took it; false is the native refusal (no adapter, out
     * of range, not ready), and speaking it is the caller's job.
     */
    fun sendAdapterCommand(command: Int): Boolean {
        if (!running) return false
        return try {
            PspAccessibilityScript.adapterCommand(command)
        } catch (t: Throwable) {
            false
        }
    }

    /**
     * Stop speech: the platform voice AND the adapter's queue, the two
     * halves iOS's GameSession.stopSpeech performs (its platform stop
     * plus the StopSpeech command the core intercepts). PSP has a direct
     * speech stop — the bridge — so there is no script-side stop here.
     */
    fun stopSpeech(context: Context) {
        try {
            AccessibilityScript.speechBridge(context.applicationContext).stop()
        } catch (t: Throwable) {
            // No bridge to stop; the command below is a no-op then too.
        }
        try {
            PspAccessibilityScript.adapterCommand(PspAdapterCommands.STOP_SPEECH)
        } catch (t: Throwable) {
            // No PSP surface in this build; nothing queued to stop.
        }
    }

    /**
     * Re-read the newest spoken line, or step one line further back
     * through what was spoken — the shared bridge's spoken-history
     * walk (see AccessibilitySpeech), iOS's RepeatNewest /
     * RepeatOlder pair. The bridge is where PSP speech converges
     * too (the adapter host speaks through it), so one walk covers
     * both consoles' lines. False when there is nothing (older) to
     * repeat; speaking the refusal is the screen's job, as it is for
     * iOS's callers.
     */
    fun repeatLastSpeech(): Boolean = AccessibilityScript.repeatLastSpeech()

    fun repeatOlderSpeech(): Boolean = AccessibilityScript.repeatOlderSpeech()

    /**
     * Forward one pad press to the adapter as its echo command — the
     * adapter.h echo contract, in this pad's own button names: face
     * buttons are the on-screen keyboard's keys while a text entry is
     * open (Cross types, Circle erases, Square spaces, Select shifts,
     * Start finishes, L and R change the keyboard's language), and the D-pad steps menus and value lists
     * whether or not the game is showing one (each adapter decides;
     * the echo is how DBZ: Another Road's target ring turns, for one).
     * Only while the adapter stands ready, and only on the press —
     * iOS's InputBridge.echoPadCommand is the same shape.
     */
    private fun forwardPadEcho(button: Int) {
        val command = when (button) {
            PspKeys.CROSS -> PspAdapterCommands.OSK_TYPE
            PspKeys.CIRCLE -> PspAdapterCommands.OSK_DELETE
            PspKeys.SQUARE -> PspAdapterCommands.OSK_SPACE
            PspKeys.SELECT -> PspAdapterCommands.OSK_SHIFT
            PspKeys.START -> PspAdapterCommands.OSK_FINISH
            PspKeys.L -> PspAdapterCommands.OSK_PREV_LANG
            PspKeys.R -> PspAdapterCommands.OSK_NEXT_LANG
            PspKeys.UP -> PspAdapterCommands.MENU_PREV
            PspKeys.DOWN -> PspAdapterCommands.MENU_NEXT
            PspKeys.LEFT -> PspAdapterCommands.MENU_LEFT
            PspKeys.RIGHT -> PspAdapterCommands.MENU_RIGHT
            else -> return
        }
        if (!adapterReadyNow) return
        try {
            PspAccessibilityScript.adapterCommand(command)
        } catch (t: Throwable) {
            // The echo path stays silent (see the section note).
        }
    }

    // ---- audio --------------------------------------------------------------

    /**
     * The Game sound switch's current value, refreshed once a frame
     * by [runFrame] from the store (the same per-frame resolution
     * [pollCues] gives the battle-cues gate, so a flip in Settings
     * takes hold on the next frame) and read by the drain thread.
     * True until the first frame says otherwise: sound on is both
     * the setting's default and the behaviour this session shipped
     * with before the switch existed.
     */
    @Volatile
    private var gameSoundOn = true

    @Volatile
    private var audioRunning = false

    private var audioThread: Thread? = null
    private var audioTrack: AudioTrack? = null

    @Volatile
    private var audioFramesWritten = 0L

    /** The track's playback head, as last read by the drain (heartbeat evidence). */
    @Volatile
    private var audioHeadPosition = 0L

    private fun startAudio() {
        val minBuffer = AudioTrack.getMinBufferSize(
            AUDIO_RATE,
            AudioFormat.CHANNEL_OUT_STEREO,
            AudioFormat.ENCODING_PCM_16BIT,
        )
        if (minBuffer <= 0) {
            Log.w(TAG, "PSP audio unavailable: min buffer size $minBuffer")
            return
        }
        val track = try {
            AudioTrack.Builder()
                .setAudioAttributes(
                    AudioAttributes.Builder()
                        .setUsage(AudioAttributes.USAGE_GAME)
                        .setContentType(AudioAttributes.CONTENT_TYPE_SONIFICATION)
                        .build()
                )
                .setAudioFormat(
                    AudioFormat.Builder()
                        .setEncoding(AudioFormat.ENCODING_PCM_16BIT)
                        .setSampleRate(AUDIO_RATE)
                        .setChannelMask(AudioFormat.CHANNEL_OUT_STEREO)
                        .build()
                )
                // [AUDIO_BUFFER_FRAMES] of stereo s16 (~62 ms), or the
                // platform minimum if larger. This used to ask for
                // ~0.5 s (AUDIO_RATE * 2 bytes): the track then stood
                // full of already-written audio, and a sound the core
                // made for a press waited behind all of it to be heard
                // -- measured on device 2026-11-11 as presses answering
                // late in an otherwise smooth session.
                .setBufferSizeInBytes(maxOf(minBuffer, AUDIO_BUFFER_FRAMES * AUDIO_FRAME_BYTES))
                .setTransferMode(AudioTrack.MODE_STREAM)
                .build()
        } catch (t: Throwable) {
            Log.w(TAG, "PSP audio unavailable: ${t.message}")
            return
        }
        audioTrack = track
        audioFramesWritten = 0L
        audioHeadPosition = 0L
        audioRunning = true
        // ⛔ NOT play()ed here. The drain primes a cushion of frames
        // into the track first and plays it from inside [audioLoop]:
        // a track set playing empty underran inside its startup
        // window on device (2026-11-11, round 2's first session —
        // removed by AudioFlinger 434 ms after start, head frozen at
        // 411), and the lead gate then held writes forever waiting
        // for that frozen head to move. Priming first removes the
        // underrun; the gate's time-based escape (see [audioLoop])
        // covers a removal that happens anyway.
        val thread = Thread { audioLoop(track) }
        thread.name = "psp-audio"
        audioThread = thread
        thread.start()
        Log.i(TAG, "PSP audio started: AudioTrack at $AUDIO_RATE Hz, stereo, " +
            "buffer ${track.bufferSizeInFrames} frames, lead bound $AUDIO_MAX_LEAD_FRAMES frames")
    }

    /**
     * The drain: ring -> cue mix -> AudioTrack, for the session's life.
     *
     * ⛔ THE LEAD OVER PLAYBACK IS BOUND, OR PRESSES ANSWER LATE. The
     * core produces audio at the track's own rate (60 emulated steps a
     * second, ~548 samples a step at 32768 Hz), but the frame clock's
     * batching and the resampler's rounding leave a small surplus, so an
     * ungated drain fills every buffer it is given and stands there:
     * before this bound, the native ring (371 ms at capacity) plus a
     * ~0.5 s track buffer meant a cursor blip the core made on a press
     * could wait the better part of a second behind older audio before
     * being heard -- smooth sound, late answers, measured on device
     * 2026-11-11 in the fixed build's first session. So before reading
     * more, the loop compares what it has written with the track's own
     * playback head and waits while the lead exceeds
     * [AUDIO_MAX_LEAD_FRAMES]: written-minus-played can then never
     * exceed that bound plus one [AUDIO_CHUNK_FRAMES] read (~131 ms
     * worst case), whatever the panel or the surplus do. The surplus
     * itself backs into the ring, whose push side already drops its
     * oldest samples at capacity -- the sink the core's audio contract
     * built for exactly this (System_AudioPushSamples).
     *
     * ⛔ PRIME BEFORE PLAY, AND ESCAPE ON TIME, NEVER ON LEAD. Round 2
     * shipped the bound above with a lead-based failsafe (a head past
     * a full second of lead was treated as broken and the gate opened)
     * and deadlocked in its first on-device session (pid 15235,
     * 2026-11-11): play() was called on an empty track, which underran
     * 434 ms in; AudioFlinger removed it (BUFFER TIMEOUT) and its
     * playbackHeadPosition froze at 411. The drain had written 3,687
     * frames, so the lead sat in the gate's sleep band -- and could
     * never climb past it, because the gate itself caps the lead at
     * the bound plus one chunk. The failsafe was unreachable by
     * construction: the drain slept forever waiting for a head that
     * only a write could revive, while the gate forbade the write.
     * Sixteen heartbeats, audioFrames frozen at 3687, emulation and
     * speech perfect, sound zero. So now the drain primes a cushion
     * of frames into the track before anything plays it (each priming
     * write capped by the room left to the target, so a pre-play
     * write can never block on a full buffer), and while the gate
     * holds, a head frozen for [AUDIO_HEAD_STALL_MS] is revived by
     * force: one chunk written anyway -- a write is what reactivates
     * a removed track -- and flush() + play() if even that does not
     * move the head within another stall interval. The escape is
     * keyed on elapsed time with a frozen head, never on lead size;
     * the bound above governs untouched once the track is genuinely
     * playing.
     */
    private fun audioLoop(track: AudioTrack) {
        val buffer = ShortArray(AUDIO_CHUNK_FRAMES * 2)
        // The track's real capacity can exceed the request (the
        // platform minimum overrides upward -- 3,942 frames for a
        // 2,048 request on device), so prime against the real number.
        val bufferFrames = try {
            track.bufferSizeInFrames
        } catch (t: Throwable) {
            AUDIO_BUFFER_FRAMES
        }
        val primeTarget = minOf(bufferFrames, AUDIO_PRIME_FRAMES).toLong()
        var playing = false
        var lastHead = -1L
        var headAdvancedAtMs = SystemClock.uptimeMillis()
        // The wedged-head revive state: stage 0 = no attempt yet this
        // stall (a forced write is next), 1 = a write was forced (a
        // flush + replay is next); the attempt's time bounds the next.
        var reviveStage = 0
        var reviveAtMs = 0L

        fun readHead(): Long = try {
            track.playbackHeadPosition.toLong() and 0xFFFF_FFFFL
        } catch (t: Throwable) {
            audioFramesWritten
        }

        // One ring read, handled exactly as every write is (silence
        // for the sound switch, cue mix, blocking write), with at
        // most [maxFrames] of it written. Returns the frames written;
        // 0 when the ring is dry. Samples read past [maxFrames] are
        // dropped — that overshoot exists only at the priming cap,
        // during startup.
        fun drainChunk(maxFrames: Int): Int {
            val frames = try {
                PspAccessibilityScript.readAudio(buffer, AUDIO_CHUNK_FRAMES)
            } catch (t: Throwable) {
                0
            }
            if (frames <= 0) return 0
            // Game sound off: the game's samples are silenced BEFORE
            // the cue mix, never instead of draining — the ring must
            // keep emptying or the core's audio backs up, and the cues
            // must keep sounding over a muted game (iOS's split
            // between audioEnabled and the cue switch, honoured at the
            // one place they meet).
            if (!gameSoundOn) {
                java.util.Arrays.fill(buffer, 0, frames * 2, 0)
            }
            // The cue synth mixes into the game's own audio here, at
            // the drain — the one output path, so cue and game can
            // never drift apart (see PspCueSynth). Silent unless a
            // frame poll armed a voice.
            PspCueSynth.render(buffer, frames)
            val toWrite = minOf(frames, maxFrames)
            if (toWrite > 0) {
                track.write(buffer, 0, toWrite * 2, AudioTrack.WRITE_BLOCKING)
                audioFramesWritten += toWrite
            }
            return toWrite
        }

        // Keep the track fed with silence while the core's ring is dry.
        // The emulation clock rides the Compose frame signal, so opening a
        // settings screen or any window transition stops the core for as
        // long as it is up (measured on device 2026-12-25: a 46 s pause
        // while Devin switched the speech engine). Writing nothing then
        // leaves the AudioTrack empty, AudioFlinger disables it for an
        // underrun and its head freezes; on return the session had to force
        // a write and flush+replay. Silence keeps the track alive and the
        // lead bound caps how much of it can sit ahead of the next sound.
        fun writeSilence(maxFrames: Int): Int {
            val n = minOf(maxFrames, AUDIO_CHUNK_FRAMES)
            if (n <= 0) return 0
            java.util.Arrays.fill(buffer, 0, n * 2, 0)
            PspCueSynth.render(buffer, n)
            track.write(buffer, 0, n * 2, AudioTrack.WRITE_BLOCKING)
            audioFramesWritten += n
            return n
        }

        // The loop's one pause: false when interrupted, which every
        // caller treats as the session ending.
        fun sleepBriefly(): Boolean = try {
            Thread.sleep(4)
            true
        } catch (e: InterruptedException) {
            false
        }

        while (audioRunning) {
            val head = readHead()
            audioHeadPosition = head
            val now = SystemClock.uptimeMillis()
            if (head != lastHead) {
                lastHead = head
                headAdvancedAtMs = now
                reviveStage = 0
            }

            if (!playing) {
                // Priming: nothing consumes yet, so the head is 0 and
                // the frames written ARE the cushion. Each write is
                // capped by the room left to the target, so a pre-play
                // write can never block waiting for a drain nothing
                // has started. A dry ring just delays play() until the
                // cushion exists — the core produces from its first
                // frames.
                val room = primeTarget - audioFramesWritten
                if (room <= 0L) {
                    try {
                        track.play()
                    } catch (t: Throwable) {
                        Log.w(TAG, "PSP audio: play after priming threw: ${t.message}")
                    }
                    playing = true
                    headAdvancedAtMs = now
                    Log.i(TAG, "PSP audio playing: primed $audioFramesWritten frames " +
                        "into a $bufferFrames-frame track")
                    continue
                }
                if (drainChunk(room.toInt()) == 0 && !sleepBriefly()) break
                continue
            }

            val lead = audioFramesWritten - head
            if (lead > AUDIO_MAX_LEAD_FRAMES) {
                // Ahead of the bound: the track is still playing what
                // was already written, so sleep briefly rather than
                // read samples that would only deepen the queue —
                // UNLESS the head has stopped moving. A head frozen
                // past [AUDIO_HEAD_STALL_MS] while the gate holds
                // means AudioFlinger has likely removed the track;
                // only a write brings it back, so force one on time,
                // and escalate to flush + replay if even that write
                // does not move the head within another interval.
                val frozenMs = now - headAdvancedAtMs
                if (frozenMs > AUDIO_HEAD_STALL_MS && now - reviveAtMs > AUDIO_HEAD_STALL_MS) {
                    if (reviveStage == 0) {
                        Log.w(TAG, "PSP audio: head frozen at $head for $frozenMs ms " +
                            "with lead $lead; forcing a write to revive the track")
                        reviveStage = 1
                    } else {
                        Log.w(TAG, "PSP audio: head still frozen at $head after a " +
                            "forced write; flushing and replaying the track")
                        try {
                            track.flush()
                        } catch (t: Throwable) {
                            // The replay below is the recovery either way.
                        }
                        try {
                            track.play()
                        } catch (t: Throwable) {
                            Log.w(TAG, "PSP audio: replay after flush threw: ${t.message}")
                        }
                    }
                    drainChunk(AUDIO_CHUNK_FRAMES)
                    reviveAtMs = now
                }
                if (!sleepBriefly()) break
                continue
            }
            // Under the bound: feed the track. A dry ring gets
            // silence up to the bound (see writeSilence) rather than
            // an empty track AudioFlinger would disable; when the bound
            // is already reached it sleeps a moment until the head
            // frees room or the ring refills.
            if (drainChunk(Int.MAX_VALUE) == 0) {
                if (writeSilence((AUDIO_MAX_LEAD_FRAMES - lead).toInt()) <= 0 && !sleepBriefly()) break
            }
        }
    }

    private fun stopAudio() {
        audioRunning = false
        val thread = audioThread
        audioThread = null
        if (thread != null) {
            try {
                thread.join(500)
            } catch (e: InterruptedException) {
                // The track is released below either way.
            }
        }
        val track = audioTrack
        audioTrack = null
        if (track != null) {
            try {
                track.stop()
            } catch (t: Throwable) {
                // Already stopped; releasing is what matters.
            }
            try {
                track.release()
            } catch (t: Throwable) {
                // Nothing useful to do with a failed release.
            }
        }
    }

    /** True once a PSP game is running, so the pad and commands can appear. */
    val isRunning: Boolean get() = running

    /** The loaded game's DISC_ID, or "" before a load lands. */
    val loadedGameCode: String get() = gameCode
}

/**
 * The PSP button ids, in the shared core's pad order (pokecore.h's
 * POKE_BTN_*). Core/oga_core.cpp's kPadToPsp translates these shared
 * slots onto PPSSPP's PSP_BTN_* order.
 *
 * ⛔ THESE ARE THE SHARED CORE'S SLOTS, NOT A UI CONVENTION — the same
 * warning as Ps1Keys / GenesisKeys: a wrong slot is a wrong button with
 * no error anywhere. The launcher contract test checks this object
 * against pokecore.h and verifies kPadToPsp lands every slot on the
 * same-named PSP_BTN_*.
 */
object PspKeys {
    const val CROSS = 0      // POKE_BTN_A -> PSP_BTN_CROSS
    const val CIRCLE = 1     // POKE_BTN_B -> PSP_BTN_CIRCLE
    const val SELECT = 2     // POKE_BTN_SELECT -> PSP_BTN_SELECT
    const val START = 3      // POKE_BTN_START -> PSP_BTN_START
    const val RIGHT = 4      // POKE_BTN_RIGHT -> PSP_BTN_RIGHT
    const val LEFT = 5       // POKE_BTN_LEFT -> PSP_BTN_LEFT
    const val UP = 6         // POKE_BTN_UP -> PSP_BTN_UP
    const val DOWN = 7       // POKE_BTN_DOWN -> PSP_BTN_DOWN
    const val R = 8          // POKE_BTN_R -> PSP_BTN_R
    const val L = 9          // POKE_BTN_L -> PSP_BTN_L
    const val TRIANGLE = 10  // POKE_BTN_X -> PSP_BTN_TRIANGLE
    const val SQUARE = 11    // POKE_BTN_Y -> PSP_BTN_SQUARE
}

/**
 * The oga::Command values the PSP screen and pad can send, as raw ints.
 *
 * ⛔ THESE ARE THE C ABI'S VALUES, NOT A UI CONVENTION — adapter.h's
 * Command enum is append-only because the integer IS the cross-language
 * contract ("Swift mirrors these integer values exactly" is its own
 * header's rule, and Android now does too). Only the commands in some
 * PSP adapter's iOS-supported set, the pad echoes, and the core's own
 * StopSpeech are mirrored here; the launcher contract test checks every
 * value below against Core/adapter.h itself.
 */
object PspAdapterCommands {
    const val WHERE_AM_I = 0
    const val NEXT_ALLY = 1
    const val PREV_ALLY = 2
    const val NEXT_ENEMY = 3
    const val PREV_ENEMY = 4
    const val NEXT_UNACTED_ALLY = 5
    const val DUMP_STATE = 6
    const val MENU_STATE = 7
    const val MENU_NEXT = 8
    const val MENU_PREV = 9
    const val MENU_LEFT = 10
    const val MENU_RIGHT = 11
    const val CUST_TOGGLE = 12
    const val CHAR_TOGGLE = 13
    const val OSK_TOGGLE = 31
    const val OSK_TYPE = 32
    const val OSK_DELETE = 33
    const val OSK_SPACE = 34
    const val OSK_SHIFT = 35
    const val OSK_FINISH = 36
    const val STOP_SPEECH = 37
    const val STATUS = 40
    const val GUIDE = 41
    const val ENEMIES = 43
    const val OSK_PREV_LANG = 45
    const val OSK_NEXT_LANG = 46
}

/**
 * Drives the PSP core while a PSP game runs: 60 emulated frames per
 * wall-clock second -- the PSP's own 60 Hz rate -- accumulated against
 * the Compose frame signal.
 *
 * The twin of GbGameSession.kt's rememberFrameClock, kept beside its
 * own session for the same reason that one is beside its. One
 * runFrame() advances exactly one emulated 1/60 s frame (psp_frame
 * runs 1/60 s chunks to the next vblank), and the core produces ~548
 * audio samples per step at the app's 32768 Hz (measured with a host
 * probe against this core: 548.3 samples per psp_frame over 300
 * frames of Dissidia). 60 steps a second is ~32,900 samples a second
 * against the 32768 the AudioTrack consumes: real time, with a small
 * surplus the drain's lead bound and ring drop absorb.
 *
 * ⛔ NOT 120 STEPS A SECOND. An earlier version drove 120, reasoning
 * from a device heartbeat that divided capped-drain audio frames by
 * frame count at a ~117 Hz panel and read ~282 samples per step. That
 * number was the AudioTrack's consumption over the emulated frame
 * rate, not the core's production -- it can never be met by 60 steps
 * because it is derived FROM the step rate -- so the "fix" doubled
 * emulation: 120 steps/s is two seconds of game time per wall second,
 * which the player hears as sped-up, raised-pitch audio while the
 * ring drops the overflow (Devin's 2026-12-25 report: PPSSPP audio
 * sped up). The console's own frame rate is the only correct pace.
 */
@Composable
fun rememberPspFrameClock(running: Boolean) {
    if (!running) return
    androidx.compose.runtime.LaunchedEffect(Unit) {
        var owed = 0.0
        var lastNanos = 0L
        while (true) {
            val now = androidx.compose.runtime.withFrameNanos { it }
            if (lastNanos != 0L) {
                owed += (now - lastNanos) / 1_000_000_000.0 * 60.0
            }
            lastNanos = now
            var steps = 0
            while (owed >= 1.0 && steps < 4) {
                PspGameSession.runFrame()
                owed -= 1.0
                steps++
            }
            // A long stall (a backgrounded minute, a frozen frame) must
            // not turn into a catch-up spiral: forgive the debt past
            // the per-tick cap.
            if (owed > 4.0) owed = 4.0
        }
    }
}
