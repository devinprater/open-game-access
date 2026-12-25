package me.magnum.melonds.accessibility

import android.content.ComponentName
import android.content.Context
import android.content.Intent
import android.content.ServiceConnection
import android.graphics.Rect
import android.os.Binder
import android.os.Handler
import android.os.IBinder
import android.os.Looper
import android.util.Log
import fyi.quin.backtalk.directtouch.IDirectTouch as LegacyDirectTouch
import io.github.aaron_gh.sandfly.directtouch.IDirectTouch as SandFlyDirectTouch

/**
 * SandFly direct touch for the touch-controls pads.
 *
 * ⛔ WHY THIS EXISTS. A running screen reader claims single-finger swipes and
 * multi-finger gestures for its own explore-by-touch before the app sees them,
 * so the two direct-touch pads read nothing while SandFly is on. SandFly
 * (io.github.aaron_gh.sandfly, Aaron Hewitt's screen reader) exposes a bound
 * AIDL service, IDirectTouch, that lets an app claim direct touch on the whole
 * screen or on chosen areas (docs/direct-touch-api.md in aaron-gh/SandFly).
 * OGA claims ONLY the two pad rectangles while the touch overlay is on screen;
 * the middle separator strip is deliberately NOT in the request, so it stays
 * a normal accessibility widget SandFly explores and activates (double-tap
 * opens the game options menu).
 *
 * The service is bound with the current action
 * (io.github.aaron_gh.sandfly.action.DIRECT_TOUCH, interface
 * io.github.aaron_gh.sandfly.directtouch.IDirectTouch) and, for SandFly 0.7
 * and earlier, with the deprecated Backtalk action
 * (fyi.quin.backtalk.action.DIRECT_TOUCH, interface
 * fyi.quin.backtalk.directtouch.IDirectTouch) when bindService returns false
 * for the first. Both AIDLs declare the same five oneway methods in the same
 * order.
 *
 * ⛔ THE REQUEST IS ONE BINDER FOR THE PROCESS, KEPT FOR LIFE. SandFly keys a
 * request to the client binder and drops it when that binder's process ends;
 * every request replaces the previous one. The app declares the
 * io.github.aaron_gh.sandfly.permission.DIRECT_TOUCH permission in its
 * manifest (SandFly checks the manifest, not Android's runtime grant) and the
 * SandFly package in <queries>, and turns direct touch on for OGA the first
 * time it sees the declaration. If the user turns direct touch off for OGA in
 * SandFly's Touch > Direct touch settings, nothing here overrides that.
 *
 * If SandFly is absent or refuses the bind, the touch controls still read raw
 * touch where Android delivers it and the client stays silent — same graceful
 * degradation as the speech channel. Requests are re-sent in
 * onServiceConnected, as SandFly's docs require after a SandFly restart.
 */
object DirectTouchClient {
    const val SANDFLY_PACKAGE = "io.github.aaron_gh.sandfly"
    const val ACTION_DIRECT_TOUCH = "io.github.aaron_gh.sandfly.action.DIRECT_TOUCH"
    const val ACTION_DIRECT_TOUCH_LEGACY = "fyi.quin.backtalk.action.DIRECT_TOUCH"
    const val DIRECT_TOUCH_PERMISSION = "io.github.aaron_gh.sandfly.permission.DIRECT_TOUCH"
    private const val TAG = "OgaDirectTouch"

    /** SandFly's own cap on areas per request; extra rectangles are ignored. */
    private const val MAX_AREAS = 32

    private interface Sink {
        fun requestAreas(areas: Array<Rect>, viewIds: Array<String>)
        fun reset()
    }

    private val lock = Any()
    private val client = Binder()
    private val mainHandler = Handler(Looper.getMainLooper())
    private var appContext: Context? = null
    private var sink: Sink? = null
    private var pendingAreas: List<Rect>? = null
    private var binding: ServiceConnection? = null

