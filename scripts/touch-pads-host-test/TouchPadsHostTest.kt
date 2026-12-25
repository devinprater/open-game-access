package com.devin.opengameaccess

/**
 * Host tests for the touch pads' pure gesture recogniser
 * (TouchPadRecognizer.kt). Run by scripts/android-touch-pads-test.sh with a
 * real Kotlin compiler on the JVM: synthetic pointer events, a fake clock.
 *
 * Covers what "DONE MEANS" asks of card 2: single swipes, held swipes,
 * diagonal swipes (two cardinals together), face-button swipes, and
 * finger-count taps 1–4, plus the threshold-fire, landing-window and
 * dwell behaviour.
 */
private var checks = 0
private var failures = 0

private fun expect(name: String, ok: Boolean, detail: () -> String = { "" }) {
    checks++
    if (ok) {
        println("ok   $name")
    } else {
        failures++
        val d = detail()
        println("FAIL $name${if (d.isNotEmpty()) " — $d" else ""}")
    }
}

private fun movementPad(
    thresholdPx: Float = 24f,
    latch: TouchShoulderLatch = TouchShoulderLatch(),
) = TouchPadRecognizer(
    mode = TouchPadRecognizer.Mode.MOVEMENT,
    config = TouchPadRecognizer.Config(swipeThresholdPx = thresholdPx),
    shoulderLatch = latch,
)

private fun facePad(
    thresholdPx: Float = 24f,
    latch: TouchShoulderLatch = TouchShoulderLatch(),
) = TouchPadRecognizer(
    mode = TouchPadRecognizer.Mode.FACE,
    config = TouchPadRecognizer.Config(swipeThresholdPx = thresholdPx),
    shoulderLatch = latch,
)

private fun dirPresses(actions: List<TouchPadAction>): Set<TouchPadDirection> =
    actions.filterIsInstance<TouchPadAction.PressDirection>().map { it.direction }.toSet()

private fun dirReleases(actions: List<TouchPadAction>): Set<TouchPadDirection> =
    actions.filterIsInstance<TouchPadAction.ReleaseDirection>().map { it.direction }.toSet()

private fun facePresses(actions: List<TouchPadAction>): Set<TouchPadFace> =
    actions.filterIsInstance<TouchPadAction.PressFace>().map { it.face }.toSet()

private fun faceReleases(actions: List<TouchPadAction>): Set<TouchPadFace> =
    actions.filterIsInstance<TouchPadAction.ReleaseFace>().map { it.face }.toSet()

private fun systemPresses(actions: List<TouchPadAction>): Set<TouchPadSystemButton> =
    actions.filterIsInstance<TouchPadAction.PressSystem>().map { it.button }.toSet()

private fun systemReleases(actions: List<TouchPadAction>): Set<TouchPadSystemButton> =
    actions.filterIsInstance<TouchPadAction.ReleaseSystem>().map { it.button }.toSet()

private fun shoulderPresses(actions: List<TouchPadAction>): Set<TouchPadShoulder> =
    actions.filterIsInstance<TouchPadAction.PressShoulder>().map { it.shoulder }.toSet()

private fun shoulderReleases(actions: List<TouchPadAction>): Set<TouchPadShoulder> =
    actions.filterIsInstance<TouchPadAction.ReleaseShoulder>().map { it.shoulder }.toSet()

private class Collector(private val pad: TouchPadRecognizer) {
    val actions = ArrayList<TouchPadAction>()
    val gestures = ArrayList<TouchPadGesture>()

    init {
        pad.onGesture = { gestures.add(it) }
    }

    fun onDown(id: Int, x: Float, y: Float, t: Long): List<TouchPadAction> = add(pad.onDown(id, x, y, t))
    fun onMove(id: Int, x: Float, y: Float, t: Long): List<TouchPadAction> = add(pad.onMove(id, x, y, t))
    fun onUp(id: Int, t: Long): List<TouchPadAction> = add(pad.onUp(id, t))
    fun onUp(id: Int, t: Long, x: Float, y: Float): List<TouchPadAction> = add(pad.onUp(id, t, x, y))
    fun tick(t: Long): List<TouchPadAction> {
        val newActions = pad.tick(t)
        add(newActions)
        return newActions
    }

    private fun add(newActions: List<TouchPadAction>): List<TouchPadAction> {
        actions.addAll(newActions)
        return newActions
    }

    fun take(): List<TouchPadAction> {
        val out = actions.toList()
        actions.clear()
        return out
    }
}

