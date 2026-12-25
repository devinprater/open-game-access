package me.magnum.melonds.accessibility

import android.content.Context
import android.provider.Settings
import android.speech.tts.TextToSpeech
import android.view.View
import android.view.accessibility.AccessibilityManager
import android.speech.tts.UtteranceProgressListener
import android.util.Log
import com.devin.opengameaccess.SpeechSettings
import com.devin.opengameaccess.SpeechVoice
import java.util.Locale
import java.util.concurrent.atomic.AtomicBoolean

/**
 * The voice for the Pokémon Access script.
 *
 * Every line main.lua says arrives here through
 * [AccessibilityScript]'s native speech callback (which fires on the emulator
 * thread, inside the frame loop), and goes straight to Android's
 * TextToSpeech. For a blind player this is the whole product: if speech does not
 * come out, nothing else the app does is usable.
 *
 * ⛔ THE NATIVE CALL MUST NEVER BLOCK. `speak()` is called from inside
 * nds->RunFrame()'s caller, so anything slow here stalls the emulated console.
 * TextToSpeech.speak() itself is asynchronous (it queues onto the TTS service),
 * which is exactly why it is used directly rather than through a coroutine.
 *
 * TTS engine bring-up is asynchronous too: the engine reports readiness through
 * OnInitListener, and the script may well say its first line before that lands.
 * Lines arriving early are held in [pendingSpeech] and flushed on init, because
 * dropping the loader line ("Pokemon black accessibility loader running.") is
 * precisely the message that tells the player the tool is alive.
 */
class AccessibilitySpeech(private val context: Context)
{
    companion object
    {
        private const val TAG = "PokemonAccess"
        private const val UTTERANCE_PREFIX = "pokemon-access"

        /** How many spoken lines are kept for the repeat walk and the
         * reading log — iOS caps its reading log at the same 400. */
        private const val HISTORY_MAX = 400
    }

    private var tts: TextToSpeech? = null
    private val ready = AtomicBoolean(false)
    private val pendingSpeech = ArrayDeque<Pair<String, Boolean>>()

    /**
     * The SandFly speech channel, built lazily on the first line sent to it
     * (see [sandFly]). Null until the player has chosen SandFly and a line
     * has been spoken.
     */
    private var sandFlyChannel: SandFlySpeech? = null

    /**
     * Everything this bridge has spoken, in order, newest last: the
     * repeat walk's ground and the reading log's content.
     *
     * iOS keeps its spoken history in the Core's announcement queue,
     * because the queue is the only thing there that knows what
     * actually reached the platform — a line suppressed as a duplicate
     * is correctly not repeatable there. On Android this bridge is
     * that thing: every script line and every app line converges on
     * [speakImmediately], whichever console produced it, so the
     * history lives here and nowhere else. Past the cap the oldest
     * lines fall off, and a walk that reaches the end of what is kept
     * refuses honestly rather than inventing an older line.
     *
     * Guarded by synchronizing on itself: lines arrive on the
     * emulator thread, the repeats are asked for on the UI thread.
     */
    private val spokenHistory = ArrayDeque<String>()

    /** Where the repeat walk is standing: an index into [spokenHistory]. */
    private var historyWalkIndex = -1

    /**
     * True while the walk itself is speaking, so a re-read line is not
     * recorded as a new line — the walk re-reads history, it does not
     * add to it. (A repeat queued because the TTS engine was still
     * starting flushes after this clears and does append; the walk
     * index simply lands back on the newest line, which is where a
     * flushed repeat leaves the player anyway.)
     */
    private var speakingFromHistory = false

    /**
     * The node game narration is announced through while a screen reader is
     * running. Set by the Activity once its views exist; null until then.
     */
    private var announcementView: android.view.View? = null

    /**
     * Point announcements at the running Activity's live-region view.
     *
     * Needed because this object outlives any one Activity and is created before
     * the views are: the bridge is built when the ROM loads, the Activity's layout
     * is inflated after. Held as a nullable reference rather than a constructor
     * argument for exactly that ordering.
     */
    fun setAnnouncementView(view: android.view.View?)
    {
        announcementView = view
    }

    /**
     * The announcement path's state in one line, for session logs:
     * whether a view is held, whether it stands in a window, and
     * whether a screen reader is the voice. The silent relaunched
     * session of 2026-11-11 logged every line as dispatched and left
     * no trace of which leg of this path was missing; a session that
     * logs this line at start cannot go silent unexplained.
     */
    fun announcementState(): String
    {
        val view = announcementView
        val viewState = when
        {
            view == null -> "view=none"
            view.isAttachedToWindow -> "view=attached"
            else -> "view=DETACHED"
        }
        return "$viewState screenReader=${if (screenReaderRunning()) "on" else "off"}"
    }

