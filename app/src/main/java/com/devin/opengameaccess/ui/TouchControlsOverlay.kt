package com.devin.opengameaccess.ui

import android.graphics.Rect
import android.os.SystemClock
import android.view.accessibility.AccessibilityManager
import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.width
import androidx.compose.runtime.Composable
import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberUpdatedState
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.input.pointer.PointerEventPass
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.layout.LayoutCoordinates
import androidx.compose.ui.layout.boundsInWindow
import androidx.compose.ui.layout.onGloballyPositioned
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.LocalDensity
import androidx.compose.ui.platform.LocalView
import androidx.compose.ui.semantics.CustomAccessibilityAction
import androidx.compose.ui.semantics.LiveRegionMode
import androidx.compose.ui.semantics.customActions
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.semantics.clearAndSetSemantics
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.liveRegion
import androidx.compose.ui.semantics.role
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.unit.dp
import com.devin.opengameaccess.ControllerInput
import com.devin.opengameaccess.DirectTouchHint
import com.devin.opengameaccess.SeparatorActions
import com.devin.opengameaccess.TouchControls
import com.devin.opengameaccess.TouchPadAction
import com.devin.opengameaccess.TouchPadDirection
import com.devin.opengameaccess.TouchPadFace
import com.devin.opengameaccess.TouchPadRecognizer
import com.devin.opengameaccess.TouchPadShoulder
import com.devin.opengameaccess.TouchPadSystemButton
import com.devin.opengameaccess.TouchShoulderLatch
import me.magnum.melonds.accessibility.DirectTouchClient
import kotlin.math.roundToInt
import kotlinx.coroutines.coroutineScope
import kotlinx.coroutines.delay
import kotlinx.coroutines.isActive
import kotlinx.coroutines.launch

/**
 * Accessible onscreen touch controls: the three-zone overlay.
 *
 * The layout is Devin's 2026-12-24 design:
 *
 *   Left zone      a direct-touch movement pad: swipes for D-pad
 *                  directions (diagonals decompose into two cardinals),
 *                  swipe-and-hold, and 2-finger tap Start / 3-finger tap
 *                  Select, counted as NEW touches.
 *   Middle strip   a REAL accessibility widget (not direct touch), full
 *                  screen height, 48–64 dp wide (a Settings preset, default
 *                  56 dp) — SandFly speaks it, so the player always knows
 *                  where each side is. Its double-tap is the screen reader's
 *                  ordinary activate gesture and opens the game options
 *                  menu. It is also the status line: the movement mode and
 *                  the shoulder latch state (L/R held) live in its spoken
 *                  description, and latch changes are announced as they
 *                  happen. NO adjustment gestures on the strip or either pad
 *                  (Devin, 2026-12-24): width is a Settings preset only.
 *   Right zone     a direct-touch face-button pad: swipes follow the
 *                  physical diamond (down = A, right = B, up = Y,
 *                  left = X), finger-count taps give 1 = A, 2 = B, 3 = Y,
 *                  4 = X, and either path holds while the finger(s) stay
 *                  down (hold-B-to-run).
 *
 * Either pad also performs the shoulder grammar: a 2-finger horizontal
 * swipe is L (left) or R (right), a 3-finger horizontal swipe is L2 or
 * R2. Swipe-and-hold L or R latches it held; the same swipe releases it.
 * The latch is shared between the pads ([TouchShoulderLatch]) and its
 * wording is part of the separator's content description.
 *
 * ⛔ THE PADS ARE DIRECT-TOUCH SURFACES: raw pointer events, read by the
 * app itself, because a running screen reader claims single-finger swipes
 * and multi-finger gestures for itself. While the overlay is composed it
 * asks SandFly for direct touch on the two pad rectangles only
 * ([DirectTouchClient]); the separator strip is NOT claimed and stays a
 * normal accessibility widget. They carry no
 * semantics of their own (TalkBack must not turn a whole pad into one
 * focus stop). All gesture logic lives in [TouchPadRecognizer], which is
 * pure Kotlin and host-tested; this file only feeds it pointer events,
 * ticks its clock and maps the actions onto TouchControls/ControllerInput
 * — the same input path a physical controller uses, so reader echoes see
 * a touch press exactly as they see any other.
 *
 * The middle strip's width is inside Android's 48 dp minimum touch target
 * and the 48–64 dp rule Devin set, and it spans the full height edge to
 * edge so no sideways swipe can slip around it.
 *
 * ⛔ ADAPTER ACTIONS ARE PUBLISHED, NOT HARDCODED. The strip carries the
 * running adapter's published actions as custom accessibility actions
 * ([SeparatorActions]) — the player focuses the strip, opens its actions
 * and picks one. Its default click (double-tap) is still the game options
 * menu, and an adapter that publishes nothing leaves the strip with only
 * that default.
 */
