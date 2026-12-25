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

private fun movementPad(thresholdPx: Float = 24f) = TouchPadRecognizer(
    mode = TouchPadRecognizer.Mode.MOVEMENT,
    config = TouchPadRecognizer.Config(swipeThresholdPx = thresholdPx),
)

private fun facePad(thresholdPx: Float = 24f) = TouchPadRecognizer(
    mode = TouchPadRecognizer.Mode.FACE,
    config = TouchPadRecognizer.Config(swipeThresholdPx = thresholdPx),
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

private class Collector(private val pad: TouchPadRecognizer) {
    val actions = ArrayList<TouchPadAction>()
    val gestures = ArrayList<TouchPadGesture>()

    init {
        pad.onGesture = { gestures.add(it) }
    }

    fun onDown(id: Int, x: Float, y: Float, t: Long) = add(pad.onDown(id, x, y, t))
    fun onMove(id: Int, x: Float, y: Float, t: Long) = add(pad.onMove(id, x, y, t))
    fun onUp(id: Int, t: Long) = add(pad.onUp(id, t))
    fun tick(t: Long): List<TouchPadAction> {
        val newActions = pad.tick(t)
        add(newActions)
        return newActions
    }

    private fun add(newActions: List<TouchPadAction>) {
        actions.addAll(newActions)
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
        c.onMove(1, 0f, -10f, 10)
        expect("below threshold presses nothing", c.take().isEmpty())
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

    // Two fingers moving on the face pad is a shoulder swipe (next card):
    // it must fire nothing and must NOT resolve as a 2-finger face tap.
    run {
        val pad = facePad()
        val c = Collector(pad)
        c.onDown(1, 0f, 100f, 0)
        c.onDown(2, 100f, 100f, 20)
        c.onMove(1, -10f, 100f, 30)
        c.onMove(1, -60f, 100f, 50)
        c.onMove(2, 120f, 100f, 60)
        c.onMove(2, 160f, 100f, 80)
        expect("two-finger move fires no face button", c.take().isEmpty())
        c.onUp(1, 120)
        c.onUp(2, 130)
        c.tick(400)
        expect("two-finger move never resolves as a face tap", c.take().isEmpty())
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
    cancelTests()
    println()
    println("$checks checks, $failures failure(s)")
    if (failures > 0) {
        println("FAILED")
        kotlin.system.exitProcess(1)
    }
    println("PASS")
}
