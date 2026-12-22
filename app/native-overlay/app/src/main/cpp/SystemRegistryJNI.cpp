// SystemRegistryJNI.cpp — the Android JNI bridge over the shared system
// registry (Core/systems.{h,cpp}), driven by SystemRegistry
// (me.magnum.melonds.accessibility) under LauncherScreen.
//
// WHY THIS EXISTS (docs/plans/emulator-agnostic-shell.md step 3 & 5):
// iOS already asks Core/systems.cpp which console a file belongs to and
// what to say when a file is unsupported (GameSystem.swift). Android
// previously routed picked files through seven parallel extension checks
// and seven pickedIs* flags in LauncherScreen.kt — and fell through to
// Game Boy for any unrecognised extension (.3ds, .zip, .txt).
//
// Core/systems.cpp is already compiled into melonDS-android-frontend by
// scripts/android-apply-overlay.sh section 9. This file exposes its pure,
// read-only C lookups to Kotlin so both platforms share one source of
// truth for console ids, display names, extensions, runnability, and
// honest refusal messages.
//
// Skipped on armeabi-v7a with the rest of section 9's shared-Core glue;
// SystemRegistry.kt catches UnsatisfiedLinkError and fails closed there.

#include <jni.h>

#include <string>
#include <vector>

#include "systems.h"

namespace {

std::string FromJString(JNIEnv *env, jstring s) {
  if (!s) return "";
  const char *chars = env->GetStringUTFChars(s, nullptr);
  std::string out = chars ? chars : "";
  if (chars) env->ReleaseStringUTFChars(s, chars);
  return out;
}

}  // namespace

extern "C" JNIEXPORT jboolean JNICALL
Java_me_magnum_melonds_accessibility_SystemRegistry_nativeRegistryAvailable(
    JNIEnv * /*env*/, jobject /*self*/) {
  return JNI_TRUE;
}

extern "C" JNIEXPORT jint JNICALL
Java_me_magnum_melonds_accessibility_SystemRegistry_nativeSystemIdForExtension(
    JNIEnv *env, jobject /*self*/, jstring ext) {
  const std::string e = FromJString(env, ext);
  const OgaSystem *sys = oga_system_for_extension(e.c_str());
  return sys ? static_cast<jint>(sys->id) : static_cast<jint>(OGA_SYS_UNKNOWN);
}

extern "C" JNIEXPORT jstring JNICALL
Java_me_magnum_melonds_accessibility_SystemRegistry_nativeSystemName(
    JNIEnv *env, jobject /*self*/, jint id) {
  const OgaSystem *sys = oga_system_by_id(static_cast<OgaSystemId>(id));
  return env->NewStringUTF((sys && sys->name) ? sys->name : "");
}

extern "C" JNIEXPORT jboolean JNICALL
Java_me_magnum_melonds_accessibility_SystemRegistry_nativeSystemRunnable(
    JNIEnv * /*env*/, jobject /*self*/, jint id) {
  const OgaSystem *sys = oga_system_by_id(static_cast<OgaSystemId>(id));
  return oga_system_is_runnable(sys) ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT jobjectArray JNICALL
Java_me_magnum_melonds_accessibility_SystemRegistry_nativeSystemExtensions(
    JNIEnv *env, jobject /*self*/, jint id) {
  jclass strClass = env->FindClass("java/lang/String");
  if (!strClass) return nullptr;
  const OgaSystem *sys = oga_system_by_id(static_cast<OgaSystemId>(id));
  std::vector<const char *> exts;
  if (sys && sys->extensions) {
    for (int i = 0; sys->extensions[i]; ++i) {
      const char *e = sys->extensions[i];
      if (e[0] == '.') ++e;
      if (e[0] != '\0') exts.push_back(e);
    }
  }
  jobjectArray out =
      env->NewObjectArray(static_cast<jsize>(exts.size()), strClass, nullptr);
  if (!out) return nullptr;
  for (jsize i = 0; i < static_cast<jsize>(exts.size()); ++i) {
    jstring js = env->NewStringUTF(exts[static_cast<size_t>(i)]);
    env->SetObjectArrayElement(out, i, js);
    env->DeleteLocalRef(js);
  }
  return out;
}

extern "C" JNIEXPORT jstring JNICALL
Java_me_magnum_melonds_accessibility_SystemRegistry_nativeUnsupportedReason(
    JNIEnv *env, jobject /*self*/, jstring path) {
  const std::string p = FromJString(env, path);
  const char *reason = oga_unsupported_reason(p.c_str());
  return env->NewStringUTF(reason ? reason : "That file cannot be played.");
}
