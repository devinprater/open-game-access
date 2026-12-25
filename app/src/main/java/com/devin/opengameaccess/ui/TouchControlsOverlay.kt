package com.devin.opengameaccess.ui

import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.width
import androidx.compose.runtime.Composable
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.semantics.clearAndSetSemantics
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.role
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.unit.dp

/**
 * Accessible onscreen touch controls: the three-zone skeleton.
 *
 * The layout is the whole of what this card lands (2026-12-24 design):
 *
 *   Left zone      a direct-touch surface for the movement pad
 *   Middle strip   a REAL accessibility widget (not direct touch), full
 *                  screen height, 56 dp wide — SandFly speaks it, so the
 *                  player always knows where each side is. Its double-tap
 *                  is the screen reader's ordinary activate gesture and
 *                  opens the game options menu.
 *   Right zone     a direct-touch surface for the face-button pad
 *
 * ⛔ NO GESTURE LOGIC YET, ON PURPOSE. Cards 2–4 fill this in: the left
 * pad's swipes, holds, diagonals and Start/Select taps; the right pad's
 * face-button swipes and finger-count taps; the shoulder latches; and
 * the separator's spoken status line (latch state and kin). The pads are
 * direct-touch surfaces so the app reads raw touch itself — a running
 * screen reader claims multi-finger gestures for itself — and carry no
 * semantics of their own (TalkBack must not turn a whole pad into one
 * focus stop). The overlay is composed only while a game runs and the
 * Touch controls switch is on.
 *
 * The middle strip's width is inside Android's 48 dp minimum touch
 * target and the 48–64 dp rule Devin set, and it spans the full height
 * edge to edge so no sideways swipe can slip around it.
 */
@Composable
fun TouchControlsOverlay(
    status: String,
    onOpenOptions: () -> Unit,
    modifier: Modifier = Modifier,
) {
    Row(modifier = modifier.fillMaxSize()) {
        // Left pad: direct-touch surface. Placeholder pointer loop only;
        // the movement gestures land in card 2.
        Box(
            modifier = Modifier
                .weight(1f)
                .fillMaxHeight()
                .clearAndSetSemantics { }
                .pointerInput(Unit) {
                    awaitPointerEventScope {
                        while (true) {
                            awaitPointerEvent()
                        }
                    }
                },
        )

        // Middle separator: the one screen-reader-native element here.
        Box(
            modifier = Modifier
                .width(56.dp)
                .fillMaxHeight()
                .background(Color(0xFF202020))
                .clickable(onClick = onOpenOptions)
                .semantics {
                    contentDescription =
                        "Touch controls separator. $status. Double tap for options."
                    role = Role.Button
                },
        )

        // Right pad: direct-touch surface. Placeholder pointer loop only;
        // the face-button gestures land in card 2.
        Box(
            modifier = Modifier
                .weight(1f)
                .fillMaxHeight()
                .clearAndSetSemantics { }
                .pointerInput(Unit) {
                    awaitPointerEventScope {
                        while (true) {
                            awaitPointerEvent()
                        }
                    }
                },
        )
    }
}