private fun movementTests() {
    println("== movement pad ==")

    // Threshold fire: the direction lands on the threshold crossing, not on lift.
    run {
        val pad = movementPad()
        val c = Collector(pad)
        c.onDown(1, 0f, 0f, 0)
        c.onMove(1, 0f, -2f, 10)
        expect("below threshold and flick floor presses nothing", c.take().isEmpty())
        c.onMove(1, 0f, -25f, 20)
        val a = c.take()
        expect("threshold crossing presses UP immediately", dirPresses(a) == setOf(TouchPadDirection.UP))
        expect("threshold crossing releases nothing yet", dirReleases(a).isEmpty())
        c.onUp(1, 30)
        // Press at 20 + min pulse 60 = release no earlier than 80.
        expect("quick swipe still held inside minimum pulse", c.take().isEmpty())
        c.tick(79)
        expect("quick swipe held at 79", c.take().isEmpty())
        c.tick(80)
        val rel = c.take()
        expect("quick swipe releases at minimum pulse", dirReleases(rel) == setOf(TouchPadDirection.UP))
        expect("quick swipe gestures as STEP", c.gestures.map { it.kind } == listOf(TouchPadGestureKind.STEP))
    }

    // A slow lift after a short hold past the pulse releases on the lift itself.
    run {
        val pad = movementPad()
        val c = Collector(pad)
        c.onDown(1, 0f, 0f, 0)
        c.onMove(1, 0f, -25f, 20)
        c.take()
        c.onUp(1, 120) // duration 100 < dwell 250, but > minPulse 60
        val rel = c.take()
        expect("short swipe past min pulse releases on lift", dirReleases(rel) == setOf(TouchPadDirection.UP))
        expect("short swipe is STEP", c.gestures.lastOrNull()?.kind == TouchPadGestureKind.STEP)
    }

    // Swipe-and-hold holds until release.
    run {
        val pad = movementPad()
        val c = Collector(pad)
        c.onDown(1, 0f, 0f, 0)
        c.onMove(1, 0f, -25f, 20)
        expect("hold presses UP", dirPresses(c.take()) == setOf(TouchPadDirection.UP))
        expect("hold stays pressed at 400ms", c.tick(400).isEmpty())
        c.onUp(1, 400)
        val rel = c.take()
        expect("hold releases on lift", dirReleases(rel) == setOf(TouchPadDirection.UP))
        expect("hold gestures as HOLD", c.gestures.lastOrNull()?.kind == TouchPadGestureKind.HOLD)
    }

    // All four cardinals.
    for ((dx, dy, want) in listOf(
        Triple(0f, -30f, TouchPadDirection.UP),
        Triple(0f, 30f, TouchPadDirection.DOWN),
        Triple(-30f, 0f, TouchPadDirection.LEFT),
        Triple(30f, 0f, TouchPadDirection.RIGHT),
    )) {
        val pad = movementPad()
        val c = Collector(pad)
        c.onDown(1, 0f, 0f, 0)
        c.onMove(1, dx, dy, 20)
        expect("swipe $want presses only $want", dirPresses(c.take()) == setOf(want))
    }

    // Diagonals decompose into their two cardinals pressed together.
    for ((dx, dy, want) in listOf(
        Triple(30f, -30f, setOf(TouchPadDirection.UP, TouchPadDirection.RIGHT)),
        Triple(-30f, -30f, setOf(TouchPadDirection.UP, TouchPadDirection.LEFT)),
        Triple(30f, 30f, setOf(TouchPadDirection.DOWN, TouchPadDirection.RIGHT)),
        Triple(-30f, 30f, setOf(TouchPadDirection.DOWN, TouchPadDirection.LEFT)),
    )) {
        val pad = movementPad()
        val c = Collector(pad)
        c.onDown(1, 0f, 0f, 0)
        c.onMove(1, dx, dy, 20)
        expect("diagonal ($dx,$dy) presses $want", dirPresses(c.take()) == want)
        c.onUp(1, 200)
        expect("diagonal ($dx,$dy) releases both", dirReleases(c.take()) == want)
    }

    // The diagonal band's edge: 13 px of cross travel on a 30 px swipe is a
    // diagonal (22.5°), 5 px is not.
    run {
        val pad = movementPad()
        val c = Collector(pad)
        c.onDown(1, 0f, 0f, 0)
        c.onMove(1, 30f, -5f, 20)
        expect("near-horizontal stays RIGHT only", dirPresses(c.take()) == setOf(TouchPadDirection.RIGHT))
        c.onUp(1, 200)
        c.take()

        val pad2 = movementPad()
        val c2 = Collector(pad2)
        c2.onDown(1, 0f, 0f, 0)
        c2.onMove(1, 30f, -13f, 20)
        expect(
            "13 px cross travel is diagonal RIGHT+UP",
            dirPresses(c2.take()) == setOf(TouchPadDirection.RIGHT, TouchPadDirection.UP),
        )
    }

    // Directions are latched at the threshold: wobbling mid-hold never re-aims.
    run {
        val pad = movementPad()
        val c = Collector(pad)
        c.onDown(1, 0f, 0f, 0)
        c.onMove(1, 0f, -25f, 20)
        c.take()
        c.onMove(1, -60f, 0f, 60)
        c.onMove(1, 30f, 80f, 90)
        expect("wobbling after threshold emits nothing", c.take().isEmpty())
        c.onUp(1, 200)
        expect("latch releases the original direction", dirReleases(c.take()) == setOf(TouchPadDirection.UP))
    }

    // A finger that rests past the landing window before swiping still swipes.
    run {
        val pad = movementPad()
        val c = Collector(pad)
        c.onDown(1, 0f, 0f, 0)
        c.tick(101) // 1-finger left tap is an open slot: nothing fires
        expect("resting single finger fires nothing at window close", c.take().isEmpty())
        c.onMove(1, 0f, -30f, 150)
        expect("resting finger still swipes after window", dirPresses(c.take()) == setOf(TouchPadDirection.UP))
    }

    // Two pointers combine: second pointer releases only its own direction.
    run {
        val pad = movementPad()
        val c = Collector(pad)
        c.onDown(1, 0f, 0f, 0)
        c.onMove(1, -30f, -30f, 10) // UP + LEFT
        expect("finger 1 presses UP+LEFT", dirPresses(c.take()) == setOf(TouchPadDirection.UP, TouchPadDirection.LEFT))
        c.onDown(2, 100f, 0f, 20)
        c.onMove(2, 100f, -30f, 30) // UP only
        val second = c.take()
        expect("second UP does not re-press held UP", dirPresses(second).isEmpty())
        c.onUp(1, 200)
        val afterFirst = c.take()
        expect("releasing finger 1 releases LEFT only", dirReleases(afterFirst) == setOf(TouchPadDirection.LEFT))
        expect("UP stays held by finger 2", dirPresses(afterFirst).isEmpty())
        c.onUp(2, 210)
        expect("releasing finger 2 releases UP", dirReleases(c.take()) == setOf(TouchPadDirection.UP))
    }

    // 2-finger tap = Start, 3-finger tap = Select, on NEW touches only.
    run {
        val pad = movementPad()
        val c = Collector(pad)
        c.onDown(1, 0f, 0f, 0)
        c.onDown(2, 50f, 0f, 40)
        c.onUp(1, 80)
        c.onUp(2, 90)
        val a = c.take()
        expect("2-finger tap presses START", systemPresses(a) == setOf(TouchPadSystemButton.START))
        expect("START not released before min pulse", systemReleases(a).isEmpty())
        c.tick(150)
        expect("START releases after min pulse", systemReleases(c.take()) == setOf(TouchPadSystemButton.START))

        val pad2 = movementPad()
        val c2 = Collector(pad2)
        c2.onDown(1, 0f, 0f, 0)
        c2.onDown(2, 40f, 0f, 30)
        c2.onDown(3, 80f, 0f, 60)
        c2.onUp(1, 100)
        c2.onUp(2, 110)
        c2.onUp(3, 120)
        val a2 = c2.take()
        expect("3-finger tap presses SELECT", systemPresses(a2) == setOf(TouchPadSystemButton.SELECT))
        c2.tick(180)
        expect("SELECT releases after min pulse", systemReleases(c2.take()) == setOf(TouchPadSystemButton.SELECT))

        val pad3 = movementPad()
        val c3 = Collector(pad3)
        c3.onDown(1, 0f, 0f, 0)
        c3.onUp(1, 30)
        c3.tick(200)
        expect("1-finger left tap fires nothing (open slot)", c3.take().isEmpty())

        val pad4 = movementPad()
        val c4 = Collector(pad4)
        c4.onDown(1, 0f, 0f, 0)
        c4.onDown(2, 40f, 0f, 30)
        c4.onDown(3, 80f, 0f, 60)
        c4.onDown(4, 120f, 0f, 90)
        c4.onUp(1, 150)
        c4.onUp(2, 160)
        c4.onUp(3, 170)
        c4.onUp(4, 180)
        c4.tick(300)
        expect("4-finger left tap fires nothing (open slot)", c4.take().isEmpty())
    }

    // Landing window: 100 ms apart joins the batch; 101 ms apart does not.
    run {
        val pad = movementPad()
        val c = Collector(pad)
        c.onDown(1, 0f, 0f, 0)
        c.onDown(2, 40f, 0f, 100) // exactly at the window edge: joins
        c.onUp(1, 130)
        c.onUp(2, 140)
        expect("second finger at 100 ms counts as 2-finger tap", systemPresses(c.take()) == setOf(TouchPadSystemButton.START))

        val pad2 = movementPad()
        val c2 = Collector(pad2)
        c2.onDown(1, 0f, 0f, 0)
        c2.onDown(2, 40f, 0f, 101) // past the window: starts a new batch
        c2.onUp(1, 150)
        c2.onUp(2, 160)
        c2.tick(300)
        expect("second finger at 101 ms is not a 2-finger tap", c2.take().isEmpty())
    }

    // A movement finger held while two NEW fingers tap counts new touches.
    run {
        val pad = movementPad()
        val c = Collector(pad)
        c.onDown(1, 0f, 0f, 0)
        c.onMove(1, 0f, -30f, 20) // holds UP
        expect("held finger presses UP", dirPresses(c.take()) == setOf(TouchPadDirection.UP))

        c.onDown(2, 100f, 100f, 200)
        c.onDown(3, 160f, 100f, 230)
        c.onUp(2, 260)
        c.onUp(3, 270)
        val a = c.take()
        expect("two new fingers tap START while UP is held", systemPresses(a) == setOf(TouchPadSystemButton.START))
        expect("UP is not released by the tap", dirReleases(a).isEmpty())
        c.tick(330)
        expect("START releases, UP still held", dirReleases(c.take()).isEmpty())
        c.onUp(1, 500)
        expect("UP releases when its finger lifts", dirReleases(c.take()) == setOf(TouchPadDirection.UP))
    }

    // Three NEW fingers tapping while a direction is held = Select, not
    // Start (the held movement finger must not be counted as a 4th touch).
    run {
        val pad = movementPad()
        val c = Collector(pad)
        c.onDown(1, 0f, 0f, 0)
        c.onMove(1, 0f, -30f, 20) // holds UP
        expect("held finger presses UP", dirPresses(c.take()) == setOf(TouchPadDirection.UP))

        c.onDown(2, 100f, 100f, 200)
        c.onDown(3, 160f, 100f, 220)
        c.onDown(4, 220f, 100f, 240)
        c.onUp(2, 260)
        c.onUp(3, 270)
        c.onUp(4, 280)
        val a = c.take()
        expect("three new fingers tap SELECT while UP is held",
            systemPresses(a) == setOf(TouchPadSystemButton.SELECT))
        expect("SELECT tap does not fire START", systemPresses(a) != setOf(TouchPadSystemButton.START))
        expect("UP is not released by the Select tap", dirReleases(a).isEmpty())
        c.tick(350)
        expect("SELECT releases, UP still held", dirReleases(c.take()).isEmpty())
        c.onUp(1, 500)
        expect("UP releases when its finger lifts", dirReleases(c.take()) == setOf(TouchPadDirection.UP))
    }
}

