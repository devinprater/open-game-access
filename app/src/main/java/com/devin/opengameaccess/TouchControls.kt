package com.devin.opengameaccess

import android.content.Context
import me.magnum.melonds.accessibility.SystemRegistry

/**
 * Accessible onscreen touch controls: the settings behind them and the
 * per-game movement mapping hook.
 *
 * The design is Devin's (2026-12-24): the screen is three zones — a
 * direct-touch movement pad on the left, a spoken separator strip in the
 * middle, and a direct-touch face-button pad on the right. The pads read
 * raw touch themselves (the SandFly / Dragon Fury arrangement), because
 * a running screen reader claims multi-finger gestures for itself. This
 * file is the foundation card's half: the on/off switch (default off
 * until the pads land) and the mapping hook the pads call to send
 * movement, so a game whose D-pad is the camera (Dissidia) can be driven
 * by its analog stick instead.
 *
 * ⛔ THE SWITCH DEFAULTS OFF. The gesture layer lands in the cards after
 * this one, so a toggle that defaulted on would offer controls that do
 * nothing. The switch persists in the same "oga_settings" preferences
 * file CueSettings, GameSettings and DisplaySettings use.
 *
 * MOVEMENT MAPPING. The left pad drives each game's MOVEMENT control:
 * the D-pad where that is how the game moves, the analog stick where it
 * is not. The defaults are:
 *
 *   Dissidia (PSP adapter "dissidia")   analog — its D-pad is camera
 *   Dissidia 012 (adapter "dissidia012") analog — same engine, same D-pad
 *   Nintendo 64 (any game)              analog — N64 games move by stick
 *   everything else                     D-pad
 *
 * A per-game override can be stored later from the game options menu
 * under "touch_movement.<game id>"; presence of the key wins over both
 * the game default and the console default. The hook is deliberately
 * keyed by the adapter registry id first (the same id the library data
 * and the native host use), then by console for a game with no reader.
 *
 * ⛔ ONE INPUT PATH. Movement presses route through ControllerInput's
 * touch sink (D-pad) or the running session's own setStick (analog) —
 * the same calls the physical controller and the on-screen accessible
 * pads use, so the reader's echoes (tracked menus, the PSP OSK) see a
 * touch press exactly as they see any other. There is no parallel input
 * system.
 */
object TouchControls {

    private const val PREFS = "oga_settings"
    private const val KEY_ENABLED = "touch_controls_enabled"
    private const val KEY_MOVEMENT_PREFIX = "touch_movement."

    /** How the left pad drives movement for the running game. */
    enum class MovementInput { DPAD, ANALOG }

    /**
     * Game-specific movement defaults, keyed by adapter registry id.
     * Dissidia's D-pad turns the camera, so its movement is the analog
     * stick. Add a game here only when its own controls are verified; an
     * unknown game falls through to the console default below.
     */
    private val defaultMovementByGame: Map<String, MovementInput> = mapOf(
        "dissidia" to MovementInput.ANALOG,
        "dissidia012" to MovementInput.ANALOG,
    )

    // ---- the on/off switch -------------------------------------------------

    fun enabled(context: Context): Boolean =
        prefs(context).getBoolean(KEY_ENABLED, false)

    fun setEnabled(context: Context, enabled: Boolean) {
        prefs(context).edit().putBoolean(KEY_ENABLED, enabled).apply()
    }

    // ---- movement mapping hook ---------------------------------------------

    /**
     * The movement input the left pad should use for a game: the stored
     * per-game override, else the game's default, else the console's
     * default (N64 is analog-only in practice, every other console here
     * starts on the D-pad).
     */
    fun movementInput(context: Context, gameId: String?, systemId: Int): MovementInput =
        movementOverride(context, gameId) ?: defaultMovementInput(gameId, systemId)

    /** The stored per-game override, or null when the game follows its default. */
    fun movementOverride(context: Context, gameId: String?): MovementInput? {
        if (gameId.isNullOrBlank()) return null
        val stored = prefs(context).getString(KEY_MOVEMENT_PREFIX + gameId, null)
        return MovementInput.values().firstOrNull { it.name == stored }
    }

    /** The default a game uses with no override: game default, else console default. */
    fun defaultMovementInput(gameId: String?, systemId: Int): MovementInput {
        if (!gameId.isNullOrBlank()) defaultMovementByGame[gameId]?.let { return it }
        return when (systemId) {
            SystemRegistry.SYS_N64 -> MovementInput.ANALOG
            else -> MovementInput.DPAD
        }
    }

    /**
     * Store a per-game movement override, or clear it with null (presence
     * of the key IS the override, the same shape GameSettings uses).
     */
    fun setMovementOverride(context: Context, gameId: String, input: MovementInput?) {
        val editor = prefs(context).edit()
        val key = KEY_MOVEMENT_PREFIX + gameId
        if (input == null) editor.remove(key) else editor.putString(key, input.name)
        editor.apply()
    }

    // ---- the separator strip's width preset ---------------------------------

    private const val KEY_SEPARATOR_WIDTH="touch_separator_width"

