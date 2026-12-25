package com.devin.opengameaccess

/**
 * The voice the player chose in Settings.
 *
 * ⛔ SANDFLY IS A CHOICE, NEVER A DEFAULT. SandFly is another app's speech
 * service: nothing is said through it until the player allows Open Game
 * Access inside SandFly (Speech > Let other apps speak), and nothing is said
 * at all while SandFly is off, paused or the phone is locked. A tool that
 * switched a blind player's voice to a service that may be silent would be
 * the worst kind of surprise, so the default stays Android's own
 * TextToSpeech and the SandFly button in Settings says plainly what it needs.
 *
 * Kept free of Android imports with the coalescer below so the host tests can
 * compile and run this file on a plain JVM.
 */
enum class SpeechVoice(val id: String) {
    ANDROID_TTS("tts"),
    SANDFLY("sandfly");

    companion object {
        /** Unknown or missing stored ids mean the default voice, never silence. */
        fun fromId(id: String?): SpeechVoice =
            values().firstOrNull { it.id == id } ?: ANDROID_TTS
    }
}

/**
 * The client-side rate budget for SandFly's speech service.
 *
 * ⛔ WHY THIS EXISTS. SandFly lets another app speak in a burst of 5
 * utterances, then about 1 per second, and SILENTLY drops what exceeds that
 * (SandFly's own SpeechControlPolicy.RateLimiter: burst 5, refill 1 per
 * 1000 ms; the 1035 ms here is a hair slower on purpose, mirroring Dragon
 * Fury's SpeechCoalescer). OGA's readers can emit several lines in one frame
 * — a map, a menu, a dialog and a status line — so speaking straight through
 * would lose lines with no error anywhere. This class spends tokens, merges
 * waiting non-interrupting lines into one utterance, lets an interrupting
 * line replace what is pending, and asks the host to come back when the next
 * token lands.
 *
 * Pure Kotlin on purpose: the host test drives it with a fake clock, and a
 * mutation pass proves each rule can fail.
 *
 * Rules:
 *  - burst tokens (default 5); one token refills every refillMs (default 1035).
 *  - A line submitted while a token is available is sent at once with its own
 *    interrupt flag.
 *  - A line submitted with no token waits; non-interrupting waiting lines MERGE
 *    into one utterance instead of being dropped (joined with a space after
 *    sentence punctuation, otherwise ". "), and the merged utterance is sent
 *    when the next token lands.
 *  - An interrupting line REPLACES whatever is waiting (the old pending text is
 *    discarded, not merged), because an interrupt means "say this now instead".
 *  - [schedule] is called at most once at a time with the wait until the next
 *    token; the host's scheduled callback calls [tick]. [cancelSchedule] is
 *    called when the pending utterance is emitted early (e.g. by an interrupt).
 *  - Fail-closed and non-blocking: [send] is invoked synchronously from inside
 *    [submit]/[tick] (the SandFly binder call is oneway, so this is fast), and
 *    a blank line is ignored without spending a token.
 */