private fun faceTests() {
    println("== face pad ==")

    // Face-button swipes follow the physical diamond: down A, right B, up Y, left X.
    for ((dx, dy, want) in listOf(
        Triple(0f, 30f, TouchPadFace.SOUTH), // A
        Triple(30f, 0f, TouchPadFace.EAST), // B
        Triple(0f, -30f, TouchPadFace.NORTH), // Y
        Triple(-30f, 0f, TouchPadFace.WEST), // X
    )) {
        val pad = facePad()
        val c = Collector(pad)
        c.onDown(1, 0f, 0f, 0)
        c.onMove(1, dx, dy, 20)
        expect("face swipe ($dx,$dy) presses $want", facePresses(c.take()) == setOf(want))
        c.onUp(1, 200)
        expect("face swipe ($dx,$dy) releases $want", faceReleases(c.take()) == setOf(want))
    }

    // Face swipe-and-hold holds the button (hold-B-to-run by swipe).
    run {
        val pad = facePad()
        val c = Collector(pad)
        c.onDown(1, 0f, 0f, 0)
        c.onMove(1, 30f, 0f, 20) // B
        expect("swipe right presses B", facePresses(c.take()) == setOf(TouchPadFace.EAST))
        expect("B stays held past dwell", c.tick(600).isEmpty())
        c.onUp(1, 600)
        expect("B releases on lift", faceReleases(c.take()) == setOf(TouchPadFace.EAST))
        expect("swipe hold gestures as HOLD", c.gestures.lastOrNull()?.kind == TouchPadGestureKind.HOLD)
    }

    // Finger-count taps 1–4: A, B, Y, X, with staggered landings inside 100 ms.
    run {
        val want = mapOf(
            1 to TouchPadFace.SOUTH,
            2 to TouchPadFace.EAST,
            3 to TouchPadFace.NORTH,
            4 to TouchPadFace.WEST,
        )
        for (count in 1..4) {
            val pad = facePad()
            val c = Collector(pad)
            for (i in 1..count) c.onDown(i, 40f * i, 40f, 25L * (i - 1))
            // All fingers stay down through the landing window: the count
            // resolves when the window closes at 100 ms.
            expect("$count-finger tap waits for landing window", c.tick(99).isEmpty())
            c.tick(101)
            val a = c.take()
            expect("$count-finger tap presses ${want[count]}", facePresses(a) == setOf(want[count]))
            for (i in 1..count) c.onUp(i, 300L + i)
            expect("$count-finger tap releases ${want[count]}", faceReleases(c.take()) == setOf(want[count]))
        }
    }

    // Fast single-finger tap: resolves on lift, then holds for the min pulse.
    run {
        val pad = facePad()
        val c = Collector(pad)
        c.onDown(1, 0f, 0f, 0)
        c.onUp(1, 30)
        val a = c.take()
        expect("quick tap presses A", facePresses(a) == setOf(TouchPadFace.SOUTH))
        expect("quick tap waits for min pulse", faceReleases(a).isEmpty())
        c.tick(89)
        expect("quick tap still held at 89", c.take().isEmpty())
        c.tick(90)
        expect("quick tap releases at 90", faceReleases(c.take()) == setOf(TouchPadFace.SOUTH))
        expect("quick tap is STEP", c.gestures.lastOrNull()?.kind == TouchPadGestureKind.STEP)
    }

    // Fast two-finger tap: both land inside the window, lift early, resolves on lift.
    run {
        val pad = facePad()
        val c = Collector(pad)
        c.onDown(1, 0f, 0f, 0)
        c.onDown(2, 60f, 0f, 40)
        c.onUp(1, 70)
        expect("first finger lifting while second is down waits", c.take().isEmpty())
        c.onUp(2, 80)
        val a = c.take()
        expect("fast 2-finger tap presses B", facePresses(a) == setOf(TouchPadFace.EAST))
        c.tick(140)
        expect("fast 2-finger tap releases B", faceReleases(c.take()) == setOf(TouchPadFace.EAST))
    }

    // Landing window boundary on the face pad: 110 ms apart is two taps, not one.
    run {
        val pad = facePad()
        val c = Collector(pad)
        c.onDown(1, 0f, 0f, 0)
        c.onDown(2, 60f, 0f, 110) // past window: finger 1's batch resolves as 1 tap
        val a = c.take()
        expect("second finger at 110 ms leaves finger 1 as a 1-finger tap", facePresses(a) == setOf(TouchPadFace.SOUTH))
        // A is already held by finger 1, so finger 2's own 1-finger tap
        // cannot press a second time until finger 1 releases.
        c.onUp(1, 120)
        c.tick(160)
        expect("finger 1's A releases after min pulse", faceReleases(c.take()) == setOf(TouchPadFace.SOUTH))
        c.tick(211) // finger 2's own window closes at 210
        expect("second finger resolves as its own 1-finger tap (A)", facePresses(c.take()) == setOf(TouchPadFace.SOUTH))
    }

    // Five fingers: no face button (the diamond has four).
    run {
        val pad = facePad()
        val c = Collector(pad)
        for (i in 1..5) c.onDown(i, 30f * i, 40f, 20L * (i - 1))
        c.tick(101)
        expect("5-finger tap presses nothing", c.take().isEmpty())
        for (i in 1..5) c.onUp(i, 300L + i)
        expect("5-finger lift releases nothing", c.take().isEmpty())
    }

    // Tap-and-hold: one finger stays down past the window; A holds until lift.
    run {
        val pad = facePad()
        val c = Collector(pad)
        c.onDown(1, 0f, 0f, 0)
        c.tick(101)
        expect("tap resolves after window", facePresses(c.take()) == setOf(TouchPadFace.SOUTH))
        expect("tap-and-hold stays held at 400", c.tick(400).isEmpty())
        c.onUp(1, 500)
        expect("tap-and-hold releases on lift", faceReleases(c.take()) == setOf(TouchPadFace.SOUTH))
        expect("tap-and-hold is HOLD", c.gestures.lastOrNull()?.kind == TouchPadGestureKind.HOLD)
    }

    // A move past the threshold is the swipe, not a tap: no extra tap on lift.
    run {
        val pad = facePad()
        val c = Collector(pad)
        c.onDown(1, 0f, 0f, 0)
        c.onMove(1, 0f, -30f, 20) // Y swipe
        expect("swipe up presses Y", facePresses(c.take()) == setOf(TouchPadFace.NORTH))
        c.onUp(1, 200)
        val a = c.take()
        expect("swipe lift releases Y", faceReleases(a) == setOf(TouchPadFace.NORTH))
        expect("swipe lift fires no tap", facePresses(a).isEmpty())
        c.tick(400)
        expect("no late tap batch after a swipe", c.take().isEmpty())
    }

    // Two fingers moving horizontally on the face pad is the shoulder swipe
    // (card 3): 2-finger left = L. It must NOT resolve as a 2-finger face tap (B).
    run {
        val pad = facePad()
        val c = Collector(pad)
        c.onDown(1, 0f, 100f, 0)
        c.onDown(2, 100f, 100f, 20)
        c.onMove(1, -10f, 100f, 30)
        c.onMove(1, -60f, 100f, 50)
        val a = c.take()
        expect("two-finger horizontal move on the face pad presses L", shoulderPresses(a) == setOf(TouchPadShoulder.L))
        expect("two-finger horizontal move presses no face button", facePresses(a).isEmpty())
        c.onMove(2, 120f, 100f, 60)
        c.onUp(1, 120)
        c.onUp(2, 130)
        c.tick(400)
        val rest = c.take()
        expect("two-finger shoulder releases L on lift", shoulderReleases(rest) == setOf(TouchPadShoulder.L))
        expect("two-finger move never resolves as a face tap",
            facePresses(rest).isEmpty() && systemPresses(rest).isEmpty())
    }

    // Two fingers moving vertically on the face pad are not a shoulder and
    // still fire nothing, never a face tap (card 2's old inert case).
    run {
        val pad = facePad()
        val c = Collector(pad)
        c.onDown(1, 0f, 100f, 0)
        c.onDown(2, 100f, 100f, 20)
        c.onMove(1, 0f, 160f, 40)
        c.onMove(2, 100f, 160f, 60)
        c.onUp(1, 120)
        c.onUp(2, 130)
        c.tick(400)
        expect("two-finger vertical move fires nothing on the face pad", c.take().isEmpty())
    }

    // A resting finger on the face pad before the window is a tap-and-hold
    // of A; dragging after resolution must not fire a second button.
    run {
        val pad = facePad()
        val c = Collector(pad)
        c.onDown(1, 0f, 0f, 0)
        c.tick(101)
        expect("resting finger resolves A", facePresses(c.take()) == setOf(TouchPadFace.SOUTH))
        c.onMove(1, 0f, -40f, 150)
        expect("dragging a resolved tap fires no second face", c.take().isEmpty())
        c.onUp(1, 200)
        expect("resolved tap releases A", faceReleases(c.take()) == setOf(TouchPadFace.SOUTH))
    }
}

