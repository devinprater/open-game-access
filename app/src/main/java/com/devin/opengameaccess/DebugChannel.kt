package com.devin.opengameaccess

import android.content.Context
import android.util.Log
import java.io.File

/**
 * Where the in-game debug channel's files live on Android
 * (docs/design/debug-channel.md): save a cmd.txt into this folder while a
 * game runs and the replies land in replies.log beside it.
 *
 * The app's external files folder, because it is the one place both the
 * app and a computer can reach without a permission prompt: over USB or
 * adb it is Android/data/<package>/files/oga-debug. When there is no
 * external storage the internal files folder is used instead, which adb
 * can still read with run-as.
 *
 * Every Android console — DS, NES/SNES, Genesis, Game Boy, PlayStation,
 * Nintendo 64, PlayStation 2 and PSP — now runs on the shared core and
 * shares this folder.
 */
object DebugChannel
{
    private const val TAG = "OgaDebugChannel"

    fun dir(context: Context): String
    {
        val root = context.getExternalFilesDir(null) ?: context.filesDir
        val dir = File(root, "oga-debug")
        if (!dir.isDirectory && !dir.mkdirs())
        {
            Log.w(TAG, "could not make ${dir.absolutePath}")
        }
        return dir.absolutePath
    }

    /**
     * Append one line to the controller scan log (controller.log beside the
     * debug channel) and echo it to logcat under [TAG]. The file is the
     * evidence a device report can be checked against: adb pull
     * Android/data/<package>/files/oga-debug/controller.log.
     */
    fun log(context: Context?, message: String)
    {
        Log.i(TAG, message)
        if (context == null) return
        try
        {
            File(dir(context), "controller.log").appendText(message + "\n")
        }
        catch (t: Throwable)
        {
            Log.w(TAG, "could not write controller.log: ${t.message}")
        }
    }
}
