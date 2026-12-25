package me.magnum.melonds.accessibility

import android.content.ComponentName
import android.content.Context
import android.content.Intent
import android.content.ServiceConnection
import android.os.Handler
import android.os.IBinder
import android.os.Looper
import android.os.SystemClock
import com.devin.opengameaccess.SandFlySubmissionQueue
import com.devin.opengameaccess.SpeechCoalescer
import fyi.quin.backtalk.speech.ISpeechControl as BacktalkSpeechControl
import io.github.aaron_gh.sandfly.speech.ISpeechControl as SandFlySpeechControl

/**
 * The SandFly speech channel: OGA's reader lines said in the player's own
 * SandFly voice.
 *
 * ⛔ WHAT THIS IS AND IS NOT. SandFly (io.github.aaron_gh.sandfly, Aaron
 * Hewitt's screen reader) exposes a bound AIDL service, ISpeechControl, that
 * lets an allowed app speak in the user's SandFly voice and speech settings
 * (docs/speech-api.md in aaron-gh/SandFly). It is a user CHOICE beside
 * Android's own TextToSpeech, never a replacement: SandFly says nothing
 * until the player turns on Speech > Let other apps speak and allows Open
 * Game Access, and nothing while SandFly is off, paused or the phone is
 * locked. SandFly also never tells the client whether a line was actually
 * spoken — so the log here says "sent", never "spoken".
 *
 * The service is bound with the current action
 * (io.github.aaron_gh.sandfly.action.SPEECH_CONTROL, interface
 * io.github.aaron_gh.sandfly.speech.ISpeechControl) and, for SandFly 0.7 and
 * earlier, with the deprecated Backtalk action
 * (fyi.quin.backtalk.action.SPEECH_CONTROL, interface
 * fyi.quin.backtalk.speech.ISpeechControl) when bindService returns false for
 * the first. Both declare the same three oneway methods, in the same order.
 *
 * FALLBACK DISCIPLINE (mirrors Dragon Fury's client):
 *  - Lines arriving while the service is still binding are held in a queue of
 *    32 (an interrupting line clears it first) and released through the
 *    coalescer when the bind lands.
 *  - Every waiting line passes the coalescer's token bucket (burst 5, then 1
 *    per 1035 ms): non-interrupting waiting lines merge into one utterance,
 *    an interrupting line replaces what is waiting, so SandFly's own rate
 *    limit never silently drops a line.
 *  - If the bind fails (SandFly not installed, refused, or never answers
 *    within BIND_TIMEOUT_MS), everything re-routes to Android TextToSpeech for
 *    the rest of the session and the lines already waiting are sent there.
 *  - If an individual speak() throws, that line alone goes to TextToSpeech,
 *    the SandFly handle is dropped, and the rest of the session falls back.
 *
 * ⛔ Speech is spoken at rate, pitch and volume 1.0 so the player's own
 * SandFly voice settings apply unchanged.
 *
 * ⛔ THE NATIVE CALL MUST NEVER BLOCK. speak() arrives on the emulator
 * thread; every binder call here is oneway and the bind, the clock tick and
 * the flush run on the main looper.
 */