private fun shoulderTests() {
    println("== shoulders ==")

    // 2-finger horizontal swipe = L (left) / R (right), on EITHER pad.
    // The press fires at the threshold; the release follows the last lift.
    for ((padName, make) in listOf<Pair<String, (TouchShoulderLatch) -> TouchPadRecognizer>>(
        "movement" to { latch -> movementPad(latch = latch) },
        "face" to { latch -> facePad(latch = latch) },
    )) {
        for ((dx, want) in listOf(-30f to TouchPadShoulder.L, 30f to TouchPadShoulder.R)) {
            val latch = TouchShoulderLatch()
            val pad = make(latch)
            val c = Collector(pad)
            c.onDown(1, 0f, 100f, 0)
            c.onDown(2, 60f, 100f, 20)
            c.onMove(1, dx, 100f, 40)
            val press = c.take()
            expect(
                "$padName pad 2-finger ${if (dx < 0) "left" else "right"} presses $want",
                shoulderPresses(press) == setOf(want),
            )
            expect(
                "$padName pad 2-finger $want emits no release at threshold",
                shoulderReleases(press).isEmpty(),
            )
            expect(
                "$padName pad 2-finger $want is not a tap",
                systemPresses(press).isEmpty() && facePresses(press).isEmpty(),
            )
            c.onMove(2, 60f + dx, 100f, 60)
            expect("$padName pad 2-finger $want: second finger adds nothing", c.take().isEmpty())
            c.onUp(1, 120)
            expect("$padName pad 2-finger $want stays held with one finger down", c.take().isEmpty())
            c.onUp(2, 140)
            val rest = c.take()
            expect("$padName pad 2-finger $want releases on last lift", shoulderReleases(rest) == setOf(want))
            expect(
                "$padName pad 2-finger $want: lift is not a tap",
                systemPresses(rest).isEmpty() && facePresses(rest).isEmpty(),
            )
            c.tick(400)
            expect("$padName pad 2-finger $want leaves no late tap", c.take().isEmpty())
            expect("$padName pad 2-finger $want never latches without dwelling", latch.latched.isEmpty())
        }
    }

    // 3-finger horizontal swipe = L2 (left) / R2 (right), on either pad.
    // L2/R2 never latch, even held past the dwell; release on the last lift.
    for ((padName, make) in listOf<Pair<String, (TouchShoulderLatch) -> TouchPadRecognizer>>(
        "movement" to { latch -> movementPad(latch = latch) },
        "face" to { latch -> facePad(latch = latch) },
    )) {
        for ((dx, want) in listOf(-30f to TouchPadShoulder.L2, 30f to TouchPadShoulder.R2)) {
            val latch = TouchShoulderLatch()
            val pad = make(latch)
            val c = Collector(pad)
            c.onDown(1, 0f, 100f, 0)
            c.onDown(2, 50f, 100f, 15)
            c.onDown(3, 100f, 100f, 30)
            c.onMove(1, dx, 100f, 50)
            val press = c.take()
            expect(
                "$padName pad 3-finger ${if (dx < 0) "left" else "right"} presses $want",
                shoulderPresses(press) == setOf(want),
            )
            expect(
                "$padName pad 3-finger $want is not a Select/face tap",
                systemPresses(press).isEmpty() && facePresses(press).isEmpty(),
            )
            c.tick(400)
            expect("$padName pad 3-finger $want does not latch past dwell", latch.latched.isEmpty())
            expect("$padName pad 3-finger $want stays held at 400", c.take().isEmpty())
            c.onUp(1, 450)
            c.onUp(2, 460)
            expect("$padName pad 3-finger $want stays held with one finger down", c.take().isEmpty())
            c.onUp(3, 470)
            val rest = c.take()
            expect("$padName pad 3-finger $want releases on last lift", shoulderReleases(rest) == setOf(want))
            expect(
                "$padName pad 3-finger $want: lift is not a Select tap",
                systemPresses(rest).isEmpty() && facePresses(rest).isEmpty(),
            )
        }
    }

    // Latch: swipe-and-hold L past the dwell latches L; lifting the fingers
    // does not release; the same swipe again releases; the state is
    // reported for the separator status line.
    run {
        val latch = TouchShoulderLatch()
        val changes = ArrayList<Set<TouchPadShoulder>>()
        latch.onChange = { changes.add(it) }
        val pad = movementPad(latch = latch)
        val c = Collector(pad)
        c.onDown(1, 0f, 100f, 0)
        c.onDown(2, 60f, 100f, 20)
        c.onMove(1, -30f, 100f, 40)
        expect("latch gesture presses L at threshold", shoulderPresses(c.take()) == setOf(TouchPadShoulder.L))

        c.tick(289) // pressTime 40 + dwell 250 = 290
        expect("L does not latch one ms before the dwell", latch.latched.isEmpty())
        c.tick(290)
        expect("L latches at the dwell", latch.latched == setOf(TouchPadShoulder.L))
        expect("latch state reports for the status line", latch.statusText() == "L held.")
        expect("recogniser exposes the latch set", pad.latchedShoulders == setOf(TouchPadShoulder.L))
        expect("recogniser exposes the status wording", pad.shoulderStatusLine() == "L held.")
        expect(
            "latch reports a HOLD shoulder gesture",
            c.gestures.lastOrNull()?.shoulder == TouchPadShoulder.L &&
                c.gestures.lastOrNull()?.kind == TouchPadGestureKind.HOLD,
        )
        expect("latch change was reported to listeners", changes == listOf(setOf(TouchPadShoulder.L)))
        expect("latched L is not released by the dwell tick", c.take().isEmpty())

        c.tick(600)
        expect("latched L stays held at 600", c.take().isEmpty())
        c.onUp(1, 650)
        c.onUp(2, 660)
        expect("lifting the fingers does not release a latched L", c.take().isEmpty())
        expect("L is still latched after lift", latch.latched == setOf(TouchPadShoulder.L))

        c.onDown(3, 0f, 100f, 800)
        c.onDown(4, 60f, 100f, 820)
        c.onMove(3, -30f, 100f, 840)
        val rel = c.take()
        expect("same 2-finger left swipe releases latched L", shoulderReleases(rel) == setOf(TouchPadShoulder.L))
        expect("releasing swipe does not press L again", shoulderPresses(rel).isEmpty())
        expect("latch is cleared after the release swipe", latch.latched.isEmpty())
        expect("cleared latch status is empty", latch.statusText() == "")
        expect("recogniser status wording clears too", pad.shoulderStatusLine() == "")
        c.onUp(3, 900)
        c.onUp(4, 910)
        c.tick(1000)
        expect("releasing swipe leaves nothing held after lift", c.take().isEmpty())
        expect("no late action after release swipe", c.tick(1200).isEmpty())
    }

    // One shared latch across both pads: L stays latched on the left pad
    // while the status line names both; the same swipe on the OTHER pad
    // releases either, and the status line keeps naming what remains.
    run {
        val latch = TouchShoulderLatch()
        val left = movementPad(latch = latch)
        val right = facePad(latch = latch)
        val lc = Collector(left)
        val rc = Collector(right)
        lc.onDown(1, 0f, 100f, 0)
        lc.onDown(2, 60f, 100f, 20)
        lc.onMove(1, -30f, 100f, 40)
        lc.tick(290)
        lc.take()
        expect("L latched on left pad", latch.latched == setOf(TouchPadShoulder.L))
        lc.onUp(1, 400)
        lc.onUp(2, 410)
        lc.take()

        rc.onDown(1, 0f, 100f, 500)
        rc.onDown(2, 60f, 100f, 520)
        rc.onMove(1, 30f, 100f, 540)
        expect("R pressed on right pad", shoulderPresses(rc.take()) == setOf(TouchPadShoulder.R))
        rc.tick(790)
        rc.take()
        expect("L and R both latched", latch.latched == setOf(TouchPadShoulder.L, TouchPadShoulder.R))
        expect("both latched status names both", latch.statusText() == "L and R held.")
        rc.onUp(1, 800)
        rc.onUp(2, 810)
        rc.take()

        lc.onDown(3, 0f, 100f, 900)
        lc.onDown(4, 60f, 100f, 920)
        lc.onMove(3, 30f, 100f, 940)
        val rel = lc.take()
        expect("same swipe on the other pad releases R", shoulderReleases(rel) == setOf(TouchPadShoulder.R))
        expect("L remains latched", latch.latched == setOf(TouchPadShoulder.L))
        expect("remaining latch status names L only", latch.statusText() == "L held.")
        lc.onUp(3, 1000)
        lc.onUp(4, 1010)
        lc.take()

        rc.onDown(3, 0f, 100f, 1100)
        rc.onDown(4, 60f, 100f, 1120)
        rc.onMove(3, -30f, 100f, 1140)
        expect("same swipe on the right pad releases L", shoulderReleases(rc.take()) == setOf(TouchPadShoulder.L))
        expect("all latches cleared", latch.latched.isEmpty())
    }

    // A latched shoulder does not eat left-pad Start/Select taps.
    run {
        val latch = TouchShoulderLatch()
        val pad = movementPad(latch = latch)
        val c = Collector(pad)
        c.onDown(1, 0f, 100f, 0)
        c.onDown(2, 60f, 100f, 20)
        c.onMove(1, 30f, 100f, 40)
        expect("R pressed", shoulderPresses(c.take()) == setOf(TouchPadShoulder.R))
        c.tick(290)
        expect("R latched", latch.latched == setOf(TouchPadShoulder.R))
        c.onUp(1, 300)
        c.onUp(2, 310)
        expect("lifting fingers keeps latched R", c.take().isEmpty())

        c.onDown(3, 150f, 0f, 400)
        c.onDown(4, 200f, 0f, 430)
        c.onUp(3, 460)
        c.onUp(4, 470)
        val a = c.take()
        expect("2-finger tap fires START while R is latched", systemPresses(a) == setOf(TouchPadSystemButton.START))
        expect("START tap does not release latched R", shoulderReleases(a).isEmpty())
        c.tick(550)
        expect("START releases after pulse", systemReleases(c.take()) == setOf(TouchPadSystemButton.START))
        expect("R still latched after START", latch.latched == setOf(TouchPadShoulder.R))
    }

    // Cancel (overlay disposal) releases a latched shoulder too.
    run {
        val latch = TouchShoulderLatch()
        val pad = movementPad(latch = latch)
        val c = Collector(pad)
        c.onDown(1, 0f, 100f, 0)
        c.onDown(2, 60f, 100f, 20)
        c.onMove(1, -30f, 100f, 40)
        c.take()
        c.tick(290)
        expect("L latched before cancel", latch.latched == setOf(TouchPadShoulder.L))
        c.onUp(1, 300)
        c.onUp(2, 310)
        c.take()
        val a = pad.cancel()
        expect("cancel releases latched L", shoulderReleases(a) == setOf(TouchPadShoulder.L))
        expect("cancel clears the latch", latch.latched.isEmpty())
    }

    // Below-threshold two-finger travel is still a tap candidate, not a shoulder.
    run {
        val latch = TouchShoulderLatch()
        val pad = movementPad(latch = latch)
        val c = Collector(pad)
        c.onDown(1, 0f, 100f, 0)
        c.onDown(2, 60f, 100f, 20)
        c.onMove(1, -3f, 100f, 40)
        c.onMove(2, 57f, 100f, 45)
        expect("2-finger move below threshold fires nothing", c.take().isEmpty())
        expect("below-threshold 2-finger move did not latch", latch.latched.isEmpty())
    }
}