@Composable
fun TouchControlsOverlay(
    status: String,
    onOpenOptions: () -> Unit,
    movementInput: TouchControls.MovementInput = TouchControls.MovementInput.DPAD,
    separatorWidth: TouchControls.SeparatorWidth = TouchControls.SeparatorWidth.STANDARD,
    adapterActions: List<SeparatorActions.AdapterAction> = emptyList(),
    onAdapterAction: (SeparatorActions.AdapterAction) -> Unit = {},
    onAnnounce: (String) -> Unit = {},
    modifier: Modifier = Modifier,
) {
    val swipeThresholdPx = with(LocalDensity.current) { 24.dp.toPx() }
    // Quick flicks: SandFly's own swipe layer starts on touch slop and reads
    // speed, so a short fast flick is a swipe here too — an 8 dp floor at
    // 300 dp/s, with the full 24 dp threshold still firing slow swipes.
    val flickMinDistancePx = with(LocalDensity.current) { 8.dp.toPx() }
    val flickVelocityPxPerMs = with(LocalDensity.current) { 300.dp.toPx() } / 1000f
    val view = LocalView.current
    val context = LocalContext.current
    var leftArea by remember { mutableStateOf<Rect?>(null) }
    var rightArea by remember { mutableStateOf<Rect?>(null) }

    // SandFly direct touch covers ONLY the two pads. The separator strip is
    // left out of the request, so SandFly keeps exploring it as a normal
    // accessibility widget (double-tap opens the options menu). Bounds are in
    // screen pixels, offset by the window's own position, and are re-sent on
    // every layout change (orientation flip, separator width preset change).
    fun screenRect(coords: LayoutCoordinates): Rect {
        val bounds = coords.boundsInWindow()
        val origin = IntArray(2)
        view.getLocationOnScreen(origin)
        return Rect(
            (bounds.left + origin[0]).roundToInt(),
            (bounds.top + origin[1]).roundToInt(),
            (bounds.right + origin[0]).roundToInt(),
            (bounds.bottom + origin[1]).roundToInt(),
        )
    }
    LaunchedEffect(leftArea, rightArea) {
        val areas = listOfNotNull(leftArea, rightArea)
        if (areas.isNotEmpty()) DirectTouchClient.claim(context, areas)
    }
    DisposableEffect(Unit) {
        onDispose { DirectTouchClient.release() }
    }
    // One latch for both pads: either pad can latch or release L/R, and
    // the separator status line shows the one shared state (card 4 reads
    // the same wording).
    val shoulderLatch = remember { TouchShoulderLatch() }
    val latchLineState = remember { mutableStateOf("") }
    val latestOnAnnounce = rememberUpdatedState(onAnnounce)
    // Direct touch failing is silent from the app's side: SandFly's oneway
    // IDirectTouch API has no reply. When a screen reader's touch exploration
    // is on and neither pad has seen a raw pointer event after the overlay
    // settles, speak the hint once (DirectTouchHint); the first real pad
    // touch disarms it for the session.
    val directTouchHint = remember { DirectTouchHint() }
    LaunchedEffect(directTouchHint) {
        val accessibility = context.getSystemService(AccessibilityManager::class.java)
        directTouchHint.start(
            accessibility?.isTouchExplorationEnabled == true,
            SystemClock.uptimeMillis(),
        )
        while (directTouchHint.armed) {
            delay(HINT_TICK_MS)
            if (directTouchHint.due(SystemClock.uptimeMillis())) {
                latestOnAnnounce.value(DirectTouchHint.HINT_TEXT)
                break
            }
        }
    }
    val previousLatched = remember { mutableStateOf(emptySet<TouchPadShoulder>()) }
    DisposableEffect(shoulderLatch) {
        shoulderLatch.onChange = { latched ->
            latchLineState.value = TouchShoulderLatch.statusText(latched)
            // The strip is the status line, so a latch change is SPOKEN as
            // it happens — not only when the player lands on the strip.
            val line = TouchShoulderLatch.announcementText(previousLatched.value, latched)
            if (line.isNotEmpty()) latestOnAnnounce.value(line)
            previousLatched.value = latched
        }
        onDispose {
            shoulderLatch.onChange = null
            latchLineState.value = ""
            previousLatched.value = emptySet()
        }
    }
    val latchLine = latchLineState.value
    val latestOnAdapterAction = rememberUpdatedState(onAdapterAction)

    Row(modifier = modifier.fillMaxSize()) {
        // Left pad: movement + Start/Select + shoulder grammar.
        TouchPadSurface(
            mode = TouchPadRecognizer.Mode.MOVEMENT,
            swipeThresholdPx = swipeThresholdPx,
            flickMinDistancePx = flickMinDistancePx,
            flickVelocityPxPerMs = flickVelocityPxPerMs,
            shoulderLatch = shoulderLatch,
            onAction = { action -> dispatchMovement(action, movementInput) },
            onPadTouch = { directTouchHint.onPadTouch() },
            modifier = Modifier
                .weight(1f)
                .fillMaxHeight()
                .onGloballyPositioned { leftArea = screenRect(it) }
                .clearAndSetSemantics { },
        )

        // Middle separator: the one screen-reader-native element here.
        // ⛔ NO ADJUSTMENT GESTURES ON THE PLAY SURFACE: this strip answers
        // the screen reader's activate (double-tap) and nothing else. Its
        // width comes from a Settings preset and its full height runs edge
        // to edge so no sideways swipe can slip around it.
        Box(
            modifier = Modifier
                .width(separatorWidth.widthDp.dp)
                .fillMaxHeight()
                .background(Color(0xFF202020))
                .clickable(onClick = onOpenOptions)
                .semantics {
                    contentDescription = buildString {
                        append("Touch controls separator. ")
                        if (status.isNotEmpty()) append(status).append(' ')
                        if (latchLine.isNotEmpty()) append(latchLine).append(' ')
                        append("Double tap for options.")
                    }
                    role = Role.Button
                    liveRegion = LiveRegionMode.Polite
                    // The current adapter's published actions. Nothing
                    // adapter-specific is named here: the labels and
                    // behaviour come from the running adapter's provider
                    // through SeparatorActions. The click above stays the
                    // default double-tap (open the game options menu).
                    if (adapterActions.isNotEmpty()) {
                        customActions = adapterActions.map { action ->
                            CustomAccessibilityAction(label = action.label) {
                                latestOnAdapterAction.value(action)
                                true
                            }
                        }
                    }
                },
        )

        // Right pad: face buttons + shoulder grammar.
        TouchPadSurface(
            mode = TouchPadRecognizer.Mode.FACE,
            swipeThresholdPx = swipeThresholdPx,
            flickMinDistancePx = flickMinDistancePx,
            flickVelocityPxPerMs = flickVelocityPxPerMs,
            shoulderLatch = shoulderLatch,
            onAction = { action -> dispatchFace(action) },
            onPadTouch = { directTouchHint.onPadTouch() },
            modifier = Modifier
                .weight(1f)
                .fillMaxHeight()
                .onGloballyPositioned { rightArea = screenRect(it) }
                .clearAndSetSemantics { },
        )
    }
}