    /**
     * True when a screen reader is running, in which case it — not this class —
     * should be the voice.
     *
     * Mirrors the iOS engine, which hands announcements to VoiceOver when it is
     * running. Two independent voices reading the same product is not a subtle
     * problem: TalkBack and TextToSpeech each own an audio focus request, so they
     * interrupt and are interrupted by each other, and the player hears fragments
     * of both.
     */
    private fun screenReaderRunning(): Boolean
    {
        val manager = context.getSystemService(Context.ACCESSIBILITY_SERVICE) as? AccessibilityManager
            ?: return false
        return manager.isEnabled && manager.isTouchExplorationEnabled
    }

    fun init()
    {
        if (tts != null) return

        // TextToSpeech(context, listener) is deliberately given no engine name:
        // null means "the engine the player selected in system settings", and
        // passing an explicit name would freeze in whichever engine was default
        // at this instant instead of following a later change. The manifest
        // <queries> entry is what makes third-party engines visible to this app
        // at all on Android 11+ — without it the system default is reachable but
        // a player's own installed engine is not.
        tts = TextToSpeech(context.applicationContext) { status ->
            if (status == TextToSpeech.SUCCESS)
            {
                val localeResult = tts?.setLanguage(Locale.getDefault())
                if (localeResult == TextToSpeech.LANG_MISSING_DATA || localeResult == TextToSpeech.LANG_NOT_SUPPORTED)
                {
                    Log.w(TAG, "[pokemon-access] default locale not available for TTS; falling back to US English")
                    tts?.setLanguage(Locale.US)
                }

                // Honour the player's own speech rate, pitch and engine, which
                // they set because it is the speed and voice they can follow.
                //
                // Hard-coding 1.0f overrode all three. For a screen-reader user
                // that setting IS the interface: someone who has tuned their
                // device to a rate they can understand gets it silently reset by
                // this app, and a rate that is too fast is unusable rather than
                // merely annoying. Reading the actual settings is the only way
                // the app matches every other thing on the device that talks.
                applySystemSpeechPreferences()
                ready.set(true)
                val engine = runCatching { tts?.defaultEngine }.getOrNull()
                Log.i(TAG, "[pokemon-access] TTS ready, engine=${engine ?: "unknown"}")

                // Flush anything the script said while the engine was starting.
                synchronized(pendingSpeech)
                {
                    while (pendingSpeech.isNotEmpty())
                    {
                        val (text, interrupt) = pendingSpeech.removeFirst()
                        speakImmediately(text, interrupt)
                    }
                }
            }
            else
            {
                Log.e(TAG, "[pokemon-access] TTS engine failed to initialise (status $status)")
            }
        }

        tts?.setOnUtteranceProgressListener(object : UtteranceProgressListener()
        {
            override fun onStart(utteranceId: String?) {}
            override fun onDone(utteranceId: String?) {}
            @Deprecated("Deprecated in Java")
            override fun onError(utteranceId: String?) {}
        })
    }

    /** Called from the emulator thread through JNI. Must be fast and must not throw. */
    @Suppress("unused")
    fun speak(text: String, interrupt: Boolean)
    {
        if (text.isBlank()) return
        if (!ready.get())
        {
            // Hold it; the engine can take a moment to come up and the script's
            // very first line is the one that matters most.
            synchronized(pendingSpeech)
            {
                if (pendingSpeech.size < 32) pendingSpeech.addLast(text to interrupt)
            }
            init()
            return
        }
        speakImmediately(text, interrupt)
    }

    /** Called from the emulator thread through JNI when the script stops speech. */
    @Suppress("unused")
    fun stop()
    {
        sandFlyChannel?.stop()
        try
        {
            tts?.stop()
        }
        catch (e: Exception)
        {
            Log.w(TAG, "[pokemon-access] TTS stop failed", e)
        }
        synchronized(pendingSpeech) { pendingSpeech.clear() }
    }

    private var soundPool: android.media.SoundPool? = null
    private val soundIds = HashMap<String, Int>()

