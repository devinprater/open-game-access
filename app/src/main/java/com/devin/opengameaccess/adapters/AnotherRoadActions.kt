package com.devin.opengameaccess.adapters

import com.devin.opengameaccess.PspAdapterCommands
import com.devin.opengameaccess.PspGameSession
import com.devin.opengameaccess.SeparatorActions

/**
 * Another Road's published separator actions (Devin, 2026-12-25).
 *
 * The strip's first registrations, proving the shell's surface: another
 * adapter publishes its own list through [SeparatorActions.register] and
 * the shell never names it. These two are Devin's own examples — Where
 * am I, and changing what the R3 beacon tracks — and both ride the
 * adapter's ordinary commands, the same calls the on-screen buttons and
 * physical pad make:
 *
 *   "Where am I"              Command::WhereAmI (0) — the field readout
 *                             the other Where Am I doors ask for.
 *   "Change beacon tracking"  Command::Guide (41) — the R3/Guide target
 *                             selection, stepping the beacon through
 *                             enemies, cities and allies.
 *
 * A refusal speaks the controller layer's own lines ("Not ready yet."
 * while the adapter is not ready, "No reader." when there is none), so a
 * picked action never goes silent.
 */
object AnotherRoadActions {

    /** The adapter registry id this module publishes for. */
    const val ADAPTER_ID = "dbzar"

    /** Install the provider; safe to call more than once. */
    fun install() {
        SeparatorActions.register(ADAPTER_ID) { actions }
    }

    /** The actions Another Road publishes on the separator strip, in order. */
    val actions: List<SeparatorActions.AdapterAction> = listOf(
        SeparatorActions.AdapterAction("Where am I") { speak ->
            sendOrRefuse(PspAdapterCommands.WHERE_AM_I, speak)
        },
        SeparatorActions.AdapterAction("Change beacon tracking") { speak ->
            sendOrRefuse(PspAdapterCommands.GUIDE, speak)
        },
    )

    private fun sendOrRefuse(command: Int, speak: (String) -> Unit) {
        if (PspGameSession.sendAdapterCommand(command)) return
        speak(
            if (PspGameSession.adapterName.isNotEmpty()) {
                "Not ready yet."
            } else {
                "No reader."
            }
        )
    }
}