/** A direct-touch pad: feeds Compose pointer events to one recogniser and ticks its clock. */
@Composable
private fun TouchPadSurface(
    mode: TouchPadRecognizer.Mode,
    swipeThresholdPx: Float,
    flickMinDistancePx: Float,
    flickVelocityPxPerMs: Float,
    shoulderLatch: TouchShoulderLatch,
    onAction: (TouchPadAction) -> Unit,
    onPadTouch: () -> Unit,
    modifier: Modifier = Modifier,
) {
    val recognizer = remember(mode, swipeThresholdPx, flickMinDistancePx, flickVelocityPxPerMs, shoulderLatch) {
        TouchPadRecognizer(
            mode = mode,
            config = TouchPadRecognizer.Config(
                swipeThresholdPx = swipeThresholdPx,
                flickMinDistancePx = flickMinDistancePx,
                flickVelocityPxPerMs = flickVelocityPxPerMs,
            ),
            shoulderLatch = shoulderLatch,
        )
    }
    val latestOnAction = rememberUpdatedState(onAction)
    val latestOnPadTouch = rememberUpdatedState(onPadTouch)
    Box(
        modifier = modifier.pointerInput(recognizer) {
            coroutineScope {
                // The recogniser's only timed work: closing a tap's landing
                // window, engaging a shoulder latch at the dwell and firing
                // a minimum-pulse release. 8 ms keeps all inside a couple
                // of frames without a busy loop.
                launch {
                    while (isActive) {
                        delay(TICK_MS)
                        val actions = recognizer.tick(SystemClock.uptimeMillis())
                        if (actions.isNotEmpty()) actions.forEach { latestOnAction.value(it) }
                    }
                }
                try {
                    awaitPointerEventScope {
                        while (true) {
                            val event = awaitPointerEvent(PointerEventPass.Initial)
                            if (event.changes.isNotEmpty()) latestOnPadTouch.value()
                            val time = SystemClock.uptimeMillis()
                            for (change in event.changes) {
                                val id = change.id.value.toInt()
                                val wasPressed = change.previousPressed
                                val pressed = change.pressed
                                val actions = when {
                                    !wasPressed && pressed ->
                                        recognizer.onDown(id, change.position.x, change.position.y, time)
                                    wasPressed && pressed ->
                                        recognizer.onMove(id, change.position.x, change.position.y, time)
                                    wasPressed && !pressed ->
                                        recognizer.onUp(id, time, change.position.x, change.position.y)
                                    else -> emptyList()
                                }
                                change.consume()
                                if (actions.isNotEmpty()) actions.forEach { latestOnAction.value(it) }
                            }
                        }
                    }
                } finally {
                    // Overlay leaving composition (toggle off, game quit,
                    // controller connected): never leave a touch input held
                    // — including a latched shoulder.
                    recognizer.cancel().forEach { latestOnAction.value(it) }
                }
            }
        },
    )
}

