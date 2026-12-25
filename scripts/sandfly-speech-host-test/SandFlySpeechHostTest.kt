package com.devin.opengameaccess

/**
 * Host tests for the SandFly speech channel's pure parts
 * (SpeechCoalescer.kt: SpeechCoalescer, SandFlySubmissionQueue, SpeechVoice).
 * Run by scripts/android-sandfly-test.sh with a real Kotlin compiler on the
 * JVM, with a fake clock and a recording sink.
 *
 * Covers what the SandFly card asks of the budget: burst 5 then 1 per 1035 ms,
 * waiting lines merge instead of dropping, interrupting lines replace what is
 * waiting, the bind queue caps at 32 and drops oldest on overflow with an
 * interrupt clearing it first, and the voice choice defaults to Android TTS
 * and survives id round-trips.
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

private class Recorder {
    val sent = ArrayList<Pair<String, Boolean>>()
    val schedules = ArrayList<Long>()
    var cancels = 0

    fun coalescer(burst: Int = SpeechCoalescer.DEFAULT_BURST, refillMs: Long = SpeechCoalescer.DEFAULT_REFILL_MS) =
        SpeechCoalescer(
            burst = burst,
            refillMs = refillMs,
            send = { text, interrupt -> sent.add(text to interrupt) },
            schedule = { delayMs -> schedules.add(delayMs) },
            cancelSchedule = { cancels++ },
        )
}

private fun coalescerBehaviour() {
    // ---- burst of 5 at once, then hold the 6th and schedule its token ----
    run {
        val r = Recorder()
        val c = r.coalescer()
        for (i in 1..5) expect("burst line $i accepted", c.submit("line $i", i == 1, 1000L))
        expect("burst of 5 goes out at once",
            r.sent.map { it.first } == listOf("line 1", "line 2", "line 3", "line 4", "line 5"),
            { r.sent.toString() })
        expect("each burst line keeps its own interrupt flag",
            r.sent.map { it.second } == listOf(true, false, false, false, false),
            { r.sent.toString() })
        expect("nothing scheduled while tokens remain", r.schedules.isEmpty(), { r.schedules.toString() })

        expect("6th line accepted while out of tokens", c.submit("line 6", false, 1000L))
        expect("6th line does not go out yet", r.sent.size == 5, { r.sent.toString() })
        expect("6th line waits as pending", c.pendingForTest == "line 6", { c.pendingForTest.toString() })
        expect("next token scheduled at 1035 ms", r.schedules == listOf(1035L), { r.schedules.toString() })
        expect("coalescer reports scheduled", c.isScheduled)

        // One millisecond early: no token yet.
        c.tick(1000L + 1034L)
        expect("tick 1 ms before the token sends nothing", r.sent.size == 5, { r.sent.toString() })
        expect("still scheduled for the remainder",
            r.schedules.size == 2 && r.schedules[1] == 1L, { r.schedules.toString() })

        c.tick(1000L + 1035L)
        expect("tick on the token sends the waiting line",
            r.sent.size == 6 && r.sent[5] == ("line 6" to false), { r.sent.toString() })
        expect("pending cleared after send", c.pendingForTest == null)
        expect("not scheduled after flush", !c.isScheduled)

        // Idle long, then a line: the bucket refills but never past the burst.
        c.submit("after idle", false, 1000L + 1035L + 60_000L)
        expect("idle refill sends immediately", r.sent.size == 7 && r.sent[6].first == "after idle",
            { r.sent.toString() })
        for (i in 1..5) c.submit("extra $i", false, 1000L + 1035L + 60_000L)
        expect("idle refill caps at the burst of 5 (4 of 5 extras sent, 5th waits)",
            r.sent.size == 11 && c.pendingForTest == "extra 5",
            { "sent=${r.sent.size} pending=${c.pendingForTest}" })
    }

    // ---- waiting non-interrupting lines MERGE into one utterance ----
    run {
        val r = Recorder()
        val c = r.coalescer()
        for (i in 1..5) c.submit("burst $i", false, 0L)
        c.submit("Hello", false, 0L)
        c.submit("World", false, 0L)
        expect("two waiting lines merge with a full stop",
            c.pendingForTest == "Hello. World", { c.pendingForTest.toString() })
        expect("merging does not send early", r.sent.size == 5)
        c.tick(1035L)
        expect("merged utterance is sent as ONE line",
            r.sent.size == 6 && r.sent[5] == ("Hello. World" to false), { r.sent.toString() })
        expect("merged batch leaves the bucket empty so the next line waits",
            run {
                c.submit("again", false, 1035L)
                r.sent.size == 6 && c.pendingForTest == "again"
            })
    }

    // ---- merge punctuation ----
    expect("merge with no pending returns the line unchanged",
        SpeechCoalescer.merge(null, "Hi") == "Hi")
    expect("merge after a full stop joins with one space",
        SpeechCoalescer.merge("One.", "Two") == "One. Two",
        { SpeechCoalescer.merge("One.", "Two") })
    expect("merge after a question mark joins with one space",
        SpeechCoalescer.merge("Really?", "yes") == "Really? yes")
    expect("merge after an exclamation joins with one space",
        SpeechCoalescer.merge("Go!", "now") == "Go! now")
    expect("merge without sentence punctuation adds a full stop",
        SpeechCoalescer.merge("Health low", "Run") == "Health low. Run")

    // ---- an interrupting line REPLACES what is waiting ----
    run {
        val r = Recorder()
        val c = r.coalescer()
        for (i in 1..5) c.submit("burst $i", false, 0L)
        c.submit("stale one", false, 0L)
        c.submit("stale two", false, 0L)
        expect("stale lines merged while waiting", c.pendingForTest == "stale one. stale two",
            { c.pendingForTest.toString() })
        c.submit("urgent", true, 0L)
        expect("interrupt replaces the pending batch outright",
            c.pendingForTest == "urgent", { c.pendingForTest.toString() })
        c.tick(1035L)
        expect("only the interrupting line is sent, flagged interrupt",
            r.sent.size == 6 && r.sent[5] == ("urgent" to true), { r.sent.toString() })
        expect("the replaced lines were never sent",
            r.sent.none { it.first.contains("stale") }, { r.sent.toString() })

        // An interrupt arriving when a token is already available goes out at
        // once and replaces pending, without waiting for the scheduled tick.
        run {
            val r2 = Recorder()
            val c2 = r2.coalescer()
            for (i in 1..5) c2.submit("b$i", false, 0L)
            c2.submit("pending", false, 0L)
            expect("pending line scheduled", r2.schedules.isNotEmpty())
            c2.submit("now", true, 1035L)
            expect("interrupt with a token emits immediately and clears pending",
                r2.sent.size == 6 && r2.sent[5] == ("now" to true) && c2.pendingForTest == null,
                { "sent=${r2.sent} pending=${c2.pendingForTest}" })
            expect("early emit cancels the scheduled tick", r2.cancels == 1, { "cancels=${r2.cancels}" })
            expect("not scheduled after the early emit", !c2.isScheduled)
        }
    }

    // ---- blank input costs nothing ----
    run {
        val r = Recorder()
        val c = r.coalescer()
        expect("blank line rejected", !c.submit("   ", false, 0L))
        expect("blank line spends no token and sends nothing", r.sent.isEmpty() && r.schedules.isEmpty())
        expect("non-blank line trimmed", c.submit("  hi  ", false, 0L) && r.sent.single() == ("hi" to false),
            { r.sent.toString() })
    }

    // ---- custom burst/refill respected (the constants are parameters, not magic) ----
    run {
        val r = Recorder()
        val c = r.coalescer(burst = 2, refillMs = 500L)
        c.submit("a", false, 0L)
        c.submit("b", false, 0L)
        c.submit("c", false, 0L)
        expect("custom burst of 2 sends two and holds the third", r.sent.size == 2 && c.pendingForTest == "c")
        expect("custom refill waits 500 ms", r.schedules == listOf(500L), { r.schedules.toString() })
        c.tick(500L)
        expect("custom refill sends on its token", r.sent.size == 3)
    }

    // ---- clearPending hands the waiting batch back (for the TTS fallback) ----
    run {
        val r = Recorder()
        val c = r.coalescer()
        for (i in 1..5) c.submit("b$i", false, 0L)
        c.submit("waiting", true, 0L)
        val taken = c.clearPending()
        expect("clearPending returns the waiting text and its interrupt flag",
            taken == ("waiting" to true), { taken.toString() })
        expect("clearPending empties the pending slot and cancels the schedule",
            c.pendingForTest == null && !c.isScheduled && r.schedules.isNotEmpty(),
            { "pending=${c.pendingForTest} scheduled=${c.isScheduled} schedules=${r.schedules}" })
        expect("clearPending on an empty coalescer returns null", c.clearPending() == null)
    }

    // ---- the default constants are the documented budget ----
    expect("default burst is 5", SpeechCoalescer.DEFAULT_BURST == 5)
    expect("default refill is 1035 ms (a hair slower than SandFly's own 1000 ms)",
        SpeechCoalescer.DEFAULT_REFILL_MS == 1035L)
    expect("default bind-queue capacity is 32", SandFlySubmissionQueue.DEFAULT_CAPACITY == 32)
}

private fun submissionQueueBehaviour() {
    run {
        val q = SandFlySubmissionQueue()
        expect("queue holds a line while binding", q.submit("loader running", true) && q.size == 1)
        expect("drain returns lines in order and empties the queue",
            run {
                q.submit("second", false)
                val drained = q.drain()
                drained == listOf("loader running" to true, "second" to false) && q.size == 0
            })
        expect("drain of an empty queue is empty", q.drain().isEmpty())
    }

    // Cap 32: overflow drops the OLDEST so the newest speech survives.
    run {
        val q = SandFlySubmissionQueue()
        for (i in 1..32) q.submit("line $i", false)
        expect("queue caps at 32", q.size == 32)
        expect("overflow line accepted", q.submit("line 33", false))
        expect("overflow keeps 32 lines", q.size == 32)
        val drained = q.drain()
        expect("overflow dropped the oldest, kept the newest",
            drained.size == 32 && drained.first().first == "line 2" && drained.last().first == "line 33",
            { "size=${drained.size} first=${drained.firstOrNull()} last=${drained.lastOrNull()}" })
    }

    // An interrupting line clears the queue first.
    run {
        val q = SandFlySubmissionQueue()
        for (i in 1..10) q.submit("old $i", false)
        expect("interrupting line accepted", q.submit("stop now", true))
        val drained = q.drain()
        expect("interrupt cleared the queue before enqueueing itself",
            drained == listOf("stop now" to true), { drained.toString() })
    }

    // A full queue plus an interrupt still lands exactly one line.
    run {
        val q = SandFlySubmissionQueue()
        for (i in 1..32) q.submit("old $i", false)
        q.submit("urgent", true)
        expect("interrupt on a full queue leaves only the interrupt line",
            q.drain() == listOf("urgent" to true) && q.size == 0)
    }

    expect("queue rejects blanks", !SandFlySubmissionQueue().submit("  ", false))
    run {
        val q = SandFlySubmissionQueue()
        for (i in 1..5) q.submit("x $i", false)
        q.clear()
        expect("clear empties the queue", q.size == 0 && q.drain().isEmpty())
    }
}

private fun voiceChoiceBehaviour() {
    expect("default speech voice is Android text to speech",
        SpeechVoice.fromId(null) == SpeechVoice.ANDROID_TTS)
    expect("unknown stored id falls back to Android text to speech, never silence",
        SpeechVoice.fromId("nonsense") == SpeechVoice.ANDROID_TTS)
    expect("SandFly id round-trips", SpeechVoice.fromId(SpeechVoice.SANDFLY.id) == SpeechVoice.SANDFLY)
    expect("Android TTS id round-trips", SpeechVoice.fromId(SpeechVoice.ANDROID_TTS.id) == SpeechVoice.ANDROID_TTS)
    expect("the two voices have distinct stored ids",
        SpeechVoice.SANDFLY.id != SpeechVoice.ANDROID_TTS.id)
    expect("both voices are enumerated", SpeechVoice.values().size == 2)
}

fun main() {
    coalescerBehaviour()
    submissionQueueBehaviour()
    voiceChoiceBehaviour()
    println()
    println("$checks checks, $failures failures")
    if (failures != 0) kotlin.system.exitProcess(1)
}