// The separator's spoken status line (card 4): the wording for a latch
// CHANGE. The strip is a live region and announces these as they happen.
private fun separatorStatusTests() {
    println("== separator status line ==")
    val empty = emptySet<TouchPadShoulder>()
    val l = setOf(TouchPadShoulder.L)
    val r = setOf(TouchPadShoulder.R)
    val lr = setOf(TouchPadShoulder.L, TouchPadShoulder.R)
    expect(
        "latching L announces L held",
        TouchShoulderLatch.announcementText(empty, l) == "L held.",
    )
    expect(
        "no latch change announces nothing",
        TouchShoulderLatch.announcementText(l, l) == "",
    )
    expect(
        "releasing L announces L released",
        TouchShoulderLatch.announcementText(l, empty) == "L released.",
    )
    expect(
        "latching R while L is held announces only the new R",
        TouchShoulderLatch.announcementText(l, lr) == "R held.",
    )
    expect(
        "releasing one of two names the one released",
        TouchShoulderLatch.announcementText(lr, r) == "L released.",
    )
    expect(
        "clearing both latches names both",
        TouchShoulderLatch.announcementText(lr, empty) == "L and R released.",
    )
    expect(
        "both latched at once names both",
        TouchShoulderLatch.announcementText(empty, lr) == "L and R held.",
    )
    // The latch's own onChange fires the same wording the strip shows.
    val latch = TouchShoulderLatch()
    val spoken = ArrayList<String>()
    var prev: Set<TouchPadShoulder> = emptySet()
    latch.onChange = { latched ->
        val line = TouchShoulderLatch.announcementText(prev, latched)
        if (line.isNotEmpty()) spoken.add(line)
        prev = latched
    }
    latch.latch(TouchPadShoulder.L)
    latch.latch(TouchPadShoulder.R)
    latch.release(TouchPadShoulder.L)
    latch.clear()
    expect(
        "latch change stream speaks held, held, released, released",
        spoken == listOf("L held.", "R held.", "L released.", "R released."),
    ) { spoken.toString() }
}

