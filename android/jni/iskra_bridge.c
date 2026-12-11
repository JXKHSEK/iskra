/* JNI bridge: runs Iskra source from the Android UI.
 *
 * stdout/stderr are redirected to a file in the app cache directory so the
 * Java side can display the same text a desktop console would show.
 *
 * The interpreter VM is allocated on the heap: `sizeof(VM)` is about one
 * megabyte (the value stack), and Android worker threads only get a small
 * native stack. Putting it on the JNI thread's stack crashes with SIGSEGV.
 */
#include <jni.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>

#include <android/log.h>
#include <android/native_window_jni.h>

#include "value.h"
#include "api.h"
#include "gfx_android.h"

#ifdef ISKRA_HAVE_RUST
extern const char* iskra_rust_version(void);
#endif

static void release_chars(JNIEnv* env, jstring string, const char* chars) {
    if (chars != NULL) (*env)->ReleaseStringUTFChars(env, string, chars);
}

static void clear_exception(JNIEnv* env) {
    if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);
}

/* Convert UTF-8 to a Java string without NewStringUTF().
 *
 * NewStringUTF() expects "modified UTF-8": four-byte sequences and raw NUL
 * bytes are not allowed and make CheckJNI abort the process. Iskra output may
 * contain any bytes, so decode explicitly and replace bad bytes with U+FFFD. */
static jstring new_utf8_string(JNIEnv* env, const char* text) {
    if (text == NULL) text = "";

    size_t bytes = strlen(text);
    size_t capacity = bytes * 2 + 2;
    jchar* units = (jchar*)malloc(capacity * sizeof(jchar));
    if (units == NULL) {
        return (*env)->NewStringUTF(env, "[out of memory]");
    }

    size_t count = 0;
    size_t i = 0;
    while (i < bytes && count + 2 <= capacity) {
        unsigned char first = (unsigned char)text[i];
        uint32_t code = 0xFFFD;
        size_t extra = 0;

        if (first < 0x80) {
            code = first;
        } else if ((first & 0xE0) == 0xC0 &&
                   i + 1 < bytes &&
                   ((unsigned char)text[i + 1] & 0xC0) == 0x80) {
            code = ((uint32_t)(first & 0x1F) << 6) |
                   (uint32_t)((unsigned char)text[i + 1] & 0x3F);
            extra = 1;
        } else if ((first & 0xF0) == 0xE0 &&
                   i + 2 < bytes &&
                   ((unsigned char)text[i + 1] & 0xC0) == 0x80 &&
                   ((unsigned char)text[i + 2] & 0xC0) == 0x80) {
            code = ((uint32_t)(first & 0x0F) << 12) |
                   ((uint32_t)((unsigned char)text[i + 1] & 0x3F) << 6) |
                   (uint32_t)((unsigned char)text[i + 2] & 0x3F);
            extra = 2;
        } else if ((first & 0xF8) == 0xF0 &&
                   i + 3 < bytes &&
                   ((unsigned char)text[i + 1] & 0xC0) == 0x80 &&
                   ((unsigned char)text[i + 2] & 0xC0) == 0x80 &&
                   ((unsigned char)text[i + 3] & 0xC0) == 0x80) {
            code = ((uint32_t)(first & 0x07) << 18) |
                   ((uint32_t)((unsigned char)text[i + 1] & 0x3F) << 12) |
                   ((uint32_t)((unsigned char)text[i + 2] & 0x3F) << 6) |
                   (uint32_t)((unsigned char)text[i + 3] & 0x3F);
            extra = 3;
        }

        i += extra + 1;
        if (code == 0 || code > 0x10FFFF) code = 0xFFFD;

        if (code <= 0xFFFF) {
            units[count++] = (jchar)code;
        } else {
            code -= 0x10000;
            units[count++] = (jchar)(0xD800 + ((code >> 10) & 0x3FF));
            units[count++] = (jchar)(0xDC00 + (code & 0x3FF));
        }
    }

    jstring result = (*env)->NewString(env, units, (jsize)count);
    free(units);
    return result;
}

static char* read_all(const char* path) {
    FILE* f = fopen(path, "rb");
    if (!f) return NULL;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return NULL; }
    long size = ftell(f);
    if (size < 0) { fclose(f); return NULL; }
    if (size > 8 * 1024 * 1024) size = 8 * 1024 * 1024; /* keep UI memory bounded */
    fseek(f, 0, SEEK_SET);
    char* data = (char*)malloc((size_t)size + 1);
    if (!data) { fclose(f); return NULL; }
    size_t got = fread(data, 1, (size_t)size, f);
    fclose(f);
    data[got] = '\0';
    return data;
}

static char* concat_status(char* text, int status) {
    char tail[64];
    snprintf(tail, sizeof(tail), "\n[exit code: %d]\n", status);
    size_t a = text ? strlen(text) : 0;
    size_t b = strlen(tail);
    char* out = (char*)malloc(a + b + 1);
    if (!out) { free(text); return NULL; }
    if (text) memcpy(out, text, a);
    memcpy(out + a, tail, b + 1);
    free(text);
    return out;
}

