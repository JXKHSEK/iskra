/* Music playback on Android through android.media.MediaPlayer.
 *
 * The Java helper class com.iskra.app.Audio owns the MediaPlayer instance.
 * This file is loaded by the JVM (JNI_OnLoad), caches the class, and forwards
 * Iskra's `music` calls to it.
 */
#include "audio.h"
#include <jni.h>
#include <string.h>
#include <android/log.h>

static JavaVM* g_jvm;
static jclass g_audio_class;

JNIEXPORT jint JNICALL JNI_OnLoad(JavaVM* vm, void* reserved) {
    (void)reserved;
    g_jvm = vm;
    JNIEnv* env = NULL;
    if ((*vm)->GetEnv(vm, (void**)&env, JNI_VERSION_1_6) != JNI_OK) return JNI_VERSION_1_6;
    jclass local = (*env)->FindClass(env, "com/iskra/app/Audio");
    if (local) {
        g_audio_class = (jclass)(*env)->NewGlobalRef(env, local);
        (*env)->DeleteLocalRef(env, local);
    } else {
        (*env)->ExceptionClear(env);
        __android_log_print(ANDROID_LOG_WARN, "Iskra", "Audio class not found");
    }
    return JNI_VERSION_1_6;
}

static JNIEnv* get_env(bool* attached) {
    *attached = false;
    if (!g_jvm) return NULL;
    JNIEnv* env = NULL;
    jint result = (*g_jvm)->GetEnv(g_jvm, (void**)&env, JNI_VERSION_1_6);
    if (result == JNI_EDETACHED) {
        if ((*g_jvm)->AttachCurrentThread(g_jvm, &env, NULL) != JNI_OK) return NULL;
        *attached = true;
    }
    return env;
}

static bool call_play(const char* path, bool loop) {
    bool attached = false;
    JNIEnv* env = get_env(&attached);
    if (!env || !g_audio_class) return false;
    jmethodID method = (*env)->GetStaticMethodID(env, g_audio_class, "play",
                                                 "(Ljava/lang/String;Z)V");
    if (!method) { (*env)->ExceptionClear(env); if (attached) (*g_jvm)->DetachCurrentThread(g_jvm); return false; }
    jstring text = (*env)->NewStringUTF(env, path);
    (*env)->CallStaticVoidMethod(env, g_audio_class, method, text, loop ? JNI_TRUE : JNI_FALSE);
    (*env)->DeleteLocalRef(env, text);
    bool ok = !(*env)->ExceptionCheck(env);
    if (!ok) (*env)->ExceptionClear(env);
    if (attached) (*g_jvm)->DetachCurrentThread(g_jvm);
    return ok;
}

static void call_void(const char* name) {
    bool attached = false;
    JNIEnv* env = get_env(&attached);
    if (!env || !g_audio_class) return;
    jmethodID method = (*env)->GetStaticMethodID(env, g_audio_class, name, "()V");
    if (method) (*env)->CallStaticVoidMethod(env, g_audio_class, method);
    if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);
    if (attached) (*g_jvm)->DetachCurrentThread(g_jvm);
}

static bool call_bool(const char* name) {
    bool attached = false;
    JNIEnv* env = get_env(&attached);
    if (!env || !g_audio_class) return false;
    bool result = false;
    jmethodID method = (*env)->GetStaticMethodID(env, g_audio_class, name, "()Z");
    if (method) result = (*env)->CallStaticBooleanMethod(env, g_audio_class, method) == JNI_TRUE;
    if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);
    if (attached) (*g_jvm)->DetachCurrentThread(g_jvm);
    return result;
}

static double call_float(const char* name) {
    bool attached = false;
    JNIEnv* env = get_env(&attached);
    if (!env || !g_audio_class) return 0.0;
    double result = 0.0;
    jmethodID method = (*env)->GetStaticMethodID(env, g_audio_class, name, "()F");
    if (method) result = (double)(*env)->CallStaticFloatMethod(env, g_audio_class, method);
    if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);
    if (attached) (*g_jvm)->DetachCurrentThread(g_jvm);
    return result;
}