private fun flickTests() {
    println("== quick flicks ==")

    // A short, fast flick fires a swipe before the full travel threshold.
    run {
        val pad = movementPad()
        val c = Collector(pad)
        c.onDown(1, 0f, 0f, 0)
        val a = c.onMove(1, 0f, -14f, 20)
        expect("short quick flick fires UP at 14 px in 20 ms", dirPresses(a) == setOf(TouchPadDirection.UP))
        c.onUp(1, 30)
        c.take()
        c.tick(90)
        expect("flick releases after minimum pulse", dirReleases(c.take()) == setOf(TouchPadDirection.UP))
        expect("flick gestures as STEP", c.gestures.lastOrNull()?.kind == TouchPadGestureKind.STEP)
    }

    // The same distance moved slowly is neither a flick nor a swipe.
    run {
        val pad = movementPad()
        val c = Collector(pad)
        c.onDown(1, 0f, 0f, 0)
        expect("short slow drag below threshold presses nothing", c.onMove(1, 0f, -14f, 400).isEmpty())
        c.onUp(1, 420)
        c.tick(600)
        expect("slow short drag releases nothing", c.take().isEmpty())
    }

    // A flick after a slow start still counts: the recent sample is fast
    // even though the stroke average is slow.
    run {
        val pad = movementPad()
        val c = Collector(pad)
        c.onDown(1, 0f, 0f, 0)
        c.onMove(1, 0f, -2f, 200)
        expect("flick after a slow start fires UP", dirPresses(c.onMove(1, 0f, -12f, 210)) == setOf(TouchPadDirection.UP))
    }

    // A flick whose move events coalesced into the lift fires on the up position.
    run {
        val pad = movementPad()
        val c = Collector(pad)
        c.onDown(1, 0f, 0f, 0)
        expect("flick seen on lift fires UP", dirPresses(c.onUp(1, 25, 0f, -14f)) == setOf(TouchPadDirection.UP))
        c.tick(120)
        expect("lift-detected flick releases at minimum pulse", dirReleases(c.take()) == setOf(TouchPadDirection.UP))
    }

    // Face pad: a quick flick presses its diamond button; a quiet tap is still A.
    run {
        val pad = facePad()
        val c = Collector(pad)
        c.onDown(1, 0f, 0f, 0)
        expect("face quick flick right fires EAST (B)", facePresses(c.onMove(1, 14f, 0f, 20)) == setOf(TouchPadFace.EAST))
        c.onUp(1, 40)
        c.take()
        val tap = facePad()
        val c2 = Collector(tap)
        c2.onDown(1, 0f, 0f, 0)
        c2.onUp(1, 30)
        expect("quiet face tap still presses A", facePresses(c2.take()) == setOf(TouchPadFace.SOUTH))
    }

    // Quick diagonal flick decomposes into both cardinals, as a long one does.
    run {
        val pad = movementPad()
        val c = Collector(pad)
        c.onDown(1, 0f, 0f, 0)
        expect(
            "quick diagonal flick presses UP+RIGHT",
            dirPresses(c.onMove(1, 10f, -10f, 20)) == setOf(TouchPadDirection.UP, TouchPadDirection.RIGHT),
        )
    }

    // Swipe-and-hold is unaffected: a flick that stays down holds.
    run {
        val pad = movementPad()
        val c = Collector(pad)
        c.onDown(1, 0f, 0f, 0)
        expect("flick presses UP", dirPresses(c.onMove(1, 0f, -14f, 20)) == setOf(TouchPadDirection.UP))
        expect("flick stays held at 400 ms", c.tick(400).isEmpty())
        c.onUp(1, 400)
        expect("held flick releases on lift", dirReleases(c.take()) == setOf(TouchPadDirection.UP))
        expect("held flick gestures as HOLD", c.gestures.lastOrNull()?.kind == TouchPadGestureKind.HOLD)
    }
}

