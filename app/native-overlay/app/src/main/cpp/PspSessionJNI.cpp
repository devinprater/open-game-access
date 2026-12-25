// PspSessionJNI.cpp — the JNI surface over the shared Core host
// (Sources/CPokeCore/include/pokecore.h) for the PSP backend, driven by
// PspAccessibilityScript (me.magnum.melonds.accessibility) under
// PspGameSession, plus the stage-2 PspProbe boot proof.
//
// STAGE 2 (kept intact): the debug boot proof. One synchronous call that
// drives Core/psp_core.h directly (no adapters, no announcement queue) so
// raw core boot regressions stay isolated from the shared host, logging
// assertions under the tag "PspProof" when PspProbe is launched via adb.
//
// STAGE 3+: the real session surface now rides Core/pokecore.cpp — the
// same multi-console host iOS and every other Android console (DS,
// GB/GBC/GBA, NES/SNES, Genesis, PS1, N64, PS2) ship. Moving PSP onto
// pokecore retires the Android-only PspAdapterHost.{h,cpp} copy and
// gives Android PSP the full shared Host contract (all oga::Command
// values through OskNextLang, Host::write32 for MKU SCREAM voice panning,
// Host::list_saves, and the in-game debug channel).
//
// Compiled into melonDS-android-frontend beside DsSessionJNI.cpp and
// GbSessionJNI.cpp (scripts/android-apply-overlay.sh section 9), skipped
// on armeabi-v7a like the rest of the shared-Core glue — on 32-bit ARM
// these symbols are absent and the Kotlin probe turns that absence into
// a plain "not in this build".

#include <jni.h>

#include <android/log.h>
#include <algorithm>
#include <cstdarg>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

#include "pokecore.h"
#include "psp_core.h"

namespace {

constexpr const char *kTag = "PspProof";

void Proof(const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  __android_log_vprint(ANDROID_LOG_INFO, kTag, fmt, ap);
  va_end(ap);
}

// The core's own log lines (adapter/host messages on iOS's console) go to
// a second tag, so a session's boot reads like the proof's did.
void CoreLog(const char *text, void * /*userdata*/) {
  __android_log_print(ANDROID_LOG_INFO, "PspCore", "%s", text ? text : "");
}

}  // namespace