    /**
     * The cue sounds the GB/GBA reader plays as it walks a map ("wall", "pass",
     * "water", "stairs"...). `pan` is -100..100 and `volume` roughly 0..100, in
     * the game's own units.
     *
     * ⛔ ALSO CALLED FROM THE EMULATOR THREAD, so this must not block. SoundPool
     * loads are asynchronous and the load is only started once per path; playing
     * an id that has not finished loading is a no-op, which is the right
     * behaviour for a cue (a dropped beep is far better than a stalled frame).
     *
     * ⛔ AND IT MUST NOT THROW. A missing SoundPool (no audio device, an emulator
     * without audio) must leave the reader fully functional — a Lua error here
     * would end the whole session, which is the single worst failure this class
     * of app has.
     */
    @Suppress("unused")
    fun playSound(path: String, pan: Int, volume: Int)
    {
        try
        {
            if (path.isBlank()) return

            if (soundPool == null)
            {
                soundPool = android.media.SoundPool.Builder()
                    .setMaxStreams(4)
                    .setAudioAttributes(
                        android.media.AudioAttributes.Builder()
                            .setUsage(android.media.AudioAttributes.USAGE_GAME)
                            .setContentType(android.media.AudioAttributes.CONTENT_TYPE_SONIFICATION)
                            .build()
                    )
                    .build()
            }

            val pool = soundPool ?: return
            val id = soundIds[path] ?: run {
                val loaded = pool.load(path, 1)
                soundIds[path] = loaded
                loaded
            }
            if (id == 0) return

            val clampedVolume = volume.coerceIn(0, 100) / 100f
            // Pan: -100..100 -> 0f..1f, left to right.
            val clampedPan = pan.coerceIn(-100, 100)
            val left = (1f - (clampedPan + 100) / 200f)
            val right = 1f - left

            pool.play(id, left * clampedVolume, right * clampedVolume, 1, 0, 1.0f)
        }
        catch (e: Exception)
        {
            // Deliberately swallowed: see the note above.
            Log.w(TAG, "[pokemon-access] cue sound failed for $path: ${e.message}")
        }
    }

    /**
     * Mirror the device's own text-to-speech settings.
     *
     * Android exposes these as a contract that every other speaking app on the
     * device follows. Copying them is what makes this app sound like the rest of
     * the system instead of like itself — and it is the difference between
     * usable and not for a listener who has already tuned them.
     *
     * Each read is individually guarded: a device can be missing any of these
     * keys (a fresh install, a non-standard engine), and none of them is worth
     * crashing the voice over. A missing rate falls back to 1.0 rather than to
     * zero, which would be silence.
     */
    private fun applySystemSpeechPreferences()
    {
        val resolver = context.contentResolver
        val rate = runCatching {
            Settings.Secure.getInt(resolver, Settings.Secure.TTS_DEFAULT_RATE)
        }.getOrNull()?.takeIf { it > 0 }?.let { it / 100f } ?: 1.0f
        tts?.setSpeechRate(rate)

        val pitch = runCatching {
            Settings.Secure.getInt(resolver, Settings.Secure.TTS_DEFAULT_PITCH)
        }.getOrNull()?.takeIf { it > 0 }?.let { it / 100f } ?: 1.0f
        tts?.setPitch(pitch)

        Log.i(TAG, "[pokemon-access] speech rate=$rate pitch=$pitch (from the player's device settings)")
    }

    private fun speakImmediately(text: String, interrupt: Boolean)
    {
        if (!speakingFromHistory)
        {
            synchronized(spokenHistory)
            {
                spokenHistory.addLast(text)
                while (spokenHistory.size > HISTORY_MAX) spokenHistory.removeFirst()
                historyWalkIndex = spokenHistory.size - 1
            }
        }

        // ⛔ SANDFLY IS A USER CHOICE, NOT A REPLACEMENT (the speech card).
        // When the player picked SandFly in Settings, the line goes to the
        // SandFly speech service in the player's own SandFly voice. SandFly is
        // then the ONLY voice this bridge uses: announcing through the view as
        // well would put SandFly's own screen-reader speech on top of its own
        // speech-service speech, two voices from one reader. The SandFly
        // channel falls back to [speakWithoutSandFly] when SandFly is missing
        // or refuses to bind, and its coalescer keeps lines inside SandFly's
        // burst-5-then-1-per-second budget.
        if (SpeechSettings.voice(context) == SpeechVoice.SANDFLY)
        {
            sandFly().speak(text, interrupt)
            return
        }
        speakWithoutSandFly(text, interrupt)
    }

    /**
     * The SandFly speech channel, built on the first line that asks for it.
     * Synchronized because speak() arrives from emulator threads; the channel
     * itself is thread-safe and binds lazily, so nothing binds until a line
     * actually needs SandFly.
     */
    private fun sandFly(): SandFlySpeech
    {
        val existing = sandFlyChannel
        if (existing != null) return existing
        synchronized(this)
        {
            val again = sandFlyChannel
            if (again != null) return again
            val channel = SandFlySpeech(
                context = context.applicationContext,
                fallback = { text, interrupt -> speakWithoutSandFly(text, interrupt) },
                log = { message -> Log.i(TAG, message) },
            )
            sandFlyChannel = channel
            return channel
        }
    }

