package com.devin.opengameaccess

/**
 * Host tests for ControllerProfile.kt — what makes an Android input device a
 * controller, decided on what the device can DO rather than on whether its
 * descriptor also declares the keyboard class.
 *
 * Run by scripts/android-controller-input-test.sh with a real Kotlin compiler
 * on the JVM.
 *
 * The ProtoArc XK04 Bluetooth keyboard from Devin's phone is the negative
 * fixture: sources 0x01000301 (recorded from dumpsys input), keys only — no
 * gamepad buttons and no axes — so it must NOT count as a controller.
 * The positive fixture is a real pad that also declares the keyboard class
 * (some pads present a keyboard HID interface for media/system keys) and
 * exposes gamepad buttons or stick axes: it MUST count as a controller so
 * the on-screen pad hides.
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

fun main() {
    println("== the keyboard class alone never decides ==")

    // Devin's ProtoArc XK04, pinned to the exact recorded profile.
    expect(
        "XK04 profile (sources 0x01000301, no gamepad buttons, no axes) is NOT a controller",
        !ControllerProfile.isController(
            isVirtual = false,
            sources = 0x01000301,
            hasGamepadButtons = false,
            hasStickAxes = false,
        ),
    )

    // The same keyboard with the complete SOURCE_JOYSTICK class present
    // (0x01000311 = KEYBOARD | DPAD | JOYSTICK): still keys only, still not a
    // controller. This is the discrimination the old !isKeyboard() filter
    // could not make.
    expect(
        "keys-only keyboard on the complete joystick class (sources 0x01000311) is NOT a controller",
        !ControllerProfile.isController(
            isVirtual = false,
            sources = 0x01000311,
            hasGamepadButtons = false,
            hasStickAxes = false,
        ),
    )

    println("== a real pad that declares the keyboard class IS a controller ==")
    expect(
        "pad with KEYBOARD|DPAD|JOYSTICK sources (0x01000311), buttons and axes IS a controller",
        ControllerProfile.isController(
            isVirtual = false,
            sources = 0x01000311,
            hasGamepadButtons = true,
            hasStickAxes = true,
        ),
    )
    expect(
        "pad with KEYBOARD|GAMEPAD sources (0x501) and gamepad buttons IS a controller",
        ControllerProfile.isController(
            isVirtual = false,
            sources = 0x501,
            hasGamepadButtons = true,
            hasStickAxes = false,
        ),
    )
    expect(
        "pad with KEYBOARD|GAMEPAD sources (0x501) and stick axes alone IS a controller",
        ControllerProfile.isController(
            isVirtual = false,
            sources = 0x501,
            hasGamepadButtons = false,
            hasStickAxes = true,
        ),
    )

    println("== plain devices and non-controllers ==")
    expect(
        "plain keyboard (sources 0x101) with no gamepad inputs is NOT a controller",
        !ControllerProfile.isController(false, 0x101, false, false),
    )
    expect(
        "plain gamepad (sources 0x401) with buttons IS a controller",
        ControllerProfile.isController(false, 0x401, true, false),
    )
    expect(
        "keyboard source class (0x101) with button-like keys is NOT a controller",
        !ControllerProfile.isController(false, 0x101, true, false),
    )
    expect(
        "a gamepad source with no buttons and no axes is NOT a controller",
        !ControllerProfile.isController(false, 0x401, false, false),
    )
    expect(
        "a virtual device is NOT a controller even with gamepad inputs",
        !ControllerProfile.isController(true, 0x501, true, true),
    )
    expect(
        "the gamepad keycode profile names the standard button codes (BUTTON_A 96, BUTTON_1 188)",
        ControllerProfile.GAMEPAD_KEYCODES.contains(96) &&
            ControllerProfile.GAMEPAD_KEYCODES.contains(188),
    )

    println()
    println("$checks checks, $failures failure(s)")
    if (failures > 0) {
        println("FAILED")
        kotlin.system.exitProcess(1)
    }
    println("PASS")
}
