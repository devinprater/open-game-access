package com.devin.opengameaccess

import kotlin.math.abs
import kotlin.math.max
import kotlin.math.min

/**
 * Gesture recognition for the two direct-touch pads (touch controls card 2).
 *
 * The design is Devin's (`/home/devin/oga-touch-handoff/CONTROLS.md`):
 *
 *   LEFT PAD (movement)   swipe up / left / down / right presses that
 *                         direction; a diagonal swipe decomposes into its
 *                         two cardinals pressed together, the TalkBack way
 *                         (up-right = up + right, as on a real D-pad);
 *                         swipe-and-hold holds the direction until lift;
 *                         a 2-finger tap is Start and a 3-finger tap is
 *                         Select, counted as NEW touches so tapping while
 *                         a movement finger is held still means Start.
 *   RIGHT PAD (face)      swipes follow the physical diamond: down = A,
 *                         right = B, up = Y, left = X; finger-count taps
 *                         are 1 = A, 2 = B, 3 = Y, 4 = X; a face button
 *                         holds while the finger(s) stay down (Pokémon's
 *                         hold-B-to-run), whether it came from a swipe or
 *                         from a tap.
 *
 * ⛔ THIS FILE IS PURE KOTLIN — NO ANDROID IMPORTS, ON PURPOSE. The pads'
 * logic is driven on the host (`scripts/android-touch-pads-test.sh`) by
 * feeding synthetic pointer events with a fake clock, so the threshold,
 * landing-window and dwell behaviour is actually measured rather than
 * eyeballed on a phone. `ui/TouchControlsOverlay.kt` is the thin Compose
 * adapter: it turns Compose pointer events into [onDown]/[onMove]/[onUp]
 * calls, ticks on a short timer, and maps the returned actions onto
 * TouchControls and ControllerInput.
 *
 * TIMING RULES (all in milliseconds, all configurable in [Config]):
 *
 * - SWIPE THRESHOLD ([Config.swipeThresholdPx]). A direction (or face
 *   button) fires the moment the finger has travelled this far from where
 *   it landed — NOT on finger-lift, so a flick lands nearly as fast as a
 *   tap. The touch surface passes this in pixels converted from 24 dp.
 * - LANDING WINDOW ([Config.landingWindowMs], 100 ms). Fingers never land
 *   at the same instant, so a tap's finger count is the number of pointers
 *   that landed within this window of the first one. The count resolves
 *   when the window closes (fingers still down) or as soon as every finger
 *   in the batch has lifted (a fast tap), whichever comes first. A pointer
 *   that moves past the swipe threshold stops being a tap candidate, so a
 *   swipe never also counts as a tap.
 * - DWELL ([Config.holdDwellMs], 250 ms). Separates a step from a hold:
 *   a swipe or tap that finishes before this is a STEP, one that stays
 *   down past it is a HOLD. The press itself is held until lift in both
 *   cases (that is what makes swipe-and-hold and tap-and-hold work); the
 *   classification is reported through [onGesture] for speech/haptics.
 * - MINIMUM PULSE ([Config.minPulseMs], 60 ms). A very quick flick could
 *   otherwise press and release between two frames of the emulated game
 *   and be missed, so a release is never emitted sooner than this after
 *   its press. It is the only time-delayed action; [tick] flushes it.
 *
 * ⛔ DIRECTIONS ARE LATCHED AT THE THRESHOLD. Once a pointer has fired a
 * direction set, dragging it further does not re-aim it: a diagonal hold
 * that wobbles must not turn into a different direction mid-walk.
 *
 * ⛔ TAP BATCHES CANCEL ON A FACE-PAD MULTI-FINGER MOVE. Two fingers
 * landing on the right pad and moving are the shoulder swipes of the next
 * card (2-finger left = L, right = R); they must not resolve on lift as a
 * 2-finger tap (B). Until the shoulder card exists, a multi-finger move
 * on the face pad produces nothing, and it never turns into a face tap.
 */