class SpeechCoalescer(
    private val burst: Int = DEFAULT_BURST,
    private val refillMs: Long = DEFAULT_REFILL_MS,
    private val send: (text: String, interrupt: Boolean) -> Unit,
    private val schedule: (delayMs: Long) -> Unit,
    private val cancelSchedule: () -> Unit = {},
) {
    init {
        require(burst >= 1) { "burst must be at least 1" }
        require(refillMs > 0) { "refillMs must be positive" }
    }

    private var tokens: Double = burst.toDouble()
    private var updatedAtMs: Long? = null
    private var pendingText: String? = null
    private var pendingInterrupt: Boolean = false
    private var scheduled: Boolean = false

    /** True while a host callback is scheduled for the next token. */
    val isScheduled: Boolean get() = scheduled

    /** The text waiting for a token, or null. */
    val pendingForTest: String? get() = pendingText

    /**
     * Offer a line. [nowMs] is the caller's monotonic clock in milliseconds.
     * Returns true when the line was accepted, false when it was blank.
     */
    fun submit(text: String, interrupt: Boolean, nowMs: Long): Boolean {
        val trimmed = text.trim()
        if (trimmed.isEmpty()) return false
        refill(nowMs)
        if (interrupt) {
            // An interrupting line replaces whatever was waiting.
            pendingText = trimmed
            pendingInterrupt = true
        } else {
            // A waiting batch keeps the head line's interrupt flag; a fresh one
            // (nothing waiting) is non-interrupting by definition.
            pendingText = merge(pendingText, trimmed)
        }
        tryFlush()
        return true
    }

    /** The host's scheduled callback: a token landed (or may have). */
    fun tick(nowMs: Long) {
        scheduled = false
        refill(nowMs)
        tryFlush()
    }

    /**
     * Drop what is waiting and hand it back, so a failing channel can route it
     * to the fallback voice instead of losing it. Returns (text, interrupt).
     */
    fun clearPending(): Pair<String, Boolean>? {
        val text = pendingText ?: return null
        val interrupt = pendingInterrupt
        pendingText = null
        pendingInterrupt = false
        cancelScheduled()
        return text to interrupt
    }

    private fun tryFlush() {
        val text = pendingText ?: return
        if (tokens >= 1.0 - EPSILON) {
            tokens -= 1.0
            pendingText = null
            val interrupt = pendingInterrupt
            pendingInterrupt = false
            // An early emit makes any scheduled wake-up pointless.
            cancelScheduled()
            send(text, interrupt)
        } else if (!scheduled) {
            val waitMs = kotlin.math.ceil((1.0 - tokens) * refillMs.toDouble() - EPSILON).toLong()
                .coerceAtLeast(1L)
            scheduled = true
            schedule(waitMs)
        }
    }

    private fun refill(nowMs: Long) {
        val last = updatedAtMs
        if (last == null) {
            updatedAtMs = nowMs
            return
        }
        val elapsed = (nowMs - last).coerceAtLeast(0L)
        tokens = (tokens + elapsed.toDouble() / refillMs.toDouble())
            .coerceAtMost(burst.toDouble())
        updatedAtMs = nowMs
    }

    private fun cancelScheduled() {
        if (scheduled) {
            scheduled = false
            cancelSchedule()
        }
    }

    companion object {
        const val DEFAULT_BURST = 5
        const val DEFAULT_REFILL_MS = 1035L

        /** Token arithmetic is double; a token that is a rounding hair short counts. */
        private const val EPSILON = 1e-9

        /**
         * Join two waiting lines into one utterance: a space after sentence
         * punctuation (".", "!", "?", "…"), otherwise a full stop and a space
         * so two lines never run together.
         */
        fun merge(existing: String?, next: String): String {
            if (existing == null) return next
            val last = existing.lastOrNull() ?: return next
            val sep = if (last == '.' || last == '!' || last == '?' || last == '\u2026') " " else ". "
            return existing + sep + next
        }
    }
}

/**
 * Lines handed to SandFly while the service is still binding.
 *
 * ⛔ THE BIND IS ASYNCHRONOUS and the reader may say its first line before it
 * lands — dropping that line is precisely the message that tells the player
 * the tool is alive. Lines are held here (cap 32), an interrupting line
 * clears the queue first (it means "say this instead"), and an overflowing
 * queue drops the OLDEST waiting line so the newest speech survives.
 * [drain] hands them to the coalescer in arrival order once the service binds;
 * [drain] is also what a failed bind sends to Android TTS so nothing is lost.
 */
class SandFlySubmissionQueue(private val capacity: Int = DEFAULT_CAPACITY) {
    init {
        require(capacity >= 1) { "capacity must be at least 1" }
    }

    private val lines = ArrayDeque<Pair<String, Boolean>>()

    val size: Int get() = lines.size

    fun submit(text: String, interrupt: Boolean): Boolean {
        val trimmed = text.trim()
        if (trimmed.isEmpty()) return false
        if (interrupt) lines.clear()
        while (lines.size >= capacity) lines.removeFirst()
        lines.addLast(trimmed to interrupt)
        return true
    }

    fun drain(): List<Pair<String, Boolean>> {
        val out = lines.toList()
        lines.clear()
        return out
    }

    fun clear() = lines.clear()

    companion object {
        const val DEFAULT_CAPACITY = 32
    }
}
