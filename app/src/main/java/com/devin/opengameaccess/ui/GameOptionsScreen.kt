package com.devin.opengameaccess.ui

import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
// Material 2, as everywhere in this app (see LauncherScreen's note).
import androidx.compose.material.Button
import androidx.compose.material.MaterialTheme
import androidx.compose.material.OutlinedButton
import androidx.compose.material.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.semantics.LiveRegionMode
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.heading
import androidx.compose.ui.semantics.liveRegion
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.devin.opengameaccess.AdapterLibraryData
import com.devin.opengameaccess.TouchControls

/**
 * The running game's options menu, opened by activating the touch separator
 * strip (Devin, 2026-12-24: "Separator double-tap = game options menu").
 *
 * It is a standard spoken Compose screen: a heading, real buttons with labels
 * and descriptions, and every change announced twice — through [announce]
 * (the app's speech bridge while a game runs) and through a polite live-region
 * line (the screen reader's own fallback, the launcher's pattern). The game
 * keeps running behind it; "Back to game" or system Back returns to the
 * launcher with the overlay re-resolved from the stored options.
 *
 * WHAT LIVES HERE. The per-game touch options: which control the left pad
 * drives for THIS game — D-pad, analog stick, or the game default — written
 * through the foundation card's mapping hook (`TouchControls.movementOverride`
 * / `setMovementOverride`). A game with no adapter id has no per-game settings
 * yet and says so in words rather than showing dead controls (the same rule
 * as the Per Game Settings panel). "Open app settings" leads to the global
 * Settings screen, where the separator width preset lives — width is never
 * adjusted on the play surface.
 */
@Composable
fun GameOptionsScreen(
    onBack: () -> Unit,
    onOpenSettings: () -> Unit,
    announce: (String) -> Unit = {},
    modifier: Modifier = Modifier,
) {
    val context = LocalContext.current
    val gameId = TouchControls.currentAdapterId()
    val game = remember(gameId) {
        gameId?.let { id -> AdapterLibraryData.games.firstOrNull { it.id == id } }
    }
    val gameName = game?.name ?: "this game"
    val systemId = TouchControls.currentSystemId()

    // Bumped after every store write so the panel re-reads the override.
    var revision by remember { mutableStateOf(0) }
    var lastChange by remember { mutableStateOf("") }
    fun changed(line: String) {
        lastChange = line
        announce(line)
    }

    val overrideValue = remember(revision) { TouchControls.movementOverride(context, gameId) }
    val defaultInput = remember(revision) { TouchControls.defaultMovementInput(gameId, systemId) }
    val effective = overrideValue ?: defaultInput

    Column(
        modifier = modifier
            .fillMaxSize()
            .verticalScroll(rememberScrollState())
            .padding(24.dp),
        verticalArrangement = Arrangement.spacedBy(14.dp),
    ) {
        Text(
            text = "Game options",
            fontSize = 26.sp,
            fontWeight = FontWeight.Bold,
            modifier = Modifier.semantics { heading() },
        )

        Button(onClick = { onBack() }, modifier = Modifier.fillMaxWidth()) {
            Text("Back to game", fontSize = 18.sp)
        }

        Text(
            text = "Options for $gameName. The game keeps running while this " +
                "menu is open.",
            fontSize = 16.sp,
        )

        // The change line: a live region, spoken as changes happen.
        if (lastChange.isNotEmpty()) {
            Text(
                text = lastChange,
                fontSize = 14.sp,
                color = MaterialTheme.colors.onSurface.copy(alpha = 0.8f),
                modifier = Modifier.semantics {
                    liveRegion = LiveRegionMode.Polite
                    contentDescription = lastChange
                },
            )
        }

        Text(
            text = "Movement pad",
            fontSize = 18.sp,
            fontWeight = FontWeight.Bold,
            modifier = Modifier.semantics { heading() },
        )

        if (game == null) {
            Text(
                text = "This game has no per-game options yet. The settings that " +
                    "apply to every game are in Settings.",
                fontSize = 16.sp,
            )
        } else {
            val provenance = if (overrideValue != null) {
                "Set for this game. The game default is ${movementLabel(defaultInput)}."
            } else {
                "Using the game default: ${movementLabel(defaultInput)}."
            }
            Text(
                text = "The left touch pad drives movement. Now: " +
                    "${movementLabel(effective)}. $provenance",
                fontSize = 16.sp,
            )
            for (option in TouchControls.MovementInput.values()) {
                val isSelected = option == effective
                val label = movementLabel(option)
                Button(
                    onClick = {
                        TouchControls.setMovementOverride(context, game!!.id, option)
                        revision++
                        changed("Movement pad for $gameName: $label.")
                    },
                    modifier = Modifier
                        .fillMaxWidth()
                        .semantics {
                            contentDescription =
                                "Movement pad for $gameName: $label" +
                                if (isSelected) ", selected." else "."
                        },
                ) {
                    Text(if (isSelected) "$label — selected" else label, fontSize = 16.sp)
                }
            }
            if (overrideValue != null) {
                OutlinedButton(
                    onClick = {
                        TouchControls.setMovementOverride(context, game!!.id, null)
                        revision++
                        changed(
                            "Movement pad for $gameName now uses the game " +
                                "default: ${movementLabel(defaultInput)}."
                        )
                    },
                    modifier = Modifier
                        .fillMaxWidth()
                        .semantics {
                            contentDescription = "Use game default for the movement " +
                                "pad. Removes this game's override, so it follows " +
                                "the default again: ${movementLabel(defaultInput)}."
                        },
                ) {
                    Text("Use game default", fontSize = 16.sp)
                }
            }
        }

        Row(modifier = Modifier.fillMaxWidth()) {
            OutlinedButton(
                onClick = { onOpenSettings() },
                modifier = Modifier
                    .fillMaxWidth()
                    .semantics {
                        contentDescription = "App settings. Opens the settings for " +
                            "touch controls, separator width, cues and sound."
                    },
            ) {
                Text("App settings", fontSize = 16.sp)
            }
        }
    }
}

/** The words the movement mapping is spoken with. */
private fun movementLabel(input: TouchControls.MovementInput): String = when (input) {
    TouchControls.MovementInput.DPAD -> "D-pad"
    TouchControls.MovementInput.ANALOG -> "analog stick"
}
