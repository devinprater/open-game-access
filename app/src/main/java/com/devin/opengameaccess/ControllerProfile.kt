package com.devin.opengameaccess

/**
 * What makes an Android input device a CONTROLLER, decided on what the
 * device can do rather than on which source classes its descriptor declares.
 *
 * Android shares source-class bits between devices (SOURCE_KEYBOARD 0x101
 * and SOURCE_GAMEPAD 0x401 overlap in bit 0), and some real pads declare the
 * keyboard class alongside gamepad/joystick for media/system keys. So the
 * keyboard class alone can neither qualify nor disqualify a device.
 * [ControllerInput] asks each device whether it exposes gamepad button key
 * codes or stick axes, and this object turns that plus the source mask into
 * an accepted/rejected verdict. Pure Kotlin (no Android imports) so the host
 * test runs on the JVM.
 */
object ControllerProfile {

    // Mirrored from android.view.InputDevice so this file stays pure Kotlin.
    const val SOURCE_KEYBOARD = 0x00000101
    const val SOURCE_DPAD = 0x00000201
    const val SOURCE_GAMEPAD = 0x00000401
    const val SOURCE_JOYSTICK = 0x01000010

    /**
     * The key codes a gamepad exposes: Android's standard button codes
     * (KeyEvent.KEYCODE_BUTTON_*). Ordinary keyboards carry none of these,
     * whatever source classes they declare.
     */
    val GAMEPAD_KEYCODES: IntArray = intArrayOf(
        96, 97, 98, 99, 100, 101, // BUTTON_A, B, C, X, Y, Z
        102, 103, 104, 105, // L1, R1, L2, R2
        106, 107, 108, 109, 110, // THUMBL, THUMBR, START, SELECT, MODE
        188, 189, 190, 191, 192, 193, 194, 195,
        196, 197, 198, 199, 200, 201, 202, 203, // BUTTON_1 .. BUTTON_16
    )

    enum class Verdict {
        ACCEPTED,
        REJECTED_VIRTUAL,
        REJECTED_NOT_GAMEPAD_SOURCE,
        REJECTED_NO_GAMEPAD_INPUTS,
    }

    /**
     * Complete-mask match on the source class, never a nonzero test:
     * SOURCE_KEYBOARD and SOURCE_GAMEPAD overlap in bit 0, so a nonzero test
     * misfiles ordinary keyboards as controllers.
     */
    fun sourceIsGamepad(sources: Int): Boolean =
        (sources and SOURCE_GAMEPAD) == SOURCE_GAMEPAD ||
            (sources and SOURCE_JOYSTICK) == SOURCE_JOYSTICK

    fun verdict(
        isVirtual: Boolean,
        sources: Int,
        hasGamepadButtons: Boolean,
        hasStickAxes: Boolean,
    ): Verdict = when {
        isVirtual -> Verdict.REJECTED_VIRTUAL
        !sourceIsGamepad(sources) -> Verdict.REJECTED_NOT_GAMEPAD_SOURCE
        !(hasGamepadButtons || hasStickAxes) -> Verdict.REJECTED_NO_GAMEPAD_INPUTS
        else -> Verdict.ACCEPTED
    }

    fun isController(
        isVirtual: Boolean,
        sources: Int,
        hasGamepadButtons: Boolean,
        hasStickAxes: Boolean,
    ): Boolean =
        verdict(isVirtual, sources, hasGamepadButtons, hasStickAxes) == Verdict.ACCEPTED
}