extern "C" JNIEXPORT jboolean JNICALL
Java_com_devin_opengameaccess_PspProbe_nativePspProof(
    JNIEnv *env, jobject /*self*/, jstring rom_path, jstring save_dir,
    jstring asset_dir, jint frames) {
  const char *rom = env->GetStringUTFChars(rom_path, nullptr);
  const char *save = env->GetStringUTFChars(save_dir, nullptr);
  const char *assets = env->GetStringUTFChars(asset_dir, nullptr);
  if (!rom || !save || !assets) {
    Proof("PROOF: FAILED args: could not read the JNI strings");
    if (rom) env->ReleaseStringUTFChars(rom_path, rom);
    if (save) env->ReleaseStringUTFChars(save_dir, save);
    if (assets) env->ReleaseStringUTFChars(asset_dir, assets);
    return JNI_FALSE;
  }
  // Same refusal as the host proof: a frame count outside (0, 5 hours].
  if (frames <= 0 || frames > 60 * 60 * 5) {
    Proof("PROOF: FAILED args: refusing frame count %d", (int)frames);
    env->ReleaseStringUTFChars(rom_path, rom);
    env->ReleaseStringUTFChars(save_dir, save);
    env->ReleaseStringUTFChars(asset_dir, assets);
    return JNI_FALSE;
  }

  Proof("PROOF: start rom=%s frames=%d", rom, (int)frames);

  bool ok = false;
  bool booted = false;
  PspCore *core = psp_create();
  if (!core) {
    Proof("PROOF: FAILED create: psp_create returned null");
  } else {
    psp_set_log_callback(core, &CoreLog, nullptr);
    psp_set_asset_dir(core, assets);
    char code[16] = {0};
    if (!psp_load_rom(core, rom, save, code)) {
      Proof("PROOF: FAILED load: %s", psp_last_error(core));
    } else {
      Proof("PROOF: gameid=%s", code);
      if (!psp_start(core)) {
        Proof("PROOF: FAILED start: %s", psp_last_error(core));
      } else {
        booted = true;
        int ran = 0;
        while (ran < frames && psp_frame(core)) ++ran;
        Proof("PROOF: frames=%d/%d completed=%llu", ran, (int)frames,
              (unsigned long long)psp_frames_completed(core));
        int w = 0, h = 0;
        long nonzero = 0;
        if (psp_framebuffer(core, &w, &h)) {
          Proof("PROOF: fb=%dx%d", w, h);
          const uint8_t *fb = psp_framebuffer_ptr(core);
          if (fb) {
            for (long i = 0; i < (long)w * h * 4; i += 4) {
              if (fb[i] | fb[i + 1] | fb[i + 2]) {
                if (++nonzero > 4096) break;
              }
            }
          }
        } else {
          Proof("PROOF: FAILED framebuffer: %s", psp_last_error(core));
        }
        Proof("PROOF: nonzero=%ld", nonzero);
        psp_stop(core);
        ok = (ran == frames && nonzero > 0);
      }
    }
    psp_destroy(core);
    // The host proof prints this once stop + destroy have returned,
    // whatever the frame/fb verdicts were (those ride the exit code).
    if (booted) Proof("PROOF: shutdown-clean");
  }

  env->ReleaseStringUTFChars(rom_path, rom);
  env->ReleaseStringUTFChars(save_dir, save);
  env->ReleaseStringUTFChars(asset_dir, assets);
  return ok ? JNI_TRUE : JNI_FALSE;
}

// ---------------------------------------------------------------------------
// Shared-Core session surface (PspAccessibilityScript's externals).
// Mirrors DsSessionJNI.cpp / MesenSessionJNI.cpp over pokecore.h.

namespace {

// ---- the speech bridge ------------------------------------------------

JavaVM *g_vm = nullptr;
jobject g_bridge = nullptr;
jmethodID g_speakMethod = nullptr;  // speak(Ljava/lang/String;Z)V
jmethodID g_stopMethod = nullptr;   // stop()V

JNIEnv *BridgeEnv(void) {
  if (!g_vm) return nullptr;
  JNIEnv *env = nullptr;
  if (g_vm->GetEnv(reinterpret_cast<void **>(&env), JNI_VERSION_1_6) ==
      JNI_OK) {
    return env;
  }
  if (g_vm->AttachCurrentThread(&env, nullptr) == JNI_OK) return env;
  return nullptr;
}

// Speak one line on the shared bridge; a null text stops speech. No
// bridge installed drops the line silently (fail-closed, like every
// other shared-Core session in this build).
void BridgeSpeak(const char *text, bool interrupt) {
  if (!g_bridge || !g_speakMethod || !g_stopMethod) return;
  JNIEnv *env = BridgeEnv();
  if (!env) return;
  if (!text) {
    env->CallVoidMethod(g_bridge, g_stopMethod);
  } else {
    jstring jtext = env->NewStringUTF(text);
    env->CallVoidMethod(g_bridge, g_speakMethod, jtext,
                        interrupt ? JNI_TRUE : JNI_FALSE);
    env->DeleteLocalRef(jtext);
  }
  if (env->ExceptionCheck()) {
    env->ExceptionDescribe();
    env->ExceptionClear();
  }
}

void OnSpeech(const char *text, bool interrupt, void * /*userdata*/) {
  BridgeSpeak(text, interrupt);
}

// ---- the one live core ------------------------------------------------

// Written only under g_lifecycle_lock (load, start, stop); read
// lock-free by the frame/audio/button calls, which PspGameSession
// confines to the lifetime between a successful load and stop().
PokeCore *g_core = nullptr;
std::string g_game_code;
std::string g_last_error;
// The in-game debug channel's folder (docs/design/debug-channel.md):
// cmd.txt in, replies.log out. Kept across loads and handed to every
// core this file creates.
std::string g_debug_dir;
long long g_frames = 0;
std::mutex g_lifecycle_lock;

std::string FromJString(JNIEnv *env, jstring s) {
  if (!s) return "";
  const char *chars = env->GetStringUTFChars(s, nullptr);
  std::string out = chars ? chars : "";
  if (chars) env->ReleaseStringUTFChars(s, chars);
  return out;
}

void StoreLastError() {
  const char *e = g_core ? poke_last_error(g_core) : nullptr;
  g_last_error = e ? e : "";
}

void DestroyCoreLocked() {
  if (g_core) {
    poke_stop(g_core);
    poke_destroy(g_core);
    g_core = nullptr;
  }
}

}  // namespace

