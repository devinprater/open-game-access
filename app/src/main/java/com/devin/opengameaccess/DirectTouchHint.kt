package com.devin.opengameaccess

/**
 * One-time spoken hint when the touch pads are not getting direct touch.
 *
 * ⛔ WHAT THIS DETECTS AND WHY SILENCE IS THE SIGNAL. SandFly's IDirectTouch
 * API is oneway: requestAreas() has no reply saying whether the service
 * accepted the claim or whether the player has direct touch turned on for
 * Open Game Access (SandFly's own trust design, not questioned here). When
 * direct touch is NOT reaching the pads, the screen reader consumes every
 * touch as explore-by-touch and the overlay sees no pointer events at all.
 * So the hint's evidence is that a screen reader's touch exploration is on
 * and the pads have stayed silent for [delayMs] after the touch overlay
 * appeared. The first raw pointer event on either pad proves direct touch is
 * working and disarms the hint for good.
 *
 * ⛔ ONCE ONLY. Once [due] returns true the hint is spent for this overlay
 * session and will not fire again, even if the player keeps playing without
 * touching a pad. When touch exploration is off the game gets raw touch
 * directly, so [start] spends the hint immediately and nothing is said.
 */
class DirectTouchHint(
    private val delayMs: Long = DEFAULT_DELAY_MS,
) {
    enum class State { IDLE, ARMED, SEEN, SPOKEN }

    var state: State = State.IDLE
        private set

    /** Whether the hint is still armed and waiting for the delay or a pad touch. */
    val armed: Boolean get() = state == State.ARMED

    /**
     * Begin watching when the touch overlay appears. [touchExplorationEnabled]
     * comes from the system AccessibilityManager. Starting twice is a no-op.
     */
    fun start(touchExplorationEnabled: Boolean, nowMs: Long) {
        if (state != State.IDLE) return
        if (!touchExplorationEnabled) {
            // No screen reader is taking touch: the pads get raw events, so
            // there is nothing to warn about.
            state = State.SEEN
            return
        }
        armedAtMs = nowMs
        state = State.ARMED
    }

    /** A raw pointer event reached a pad: direct touch works, disarm. */
    fun onPadTouch() {
        if (state == State.ARMED) state = State.SEEN
    }

    /**
     * Advance the clock. Returns true exactly once, when the delay has passed
     * with the hint still armed and no pad touch seen.
     */
    fun due(nowMs: Long): Boolean {
        if (state != State.ARMED) return false
        if (nowMs - armedAtMs < delayMs) return false
        state = State.SPOKEN
        return true
    }

    private var armedAtMs: Long = 0L

    companion object {
        /** How long the pads may stay silent after the overlay appears before the hint. */
        const val DEFAULT_DELAY_MS = 5000L

        /**
         * The spoken line. It says what is wrong and the exact place to fix
         * it, and names the permission state in SandFly's own words.
         */
        const val HINT_TEXT =
            "Direct touch for Open Game Access is not on. Turn it on for Open Game Access " +
                "in SandFly settings to use the touch pads."
    }
}
