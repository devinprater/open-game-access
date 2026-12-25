package com.devin.opengameaccess

import android.content.Context

/**
 * The Speech settings: which voice speaks OGA's lines.
 *
 * Stored in the same preferences file as the cue, game-sound, picture and
 * touch-controls switches, under its own key. Read at speak time rather than
 * only at startup, so flipping the choice in Settings takes effect on the
 * next line without restarting the game (the SandFly channel binds lazily on
 * the first line sent to it).
 *
 * Default is Android text to speech. SandFly is a choice the player makes,
 * because SandFly also has to be told to let this app speak (see
 * SandFlySpeech's note).
 */
object SpeechSettings {

    private const val PREFS = "oga_settings"
    private const val KEY_SPEECH_VOICE = "speech_voice"

    fun voice(context: Context): SpeechVoice =
        SpeechVoice.fromId(
            context.getSharedPreferences(PREFS, Context.MODE_PRIVATE)
                .getString(KEY_SPEECH_VOICE, SpeechVoice.ANDROID_TTS.id)
        )

    fun setVoice(context: Context, voice: SpeechVoice) {
        context.getSharedPreferences(PREFS, Context.MODE_PRIVATE)
            .edit()
            .putString(KEY_SPEECH_VOICE, voice.id)
            .apply()
    }
}