extern "C" JNIEXPORT void JNICALL
Java_me_magnum_melonds_accessibility_PspAccessibilityScript_nativePspSetDebugDir(
    JNIEnv *env, jobject /*self*/, jstring dir) {
  std::lock_guard<std::mutex> lock(g_lifecycle_lock);
  g_debug_dir = FromJString(env, dir);
  if (g_core) poke_debug_set_dir(g_core, g_debug_dir.c_str());
}

extern "C" JNIEXPORT void JNICALL
Java_me_magnum_melonds_accessibility_PspAccessibilityScript_nativePspDebugCommand(
    JNIEnv *env, jobject /*self*/, jstring text) {
  std::lock_guard<std::mutex> lock(g_lifecycle_lock);
  if (!g_core) return;
  const std::string t = FromJString(env, text);
  poke_debug_command(g_core, t.c_str());
}

extern "C" JNIEXPORT jboolean JNICALL
Java_me_magnum_melonds_accessibility_PspAccessibilityScript_nativePspAvailable(
    JNIEnv * /*env*/, jobject /*self*/) {
  // The function's existence IS the answer: where the shared-Core glue is
  // not compiled (armeabi-v7a), the symbol is absent and the Kotlin call
  // throws UnsatisfiedLinkError instead of reaching here.
  return JNI_TRUE;
}

extern "C" JNIEXPORT void JNICALL
Java_me_magnum_melonds_accessibility_PspAccessibilityScript_setPspSpeechBridge(
    JNIEnv *env, jobject /*self*/, jobject bridge) {
  std::lock_guard<std::mutex> lock(g_lifecycle_lock);
  if (g_bridge) {
    env->DeleteGlobalRef(g_bridge);
    g_bridge = nullptr;
    g_speakMethod = nullptr;
    g_stopMethod = nullptr;
  }
  if (!bridge) return;
  env->GetJavaVM(&g_vm);
  jclass bridgeClass = env->GetObjectClass(bridge);
  g_speakMethod =
      env->GetMethodID(bridgeClass, "speak", "(Ljava/lang/String;Z)V");
  g_stopMethod = env->GetMethodID(bridgeClass, "stop", "()V");
  env->DeleteLocalRef(bridgeClass);
  if (!g_speakMethod || !g_stopMethod) {
    g_speakMethod = nullptr;
    g_stopMethod = nullptr;
    return;
  }
  g_bridge = env->NewGlobalRef(bridge);
}

