/* Music playback on Windows through MCI (winmm).
 *
 * Supports WAV and MP3 (and whatever else the system MCI codecs understand).
 * No extra libraries beyond winmm, which the desktop build already links.
 */
#include "audio.h"
#include <windows.h>
#include <mmsystem.h>
#include <string.h>
#include <wchar.h>
#include <wctype.h>

static bool g_open;

static void to_wide(const char* text, wchar_t* out, int capacity) {
    if (capacity <= 0) return;
    MultiByteToWideChar(CP_UTF8, 0, text, -1, out, capacity);
    out[capacity - 1] = L'\0';
}

static bool has_wav_extension(const wchar_t* path) {
    const wchar_t* dot = wcsrchr(path, L'.');
    return dot && _wcsicmp(dot, L".wav") == 0;
}

static void mci_close(void) {
    if (!g_open) return;
    mciSendStringW(L"stop iskra_music", NULL, 0, NULL);
    mciSendStringW(L"close iskra_music", NULL, 0, NULL);
    g_open = false;
}

static bool bi_music_play(VM* vm, int argc, Value* args, Value* out) {
    if (argc < 1 || argc > 2) return isk_vm_runtime_error(vm, "music.play() expects 1..2 arguments");
    if (!(args[0].type == VAL_OBJ && args[0].as.obj->type == OBJ_STRING))
        return isk_vm_runtime_error(vm, "music.play() expects a file path");
    bool loop = false;
    if (argc == 2) loop = isk_is_truthy(args[1]);

    wchar_t path[2048];
    to_wide(ISK_AS_STRING(args[0])->chars, path, 2048);

    mci_close();
    wchar_t command[4096];
    const wchar_t* type = has_wav_extension(path) ? L"waveaudio" : L"mpegvideo";
    swprintf(command, 4096, L"open \"%ls\" type %ls alias iskra_music", path, type);
    MCIERROR error = mciSendStringW(command, NULL, 0, NULL);
    if (error != 0) {
        swprintf(command, 4096, L"open \"%ls\" alias iskra_music", path);
        error = mciSendStringW(command, NULL, 0, NULL);
    }
    if (error != 0) {
        *out = ISK_BOOL(false);
        return true;
    }
    g_open = true;
    error = mciSendStringW(loop ? L"play iskra_music repeat" : L"play iskra_music",
                           NULL, 0, NULL);
    if (error != 0) {
        mci_close();
        *out = ISK_BOOL(false);
        return true;
    }
    *out = ISK_BOOL(true);
    return true;
}

static bool bi_music_stop(VM* vm, int argc, Value* args, Value* out) {
    (void)vm; (void)argc; (void)args;
    mci_close();
    *out = ISK_NIL;
    return true;
}

static bool bi_music_pause(VM* vm, int argc, Value* args, Value* out) {
    (void)vm; (void)argc; (void)args;
    if (g_open) mciSendStringW(L"pause iskra_music", NULL, 0, NULL);
    *out = ISK_NIL;
    return true;
}

static bool bi_music_resume(VM* vm, int argc, Value* args, Value* out) {
    (void)vm; (void)argc; (void)args;
    if (g_open) mciSendStringW(L"resume iskra_music", NULL, 0, NULL);
    *out = ISK_NIL;
    return true;
}

static bool bi_music_playing(VM* vm, int argc, Value* args, Value* out) {
    (void)vm; (void)argc; (void)args;
    if (!g_open) { *out = ISK_BOOL(false); return true; }
    wchar_t mode[64] = L"";
    mciSendStringW(L"status iskra_music mode", mode, 64, NULL);
    *out = ISK_BOOL(_wcsicmp(mode, L"playing") == 0);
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
    if (g_open) {
        wchar_t command[128];
        swprintf(command, 128, L"setaudio iskra_music volume to %d", (int)(value * 1000.0));
        mciSendStringW(command, NULL, 0, NULL);
    }
    *out = ISK_NIL;
    return true;
}

static bool music_time(VM* vm, int argc, Value* args, Value* out, const wchar_t* what) {
    (void)vm; (void)argc; (void)args;
    if (!g_open) { *out = ISK_FLOAT(0.0); return true; }
    wchar_t command[128];
    swprintf(command, 128, L"status iskra_music %ls", what);
    wchar_t value[64] = L"0";
    mciSendStringW(command, value, 64, NULL);
    *out = ISK_FLOAT((double)_wtoi(value) / 1000.0);
    return true;
}

static bool bi_music_position(VM* vm, int argc, Value* args, Value* out) {
    return music_time(vm, argc, args, out, L"position");
}

static bool bi_music_length(VM* vm, int argc, Value* args, Value* out) {
    return music_time(vm, argc, args, out, L"length");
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