private const val TICK_MS = 8L

/** How often the direct-touch hint watchdog checks the clock. */
private const val HINT_TICK_MS = 250L

private fun dispatchMovement(action: TouchPadAction, input: TouchControls.MovementInput) {
    when (action) {
        is TouchPadAction.PressDirection ->
            TouchControls.pressMovement(action.direction.toTouchDirection(), pressed = true, input = input)
        is TouchPadAction.ReleaseDirection ->
            TouchControls.pressMovement(action.direction.toTouchDirection(), pressed = false, input = input)
        is TouchPadAction.PressSystem ->
            ControllerInput.touchButton(action.button.toTouchButton(), pressed = true)
        is TouchPadAction.ReleaseSystem ->
            ControllerInput.touchButton(action.button.toTouchButton(), pressed = false)
        is TouchPadAction.PressShoulder ->
            ControllerInput.touchButton(action.shoulder.toTouchButton(), pressed = true)
        is TouchPadAction.ReleaseShoulder ->
            ControllerInput.touchButton(action.shoulder.toTouchButton(), pressed = false)
        else -> Unit // face actions never come from the movement pad
    }
}

private fun dispatchFace(action: TouchPadAction) {
    when (action) {
        is TouchPadAction.PressFace -> ControllerInput.touchFace(action.face.toTouchFace(), pressed = true)
        is TouchPadAction.ReleaseFace -> ControllerInput.touchFace(action.face.toTouchFace(), pressed = false)
        is TouchPadAction.PressShoulder ->
            ControllerInput.touchButton(action.shoulder.toTouchButton(), pressed = true)
        is TouchPadAction.ReleaseShoulder ->
            ControllerInput.touchButton(action.shoulder.toTouchButton(), pressed = false)
        else -> Unit // directions and system buttons come from the movement pad
    }
}

private fun TouchPadDirection.toTouchDirection(): ControllerInput.TouchDirection = when (this) {
    TouchPadDirection.UP -> ControllerInput.TouchDirection.UP
    TouchPadDirection.DOWN -> ControllerInput.TouchDirection.DOWN
    TouchPadDirection.LEFT -> ControllerInput.TouchDirection.LEFT
    TouchPadDirection.RIGHT -> ControllerInput.TouchDirection.RIGHT
}

private fun TouchPadFace.toTouchFace(): ControllerInput.TouchFace = when (this) {
    TouchPadFace.SOUTH -> ControllerInput.TouchFace.SOUTH
    TouchPadFace.EAST -> ControllerInput.TouchFace.EAST
    TouchPadFace.WEST -> ControllerInput.TouchFace.WEST
    TouchPadFace.NORTH -> ControllerInput.TouchFace.NORTH
}

private fun TouchPadSystemButton.toTouchButton(): ControllerInput.TouchButton = when (this) {
    TouchPadSystemButton.START -> ControllerInput.TouchButton.START
    TouchPadSystemButton.SELECT -> ControllerInput.TouchButton.SELECT
}

private fun TouchPadShoulder.toTouchButton(): ControllerInput.TouchButton = when (this) {
    TouchPadShoulder.L -> ControllerInput.TouchButton.L
    TouchPadShoulder.R -> ControllerInput.TouchButton.R
    TouchPadShoulder.L2 -> ControllerInput.TouchButton.L2
    TouchPadShoulder.R2 -> ControllerInput.TouchButton.R2
}