class SandFlySpeech(
    context: Context,
    private val fallback: (text: String, interrupt: Boolean) -> Unit,
    private val log: (String) -> Unit = {},
    private val clock: () -> Long = { SystemClock.uptimeMillis() },
) {
    companion object {
        const val SANDFLY_PACKAGE = "io.github.aaron_gh.sandfly"
        const val ACTION_SPEECH_CONTROL = "io.github.aaron_gh.sandfly.action.SPEECH_CONTROL"
        const val ACTION_SPEECH_CONTROL_LEGACY = "fyi.quin.backtalk.action.SPEECH_CONTROL"
        const val SPEAK_PERMISSION = "io.github.aaron_gh.sandfly.permission.SPEAK"

        /** The user's own SandFly voice settings, unchanged. */
        const val RATE = 1f
        const val PITCH = 1f
        const val VOLUME = 1f

        /** If the service never connects, fall back rather than hold lines forever. */
        const val BIND_TIMEOUT_MS = 5000L
    }

    private interface Sink {
        fun speak(text: String, interrupt: Boolean)
        fun stop()
    }

    private class InterfaceSink(
        private val speakFn: (String, Boolean, Float, Float, Float) -> Unit,
        private val stopFn: () -> Unit,
    ) : Sink {
        override fun speak(text: String, interrupt: Boolean) =
            speakFn(text, interrupt, RATE, PITCH, VOLUME)

        override fun stop() = stopFn()
    }

    private enum class State { IDLE, BINDING, BOUND, FAILED }

    private val appContext = context.applicationContext
    private val lock = Any()
    private val handler = Handler(Looper.getMainLooper())
    private val queue = SandFlySubmissionQueue()
    private var sink: Sink? = null
    private var state = State.IDLE
    private var connection: ServiceConnection? = null
    private var tickRunnable: Runnable? = null
    private var bindTimeoutRunnable: Runnable? = null

    private val coalescer = SpeechCoalescer(
        send = { text, interrupt -> sendToService(text, interrupt) },
        schedule = { delayMs -> scheduleTick(delayMs) },
        cancelSchedule = { cancelTickLocked() },
    )

    private val newConnection = object : ServiceConnection {
        override fun onServiceConnected(name: ComponentName?, binder: IBinder?) {
            val iface = binder?.let {
                runCatching { SandFlySpeechControl.Stub.asInterface(it) }.getOrNull()
            }
            if (iface == null) {
                onConnectFailed(ACTION_SPEECH_CONTROL, "no ISpeechControl binder")
                return
            }
            onBound(InterfaceSink(iface::speak, iface::stop), ACTION_SPEECH_CONTROL)
        }

        override fun onServiceDisconnected(name: ComponentName?) = onLost("service disconnected")

        override fun onBindingDied(name: ComponentName?) = onLost("binding died")
    }

    private val legacyConnection = object : ServiceConnection {
        override fun onServiceConnected(name: ComponentName?, binder: IBinder?) {
            val iface = binder?.let {
                runCatching { BacktalkSpeechControl.Stub.asInterface(it) }.getOrNull()
            }
            if (iface == null) {
                onConnectFailed(ACTION_SPEECH_CONTROL_LEGACY, "no ISpeechControl binder")
                return
            }
            onBound(InterfaceSink(iface::speak, iface::stop), ACTION_SPEECH_CONTROL_LEGACY)
        }

        override fun onServiceDisconnected(name: ComponentName?) = onLost("service disconnected")

        override fun onBindingDied(name: ComponentName?) = onLost("binding died")
    }

    /**
     * Hand one reader line to the SandFly channel. Called from any thread,
     * including inside the emulator's frame loop; never blocks and never
     * throws.
     */
    fun speak(text: String, interrupt: Boolean) {
        if (text.isBlank()) return
        var fallbackNow = false
        synchronized(lock) {
            if (state == State.IDLE) {
                if (!startBindLocked()) fallbackNow = true
            }
            when (state) {
                State.BOUND -> coalescer.submit(text, interrupt, clock())
                State.BINDING -> queue.submit(text, interrupt)
                State.FAILED -> fallbackNow = true
                State.IDLE -> fallbackNow = true
            }
        }
        if (fallbackNow) fallback(text, interrupt)
    }

    /** Stop what this app was saying through SandFly and drop what is waiting. */
    fun stop() {
        synchronized(lock) {
            queue.clear()
            coalescer.clearPending()
            val current = sink
            if (state == State.BOUND && current != null) {
                try {
                    current.stop()
                } catch (e: Exception) {
                    log("[speech] SandFly stop() threw: ${e.message}")
                }
            }
        }
    }

    /** Release the service binding. Called when the speech bridge shuts down. */
    fun shutdown() {
        synchronized(lock) {
            sink = null
            queue.clear()
            coalescer.clearPending()
            cancelTickLocked()
            cancelBindTimeoutLocked()
            val c = connection
            connection = null
            if (c != null) runCatching { appContext.unbindService(c) }
            handler.removeCallbacksAndMessages(null)
            state = State.FAILED
        }
    }

    /** Caller holds [lock]. Returns true when a bind request was accepted. */
    private fun startBindLocked(): Boolean {
        state = State.BINDING
        val newBound = try {
            appContext.bindService(
                Intent(ACTION_SPEECH_CONTROL).setPackage(SANDFLY_PACKAGE),
                newConnection,
                Context.BIND_AUTO_CREATE,
            )
        } catch (e: Exception) {
            log("[speech] SandFly bind (SandFly action) threw: ${e.message}")
            false
        }
        if (newBound) {
            connection = newConnection
            scheduleBindTimeoutLocked()
            return true
        }
        // Older SandFly (0.7 and earlier) takes only the deprecated Backtalk names.
        val legacyBound = try {
            appContext.bindService(
                Intent(ACTION_SPEECH_CONTROL_LEGACY).setPackage(SANDFLY_PACKAGE),
                legacyConnection,
                Context.BIND_AUTO_CREATE,
            )
        } catch (e: Exception) {
            log("[speech] SandFly bind (Backtalk action) threw: ${e.message}")
            false
        }
        if (legacyBound) {
            connection = legacyConnection
            log("[speech] SandFly answered the deprecated Backtalk action (older SandFly)")
            scheduleBindTimeoutLocked()
            return true
        }
        state = State.FAILED
        log("[speech] SandFly is not installed or would not bind; using Android text to speech")
        return false
    }

    private fun onConnectFailed(action: String, reason: String) {
        var pending: List<Pair<String, Boolean>> = emptyList()
        synchronized(lock) {
            if (state != State.BINDING) return
            pending = failLocked("$action: $reason")
        }
        for ((line, intr) in pending) fallback(line, intr)
    }

    private fun onBound(newSink: Sink, action: String) {
        var queued = 0
        synchronized(lock) {
            if (state != State.BINDING) {
                // A late connect after a timeout or shutdown: release it, do not
                // start speaking through a handle that was already written off.
                connection?.let { runCatching { appContext.unbindService(it) } }
                return
            }
            sink = newSink
            state = State.BOUND
            cancelBindTimeoutLocked()
            val pending = queue.drain()
            queued = pending.size
            val now = clock()
            for ((line, intr) in pending) coalescer.submit(line, intr, now)
        }
        log(
            "[speech] SandFly connected ($action)" +
                if (queued > 0) "; $queued line(s) that waited for the bind released" else ""
        )
    }

    private fun onLost(reason: String) {
        var pending: List<Pair<String, Boolean>> = emptyList()
        synchronized(lock) {
            if (state != State.BOUND) return
            pending = failLocked(reason)
        }
        for ((line, intr) in pending) fallback(line, intr)
    }

    /** Caller holds [lock]. Drops the handle and returns the lines still waiting. */
    private fun failLocked(reason: String): List<Pair<String, Boolean>> {
        state = State.FAILED
        sink = null
        cancelTickLocked()
        cancelBindTimeoutLocked()
        val out = ArrayList<Pair<String, Boolean>>()
        out.addAll(queue.drain())
        coalescer.clearPending()?.let { out.add(it) }
        val c = connection
        connection = null
        if (c != null) runCatching { appContext.unbindService(c) }
        log("[speech] SandFly unavailable ($reason); the rest of this session uses Android text to speech")
        return out
    }

    /**
     * The coalescer's send callback: runs under [lock], calls the oneway
     * binder method. A throw costs this line and drops the handle, so the
     * line and anything still waiting go to the fallback voice instead of
     * being lost or retried against a dead service.
     */
    private fun sendToService(text: String, interrupt: Boolean) {
        val current = sink
        if (current == null) {
            val pending = failLocked("no SandFly handle at send")
            fallback(text, interrupt)
            for ((line, intr) in pending) fallback(line, intr)
            return
        }
        try {
            current.speak(text, interrupt)
            log("[speech] sandfly sent${if (interrupt) " (interrupt)" else ""}: $text")
        } catch (e: Exception) {
            val pending = failLocked("speak() threw: ${e.message}")
            fallback(text, interrupt)
            for ((line, intr) in pending) fallback(line, intr)
        }
    }

    /** Called under [lock] by the coalescer when the next token lands. */
    private fun scheduleTick(delayMs: Long) {
        cancelTickLocked()
        val r = Runnable {
            val now = clock()
            synchronized(lock) {
                tickRunnable = null
                coalescer.tick(now)
            }
        }
        tickRunnable = r
        handler.postDelayed(r, delayMs)
    }

    /** Called under [lock], including by the coalescer's cancelSchedule. */
    private fun cancelTickLocked() {
        val r = tickRunnable ?: return
        tickRunnable = null
        handler.removeCallbacks(r)
    }

    private fun scheduleBindTimeoutLocked() {
        cancelBindTimeoutLocked()
        val r = Runnable {
            var pending: List<Pair<String, Boolean>> = emptyList()
            synchronized(lock) {
                bindTimeoutRunnable = null
                if (state != State.BINDING) return@Runnable
                pending = failLocked("no answer from the SandFly service in ${BIND_TIMEOUT_MS} ms")
            }
            for ((line, intr) in pending) fallback(line, intr)
        }
        bindTimeoutRunnable = r
        handler.postDelayed(r, BIND_TIMEOUT_MS)
    }

    private fun cancelBindTimeoutLocked() {
        val r = bindTimeoutRunnable ?: return
        bindTimeoutRunnable = null
        handler.removeCallbacks(r)
    }
}
