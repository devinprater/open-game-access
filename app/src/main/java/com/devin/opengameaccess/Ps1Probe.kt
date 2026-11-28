package com.devin.opengameaccess

import android.app.Activity
import android.content.Intent
import android.net.Uri
import android.util.Log
import me.magnum.melonds.accessibility.Ps1AccessibilityScript
import java.io.File
import java.util.concurrent.CountDownLatch
import java.util.concurrent.TimeUnit

/**
 * In-app PlayStation proof harness: inert unless the launch intent carries
 * [EXTRA_ROM] (`adb shell am start --es oga_ps1_probe_rom <path>`). Drives
 * the real [Ps1GameSession.start], optional savestate load, live reader
 * commands, and framebuffer sampling while speech flows through PokemonAccess.
 */
object Ps1Probe {

    private const val TAG = "Ps1Proof"

    const val EXTRA_ROM = "oga_ps1_probe_rom"
    const val EXTRA_STATE = "oga_ps1_probe_state"
    const val EXTRA_SECONDS = "oga_ps1_probe_seconds"

    fun maybeStart(activity: Activity, intent: Intent?) {
        val rom = intent?.getStringExtra(EXTRA_ROM)?.takeIf { it.isNotBlank() } ?: return
        val statePath = intent.getStringExtra(EXTRA_STATE)?.takeIf { it.isNotBlank() } ?: ""
        val seconds = intent.getIntExtra(EXTRA_SECONDS, 25)
        val thread = Thread { runProof(activity, rom, statePath, seconds) }
        thread.name = "ps1-probe"
        thread.start()
    }

    private fun runProof(activity: Activity, rom: String, statePath: String, seconds: Int) {
        Log.i(TAG, "PROOF: start rom=$rom state=$statePath seconds=$seconds")
        val done = CountDownLatch(1)
        val error = arrayOfNulls<String>(1)
        Ps1GameSession.start(activity, Uri.fromFile(File(rom))) { e ->
            error[0] = e
            done.countDown()
        }
        if (!done.await(60, TimeUnit.SECONDS)) {
            Log.e(TAG, "PROOF: FAILED start: timed out waiting for the session")
            return
        }
        val startError = error[0]
        if (startError != null) {
            Log.e(TAG, "PROOF: FAILED start: $startError")
            return
        }
        val ready = try {
            Ps1AccessibilityScript.adapterReady()
        } catch (t: Throwable) {
            false
        }
        Log.i(
            TAG,
            "PROOF: session running code=${Ps1GameSession.loadedGameCode} " +
                "adapter=${Ps1GameSession.adapterId} name=${Ps1GameSession.adapterName} ready=$ready",
        )

        if (statePath.isNotEmpty()) {
            Thread.sleep(1_000)
            val stateOk = try {
                Ps1AccessibilityScript.loadState(statePath)
            } catch (t: Throwable) {
                false
            }
            Log.i(TAG, "PROOF: loadState ok=$stateOk path=$statePath")
            Thread.sleep(2_000)
        } else {
            Thread.sleep(2_000)
        }

        val deadline = System.nanoTime() + seconds.toLong() * 1_000_000_000L
        for (cmd in listOf(0, 40, 42, 41, 7)) {
            val ok = Ps1GameSession.sendAdapterCommand(cmd)
            Log.i(TAG, "PROOF: cmd $cmd ok=$ok")
            Thread.sleep(1_000)
        }

        var samples = 0
        var lastSignature = ""
        while (true) {
            val frame = try {
                Ps1GameSession.currentFrame()
            } catch (t: Throwable) {
                null
            }
            if (frame == null) {
                Log.i(TAG, "PROOF: frame sample: none yet")
            } else {
                val (pixels, w, h) = frame
                var lit = 0
                var sumR = 0L
                var sumG = 0L
                var sumB = 0L
                for (p in pixels) {
                    val r = (p shr 16) and 0xFF
                    val g = (p shr 8) and 0xFF
                    val b = p and 0xFF
                    if (r or g or b != 0) lit++
                    sumR += r
                    sumG += g
                    sumB += b
                }
                val n = if (pixels.isEmpty()) 1 else pixels.size
                val signature = "${w}x${h} lit=$lit mean=${sumR / n}/${sumG / n}/${sumB / n}"
                samples++
                Log.i(TAG, "PROOF: frame sample $samples: $signature")
                lastSignature = signature
            }
            val remainingMs = (deadline - System.nanoTime()) / 1_000_000L
            if (remainingMs <= 0L) break
            Thread.sleep(minOf(3_000L, remainingMs))
        }

        Log.i(
            TAG,
            "PROOF: done code=${Ps1GameSession.loadedGameCode} adapter=${Ps1GameSession.adapterId} " +
                "samples=$samples last=$lastSignature",
        )
        activity.runOnUiThread { Ps1GameSession.stop() }
    }
}
