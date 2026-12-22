package me.magnum.melonds.accessibility

/**
 * Android's read-only view of the shared system registry
 * (Core/systems.{h,cpp}), via SystemRegistryJNI.cpp — the twin of iOS's
 * GameSystem.swift.
 *
 * ⛔ THESE IDS ARE THE C ABI (OgaSystemId in Core/systems.h), APPEND-ONLY.
 * The launcher contract test checks every SYS_* constant below against
 * Core/systems.h so the two cannot drift silently.
 *
 * On 32-bit ARM builds (armeabi-v7a) the shared-Core glue is absent, so
 * every native call is wrapped in an UnsatisfiedLinkError catch and falls
 * back cleanly instead of crashing at pick time.
 */
object SystemRegistry {

    const val SYS_UNKNOWN = 0
    const val SYS_DS = 1
    const val SYS_GB = 2
    const val SYS_GBA = 3
    const val SYS_PSP = 4
    const val SYS_NES = 5
    const val SYS_SNES = 6
    const val SYS_N64 = 7
    const val SYS_PS1 = 8
    const val SYS_PS2 = 9
    const val SYS_GAMECUBE = 10
    const val SYS_WII = 11
    const val SYS_GENESIS = 12
    const val SYS_DREAMCAST = 13
    const val SYS_3DS = 14
    const val SYS_MASTER = 15
    const val SYS_PCE = 16
    const val SYS_WONDERSWAN = 17

    // Native side (SystemRegistryJNI.cpp, section 9 shared-Core glue).
    private external fun nativeRegistryAvailable(): Boolean
    private external fun nativeSystemIdForExtension(ext: String): Int
    private external fun nativeSystemName(id: Int): String
    private external fun nativeSystemRunnable(id: Int): Boolean
    private external fun nativeSystemExtensions(id: Int): Array<String>
    private external fun nativeUnsupportedReason(path: String): String

    /** True when the native system registry is linked into this build. */
    fun isAvailable(): Boolean = try {
        nativeRegistryAvailable()
    } catch (_: UnsatisfiedLinkError) {
        false
    } catch (_: Throwable) {
        false
    }

    /**
     * Resolve a bare file extension (with or without a leading dot) to its
     * [OgaSystemId] in Core/systems.cpp, or [SYS_UNKNOWN] when unrecognised.
     * Falls back to the session extension sets only when the native registry
     * is not linked (armeabi-v7a).
     */
    fun systemIdForExtension(extension: String): Int {
        val ext = extension.trimStart('.').lowercase()
        if (ext.isEmpty()) return SYS_UNKNOWN
        return try {
            nativeSystemIdForExtension(ext)
        } catch (_: UnsatisfiedLinkError) {
            fallbackSystemIdForExtension(ext)
        } catch (_: Throwable) {
            fallbackSystemIdForExtension(ext)
        }
    }

    /** Display name for [id] from Core/systems.cpp ("Nintendo DS", ...). */
    fun systemName(id: Int): String {
        val native = try {
            nativeSystemName(id)
        } catch (_: UnsatisfiedLinkError) {
            ""
        } catch (_: Throwable) {
            ""
        }
        if (native.isNotEmpty()) return native
        return fallbackSystemName(id)
    }

    /** True when Core/systems.cpp marks [id] as OGA_BACKEND_READY. */
    fun isRunnable(id: Int): Boolean = try {
        nativeSystemRunnable(id)
    } catch (_: UnsatisfiedLinkError) {
        id in RUNNABLE_FALLBACK_IDS
    } catch (_: Throwable) {
        id in RUNNABLE_FALLBACK_IDS
    }

    /** Extensions (lowercase, without leading dot) for [id] from Core/systems.cpp. */
    fun extensionsForSystem(id: Int): List<String> = try {
        nativeSystemExtensions(id).toList()
    } catch (_: UnsatisfiedLinkError) {
        emptyList()
    } catch (_: Throwable) {
        emptyList()
    }

    /**
     * Honest player-facing refusal from Core/systems.cpp for a file this app
     * cannot play (names the console when known, or the extension otherwise).
     */
    fun unsupportedReason(fileName: String): String {
        val native = try {
            nativeUnsupportedReason(fileName)
        } catch (_: UnsatisfiedLinkError) {
            ""
        } catch (_: Throwable) {
            ""
        }
        if (native.isNotEmpty()) return native
        val ext = fileName.substringAfterLast('.', "").lowercase()
        return if (ext.isEmpty()) {
            "That file has no extension this app recognises."
        } else {
            "$ext files are not supported yet."
        }
    }

    private val RUNNABLE_FALLBACK_IDS = setOf(
        SYS_DS, SYS_GB, SYS_GBA, SYS_PSP, SYS_NES, SYS_SNES,
        SYS_N64, SYS_PS1, SYS_PS2, SYS_GENESIS,
    )

    private fun fallbackSystemIdForExtension(ext: String): Int = when (ext) {
        "nds", "dsi", "srl" -> SYS_DS
        "gb", "gbc" -> SYS_GB
        "gba" -> SYS_GBA
        "iso", "cso", "pbp", "elf", "prx", "ppdmp" -> SYS_PSP
        "nes", "fds", "unf", "unif" -> SYS_NES
        "sfc", "smc", "fig", "swc" -> SYS_SNES
        "n64", "z64", "v64" -> SYS_N64
        "md", "gen", "smd", "bin" -> SYS_GENESIS
        "cue", "chd", "m3u", "ccd" -> SYS_PS1
        else -> SYS_UNKNOWN
    }

    private fun fallbackSystemName(id: Int): String = when (id) {
        SYS_DS -> "Nintendo DS"
        SYS_GB -> "Game Boy"
        SYS_GBA -> "Game Boy Advance"
        SYS_PSP -> "PlayStation Portable"
        SYS_NES -> "Nintendo Entertainment System"
        SYS_SNES -> "Super Nintendo"
        SYS_N64 -> "Nintendo 64"
        SYS_PS1 -> "PlayStation"
        SYS_PS2 -> "PlayStation 2"
        SYS_GENESIS -> "Sega Genesis"
        else -> "that console"
    }
}