static bool bi_music_play(VM* vm, int argc, Value* args, Value* out) {
    if (argc < 1 || argc > 2) return isk_vm_runtime_error(vm, "music.play() expects 1..2 arguments");
    if (!(args[0].type == VAL_OBJ && args[0].as.obj->type == OBJ_STRING))
        return isk_vm_runtime_error(vm, "music.play() expects a file path");
    bool loop = argc == 2 && isk_is_truthy(args[1]);
    *out = ISK_BOOL(call_play(ISK_AS_STRING(args[0])->chars, loop));
    return true;
}

static bool bi_music_stop(VM* vm, int argc, Value* args, Value* out) {
    (void)vm; (void)argc; (void)args;
    call_void("stop");
    *out = ISK_NIL;
    return true;
}

static bool bi_music_pause(VM* vm, int argc, Value* args, Value* out) {
    (void)vm; (void)argc; (void)args;
    call_void("pause");
    *out = ISK_NIL;
    return true;
}

static bool bi_music_resume(VM* vm, int argc, Value* args, Value* out) {
    (void)vm; (void)argc; (void)args;
    call_void("resume");
    *out = ISK_NIL;
    return true;
}

static bool bi_music_playing(VM* vm, int argc, Value* args, Value* out) {
    (void)vm; (void)argc; (void)args;
    *out = ISK_BOOL(call_bool("isPlaying"));
    return true;
}

static bool bi_music_volume(VM* vm, int argc, Value* args, Value* out) {
    if (argc != 1) return isk_vm_runtime_error(vm, "music.volume() expects 1 argument");
    double value = 0.0;
    if (args[0].type == VAL_INT) value = (double)ISK_AS_INT(args[0]);
    else if (args[0].type == VAL_FLOAT) value = ISK_AS_FLOAT(args[0]);
    else return isk_vm_runtime_error(vm, "music.volume() expects a number 0..1");
    if (value < 0.0) value = 0.0;
    if (value > 1.0) value = 1.0;

    bool attached = false;
    JNIEnv* env = get_env(&attached);
    if (env && g_audio_class) {
        jmethodID method = (*env)->GetStaticMethodID(env, g_audio_class, "setVolume", "(F)V");
        if (method) (*env)->CallStaticVoidMethod(env, g_audio_class, method, (jfloat)value);
        if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);
    }
    if (attached) (*g_jvm)->DetachCurrentThread(g_jvm);
    *out = ISK_NIL;
    return true;
}

static bool bi_music_position(VM* vm, int argc, Value* args, Value* out) {
    (void)vm; (void)argc; (void)args;
    *out = ISK_FLOAT(call_float("position"));
    return true;
}

static bool bi_music_length(VM* vm, int argc, Value* args, Value* out) {
    (void)vm; (void)argc; (void)args;
    *out = ISK_FLOAT(call_float("length"));
    return true;
}

static void add_music(VM* vm, ObjMap* map, const char* name, NativeFn fn, int arity) {
    ObjString* key = isk_string_new(vm, name, (int)strlen(name));
    ObjNative* native = isk_native_new(vm, name, fn, arity);
    isk_vm_push(vm, ISK_OBJ(key));
    isk_vm_push(vm, ISK_OBJ(native));
    isk_map_set(vm, map, ISK_OBJ(key), ISK_OBJ(native));
    isk_vm_pop(vm);
    isk_vm_pop(vm);
}

void isk_install_audio(VM* vm) {
    ObjMap* map = isk_map_new(vm);
    isk_vm_push(vm, ISK_OBJ(map));
    add_music(vm, map, "play", bi_music_play, -1);
    add_music(vm, map, "stop", bi_music_stop, 0);
    add_music(vm, map, "pause", bi_music_pause, 0);
    add_music(vm, map, "resume", bi_music_resume, 0);
    add_music(vm, map, "playing", bi_music_playing, 0);
    add_music(vm, map, "volume", bi_music_volume, 1);
    add_music(vm, map, "position", bi_music_position, 0);
    add_music(vm, map, "length", bi_music_length, 0);
    isk_define_global(vm, "music", ISK_OBJ(map));
    isk_vm_pop(vm);
}
