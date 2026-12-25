package com.devin.opengameaccess

import kotlin.math.abs
import kotlin.math.hypot
import kotlin.math.max
import kotlin.math.min
import kotlin.math.sqrt

/**
 * Gesture recognition for the two direct-touch pads (touch controls cards 2–3).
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
 *   EITHER PAD (shoulders) a multi-finger horizontal swipe: 2 fingers
 *                         left = L, right = R; 3 fingers left = L2, right
 *                         = R2. Swipe-and-hold L or R past the dwell
 *                         LATCHES it held (the fingers may lift and L/R
 *                         stays down); the same swipe again releases the
 *                         latch. L2/R2 never latch. The latch lives in a
 *                         shared [TouchShoulderLatch] so both pads see and
 *                         report the same state for the separator status
 *                         line.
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
 * - QUICK FLICK ([Config.flickMinDistancePx], [Config.flickVelocityPxPerMs]).
 *   A short, fast gesture is a swipe too, the way SandFly's own swipe layer
 *   reads a flick: once the finger has travelled the flick floor (8 dp,
 *   Android touch slop) at or above the flick speed (300 dp/s), it fires in
 *   its direction without waiting for the full 24 dp. A finger-lift that
 *   ends outside the floor/speed test is also checked on the up position, so
 *   a flick whose move events were coalesced into the lift still lands.
 *   Slow small movements stay taps, and the hold path is unchanged.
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
 *   For the latchable shoulders L and R, staying down past the dwell also
 *   LATCHES the shoulder (see [TouchShoulderLatch]).
 * - MINIMUM PULSE ([Config.minPulseMs], 60 ms). A very quick flick could
 *   otherwise press and release between two frames of the emulated game
 *   and be missed, so a release is never emitted sooner than this after
 *   its press. It is the only time-delayed action; [tick] flushes it.
 *
 * ⛔ DIRECTIONS ARE LATCHED AT THE THRESHOLD. Once a pointer has fired a
 * direction set, dragging it further does not re-aim it: a diagonal hold
 * that wobbles must not turn into a different direction mid-walk.
 *
 * ⛔ MULTI-FINGER SWIPES ARE RECOGNISED FROM THE BATCH, NOT FROM ONE
 * POINTER. Fingers landing inside the landing window form one batch; if
 * two or three of them are down together when a pointer first crosses the
 * swipe threshold horizontally, the whole batch is a shoulder swipe
 * (2 fingers = L/R, 3 = L2/R2) and the batch is cancelled so it can never
 * also resolve as a tap (Start/Select or a face button). A multi-finger
 * move that is not a horizontal shoulder — vertical, diagonal, or 4+
 * fingers — fires nothing and taints the batch the same way. A single
 * pointer in its batch keeps its old behaviour: movement or face swipe.
 */