    /**
     * The middle separator strip's width, as presets only (48, 56, 64 dp).
     * Devin's rule (2026-12-24): a reliable double-tap target — 48 dp is
     * Android's minimum touch target, about 9 mm — small enough not to steal
     * touch area from the pads, so 48–64 dp in landscape. Width is adjusted
     * HERE, in Settings, never on the play surface: a mid-game swipe-adjusted
     * strip could be taken for a button press. The enum values are the whole
     * range, so no stored value can ever fall outside 48–64 dp.
     */
    enum class SeparatorWidth(val widthDp: Int) {
        NARROW(48),
        STANDARD(56),
        WIDE(64),
    }

    fun separatorWidth(context: Context): SeparatorWidth {
        val stored = prefs(context).getString(KEY_SEPARATOR_WIDTH, null)
        return SeparatorWidth.values().firstOrNull { it.name == stored } ?: SeparatorWidth.STANDARD
    }

    fun setSeparatorWidth(context: Context, width: SeparatorWidth) {
        prefs(context).edit().putString(KEY_SEPARATOR_WIDTH, width.name).apply()
    }

    /** The running game's adapter id, or null when it has no reader. */
    fun currentAdapterId(): String? = when {
        PspGameSession.isRunning -> PspGameSession.adapterId.ifEmpty { null }
        MesenGameSession.isRunning -> MesenGameSession.adapterId.ifEmpty { null }
        Ps1GameSession.isRunning -> Ps1GameSession.adapterId.ifEmpty { null }
        else -> null
    }

    /** The running game's console id, for the console-default fallback. */
    fun currentSystemId(): Int = when {
        PspGameSession.isRunning -> SystemRegistry.SYS_PSP
        MesenGameSession.isRunning ->
            if (MesenGameSession.backendId == "snes") SystemRegistry.SYS_SNES else SystemRegistry.SYS_NES
        GenesisGameSession.isRunning -> SystemRegistry.SYS_GENESIS
        Ps1GameSession.isRunning -> SystemRegistry.SYS_PS1
        Ps2GameSession.isRunning -> SystemRegistry.SYS_PS2
        N64GameSession.isRunning -> SystemRegistry.SYS_N64
        DsGameSession.isRunning -> SystemRegistry.SYS_DS
        else -> SystemRegistry.SYS_GB
    }

    // ---- movement input sink ------------------------------------------------

    /** Directions currently held on the left pad (for analog vectoring). */
    private val heldDirections = mutableSetOf<ControllerInput.TouchDirection>()

    /**
     * One movement direction pressed or released on the left pad. The
     * cards after this one call this from their swipe/hold recogniser;
     * the mapping decides whether it lands on the D-pad or the stick.
     */
    fun pressMovement(direction: ControllerInput.TouchDirection, pressed: Boolean, input: MovementInput) {
        if (pressed) heldDirections.add(direction) else heldDirections.remove(direction)
        when (input) {
            MovementInput.DPAD -> {
                clearAnalog()
                ControllerInput.touchDirection(direction, pressed)
            }
            MovementInput.ANALOG -> {
                // The stick carries the whole direction state, so release
                // any D-pad sources a mapping change may have left down.
                for (d in ControllerInput.TouchDirection.values()) {
                    ControllerInput.touchDirection(d, false)
                }
                applyAnalog()
            }
        }
    }

    /** Normalised stick vector: up is -y, down is +y (the core's convention). */
    private fun applyAnalog() {
        val x = (if (ControllerInput.TouchDirection.RIGHT in heldDirections) 1f else 0f) -
            (if (ControllerInput.TouchDirection.LEFT in heldDirections) 1f else 0f)
        val y = (if (ControllerInput.TouchDirection.DOWN in heldDirections) 1f else 0f) -
            (if (ControllerInput.TouchDirection.UP in heldDirections) 1f else 0f)
        val magnitude = kotlin.math.sqrt(x * x + y * y)
        val nx = if (magnitude > 0f) x / magnitude else 0f
        val ny = if (magnitude > 0f) y / magnitude else 0f
        when {
            PspGameSession.isRunning -> PspGameSession.setStick(nx, ny)
            N64GameSession.isRunning -> N64GameSession.setStick(nx, ny)
            Ps1GameSession.isRunning -> Ps1GameSession.setStick(0, nx, ny)
            Ps2GameSession.isRunning -> Ps2GameSession.setStick(0, nx, ny)
            else -> Unit // this console has no analog stick; mapping stays DPAD
        }
    }

    private fun clearAnalog() {
        when {
            PspGameSession.isRunning -> PspGameSession.setStick(0f, 0f)
            N64GameSession.isRunning -> N64GameSession.setStick(0f, 0f)
            Ps1GameSession.isRunning -> Ps1GameSession.setStick(0, 0f, 0f)
            Ps2GameSession.isRunning -> Ps2GameSession.setStick(0, 0f, 0f)
        }
    }

    /** Release everything the touch layer is holding (session end, toggle off). */
    fun releaseAll() {
        for (d in heldDirections.toList()) {
            ControllerInput.touchDirection(d, false)
        }
        heldDirections.clear()
        clearAnalog()
    }

    private fun prefs(context: Context) =
        context.getSharedPreferences(PREFS, Context.MODE_PRIVATE)
}
