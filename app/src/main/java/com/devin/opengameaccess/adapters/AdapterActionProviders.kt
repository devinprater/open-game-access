package com.devin.opengameaccess.adapters

/**
 * Installs every adapter's separator-action provider at app start.
 *
 * This is the one wiring point between an adapter module and the shell's
 * registration surface ([com.devin.opengameaccess.SeparatorActions]). The
 * shell itself — the separator widget and the launcher — never names an
 * adapter id or a label: it asks the surface for the running adapter's
 * actions, and only the provider registered for THAT id answers.
 *
 * To publish actions for a new adapter, add its module here beside
 * [AnotherRoadActions.install]. An adapter with no module here simply has
 * no provider, and its strip keeps only the default menu activation.
 */
object AdapterActionProviders {

    /** Register each adapter's provider; idempotent. */
    fun install() {
        AnotherRoadActions.install()
    }
}