    /**
     * The voice OGA had before SandFly: the screen reader's live region while
     * one runs, otherwise Android's TextToSpeech. Also the fallback voice for
     * the SandFly channel, so a missing or broken SandFly service never
     * leaves the reader silent.
     */
    private fun speakWithoutSandFly(text: String, interrupt: Boolean)
    {
        // A screen reader is running: let IT be the voice, exactly as iOS hands
        // announcements to VoiceOver. Speaking through TextToSpeech as well would
        // put two voices on the same output, each interrupting the other.
        //
        // The queue/interrupt contract still has to be honoured. It is
        // carried by dispatchAnnouncement below: the view's live-region
        // politeness (polite queues behind whatever is being read,
        // assertive interrupts) plus an explicit announcement event
        // per line, so a single view carries both cases.
        if (screenReaderRunning())
        {
            val view = announcementView
            if (view != null)
            {
                // ⛔ THE REGION CHANGE MUST RUN ON THE MAIN THREAD, AS ONE
                // STEP. speak() arrives from emulator threads (adapter
                // announcements are made inside the frame loop), and a
                // contentDescription set from a background thread is not
                // guaranteed to reach the accessibility service at all:
                // the property set and its content-change event are the
                // view's main-thread business. Measured on device
                // (2026-11-11): a game relaunched inside the running app
                // logged every menu line as "[speech] say (screen
                // reader)" and the player heard none of them -- the sets
                // happened, off the main thread, and no announcement
                // followed. Posting the whole change as one runnable
                // keeps politeness, clear and text atomic and ordered,
                // and the [speech] log line moves inside
                // dispatchAnnouncement, so it now means the change
                // actually landed on the view.
                if (android.os.Looper.myLooper() == android.os.Looper.getMainLooper())
                {
                    dispatchAnnouncement(view, text, interrupt)
                }
                else
                {
                    view.post { dispatchAnnouncement(view, text, interrupt) }
                }
                return
            }
            // No view yet (narration started before the layout inflated). Falling
            // through to TTS is better than dropping the line — the loader line is
            // the one that tells the player the tool is alive.
            Log.w(TAG, "[speech] no announcement view yet; speaking via TTS: $text")
        }

        val mode = if (interrupt) TextToSpeech.QUEUE_FLUSH else TextToSpeech.QUEUE_ADD
        try
        {
            tts?.speak(text, mode, null, "$UTTERANCE_PREFIX-${System.nanoTime()}")
        }
        catch (e: Exception)
        {
            Log.e(TAG, "[pokemon-access] TTS speak failed: ${e.message}")
        }
        Log.i(TAG, "[speech] ${if (interrupt) "say" else "queue"}: $text")
    }

    /**
     * Land one announcement on the announcement view: an explicit
     * announcement event, with the view's live region and description
     * kept current as the node's state, as one indivisible main-thread
     * step. Main thread only -- see the posting at the call site in
     * [speakImmediately].
     *
     * ⛔ THE EVENT IS THE ANNOUNCEMENT; THE DESCRIPTION IS ONLY STATE.
     * Until now this only mutated the view -- politeness flip,
     * clear-for-repeat, the description set -- and relied on the
     * resulting content-change event reaching the screen reader as a
     * live-region update. On device that proved unreliable in exactly
     * the sessions that matter: the 2026-11-11 13:04 session logged
     * every line as landed, on the main thread, on an attached view,
     * and the player heard none of them, while a build three merges
     * earlier announcing the identical way WAS heard at 05:53.
     * Whether a property set becomes an announcement a reader voices
     * depends on node synthesis and content-change delivery this class
     * cannot observe, and the bare [speech] line could not tell a
     * landed announcement from a lost one.
     * [android.view.View.announceForAccessibility] is the
     * purpose-built route: it dispatches a TYPE_ANNOUNCEMENT event
     * carrying the text itself, which a screen reader speaks from the
     * event rather than by re-reading a node -- and a repeated line is
     * a fresh event, so repeats announce on their own. The region and
     * description still update (the region only when its mode actually
     * changes, so the region the reader tracks is not churned on every
     * line): they are the node's inspectable state, and they keep the
     * node path available to anything that reads it. The log line now
     * records the dispatch itself -- method, view, attached, shown,
     * window focus, display -- so a silent session, if there is
     * another, separates "no event was emitted here" from "the event
     * was emitted and something downstream let it go".
     *
     * The detached-view warning stays: announceForAccessibility is a
     * no-op on a view with no window, so a detached view is still
     * called out by name rather than logged as dispatched.
     */
    private fun dispatchAnnouncement(view: android.view.View, text: String, interrupt: Boolean)
    {
        val region = if (interrupt)
            android.view.View.ACCESSIBILITY_LIVE_REGION_ASSERTIVE
        else
            android.view.View.ACCESSIBILITY_LIVE_REGION_POLITE
        if (view.accessibilityLiveRegion != region)
        {
            view.accessibilityLiveRegion = region
        }
        // The clear-for-repeat still applies on the node: assigning the
        // identical description is no change at all there, and a
        // repeated line should differ observably in the node's state
        // even though the event no longer depends on it.
        if (view.contentDescription?.toString() == text)
        {
            view.contentDescription = null
        }
        view.contentDescription = text
        val attached = view.isAttachedToWindow
        if (attached)
        {
            view.announceForAccessibility(text)
        }
        else
        {
            Log.w(TAG, "[speech] announcement reached a DETACHED view; no screen reader can announce it: $text")
        }
        Log.i(TAG, "[speech] ${if (interrupt) "say" else "queue"} (screen reader): $text" +
            " [dispatch: announceForAccessibility ${if (attached) "sent" else "SKIPPED (detached)"}" +
            ", view=${view.javaClass.simpleName}, attached=$attached, shown=${view.isShown}" +
            ", windowFocus=${view.hasWindowFocus()}, display=${view.display?.displayId ?: -1}]")
    }