extern "C" JNIEXPORT jboolean JNICALL
Java_me_magnum_melonds_accessibility_PspAccessibilityScript_nativePspLoadRom(
    JNIEnv *env, jobject /*self*/, jstring rom_path, jstring save_dir,
    jstring asset_dir) {
  std::lock_guard<std::mutex> lock(g_lifecycle_lock);
  DestroyCoreLocked();
  g_game_code.clear();
  g_last_error.clear();
  g_frames = 0;

  const std::string rom = FromJString(env, rom_path);
  const std::string save = FromJString(env, save_dir);
  const std::string assets = FromJString(env, asset_dir);

  PokeCore *core = poke_create();
  if (!core) {
    g_last_error = "poke_create returned null";
    return JNI_FALSE;
  }
  poke_set_log_callback(core, &CoreLog, nullptr);
  poke_debug_set_dir(core, g_debug_dir.c_str());
  poke_set_speech_callback(core, &OnSpeech, nullptr);
  poke_set_psp_asset_dir(core, assets.c_str());
  if (!poke_load_rom(core, rom.c_str(), save.c_str())) {
    const char *e = poke_last_error(core);
    g_last_error = e ? e : "";
    poke_destroy(core);
    return JNI_FALSE;
  }
  g_core = core;
  const char *code = poke_game_code(core);
  g_game_code = code ? code : "";
  return JNI_TRUE;
}

extern "C" JNIEXPORT jstring JNICALL
Java_me_magnum_melonds_accessibility_PspAccessibilityScript_nativePspGameCode(
    JNIEnv *env, jobject /*self*/) {
  return env->NewStringUTF(g_game_code.c_str());
}

extern "C" JNIEXPORT jstring JNICALL
Java_me_magnum_melonds_accessibility_PspAccessibilityScript_nativePspCoreMode(
    JNIEnv *env, jobject /*self*/) {
  return env->NewStringUTF(poke_psp_core_mode(g_core));
}

extern "C" JNIEXPORT jstring JNICALL
Java_me_magnum_melonds_accessibility_PspAccessibilityScript_nativePspLastError(
    JNIEnv *env, jobject /*self*/) {
  return env->NewStringUTF(g_last_error.c_str());
}

extern "C" JNIEXPORT jboolean JNICALL
Java_me_magnum_melonds_accessibility_PspAccessibilityScript_nativePspStart(
    JNIEnv * /*env*/, jobject /*self*/) {
  std::lock_guard<std::mutex> lock(g_lifecycle_lock);
  if (!g_core) {
    g_last_error = "no PSP game is loaded";
    return JNI_FALSE;
  }
  if (!poke_start(g_core)) {
    StoreLastError();
    return JNI_FALSE;
  }
  return JNI_TRUE;
}

extern "C" JNIEXPORT void JNICALL
Java_me_magnum_melonds_accessibility_PspAccessibilityScript_nativePspStop(
    JNIEnv * /*env*/, jobject /*self*/) {
  std::lock_guard<std::mutex> lock(g_lifecycle_lock);
  DestroyCoreLocked();
}