class TouchPadRecognizer(
    private val mode: Mode,
    private val config: Config = Config(),
) {
    /** Which pad this recogniser drives. */
    enum class Mode { MOVEMENT, FACE }

    data class Config(
        /** Travel from the landing point that fires a swipe, in surface pixels. */
        val swipeThresholdPx: Float = 24f,
        /** Pointers landing within this many ms of the first one count as one tap. */
        val landingWindowMs: Long = 100L,
        /** A gesture finishing at or beyond this age is a HOLD; below it, a STEP. */
        val holdDwellMs: Long = 250L,
        /** Shortest press kept before its release may be emitted. */
        val minPulseMs: Long = 60L,
        /**
         * Diagonal band: a swipe is a diagonal when its minor axis is at
         * least this fraction of its major axis — 0.4142 is tan(22.5°), the
         * usual 45° ± 22.5° diagonal sector.
         */
        val diagonalRatio: Float = 0.4142f,
    )

    /**
     * Called once for each finished gesture, just before its release
     * action is returned. Step vs hold lives here, not in the actions:
     * the actions are the same press/release pair either way.
     */
    var onGesture: ((TouchPadGesture) -> Unit)? = null

    private enum class Role { TAP_MEMBER, SWIPE, TAP_PRESSED, INERT }

    private class Pointer(
        val id: Int,
        val startX: Float,
        val startY: Float,
        val downTime: Long,
    ) {
        var role = Role.TAP_MEMBER
        var batch: Batch? = null
        var token: HoldToken? = null
        var lifted = false
        var liftTime = 0L
    }

    private class Batch(val startTime: Long) {
        val members = ArrayList<Pointer>()
        var resolved = false
        var cancelled = false
        var token: HoldToken? = null
    }

    private class HoldToken(
        val directions: Set<TouchPadDirection>,
        val face: TouchPadFace?,
        val systemButton: TouchPadSystemButton?,
        val pressTime: Long,
        var remainingHolders: Int,
    ) {
        var releaseAt: Long? = null
        var released = false
        var gesture: TouchPadGesture? = null
    }

    private val pointers = LinkedHashMap<Int, Pointer>()
    private var batch: Batch? = null
    private val directionTokens = LinkedHashMap<TouchPadDirection, LinkedHashSet<HoldToken>>()
    private val faceTokens = LinkedHashMap<TouchPadFace, LinkedHashSet<HoldToken>>()
    private val buttonTokens = LinkedHashMap<TouchPadSystemButton, LinkedHashSet<HoldToken>>()
    private val pendingRelease = ArrayList<HoldToken>()

    /** Pointers currently down on this pad (tap + swipes). */
    val activePointerCount: Int get() = pointers.size

    // ---- pointer input -------------------------------------------------------

    fun onDown(id: Int, x: Float, y: Float, timeMs: Long): List<TouchPadAction> {
        val actions = ArrayList<TouchPadAction>()
        expireBatch(timeMs, actions)
        val p = Pointer(id, x, y, timeMs)
        pointers[id] = p
        val b = batch
        if (b != null && !b.resolved && !b.cancelled && timeMs - b.startTime <= config.landingWindowMs) {
            p.batch = b
            b.members.add(p)
        } else {
            val fresh = Batch(timeMs)
            fresh.members.add(p)
            p.batch = fresh
            batch = fresh
        }
        flushReleases(timeMs, actions)
        return actions
    }

    fun onMove(id: Int, x: Float, y: Float, timeMs: Long): List<TouchPadAction> {
        val actions = ArrayList<TouchPadAction>()
        val p = pointers[id] ?: return actions
        if (p.lifted) return actions
        expireBatch(timeMs, actions)
        if (p.role == Role.TAP_MEMBER) {
            val dx = x - p.startX
            val dy = y - p.startY
            if (dx * dx + dy * dy >= config.swipeThresholdPx * config.swipeThresholdPx) {
                crossThreshold(p, dx, dy, timeMs, actions)
            }
        }
        flushReleases(timeMs, actions)
        return actions
    }

    fun onUp(id: Int, timeMs: Long): List<TouchPadAction> {
        val actions = ArrayList<TouchPadAction>()
        expireBatch(timeMs, actions)
        val p = pointers.remove(id) ?: return actions
        p.lifted = true
        p.liftTime = timeMs
        when (p.role) {
            Role.SWIPE -> {
                val token = p.token
                if (token != null) {
                    token.remainingHolders -= 1
                    if (token.remainingHolders <= 0) finishHold(token, timeMs)
                }
            }
            Role.TAP_MEMBER -> {
                val b = p.batch
                if (b != null && !b.resolved && !b.cancelled) {
                    // A fast tap: the last finger lifting closes the window.
                    if (b.members.none { !it.lifted }) resolveBatch(b, timeMs, actions)
                }
                // b.resolved with no token (unassigned count): nothing to release.
            }
            Role.TAP_PRESSED -> {
                val token = p.token
                if (token != null) {
                    token.remainingHolders -= 1
                    if (token.remainingHolders <= 0) finishHold(token, timeMs)
                }
            }
            Role.INERT -> Unit
        }
        flushReleases(timeMs, actions)
        return actions
    }

    /** Advance time: close lapsed landing windows and fire due releases. */
    fun tick(timeMs: Long): List<TouchPadAction> {
        val actions = ArrayList<TouchPadAction>()
        expireBatch(timeMs, actions)
        flushReleases(timeMs, actions)
        return actions
    }

    /**
     * Release everything immediately, ignoring minimum pulses (overlay
     * disposal, session end, toggle off). No gesture classification fires
     * for a cancelled gesture.
     */
    fun cancel(): List<TouchPadAction> {
        val actions = ArrayList<TouchPadAction>()
        val tokens = LinkedHashSet<HoldToken>()
        directionTokens.values.forEach { tokens.addAll(it) }
        faceTokens.values.forEach { tokens.addAll(it) }
        buttonTokens.values.forEach { tokens.addAll(it) }
        for (t in tokens) releaseToken(t, actions)
        pointers.clear()
        batch = null
        pendingRelease.clear()
        return actions
    }

    // ---- swipe recognition ---------------------------------------------------

    private fun crossThreshold(
        p: Pointer,
        dx: Float,
        dy: Float,
        timeMs: Long,
        actions: MutableList<TouchPadAction>,
    ) {
        val b = p.batch
        if (mode == Mode.FACE) {
            if (b != null && b.resolved) {
                // A tap already became a button (tap-and-hold): dragging
                // after it is the hold, not a second button.
                if (b.token != null) {
                    p.role = Role.TAP_PRESSED
                    return
                }
            } else if (b != null && !b.resolved && !b.cancelled) {
                val peers = b.members.filter { it !== p && !it.lifted }
                if (peers.isNotEmpty()) {
                    // Multi-finger move on the face pad: the shoulder swipes
                    // (next card). Nothing fires, and the batch is tainted so
                    // remaining fingers cannot resolve as a face tap.
                    b.cancelled = true
                    for (m in b.members) m.role = Role.INERT
                    if (batch === b) batch = null
                    return
                }
                b.cancelled = true
                b.members.remove(p)
                if (batch === b) batch = null
            }
            fireSwipe(p, dx, dy, timeMs, actions)
        } else {
            // Movement pad: every pointer that moves past the threshold
            // drives movement (two fingers can combine into a diagonal).
            if (b != null && !b.resolved && !b.cancelled) {
                b.members.remove(p)
                if (b.members.isEmpty()) {
                    b.cancelled = true
                    if (batch === b) batch = null
                }
            }
            fireSwipe(p, dx, dy, timeMs, actions)
        }
    }

    private fun fireSwipe(
        p: Pointer,
        dx: Float,
        dy: Float,
        timeMs: Long,
        actions: MutableList<TouchPadAction>,
    ) {
        p.role = Role.SWIPE
        val token = if (mode == Mode.MOVEMENT) {
            val dirs = directionsFor(dx, dy)
            HoldToken(dirs, null, null, timeMs, remainingHolders = 1)
        } else {
            HoldToken(emptySet(), faceForSwipe(dx, dy), null, timeMs, remainingHolders = 1)
        }
        p.token = token
        emitPress(token, actions)
    }

    /**
     * Android's +x is right and +y is DOWN. A swipe is a diagonal when the
     * minor axis is within the 45° ± 22.5° sector around the diagonal;
     * otherwise the dominant axis alone is pressed.
     */
    private fun directionsFor(dx: Float, dy: Float): Set<TouchPadDirection> {
        val ax = abs(dx)
        val ay = abs(dy)
        if (ax == 0f && ay == 0f) return emptySet()
        val horizontal = if (dx > 0f) TouchPadDirection.RIGHT else TouchPadDirection.LEFT
        val vertical = if (dy > 0f) TouchPadDirection.DOWN else TouchPadDirection.UP
        val major = max(ax, ay)
        val minor = min(ax, ay)
        return if (minor >= major * config.diagonalRatio) {
            setOf(horizontal, vertical)
        } else if (ax > ay) {
            setOf(horizontal)
        } else {
            setOf(vertical)
        }
    }

    /** The face diamond: A bottom, B right, Y top, X left. */
    private fun faceForSwipe(dx: Float, dy: Float): TouchPadFace =
        if (abs(dx) >= abs(dy)) {
            if (dx > 0f) TouchPadFace.EAST else TouchPadFace.WEST
        } else {
            if (dy > 0f) TouchPadFace.SOUTH else TouchPadFace.NORTH
        }

    // ---- tap batches ---------------------------------------------------------

    private fun expireBatch(timeMs: Long, actions: MutableList<TouchPadAction>) {
        val b = batch ?: return
        if (b.resolved || b.cancelled) return
        if (timeMs > b.startTime + config.landingWindowMs) {
            resolveBatch(b, b.startTime + config.landingWindowMs, actions)
        }
    }

    private fun resolveBatch(b: Batch, timeMs: Long, actions: MutableList<TouchPadAction>) {
        if (b.resolved || b.cancelled) return
        b.resolved = true
        if (batch === b) batch = null
        val count = b.members.size
        val face: TouchPadFace? = if (mode == Mode.FACE) {
            when (count) {
                1 -> TouchPadFace.SOUTH // A
                2 -> TouchPadFace.EAST // B
                3 -> TouchPadFace.NORTH // Y
                4 -> TouchPadFace.WEST // X
                else -> null
            }
        } else null
        val button: TouchPadSystemButton? = if (mode == Mode.MOVEMENT) {
            when (count) {
                2 -> TouchPadSystemButton.START
                3 -> TouchPadSystemButton.SELECT
                else -> null // 1-finger and 4-finger left taps are open slots
            }
        } else null
        if (face == null && button == null) return
        val stillDown = b.members.filter { !it.lifted }
        val token = HoldToken(emptySet(), face, button, timeMs, remainingHolders = stillDown.size)
        b.token = token
        for (m in stillDown) {
            m.role = Role.TAP_PRESSED
            m.token = token
        }
        emitPress(token, actions)
        if (stillDown.isEmpty()) finishHold(token, timeMs)
    }

    // ---- press / release bookkeeping -----------------------------------------

    private fun emitPress(token: HoldToken, actions: MutableList<TouchPadAction>) {
        for (d in token.directions) {
            val holders = directionTokens.getOrPut(d) { LinkedHashSet() }
            if (holders.isEmpty()) actions.add(TouchPadAction.PressDirection(d))
            holders.add(token)
        }
        token.face?.let { f ->
            val holders = faceTokens.getOrPut(f) { LinkedHashSet() }
            if (holders.isEmpty()) actions.add(TouchPadAction.PressFace(f))
            holders.add(token)
        }
        token.systemButton?.let { s ->
            val holders = buttonTokens.getOrPut(s) { LinkedHashSet() }
            if (holders.isEmpty()) actions.add(TouchPadAction.PressSystem(s))
            holders.add(token)
        }
    }

    private fun finishHold(token: HoldToken, liftTime: Long) {
        if (token.released || token.releaseAt != null) return
        val duration = max(0L, liftTime - token.pressTime)
        token.gesture = TouchPadGesture(
            kind = if (duration >= config.holdDwellMs) TouchPadGestureKind.HOLD
            else TouchPadGestureKind.STEP,
            directions = token.directions,
            face = token.face,
            systemButton = token.systemButton,
            durationMs = duration,
        )
        token.releaseAt = maxOf(liftTime, token.pressTime + config.minPulseMs)
        pendingRelease.add(token)
    }

    private fun flushReleases(timeMs: Long, actions: MutableList<TouchPadAction>) {
        if (pendingRelease.isEmpty()) return
        val iterator = pendingRelease.iterator()
        val ready = ArrayList<HoldToken>()
        while (iterator.hasNext()) {
            val t = iterator.next()
            val at = t.releaseAt
            if (at != null && at <= timeMs) {
                ready.add(t)
                iterator.remove()
            }
        }
        for (t in ready) releaseToken(t, actions)
    }

    private fun releaseToken(token: HoldToken, actions: MutableList<TouchPadAction>) {
        if (token.released) return
        token.released = true
        for (d in token.directions) {
            val holders = directionTokens[d]
            holders?.remove(token)
            if (holders != null && holders.isEmpty()) actions.add(TouchPadAction.ReleaseDirection(d))
        }
        token.face?.let { f ->
            val holders = faceTokens[f]
            holders?.remove(token)
            if (holders != null && holders.isEmpty()) actions.add(TouchPadAction.ReleaseFace(f))
        }
        token.systemButton?.let { s ->
            val holders = buttonTokens[s]
            holders?.remove(token)
            if (holders != null && holders.isEmpty()) actions.add(TouchPadAction.ReleaseSystem(s))
        }
        token.gesture?.let { g -> onGesture?.invoke(g) }
    }
}

enum class TouchPadDirection { UP, DOWN, LEFT, RIGHT }

/** Face positions in the physical diamond: A bottom, B right, Y top, X left. */
enum class TouchPadFace { SOUTH, EAST, WEST, NORTH }

enum class TouchPadSystemButton { START, SELECT }

enum class TouchPadGestureKind { STEP, HOLD }

data class TouchPadGesture(
    val kind: TouchPadGestureKind,
    val directions: Set<TouchPadDirection> = emptySet(),
    val face: TouchPadFace? = null,
    val systemButton: TouchPadSystemButton? = null,
    val durationMs: Long,
)

/** One input change the pads inject; the Compose layer maps it to TouchControls/ControllerInput. */
sealed interface TouchPadAction {
    data class PressDirection(val direction: TouchPadDirection) : TouchPadAction
    data class ReleaseDirection(val direction: TouchPadDirection) : TouchPadAction
    data class PressFace(val face: TouchPadFace) : TouchPadAction
    data class ReleaseFace(val face: TouchPadFace) : TouchPadAction
    data class PressSystem(val button: TouchPadSystemButton) : TouchPadAction
    data class ReleaseSystem(val button: TouchPadSystemButton) : TouchPadAction
}