class TouchPadRecognizer(
    private val mode: Mode,
    private val config: Config = Config(),
    private val shoulderLatch: TouchShoulderLatch = TouchShoulderLatch(),
) {
    /** Which pad this recogniser drives. */
    enum class Mode { MOVEMENT, FACE }

    data class Config(
        /** Travel from the landing point that fires a swipe, in surface pixels. */
        val swipeThresholdPx: Float = 24f,
        /** Shortest travel of a quick flick that fires a swipe before the full threshold. */
        val flickMinDistancePx: Float = 8f,
        /** Speed in pixels per millisecond that turns a short travel into a flick. */
        val flickVelocityPxPerMs: Float = 0.3f,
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

    private enum class Role { TAP_MEMBER, SWIPE, TAP_PRESSED, INERT, SHOULDER }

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
        var lastX: Float = startX
        var lastY: Float = startY
        var lastTime: Long = downTime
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
        val shoulder: TouchPadShoulder? = null,
    ) {
        var releaseAt: Long? = null
        var released = false
        var latched = false
        var gesture: TouchPadGesture? = null
    }

    private val pointers = LinkedHashMap<Int, Pointer>()
    private var batch: Batch? = null
    private val directionTokens = LinkedHashMap<TouchPadDirection, LinkedHashSet<HoldToken>>()
    private val faceTokens = LinkedHashMap<TouchPadFace, LinkedHashSet<HoldToken>>()
    private val buttonTokens = LinkedHashMap<TouchPadSystemButton, LinkedHashSet<HoldToken>>()
    private val shoulderTokens = LinkedHashMap<TouchPadShoulder, LinkedHashSet<HoldToken>>()
    private val pendingRelease = ArrayList<HoldToken>()

    /** Pointers currently down on this pad (tap + swipes). */
    val activePointerCount: Int get() = pointers.size

    /** Shoulders currently latched via the shared latch (L and/or R). */
    val latchedShoulders: Set<TouchPadShoulder> get() = shoulderLatch.latched

    /** The latch state as the separator status line should show it ("" when none). */
    fun shoulderStatusLine(): String = shoulderLatch.statusText()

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
            val crossed = crossesSwipe(p, x, y, timeMs)
            p.lastX = x
            p.lastY = y
            p.lastTime = timeMs
            if (crossed) crossThreshold(p, dx, dy, timeMs, actions)
        }
        maybeLatch(timeMs)
        flushReleases(timeMs, actions)
        return actions
    }

    fun onUp(
        id: Int,
        timeMs: Long,
        x: Float = Float.NaN,
        y: Float = Float.NaN,
    ): List<TouchPadAction> {
        val actions = ArrayList<TouchPadAction>()
        expireBatch(timeMs, actions)
        maybeLatch(timeMs)
        val p = pointers.remove(id) ?: return actions
        p.lifted = true
        p.liftTime = timeMs
        // A fast flick can reach its final position on the lift itself, with
        // no move event past the threshold. Judge the up position before the
        // batch resolves as a tap.
        if (p.role == Role.TAP_MEMBER && !x.isNaN() && !y.isNaN()) {
            val dx = x - p.startX
            val dy = y - p.startY
            val crossed = crossesSwipe(p, x, y, timeMs)
            p.lastX = x
            p.lastY = y
            p.lastTime = timeMs
            if (crossed) crossThreshold(p, dx, dy, timeMs, actions)
        }
        when (p.role) {
            Role.SWIPE -> {
                val token = p.token
                if (token != null) {
                    token.remainingHolders -= 1
                    if (token.remainingHolders <= 0) finishHold(token, timeMs)
                }
            }
            Role.SHOULDER -> {
                val token = p.token
                if (token != null) {
                    token.remainingHolders -= 1
                    // A latched shoulder stays down until the same swipe
                    // releases it; lifting the fingers releases nothing.
                    if (token.remainingHolders <= 0 && !token.latched) finishHold(token, timeMs)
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
        maybeLatch(timeMs)
        flushReleases(timeMs, actions)
        return actions
    }

    /**
     * Release everything immediately, ignoring minimum pulses (overlay
     * disposal, session end, toggle off), including any latched shoulders.
     * No gesture classification fires for a cancelled gesture.
     */
    fun cancel(): List<TouchPadAction> {
        val actions = ArrayList<TouchPadAction>()
        val tokens = LinkedHashSet<HoldToken>()
        directionTokens.values.forEach { tokens.addAll(it) }
        faceTokens.values.forEach { tokens.addAll(it) }
        buttonTokens.values.forEach { tokens.addAll(it) }
        shoulderTokens.values.forEach { tokens.addAll(it) }
        for (t in tokens) releaseToken(t, actions)
        for (s in shoulderLatch.latched.toList()) {
            shoulderLatch.release(s)
            actions.add(TouchPadAction.ReleaseShoulder(s))
        }
        pointers.clear()
        batch = null
        pendingRelease.clear()
        return actions
    }

    // ---- swipe recognition ---------------------------------------------------

    /**
     * Whether the pointer at ([x], [y]) has become a swipe. The full travel
     * threshold fires at any speed; below it, a quick flick fires once the
     * finger has left the flick floor at the flick speed — measured both
     * over the last sample (so a flick after a slow start still counts) and
     * over the whole stroke (so a coalesced move still counts).
     */
    private fun crossesSwipe(p: Pointer, x: Float, y: Float, timeMs: Long): Boolean {
        val dx = x - p.startX
        val dy = y - p.startY
        val distanceSq = dx * dx + dy * dy
        if (distanceSq >= config.swipeThresholdPx * config.swipeThresholdPx) return true
        val distance = sqrt(distanceSq)
        if (distance < config.flickMinDistancePx) return false
        val sampleDt = max(1L, timeMs - p.lastTime)
        val jump = hypot(x - p.lastX, y - p.lastY)
        if (jump / sampleDt >= config.flickVelocityPxPerMs) return true
        val elapsed = max(1L, timeMs - p.downTime)
        return distance / elapsed >= config.flickVelocityPxPerMs
    }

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
                val live = b.members.filter { !it.lifted }
                if (live.size >= 2) {
                    if (tryShoulderSwipe(b, live, dx, dy, timeMs, actions)) return
                    // Multi-finger move on the face pad that is not a
                    // horizontal shoulder: nothing fires, and the batch is
                    // tainted so remaining fingers cannot resolve as a tap.
                    cancelBatchInert(b)
                    return
                }
                b.cancelled = true
                b.members.remove(p)
                if (batch === b) batch = null
            }
            fireSwipe(p, dx, dy, timeMs, actions)
        } else {
            // Movement pad: a singleton pointer drives movement as before
            // (two pointers can still combine into directions). A batch of
            // 2–3 fingers moving horizontally is a shoulder swipe instead.
            if (b != null && !b.resolved && !b.cancelled) {
                val live = b.members.filter { !it.lifted }
                if (live.size >= 2 && abs(dx) > abs(dy)) {
                    if (tryShoulderSwipe(b, live, dx, dy, timeMs, actions)) return
                    cancelBatchInert(b)
                    return
                }
                b.members.remove(p)
                if (b.members.isEmpty()) {
                    b.cancelled = true
                    if (batch === b) batch = null
                }
            }
            fireSwipe(p, dx, dy, timeMs, actions)
        }
    }

    private fun cancelBatchInert(b: Batch) {
        b.cancelled = true
        for (m in b.members) {
            if (!m.lifted) m.role = Role.INERT
        }
        if (batch === b) batch = null
    }

    /**
     * Recognise a horizontal multi-finger shoulder swipe from the live
     * members of [b]. Returns false when the gesture is not a shoulder
     * (vertical/diagonal, or a finger count with no shoulder assigned) so
     * the caller can handle it the pad's own way.
     */
    private fun tryShoulderSwipe(
        b: Batch,
        live: List<Pointer>,
        dx: Float,
        dy: Float,
        timeMs: Long,
        actions: MutableList<TouchPadAction>,
    ): Boolean {
        if (abs(dx) <= abs(dy)) return false
        val right = dx > 0f
        val shoulder = when (live.size) {
            2 -> if (right) TouchPadShoulder.R else TouchPadShoulder.L
            3 -> if (right) TouchPadShoulder.R2 else TouchPadShoulder.L2
            else -> return false
        }
        b.cancelled = true
        if (batch === b) batch = null
        val latchable = shoulder == TouchPadShoulder.L || shoulder == TouchPadShoulder.R
        if (latchable && shoulderLatch.isLatched(shoulder)) {
            // The same swipe again releases the latch; this gesture must
            // not press or re-latch anything.
            shoulderLatch.release(shoulder)
            actions.add(TouchPadAction.ReleaseShoulder(shoulder))
            val token = HoldToken(
                emptySet(), null, null, timeMs,
                remainingHolders = live.size, shoulder = shoulder,
            )
            token.released = true
            token.latched = true
            for (m in live) {
                m.role = Role.SHOULDER
                m.token = token
            }
            return true
        }
        val token = HoldToken(
            emptySet(), null, null, timeMs,
            remainingHolders = live.size, shoulder = shoulder,
        )
        for (m in live) {
            m.role = Role.SHOULDER
            m.token = token
        }
        emitPress(token, actions)
        return true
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
        token.shoulder?.let { s ->
            val holders = shoulderTokens.getOrPut(s) { LinkedHashSet() }
            if (holders.isEmpty()) actions.add(TouchPadAction.PressShoulder(s))
            holders.add(token)
        }
    }

    /**
     * L and R latch when their swipe stays down past the dwell. Once
     * latched, the token is detached from the finger-held map: lifting the
     * fingers releases nothing, and only the same swipe again emits the
     * release. L2/R2 never latch.
     */
    private fun maybeLatch(timeMs: Long) {
        if (shoulderTokens.isEmpty()) return
        val newlyLatched = ArrayList<TouchPadGesture>()
        for ((shoulder, holders) in shoulderTokens.entries.toList()) {
            if (shoulder != TouchPadShoulder.L && shoulder != TouchPadShoulder.R) continue
            if (shoulderLatch.isLatched(shoulder)) continue
            var engaged = false
            val iterator = holders.iterator()
            while (iterator.hasNext()) {
                val t = iterator.next()
                if (t.released || t.latched) continue
                if (timeMs >= t.pressTime + config.holdDwellMs) {
                    t.latched = true
                    val gesture = TouchPadGesture(
                        kind = TouchPadGestureKind.HOLD,
                        shoulder = shoulder,
                        durationMs = max(0L, timeMs - t.pressTime),
                    )
                    t.gesture = gesture
                    newlyLatched.add(gesture)
                    iterator.remove()
                    engaged = true
                }
            }
            if (holders.isEmpty()) shoulderTokens.remove(shoulder)
            if (engaged) shoulderLatch.latch(shoulder)
        }
        // Report the hold once, here, since the lift will not finish the token.
        for (g in newlyLatched) onGesture?.invoke(g)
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
            shoulder = token.shoulder,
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
        token.shoulder?.let { s ->
            val holders = shoulderTokens[s]
            holders?.remove(token)
            if (holders != null && holders.isEmpty()) actions.add(TouchPadAction.ReleaseShoulder(s))
        }
        token.gesture?.let { g -> onGesture?.invoke(g) }
    }
}

