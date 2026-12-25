package com.devin.opengameaccess

/**
 * Host tests for the separator's registration surface
 * (SeparatorActions.kt). Run by scripts/android-separator-actions-test.sh
 * with a real Kotlin compiler on the JVM.
 *
 * Covers what the card asks of the shell's half: nothing adapter-specific
 * is baked in; actions are looked up per adapter id at runtime; an
 * adapter with no provider leaves the strip with no extra actions; a
 * provider is asked each time (the list follows running state); each
 * published action carries its spoken label and can speak a refusal
 * through the callback it is handed.
 */
private var checks = 0
private var failures = 0

private fun expect(name: String, ok: Boolean) {
    checks++
    if (ok) {
        println("ok   $name")
    } else {
        failures++
        println("FAIL $name")
    }
}

private fun action(label: String, log: MutableList<String>): SeparatorActions.AdapterAction =
    SeparatorActions.AdapterAction(label) { speak ->
        log.add("$label performed")
        speak("refusal from $label")
    }

fun main() {
    SeparatorActions.clear()

    // ---- nothing registered yet -------------------------------------------
    expect("no provider means no extra actions for any id", SeparatorActions.actionsFor("dbzar").isEmpty())
    expect("a null adapter id returns no actions", SeparatorActions.actionsFor(null).isEmpty())
    expect("a blank adapter id returns no actions", SeparatorActions.actionsFor("  ").isEmpty())
    expect("an unknown adapter id returns no actions", SeparatorActions.actionsFor("never-registered").isEmpty())

    // ---- per-adapter lookup ------------------------------------------------
    val logA = mutableListOf<String>()
    val logB = mutableListOf<String>()
    val a1 = action("Where am I", logA)
    val a2 = action("Change beacon tracking", logA)
    val b1 = action("Other adapter action", logB)
    SeparatorActions.register("adapter-a") { listOf(a1, a2) }
    SeparatorActions.register("adapter-b") { listOf(b1) }

    val gotA = SeparatorActions.actionsFor("adapter-a")
    val gotB = SeparatorActions.actionsFor("adapter-b")
    expect(
        "the active adapter's actions come back with their spoken labels, in order",
        gotA.map { it.label } == listOf("Where am I", "Change beacon tracking"),
    )
    expect(
        "another adapter's actions never leak into this adapter's list",
        gotB.map { it.label } == listOf("Other adapter action")
            && gotA.none { it.label == "Other adapter action" },
    )
    expect("an adapter with no provider still gets nothing beside its neighbours",
        SeparatorActions.actionsFor("adapter-c").isEmpty())
    expect("registeredAdapterIds reports exactly the registered adapters",
        SeparatorActions.registeredAdapterIds() == setOf("adapter-a", "adapter-b"))

    // ---- the provider is evaluated at runtime -----------------------------
    var calls = 0
    val dynamic = mutableListOf("First")
    SeparatorActions.register("adapter-dynamic") {
        calls++
        dynamic.map { label -> SeparatorActions.AdapterAction(label) { } }
    }
    val first = SeparatorActions.actionsFor("adapter-dynamic")
    dynamic.add("Second")
    val second = SeparatorActions.actionsFor("adapter-dynamic")
    expect(
        "the provider is asked on every lookup (the list follows running state)",
        calls == 2 && first.map { it.label } == listOf("First")
            && second.map { it.label } == listOf("First", "Second"),
    )

    // ---- perform carries the label and the speech callback ----------------
    val spoken = mutableListOf<String>()
    gotA.first().perform { line -> spoken.add(line) }
    expect(
        "picking an action runs its own behaviour and hands it the speech callback",
        logA.firstOrNull() == "Where am I performed" && spoken == listOf("refusal from Where am I"),
    )

    // ---- replacement, unregister and clear --------------------------------
    val replacement = action("Replacement", logA)
    SeparatorActions.register("adapter-a") { listOf(replacement) }
    expect("re-registering an adapter replaces its provider (install is idempotent)",
        SeparatorActions.actionsFor("adapter-a").map { it.label } == listOf("Replacement"))
    SeparatorActions.unregister("adapter-a")
    expect(
        "unregistering an adapter removes only that adapter",
        SeparatorActions.actionsFor("adapter-a").isEmpty()
            && SeparatorActions.actionsFor("adapter-b").map { it.label } == listOf("Other adapter action"),
    )

    // ---- failures and aliasing --------------------------------------------
    SeparatorActions.register("adapter-broken") { throw IllegalStateException("boom") }
    expect("a provider that throws publishes nothing instead of taking the strip down",
        SeparatorActions.actionsFor("adapter-broken").isEmpty())

    val mutableBacking = mutableListOf(a1)
    SeparatorActions.register("adapter-aliased") { mutableBacking }
    val snapshot = SeparatorActions.actionsFor("adapter-aliased")
    mutableBacking.add(a2)
    expect(
        "the returned list is a snapshot, not the provider's mutable backing list",
        snapshot.size == 1 && SeparatorActions.actionsFor("adapter-aliased").size == 2,
    )

    SeparatorActions.clear()
    expect(
        "clear removes every provider",
        SeparatorActions.registeredAdapterIds().isEmpty()
            && SeparatorActions.actionsFor("adapter-b").isEmpty(),
    )

    // A blank id registration is ignored rather than stored as an unreachable entry.
    SeparatorActions.register("  ") { listOf(a1) }
    expect("registering a blank adapter id is ignored", SeparatorActions.registeredAdapterIds().isEmpty())

    println()
    println("$checks checks, $failures failure(s)")
    if (failures > 0) {
        throw RuntimeException("$failures host check(s) failed")
    }
}