private fun directTouchHintTests() {
    println("== direct touch hint ==")

    run {
        val hint = DirectTouchHint(delayMs = 1000)
        hint.start(touchExplorationEnabled = true, nowMs = 0)
        expect("armed when touch exploration is on", hint.armed)
        expect("not due before the delay", !hint.due(999))
        expect("due when the delay passes", hint.due(1000))
        expect("never due twice", !hint.due(5000))
        expect("spoken is final", hint.state == DirectTouchHint.State.SPOKEN)
    }
    run {
        val hint = DirectTouchHint(delayMs = 1000)
        hint.start(true, 0)
        hint.onPadTouch()
        expect("a pad touch disarms the hint", !hint.armed)
        expect("disarmed hint never fires", !hint.due(5000))
        expect("disarmed state is SEEN", hint.state == DirectTouchHint.State.SEEN)
    }
    run {
        val hint = DirectTouchHint(delayMs = 1000)
        hint.start(false, 0)
        expect("no touch exploration means no hint", !hint.armed && !hint.due(5000))
        expect("no-reader state is SEEN", hint.state == DirectTouchHint.State.SEEN)
    }
    run {
        val hint = DirectTouchHint(delayMs = 1000)
        hint.start(true, 0)
        hint.start(true, 500)
        expect("starting twice does not reset the clock", hint.due(1000))
    }
    expect(
        "hint text names Open Game Access and SandFly settings",
        "Open Game Access" in DirectTouchHint.HINT_TEXT && "SandFly settings" in DirectTouchHint.HINT_TEXT,
    )
}

private fun cancelTests() {
    println("== cancel ==")
    val pad = movementPad()
    val c = Collector(pad)
    c.onDown(1, 0f, 0f, 0)
    c.onMove(1, 0f, -30f, 10)
    expect("held UP before cancel", dirPresses(c.take()) == setOf(TouchPadDirection.UP))
    val a = pad.cancel()
    expect("cancel releases held UP immediately", dirReleases(a) == setOf(TouchPadDirection.UP))
    expect("cancel emits no gesture", c.gestures.isEmpty())
    expect("cancel clears pointers", pad.activePointerCount == 0)
}

fun main() {
    movementTests()
    faceTests()
    flickTests()
    directTouchHintTests()
    shoulderTests()
    separatorStatusTests()
    cancelTests()
    println()
    println("$checks checks, $failures failure(s)")
    if (failures > 0) {
        println("FAILED")
        kotlin.system.exitProcess(1)
    }
    println("PASS")
}
