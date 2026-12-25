package com.devin.opengameaccess

/**
 * The middle separator strip's per-adapter accessibility actions.
 *
 * Devin's design (2026-12-25): the separator is already a standard
 * accessibility widget that the screen reader focuses and speaks. Its
 * default activation (double-tap) opens the game options menu and does
 * not change. Adapter features — where am I, changing the beacon's
 * target, and whatever later readers publish — live HERE instead, as
 * custom accessibility actions on that same widget: the player focuses
 * the strip, opens its actions, and picks one. No game-input gesture is
 * spent on an adapter feature and nothing about the pads changes.
 *
 * ⛔ THIS IS THE SHELL'S REGISTRATION SURFACE, NOT A LIST. Nothing
 * adapter-specific lives here: the strip asks [actionsFor] with the
 * running adapter's registry id, and the active adapter's provider
 * publishes the actions at runtime. An adapter with no registration
 * leaves the strip with just its default (open the menu), and the
 * status line already living on the strip is unaffected.
 *
 * A provider is a function so an adapter's list follows its own running
 * state (the same adapter can publish different actions in a menu and in
 * the field). [AdapterAction.perform] is handed the app's speech
 * callback so an adapter can say why a command was refused in its own
 * words instead of going silent.
 */
object SeparatorActions {

    /**
     * One action an adapter publishes on the separator strip.
     *
     * [label] is the spoken name the screen reader shows in the strip's
     * actions menu. [perform] runs when the player picks it; [speak] is
     * the app's speech path for any answer the action itself must voice.
     */
    class AdapterAction(
        val label: String,
        val perform: (speak: (String) -> Unit) -> Unit,
    )

    /** Adapter id -> the provider that publishes that adapter's actions. */
    private val providers = mutableMapOf<String, () -> List<AdapterAction>>()

    /**
     * Publish [provider] for [adapterId]. Re-registering the same adapter
     * replaces its old provider, so installing providers twice at startup
     * is safe. A blank id is ignored: the strip would never look it up.
     */
    fun register(adapterId: String, provider: () -> List<AdapterAction>) {
        if (adapterId.isBlank()) return
        providers[adapterId] = provider
    }

    /** Remove one adapter's published actions (test or session teardown). */
    fun unregister(adapterId: String) {
        providers.remove(adapterId)
    }

    /** Remove every adapter's published actions (host tests). */
    fun clear() {
        providers.clear()
    }

    /** The adapter ids that currently have a provider registered. */
    fun registeredAdapterIds(): Set<String> = providers.keys.toSet()

    /**
     * The actions the running adapter [adapterId] publishes right now.
     *
     * Evaluated on every call so the list follows the adapter's running
     * state. An unknown or blank adapter id — an adapter with no extra
     * actions — returns an empty list: the strip keeps only its default
     * activation (open the game options menu). A provider that throws is
     * treated as publishing nothing rather than taking the strip down.
     */
    fun actionsFor(adapterId: String?): List<AdapterAction> {
        if (adapterId.isNullOrBlank()) return emptyList()
        val provider = providers[adapterId] ?: return emptyList()
        return try {
            provider().toList()
        } catch (t: Throwable) {
            emptyList()
        }
    }
}