extern "C" JNIEXPORT jboolean JNICALL
Java_me_magnum_melonds_accessibility_PspAccessibilityScript_nativePspRunning(
    JNIEnv * /*env*/, jobject /*self*/) {
  return (g_core && poke_running(g_core)) ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_me_magnum_melonds_accessibility_PspAccessibilityScript_nativePspFrame(
    JNIEnv * /*env*/, jobject /*self*/) {
  PokeCore *core = g_core;
  if (!core || !poke_frame(core)) return JNI_FALSE;
  ++g_frames;
  return JNI_TRUE;
}

extern "C" JNIEXPORT jlong JNICALL
Java_me_magnum_melonds_accessibility_PspAccessibilityScript_nativePspFramesCompleted(
    JNIEnv * /*env*/, jobject /*self*/) {
  return (jlong)g_frames;
}

// Buttons are shared POKE_BTN_* ids (Sources/CPokeCore/include/pokecore.h);
// Core/oga_core.cpp's kPadToPsp translates them onto PSP_BTN_*.
extern "C" JNIEXPORT void JNICALL
Java_me_magnum_melonds_accessibility_PspAccessibilityScript_nativePspSetButton(
    JNIEnv * /*env*/, jobject /*self*/, jint button, jboolean down) {
  PokeCore *core = g_core;
  if (core) poke_set_button(core, (int)button, down == JNI_TRUE);
}

// The PSP's analog stick: the touch controls' movement pad drives this on
// games whose D-pad is the camera (Dissidia). poke_set_analog -> PspSetAnalog
// -> psp_set_analog -> __CtrlSetAnalogXY, the same convention as the
// physical pad's stick: -1..1, +y down.
extern "C" JNIEXPORT void JNICALL
Java_me_magnum_melonds_accessibility_PspAccessibilityScript_nativePspSetAnalog(
    JNIEnv * /*env*/, jobject /*self*/, jfloat x, jfloat y) {
  PokeCore *core = g_core;
  if (core) poke_set_analog(core, (float)x, (float)y);
}

extern "C" JNIEXPORT jint JNICALL
Java_me_magnum_melonds_accessibility_PspAccessibilityScript_nativePspReadAudio(
    JNIEnv *env, jobject /*self*/, jshortArray out, jint max_frames) {
  PokeCore *core = g_core;
  if (!core || !out || max_frames <= 0) return 0;
  const jsize capacity_frames = env->GetArrayLength(out) / 2;
  const int want = (int)std::min<jint>(max_frames, capacity_frames);
  if (want <= 0) return 0;
  // Through a scratch buffer rather than the array's elements: the drain
  // hands back however many frames the ring actually had, and only those
  // are committed to the caller's array.
  static thread_local std::vector<int16_t> scratch;
  scratch.resize((size_t)want * 2);
  const int frames = poke_read_audio(core, scratch.data(), want);
  if (frames > 0) env->SetShortArrayRegion(out, 0, frames * 2, scratch.data());
  return frames;
}

extern "C" JNIEXPORT jint JNICALL
Java_me_magnum_melonds_accessibility_PspAccessibilityScript_nativePspCopyFrame(
    JNIEnv *env, jobject /*self*/, jintArray out, jintArray sizeOut) {
  PokeCore *core = g_core;
  if (!core || !out) return 0;
  int w = 0, h = 0;
  // ⛔ THE FILL CALL MUST COME FIRST: poke_framebuffer stages the pixels
  // in the core (the GPU readback + RGBA expansion), and the pointer
  // accessor only hands back that staging buffer.
  if (!poke_framebuffer(core, 0, &w, &h) || w <= 0 || h <= 0) return 0;
  const uint8_t *fb = poke_framebuffer_ptr(core, 0);
  if (!fb) return 0;
  const int count = w * h;
  if (env->GetArrayLength(out) < count) return 0;
  std::vector<jint> words((size_t)count);
  std::memcpy(words.data(), fb, (size_t)count * 4);
  env->SetIntArrayRegion(out, 0, count, words.data());
  if (sizeOut && env->GetArrayLength(sizeOut) >= 2) {
    jint size[2] = {(jint)w, (jint)h};
    env->SetIntArrayRegion(sizeOut, 0, 2, size);
  }
  return count;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_me_magnum_melonds_accessibility_PspAccessibilityScript_nativePspSaveState(
    JNIEnv *env, jobject /*self*/, jstring path) {
  PokeCore *core = g_core;
  if (!core) return JNI_FALSE;
  if (!poke_save_state(core, FromJString(env, path).c_str())) {
    StoreLastError();
    return JNI_FALSE;
  }
  return JNI_TRUE;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_me_magnum_melonds_accessibility_PspAccessibilityScript_nativePspLoadState(
    JNIEnv *env, jobject /*self*/, jstring path) {
  PokeCore *core = g_core;
  if (!core) return JNI_FALSE;
  if (!poke_load_state(core, FromJString(env, path).c_str())) {
    StoreLastError();
    return JNI_FALSE;
  }
  return JNI_TRUE;
}

// ---- the adapter surface ----------------------------------------------
// Thin forwards to pokecore's registry answers (matching DsSessionJNI and
// MesenSessionJNI). The command integer is oga::Command's raw value
// (Core/adapter.h); PspGameSession's PspAdapterCommands mirror is what
// the UI sends, and the contract test checks it against adapter.h itself.

extern "C" JNIEXPORT jstring JNICALL
Java_me_magnum_melonds_accessibility_PspAccessibilityScript_nativePspAdapterId(
    JNIEnv *env, jobject /*self*/) {
  PokeCore *core = g_core;
  const char *id = core ? poke_adapter_id(core) : nullptr;
  return env->NewStringUTF(id ? id : "");
}

extern "C" JNIEXPORT jstring JNICALL
Java_me_magnum_melonds_accessibility_PspAccessibilityScript_nativePspAdapterName(
    JNIEnv *env, jobject /*self*/) {
  PokeCore *core = g_core;
  const char *name = core ? poke_adapter_name(core) : nullptr;
  return env->NewStringUTF(name ? name : "");
}

extern "C" JNIEXPORT jboolean JNICALL
Java_me_magnum_melonds_accessibility_PspAccessibilityScript_nativePspAdapterReady(
    JNIEnv * /*env*/, jobject /*self*/) {
  PokeCore *core = g_core;
  return (core && poke_adapter_ready(core)) ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_me_magnum_melonds_accessibility_PspAccessibilityScript_nativePspAdapterCommand(
    JNIEnv * /*env*/, jobject /*self*/, jint cmd) {
  PokeCore *core = g_core;
  return (core && poke_command(core, (int)cmd)) ? JNI_TRUE : JNI_FALSE;
}

// The cue poll: one frame of battle-cue data from pokecore's per-frame
// cached snapshot, packed into the two scratch arrays Kotlin owns.
extern "C" JNIEXPORT jboolean JNICALL
Java_me_magnum_melonds_accessibility_PspAccessibilityScript_nativePspCuePoll(
    JNIEnv *env, jobject /*self*/, jintArray ints, jfloatArray floats) {
  if (!ints || !floats) return JNI_FALSE;
  if (env->GetArrayLength(ints) < 8 || env->GetArrayLength(floats) < 8) {
    return JNI_FALSE;
  }
  int state = 0, field = 0, kind = 0, heading_live = 0, health_bits = 0;
  int guard_active = 0, guard_beat = 0, elevation = 0;
  float dist = 0.0f, bearing = 0.0f, field_dist = 0.0f;
  float foe_hz = 0.0f, foe_pan = 0.0f, own_hz = 0.0f, own_pan = 0.0f;
  float guard_frac = 0.0f;

  PokeCore *core = g_core;
  const char *adapter_id = core ? poke_adapter_id(core) : nullptr;
  const bool selected = adapter_id && adapter_id[0] != '\0';
  if (selected) {
    state = poke_cue_snapshot(core, &dist);
    field = poke_cue_snapshot_field(core, &kind, &bearing, &field_dist,
                                    &heading_live, &elevation);
    health_bits = poke_cue_health(core, &foe_hz, &foe_pan, &own_hz, &own_pan);
    guard_active = poke_cue_guard(core, &guard_frac, &guard_beat);
  }

  const jint iv[8] = {state, field, kind, heading_live, health_bits,
                      guard_active, guard_beat, elevation};
  const jfloat fv[8] = {dist, field_dist, bearing, foe_hz,
                        foe_pan, own_hz, own_pan, guard_frac};
  env->SetIntArrayRegion(ints, 0, 8, iv);
  env->SetFloatArrayRegion(floats, 0, 8, fv);
  return selected ? JNI_TRUE : JNI_FALSE;
}

// The per-game-settings seam: Birth by Sleep's HUD gauge-cue choice,
// pushed into the adapter at session start through pokecore.
extern "C" JNIEXPORT void JNICALL
Java_me_magnum_melonds_accessibility_PspAccessibilityScript_nativePspSetHudGaugeCues(
    JNIEnv * /*env*/, jobject /*self*/, jboolean use_sound) {
  PokeCore *core = g_core;
  if (core) poke_set_hud_gauge_cues(core, use_sound == JNI_TRUE);
}