    /** The script's repeat key ("U") re-reads the last spoken line. */
    fun repeatLast()
    {
        repeatNewest()
    }

    /** The most recent line this bridge spoke, or "" when it has said nothing yet. */
    fun lastSpokenText(): String = synchronized(spokenHistory) { spokenHistory.lastOrNull() ?: "" }

    /** Everything spoken, in order (oldest first): the reading log's lines. */
    fun spokenHistory(): List<String> = synchronized(spokenHistory) { spokenHistory.toList() }

    /**
     * Re-read the newest line in the spoken history, and stand the
     * walk back on it. True when there was a line to repeat.
     *
     * iOS's RepeatNewest (Core command 38) over its queue history.
     * Silent on refusal by the same contract: the caller speaks
     * "Nothing to repeat." itself, so a line from here as well would
     * make the player hear it twice.
     */
    fun repeatNewest(): Boolean
    {
        val line = synchronized(spokenHistory)
        {
            if (spokenHistory.isEmpty()) return false
            historyWalkIndex = spokenHistory.size - 1
            spokenHistory[historyWalkIndex]
        }
        speakFromHistory(line)
        return true
    }

    /**
     * Step the walk one line further back and re-read that line
     * (iOS's RepeatOlder, Core command 39). True when an older line
     * existed; at the oldest recorded line the walk refuses — false,
     * silently, for the reason [repeatNewest] gives.
     */
    fun repeatOlder(): Boolean
    {
        val line = synchronized(spokenHistory)
        {
            if (historyWalkIndex <= 0) return false
            historyWalkIndex -= 1
            spokenHistory[historyWalkIndex]
        }
        speakFromHistory(line)
        return true
    }

    private fun speakFromHistory(line: String)
    {
        speakingFromHistory = true
        try
        {
            speak(line, true)
        }
        finally
        {
            speakingFromHistory = false
        }
    }

    /**
     * Speak feedback ABOUT the speech feature itself — the repeat
     * walk's refusals ("Nothing to repeat." / "Nothing older to
     * repeat."), spoken by the app when [repeatNewest] /
     * [repeatOlder] return false.
     *
     * ⛔ SUCH A LINE MUST NOT ENTER THE HISTORY. Recorded like any
     * other line, a refusal would become the newest entry and stand
     * the walk back on it (speakImmediately resets the walk index to
     * the newest line), so one refused step backwards would undo the
     * player's place in the walk — and the history and the reading
     * log would fill with the refusals themselves. The walk re-reads
     * history without adding to it ([speakFromHistory]); its
     * refusals are control feedback of the same kind, so they ride
     * the same suppression.
     */
    fun speakControl(text: String)
    {
        speakingFromHistory = true
        try
        {
            speak(text, true)
        }
        finally
        {
            speakingFromHistory = false
        }
    }

    fun shutdown()
    {
        ready.set(false)
        sandFlyChannel?.shutdown()
        sandFlyChannel = null
        try
        {
            tts?.stop()
            tts?.shutdown()
        }
        catch (_: Exception)
        {
        }
        tts = null
    }
}