    private fun newConnection(legacy: Boolean): ServiceConnection = object : ServiceConnection {
        override fun onServiceConnected(name: ComponentName?, binder: IBinder?) {
            if (binder == null) {
                Log.w(TAG, "SandFly direct touch connected without a binder")
                return
            }
            val newSink: Sink? = if (legacy) {
                val api = runCatching { LegacyDirectTouch.Stub.asInterface(binder) }.getOrNull()
                api?.let { legacyApi ->
                    object : Sink {
                        override fun requestAreas(areas: Array<Rect>, viewIds: Array<String>) =
                            legacyApi.requestAreas(client, areas, viewIds)

                        override fun reset() = legacyApi.reset(client)
                    }
                }
            } else {
                val api = runCatching { SandFlyDirectTouch.Stub.asInterface(binder) }.getOrNull()
                api?.let { currentApi ->
                    object : Sink {
                        override fun requestAreas(areas: Array<Rect>, viewIds: Array<String>) =
                            currentApi.requestAreas(client, areas, viewIds)

                        override fun reset() = currentApi.reset(client)
                    }
                }
            }
            synchronized(lock) {
                if (binding !== this) return
                if (newSink == null) {
                    Log.w(TAG, "SandFly direct touch connected without an IDirectTouch binder")
                    return
                }
                sink = newSink
                Log.i(
                    TAG,
                    "SandFly direct touch bound (" + (if (legacy) "legacy" else "current") + " action)",
                )
                // SandFly's docs: send the request again in onServiceConnected,
                // because a SandFly restart drops it.
                val areas = pendingAreas
                if (areas != null) sendAreasLocked(areas)
            }
        }

        override fun onServiceDisconnected(name: ComponentName?) = lost(this, "service disconnected")

        override fun onBindingDied(name: ComponentName?) = lost(this, "binding died")

        override fun onNullBinding(name: ComponentName?) = lost(this, "null binding")
    }

    /**
     * Claim direct touch for [areas] (screen pixels) while the touch overlay is
     * on screen. Replaces the previous request. Safe to call on every layout
     * change; each call sends the current pad rectangles again.
     */
    fun claim(context: Context, areas: List<Rect>) {
        val clean = areas.filter { !it.isEmpty }.map { Rect(it) }.take(MAX_AREAS)
        if (clean.isEmpty()) return
        val ctx = context.applicationContext
        synchronized(lock) {
            appContext = ctx
            pendingAreas = clean
            if (sink != null) {
                sendAreasLocked(clean)
            } else if (binding == null) {
                startBindLocked()
            }
        }
    }

    /**
     * Drop the request and release the service binding (overlay disposed:
     * toggle off, game quit, controller connected). reset() rather than stop():
     * stop() would suppress even a user-enabled whole-screen choice for OGA,
     * while reset() returns to the manifest state for an app that declares the
     * permission with no areas, which is no direct touch.
     */
    fun release() {
        var current: Sink? = null
        var conn: ServiceConnection? = null
        val ctx = appContext
        synchronized(lock) {
            pendingAreas = null
            current = sink
            sink = null
            conn = binding
            binding = null
        }
        if (current != null) {
            try {
                current.reset()
            } catch (e: Exception) {
                Log.w(TAG, "SandFly direct touch reset threw: ${e.message}")
            }
        }
        if (ctx != null && conn != null) {
            runCatching { ctx.unbindService(conn) }
        }
    }

    private fun lost(conn: ServiceConnection, reason: String) {
        var rebind = false
        var ctx: Context? = null
        synchronized(lock) {
            if (binding !== conn) return
            Log.i(TAG, "SandFly direct touch lost: $reason")
            sink = null
            binding = null
            ctx = appContext
            rebind = pendingAreas != null
        }
        if (ctx != null) runCatching { ctx.unbindService(conn) }
        if (rebind) {
            mainHandler.post {
                synchronized(lock) {
                    if (pendingAreas != null && binding == null) startBindLocked()
                }
            }
        }
    }

    private fun startBindLocked() {
        val ctx = appContext ?: return
        val current = newConnection(legacy = false)
        val intent = Intent(ACTION_DIRECT_TOUCH).setPackage(SANDFLY_PACKAGE)
        val bound = runCatching {
            ctx.bindService(intent, current, Context.BIND_AUTO_CREATE)
        }.getOrDefault(false)
        if (bound) {
            binding = current
            Log.i(TAG, "binding SandFly direct touch (current action)")
            return
        }
        val legacy = newConnection(legacy = true)
        val legacyIntent = Intent(ACTION_DIRECT_TOUCH_LEGACY).setPackage(SANDFLY_PACKAGE)
        val legacyBound = runCatching {
            ctx.bindService(legacyIntent, legacy, Context.BIND_AUTO_CREATE)
        }.getOrDefault(false)
        if (legacyBound) {
            binding = legacy
            Log.i(TAG, "binding SandFly direct touch (legacy action)")
        } else {
            Log.i(TAG, "SandFly direct touch unavailable; touch controls fall back to raw touch")
        }
    }

    private fun sendAreasLocked(areas: List<Rect>) {
        val current = sink ?: return
        try {
            current.requestAreas(areas.toTypedArray(), emptyArray())
        } catch (e: Exception) {
            Log.w(TAG, "SandFly direct touch request failed: ${e.message}")
            sink = null
            val conn = binding
            binding = null
            runCatching { current.reset() }
            val ctx = appContext
            if (ctx != null && conn != null) runCatching { ctx.unbindService(conn) }
            if (pendingAreas != null) {
                mainHandler.post {
                    synchronized(lock) {
                        if (pendingAreas != null && binding == null) startBindLocked()
                    }
                }
            }
        }
    }
}