static bool android_exit(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    int64_t code = 0;
    if (argc > 0 && args[0].type == VAL_INT) code = ISK_AS_INT(args[0]);
    printf("\n[exit(%lld) ignored on Android]\n", (long long)code);
    fflush(stdout);
    *out = ISK_NIL;
    return true;
}

JNIEXPORT void JNICALL
Java_com_iskra_app_MainActivity_nativeSurface(JNIEnv* env, jobject thiz,
                                              jobject jsurface, jint width, jint height) {
    (void)thiz;
    ANativeWindow* window = NULL;
    if (jsurface != NULL) window = ANativeWindow_fromSurface(env, jsurface);
    isk_android_gfx_surface(window, (int)width, (int)height);
    if (window != NULL) ANativeWindow_release(window);
}

JNIEXPORT void JNICALL
Java_com_iskra_app_MainActivity_nativeSurfaceDestroyed(JNIEnv* env, jobject thiz) {
    (void)env; (void)thiz;
    isk_android_gfx_surface(NULL, 0, 0);
}

JNIEXPORT void JNICALL
Java_com_iskra_app_MainActivity_nativeResize(JNIEnv* env, jobject thiz,
                                             jint width, jint height) {
    (void)env; (void)thiz;
    isk_android_gfx_resize((int)width, (int)height);
}

JNIEXPORT void JNICALL
Java_com_iskra_app_MainActivity_nativeTouch(JNIEnv* env, jobject thiz,
                                            jint x, jint y, jint down) {
    (void)env; (void)thiz;
    isk_android_gfx_touch((int)x, (int)y, (int)down);
}

JNIEXPORT void JNICALL
Java_com_iskra_app_MainActivity_nativeStop(JNIEnv* env, jobject thiz) {
    (void)env; (void)thiz;
    isk_android_gfx_stop();
}

JNIEXPORT jstring JNICALL
Java_com_iskra_app_MainActivity_nativeRun(JNIEnv* env, jobject thiz,
                                          jstring jsource, jstring jname, jstring jcache) {
    (void)thiz;
    const char* source = (*env)->GetStringUTFChars(env, jsource, NULL);
    const char* name = (*env)->GetStringUTFChars(env, jname, NULL);
    const char* cache = (*env)->GetStringUTFChars(env, jcache, NULL);
    if (!source || !name || !cache) {
        release_chars(env, jsource, source);
        release_chars(env, jname, name);
        release_chars(env, jcache, cache);
        clear_exception(env);
        return new_utf8_string(env, "[error] out of memory\n");
    }

    char log_path[2048];
    snprintf(log_path, sizeof(log_path), "%s/iskra_run.txt", cache);

    /* Keep a real script path in the cache so imports resolve relative to it. */
    char script_path[2048];
    snprintf(script_path, sizeof(script_path), "%s/main.isk", cache);
    FILE* script_file = fopen(script_path, "wb");
    if (script_file) {
        fwrite(source, 1, strlen(source), script_file);
        fclose(script_file);
    }

    char previous_cwd[2048];
    bool have_cwd = getcwd(previous_cwd, sizeof(previous_cwd)) != NULL;
    chdir(cache);

#ifdef ISKRA_HAVE_RUST
    __android_log_print(ANDROID_LOG_INFO, "Iskra", "native core + Rust bridge %s",
                        iskra_rust_version());
#endif

    fflush(stdout);
    fflush(stderr);
    int saved_out = dup(STDOUT_FILENO);
    int saved_err = dup(STDERR_FILENO);
    int fd = open(log_path, O_CREAT | O_TRUNC | O_WRONLY, 0600);
    if (fd >= 0) {
        dup2(fd, STDOUT_FILENO);
        dup2(fd, STDERR_FILENO);
        close(fd);
    }

    int status = 1;
    VM* vm = (VM*)malloc(sizeof(VM));
    if (vm != NULL) {
        isk_vm_init(vm);
        vm->gc_enabled = false;
        ObjList* arg_list = isk_list_new(vm);
        isk_vm_push(vm, ISK_OBJ(arg_list));
        isk_define_global(vm, "args", ISK_OBJ(arg_list));
        isk_vm_pop(vm);
        isk_define_native(vm, "exit", android_exit, -1);
        vm->gc_enabled = true;

        status = isk_run_source(vm, source, script_path, false);
        fflush(stdout);
        fflush(stderr);
        isk_android_gfx_shutdown();
        isk_vm_free(vm);
        free(vm);
    } else {
        printf("[error] cannot allocate interpreter memory\n");
        fflush(stdout);
    }

    if (have_cwd) chdir(previous_cwd);

    if (saved_out >= 0) { dup2(saved_out, STDOUT_FILENO); close(saved_out); }
    if (saved_err >= 0) { dup2(saved_err, STDERR_FILENO); close(saved_err); }

    char* text = read_all(log_path);
    if (!text) {
        text = (char*)malloc(64);
        if (text) snprintf(text, 64, "[no output captured]\n");
    }
    text = concat_status(text, status);

    release_chars(env, jsource, source);
    release_chars(env, jname, name);
    release_chars(env, jcache, cache);

    jstring result = new_utf8_string(env, text ? text : "");
    free(text);
    return result;
}