enum class TouchPadDirection { UP, DOWN, LEFT, RIGHT }

/** Face positions in the physical diamond: A bottom, B right, Y top, X left. */
enum class TouchPadFace { SOUTH, EAST, WEST, NORTH }

enum class TouchPadSystemButton { START, SELECT }

/** Shoulder buttons: 2-finger swipe gives L/R, 3-finger swipe gives L2/R2. */
enum class TouchPadShoulder { L, R, L2, R2 }

enum class TouchPadGestureKind { STEP, HOLD }

data class TouchPadGesture(
    val kind: TouchPadGestureKind,
    val directions: Set<TouchPadDirection> = emptySet(),
    val face: TouchPadFace? = null,
    val systemButton: TouchPadSystemButton? = null,
    val shoulder: TouchPadShoulder? = null,
    val durationMs: Long,
)

/**
 * Shared L/R latch state for the two pads (touch controls card 3).
 *
 * L and R latch by swipe-and-hold; the same swipe again releases. The
 * latch is one piece of app-level state, not per-pad, because both pads
 * can perform the shoulder grammar and the separator strip (card 4) must
 * show one status line. [statusText] is the exact wording for that line
 * ("L held.", "R held.", "L and R held.", or "" when nothing is latched).
 */
class TouchShoulderLatch {
    private val latchedSet = LinkedHashSet<TouchPadShoulder>()

    /** The latched shoulders, in the order they were latched. */
    val latched: Set<TouchPadShoulder> get() = latchedSet.toSet()

    /** Fired after every change with the new latched set. */
    var onChange: ((Set<TouchPadShoulder>) -> Unit)? = null

    fun isLatched(shoulder: TouchPadShoulder): Boolean = shoulder in latchedSet

    fun latch(shoulder: TouchPadShoulder): Boolean {
        if (!latchedSet.add(shoulder)) return false
        onChange?.invoke(latched)
        return true
    }

    fun release(shoulder: TouchPadShoulder): Boolean {
        if (!latchedSet.remove(shoulder)) return false
        onChange?.invoke(latched)
        return true
    }

    fun clear() {
        if (latchedSet.isEmpty()) return
        latchedSet.clear()
        onChange?.invoke(latched)
    }

    /** The separator status line's latch wording ("" when nothing is latched). */
    fun statusText(): String = statusText(latchedSet)

    companion object {
        fun statusText(latched: Set<TouchPadShoulder>): String = when (latched.size) {
            0 -> ""
            1 -> "${latched.first().name} held."
            else -> latched.joinToString(" and ") { it.name } + " held."
        }

        /**
         * The spoken line for a latch CHANGE — the separator's status line
         * announces this. Empty when nothing changed, so a no-op callback can
         * never speak. A latch says "L held."; an unlatch says "L released.";
         * several at once name them all ("L and R held." / "L and R released.").
         */
        fun announcementText(previous: Set<TouchPadShoulder>, current: Set<TouchPadShoulder>): String {
            val added = current.filter { it !in previous }
            val removed = previous.filter { it !in current }
            if (added.isEmpty() && removed.isEmpty()) return ""
            val parts = mutableListOf<String>()
            if (added.isNotEmpty()) parts.add(added.joinToString(" and ") { it.name } + " held.")
            if (removed.isNotEmpty()) parts.add(removed.joinToString(" and ") { it.name } + " released.")
            return parts.joinToString(" ")
        }
    }
}

/** One input change the pads inject; the Compose layer maps it to TouchControls/ControllerInput. */
sealed interface TouchPadAction {
    data class PressDirection(val direction: TouchPadDirection) : TouchPadAction
    data class ReleaseDirection(val direction: TouchPadDirection) : TouchPadAction
    data class PressFace(val face: TouchPadFace) : TouchPadAction
    data class ReleaseFace(val face: TouchPadFace) : TouchPadAction
    data class PressSystem(val button: TouchPadSystemButton) : TouchPadAction
    data class ReleaseSystem(val button: TouchPadSystemButton) : TouchPadAction
    data class PressShoulder(val shoulder: TouchPadShoulder) : TouchPadAction
    data class ReleaseShoulder(val shoulder: TouchPadShoulder) : TouchPadAction
}
