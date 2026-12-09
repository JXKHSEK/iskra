/* JNI bridge for the JVM and Kotlin bindings.
 *
 * Class: org.iskra.IskraNative
 * Library: iskra_jvm (Windows: iskra_jvm.dll, Linux/Android: libiskra_jvm.so)
 *
 * Values cross the boundary as plain Java objects:
 *   nil -> null, bool -> Boolean, int -> Long, float -> Double,
 *   string -> String, list -> ArrayList, map -> LinkedHashMap.
 */

#include <jni.h>
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "value.h"
#include "api.h"
#include "embed.h"

/* The VM is about 1 MB (value stack), so always keep it on the heap. */
#define VM_FROM_HANDLE(h) ((VM*)(intptr_t)(h))

static void clear_exception(JNIEnv* env) {
    if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);
}

/* UTF-8 -> Java string without NewStringUTF: that function rejects four-byte
 * sequences and embedded NUL bytes, which Iskra strings may contain. */
static jstring new_utf8_string(JNIEnv* env, const char* text, int length) {
    if (text == NULL) return NULL;
    if (length < 0) length = (int)strlen(text);

    size_t capacity = (size_t)length * 2 + 2;
    jchar* units = (jchar*)malloc(capacity * sizeof(jchar));
    if (units == NULL) return NULL;

    size_t count = 0;
    size_t i = 0;
    while (i < (size_t)length && count + 2 <= capacity) {
        unsigned char first = (unsigned char)text[i];
        uint32_t code = 0xFFFD;
        size_t extra = 0;

        if (first < 0x80) {
            code = first;
        } else if ((first & 0xE0) == 0xC0 && i + 1 < (size_t)length &&
                   ((unsigned char)text[i + 1] & 0xC0) == 0x80) {
            code = ((uint32_t)(first & 0x1F) << 6) | (uint32_t)((unsigned char)text[i + 1] & 0x3F);
            extra = 1;
        } else if ((first & 0xF0) == 0xE0 && i + 2 < (size_t)length &&
                   ((unsigned char)text[i + 1] & 0xC0) == 0x80 &&
                   ((unsigned char)text[i + 2] & 0xC0) == 0x80) {
            code = ((uint32_t)(first & 0x0F) << 12) |
                   ((uint32_t)((unsigned char)text[i + 1] & 0x3F) << 6) |
                   (uint32_t)((unsigned char)text[i + 2] & 0x3F);
            extra = 2;
        } else if ((first & 0xF8) == 0xF0 && i + 3 < (size_t)length &&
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

/* Java UTF-16 -> freshly allocated UTF-8 string. */
static char* jstring_to_utf8(JNIEnv* env, jstring value, int* out_length) {
    if (value == NULL) return NULL;
    jsize length = (*env)->GetStringLength(env, value);
    const jchar* units = (*env)->GetStringChars(env, value, NULL);
    if (units == NULL) return NULL;

    char* result = (char*)malloc((size_t)length * 4 + 1);
    if (result == NULL) {
        (*env)->ReleaseStringChars(env, value, units);
        return NULL;
    }

    size_t used = 0;
    for (jsize i = 0; i < length; i++) {
        uint32_t code = units[i];
        if (code >= 0xD800 && code <= 0xDBFF && i + 1 < length &&
            units[i + 1] >= 0xDC00 && units[i + 1] <= 0xDFFF) {
            code = 0x10000 + ((code - 0xD800) << 10) + (units[i + 1] - 0xDC00);
            i++;
        }
        if (code < 0x80) {
            result[used++] = (char)code;
        } else if (code < 0x800) {
            result[used++] = (char)(0xC0 | (code >> 6));
            result[used++] = (char)(0x80 | (code & 0x3F));
        } else if (code < 0x10000) {
            result[used++] = (char)(0xE0 | (code >> 12));
            result[used++] = (char)(0x80 | ((code >> 6) & 0x3F));
            result[used++] = (char)(0x80 | (code & 0x3F));
        } else {
            result[used++] = (char)(0xF0 | (code >> 18));
            result[used++] = (char)(0x80 | ((code >> 12) & 0x3F));
            result[used++] = (char)(0x80 | ((code >> 6) & 0x3F));
            result[used++] = (char)(0x80 | (code & 0x3F));
        }
    }
    result[used] = '\0';
    if (out_length) *out_length = (int)used;
    (*env)->ReleaseStringChars(env, value, units);
    return result;
}

static jobject box_boolean(JNIEnv* env, jboolean value) {
    jclass cls = (*env)->FindClass(env, "java/lang/Boolean");
    jmethodID method = (*env)->GetStaticMethodID(env, cls, "valueOf", "(Z)Ljava/lang/Boolean;");
    return (*env)->CallStaticObjectMethod(env, cls, method, value);
}

static jobject box_long(JNIEnv* env, jlong value) {
    jclass cls = (*env)->FindClass(env, "java/lang/Long");
    jmethodID method = (*env)->GetStaticMethodID(env, cls, "valueOf", "(J)Ljava/lang/Long;");
    return (*env)->CallStaticObjectMethod(env, cls, method, value);
}

static jobject box_double(JNIEnv* env, jdouble value) {
    jclass cls = (*env)->FindClass(env, "java/lang/Double");
    jmethodID method = (*env)->GetStaticMethodID(env, cls, "valueOf", "(D)Ljava/lang/Double;");
    return (*env)->CallStaticObjectMethod(env, cls, method, value);
}

static jobject to_java(JNIEnv* env, Value value) {
    switch (value.type) {
        case VAL_NIL: return NULL;
        case VAL_BOOL: return box_boolean(env, value.as.boolean ? JNI_TRUE : JNI_FALSE);
        case VAL_INT: return box_long(env, (jlong)value.as.integer);
        case VAL_FLOAT: return box_double(env, (jdouble)value.as.floating);
        case VAL_OBJ: break;
    }

    Obj* obj = value.as.obj;
    switch (obj->type) {
        case OBJ_STRING: {
            ObjString* text = (ObjString*)obj;
            return new_utf8_string(env, text->chars, text->length);
        }
        case OBJ_LIST: {
            ObjList* list = (ObjList*)obj;
            jclass cls = (*env)->FindClass(env, "java/util/ArrayList");
            jmethodID init = (*env)->GetMethodID(env, cls, "<init>", "(I)V");
            jmethodID add = (*env)->GetMethodID(env, cls, "add", "(Ljava/lang/Object;)Z");
            jobject array = (*env)->NewObject(env, cls, init, (jint)list->count);
            for (int i = 0; i < list->count; i++) {
                jobject item = to_java(env, list->items[i]);
                (*env)->CallBooleanMethod(env, array, add, item);
                if (item) (*env)->DeleteLocalRef(env, item);
            }
            return array;
        }
        case OBJ_MAP: {
            ObjMap* map = (ObjMap*)obj;
            jclass cls = (*env)->FindClass(env, "java/util/LinkedHashMap");
            jmethodID init = (*env)->GetMethodID(env, cls, "<init>", "()V");
            jmethodID put = (*env)->GetMethodID(env, cls, "put",
                "(Ljava/lang/Object;Ljava/lang/Object;)Ljava/lang/Object;");
            jobject object = (*env)->NewObject(env, cls, init);
            for (int i = 0; i < map->count; i++) {
                MapEntry* entry = &map->entries[i];
                if (!entry->used) continue;
                jobject key = to_java(env, entry->key);
                jobject item = to_java(env, entry->value);
                jobject previous = (*env)->CallObjectMethod(env, object, put, key, item);
                if (previous) (*env)->DeleteLocalRef(env, previous);
                if (key) (*env)->DeleteLocalRef(env, key);
                if (item) (*env)->DeleteLocalRef(env, item);
            }
            return object;
        }
        default:
            return new_utf8_string(env, "<object>", -1);
    }
}

static bool is_instance(JNIEnv* env, jobject object, const char* name) {
    jclass cls = (*env)->FindClass(env, name);
    if (cls == NULL) { clear_exception(env); return false; }
    jboolean result = (*env)->IsInstanceOf(env, object, cls);
    (*env)->DeleteLocalRef(env, cls);
    return result == JNI_TRUE;
}

static bool from_java(JNIEnv* env, VM* vm, jobject object, Value* out) {
    if (object == NULL) { *out = ISK_NIL; return true; }

    if (is_instance(env, object, "java/lang/Boolean")) {
        jclass cls = (*env)->GetObjectClass(env, object);
        jmethodID method = (*env)->GetMethodID(env, cls, "booleanValue", "()Z");
        jboolean value = (*env)->CallBooleanMethod(env, object, method);
        (*env)->DeleteLocalRef(env, cls);
        *out = ISK_BOOL(value == JNI_TRUE);
        return true;
    }

    if (is_instance(env, object, "java/lang/Long") ||
        is_instance(env, object, "java/lang/Integer") ||
        is_instance(env, object, "java/lang/Short") ||
        is_instance(env, object, "java/lang/Byte")) {
        jclass cls = (*env)->GetObjectClass(env, object);
        jmethodID method = (*env)->GetMethodID(env, cls, "longValue", "()J");
        jlong value = (*env)->CallLongMethod(env, object, method);
        (*env)->DeleteLocalRef(env, cls);
        *out = ISK_INT((int64_t)value);
        return true;
    }

    if (is_instance(env, object, "java/lang/Double") ||
        is_instance(env, object, "java/lang/Float")) {
        jclass cls = (*env)->GetObjectClass(env, object);
        jmethodID method = (*env)->GetMethodID(env, cls, "doubleValue", "()D");
        jdouble value = (*env)->CallDoubleMethod(env, object, method);
        (*env)->DeleteLocalRef(env, cls);
        *out = ISK_FLOAT((double)value);
        return true;
    }

    if (is_instance(env, object, "java/lang/String")) {
        int length = 0;
        char* text = jstring_to_utf8(env, (jstring)object, &length);
        if (text == NULL) {
            return isk_vm_runtime_error(vm, "cannot read Java string");
        }
        ObjString* string = isk_string_new(vm, text, length);
        free(text);
        *out = ISK_OBJ(string);
        return true;
    }

    if (is_instance(env, object, "java/util/List")) {
        jclass cls = (*env)->FindClass(env, "java/util/List");
        jmethodID size = (*env)->GetMethodID(env, cls, "size", "()I");
        jmethodID get = (*env)->GetMethodID(env, cls, "get", "(I)Ljava/lang/Object;");
        jint count = (*env)->CallIntMethod(env, object, size);
        ObjList* list = isk_list_new(vm);
        Value list_value = ISK_OBJ(list);
        isk_vm_push(vm, list_value);
        for (jint i = 0; i < count; i++) {
            jobject item = (*env)->CallObjectMethod(env, object, get, i);
            Value converted;
            bool ok = from_java(env, vm, item, &converted);
            if (item) (*env)->DeleteLocalRef(env, item);
            if (!ok) { isk_vm_pop(vm); (*env)->DeleteLocalRef(env, cls); return false; }
            isk_vm_push(vm, converted);
            isk_list_push(vm, list, converted);
            isk_vm_pop(vm);
        }
        isk_vm_pop(vm);
        (*env)->DeleteLocalRef(env, cls);
        *out = list_value;
        return true;
    }

    if (is_instance(env, object, "java/util/Map")) {
        jclass map_cls = (*env)->FindClass(env, "java/util/Map");
        jmethodID entry_set = (*env)->GetMethodID(env, map_cls, "entrySet", "()Ljava/util/Set;");
        jobject set = (*env)->CallObjectMethod(env, object, entry_set);

        jclass set_cls = (*env)->FindClass(env, "java/util/Set");
        jmethodID iterator = (*env)->GetMethodID(env, set_cls, "iterator", "()Ljava/util/Iterator;");
        jobject it = (*env)->CallObjectMethod(env, set, iterator);

        jclass iter_cls = (*env)->FindClass(env, "java/util/Iterator");
        jmethodID has_next = (*env)->GetMethodID(env, iter_cls, "hasNext", "()Z");
        jmethodID next = (*env)->GetMethodID(env, iter_cls, "next", "()Ljava/lang/Object;");

        jclass entry_cls = (*env)->FindClass(env, "java/util/Map$Entry");
        jmethodID get_key = (*env)->GetMethodID(env, entry_cls, "getKey", "()Ljava/lang/Object;");
        jmethodID get_value = (*env)->GetMethodID(env, entry_cls, "getValue", "()Ljava/lang/Object;");

        ObjMap* map = isk_map_new(vm);
        Value map_value = ISK_OBJ(map);
        isk_vm_push(vm, map_value);

        bool ok = true;
        while ((*env)->CallBooleanMethod(env, it, has_next) == JNI_TRUE) {
            jobject entry = (*env)->CallObjectMethod(env, it, next);
            jobject key = (*env)->CallObjectMethod(env, entry, get_key);
            jobject item = (*env)->CallObjectMethod(env, entry, get_value);
            Value key_value, item_value;
            ok = from_java(env, vm, key, &key_value) &&
                 from_java(env, vm, item, &item_value);
            if (key) (*env)->DeleteLocalRef(env, key);
            if (item) (*env)->DeleteLocalRef(env, item);
            if (entry) (*env)->DeleteLocalRef(env, entry);
            if (!ok) break;
            isk_vm_push(vm, key_value);
            isk_vm_push(vm, item_value);
            ok = isk_map_set(vm, map, key_value, item_value);
            isk_vm_pop(vm);
            isk_vm_pop(vm);
            if (!ok) {
                isk_vm_runtime_error(vm, "map keys must be nil, bool, int, float or string");
                break;
            }
        }

        isk_vm_pop(vm);
        (*env)->DeleteLocalRef(env, map_cls);
        (*env)->DeleteLocalRef(env, set_cls);
        (*env)->DeleteLocalRef(env, iter_cls);
        (*env)->DeleteLocalRef(env, entry_cls);
        if (set) (*env)->DeleteLocalRef(env, set);
        if (it) (*env)->DeleteLocalRef(env, it);
        if (!ok) return false;
        *out = map_value;
        return true;
    }

    /* Fallback: call toString() and pass it as an Iskra string. */
    jclass cls = (*env)->GetObjectClass(env, object);
    jmethodID to_string = (*env)->GetMethodID(env, cls, "toString", "()Ljava/lang/String;");
    jobject text_object = (*env)->CallObjectMethod(env, object, to_string);
    if (text_object == NULL) {
        (*env)->DeleteLocalRef(env, cls);
        return isk_vm_runtime_error(vm, "cannot convert Java value to Iskra");
    }
    int length = 0;
    char* text = jstring_to_utf8(env, (jstring)text_object, &length);
    ObjString* string = text ? isk_string_new(vm, text, length) : NULL;
    free(text);
    (*env)->DeleteLocalRef(env, text_object);
    (*env)->DeleteLocalRef(env, cls);
    if (string == NULL) return isk_vm_runtime_error(vm, "cannot read Java string");
    *out = ISK_OBJ(string);
    return true;
}

static bool jvm_exit(VM* vm, int argc, Value* args, Value* out) {
    (void)argc; (void)args; (void)out;
    return isk_vm_runtime_error(vm, "exit() is not allowed when Iskra is embedded in the JVM");
}

static void reset_error(VM* vm) {
    vm->has_error = false;
    vm->error[0] = '\0';
}

JNIEXPORT jlong JNICALL Java_org_iskra_IskraNative_create(JNIEnv* env, jclass cls) {
    (void)env; (void)cls;
    VM* vm = (VM*)malloc(sizeof(VM));
    if (vm == NULL) return 0;
    isk_vm_init(vm);
    vm->gc_enabled = false;
    ObjList* arguments = isk_list_new(vm);
    isk_define_global(vm, "args", ISK_OBJ(arguments));
    isk_define_native(vm, "exit", jvm_exit, -1);
    vm->gc_enabled = true;
    return (jlong)(intptr_t)vm;
}

JNIEXPORT void JNICALL Java_org_iskra_IskraNative_destroy(JNIEnv* env, jclass cls, jlong handle) {
    (void)env; (void)cls;
    VM* vm = VM_FROM_HANDLE(handle);
    if (vm == NULL) return;
    isk_vm_free(vm);
    free(vm);
}

JNIEXPORT jint JNICALL Java_org_iskra_IskraNative_run(JNIEnv* env, jclass cls,
                                                      jlong handle, jstring jsource, jstring jname) {
    (void)cls;
    VM* vm = VM_FROM_HANDLE(handle);
    if (vm == NULL) return 1;
    int source_length = 0;
    char* source = jstring_to_utf8(env, jsource, &source_length);
    char* name = jstring_to_utf8(env, jname, NULL);
    if (source == NULL) {
        free(name);
        return 1;
    }
    bool owned_name = name != NULL;
    if (name == NULL) name = (char*)"<jvm>";
    reset_error(vm);
    int status = isk_run_source(vm, source, name, false);
    free(source);
    if (owned_name) free(name);
    return status;
}

JNIEXPORT jobject JNICALL Java_org_iskra_IskraNative_eval(JNIEnv* env, jclass cls,
                                                          jlong handle, jstring jexpression) {
    (void)cls;
    VM* vm = VM_FROM_HANDLE(handle);
    if (vm == NULL) return NULL;
    char* expression = jstring_to_utf8(env, jexpression, NULL);
    if (expression == NULL) return NULL;
    reset_error(vm);
    Value result;
    bool ok = isk_embed_eval(vm, expression, &result);
    free(expression);
    if (!ok) return NULL;
    return to_java(env, result);
}

JNIEXPORT jobject JNICALL Java_org_iskra_IskraNative_get(JNIEnv* env, jclass cls,
                                                         jlong handle, jstring jname) {
    (void)cls;
    VM* vm = VM_FROM_HANDLE(handle);
    if (vm == NULL) return NULL;
    char* name = jstring_to_utf8(env, jname, NULL);
    if (name == NULL) return NULL;
    reset_error(vm);
    Value value;
    bool found = isk_vm_get_global(vm, name, &value);
    free(name);
    if (!found) return NULL;
    return to_java(env, value);
}

JNIEXPORT void JNICALL Java_org_iskra_IskraNative_set(JNIEnv* env, jclass cls,
                                                      jlong handle, jstring jname, jobject jvalue) {
    (void)cls;
    VM* vm = VM_FROM_HANDLE(handle);
    if (vm == NULL) return;
    char* name = jstring_to_utf8(env, jname, NULL);
    if (name == NULL) return;
    reset_error(vm);
    Value value;
    if (from_java(env, vm, jvalue, &value)) {
        isk_define_global(vm, name, value);
    }
    free(name);
}

JNIEXPORT jobject JNICALL Java_org_iskra_IskraNative_call(JNIEnv* env, jclass cls,
                                                          jlong handle, jstring jname,
                                                          jobjectArray jargs) {
    (void)cls;
    VM* vm = VM_FROM_HANDLE(handle);
    if (vm == NULL) return NULL;
    char* name = jstring_to_utf8(env, jname, NULL);
    if (name == NULL) return NULL;

    jsize count = jargs ? (*env)->GetArrayLength(env, jargs) : 0;
    reset_error(vm);
    Value* args = count > 0 ? (Value*)malloc(sizeof(Value) * (size_t)count) : NULL;
    bool ok = true;
    for (jsize i = 0; i < count; i++) {
        jobject item = (*env)->GetObjectArrayElement(env, jargs, i);
        ok = from_java(env, vm, item, &args[i]);
        if (item) (*env)->DeleteLocalRef(env, item);
        if (!ok) break;
        isk_vm_push(vm, args[i]);
    }

    Value result;
    if (ok) ok = isk_embed_call(vm, name, args, (int)count, &result);
    free(args);
    free(name);
    if (!ok) return NULL;
    return to_java(env, result);
}

JNIEXPORT jstring JNICALL Java_org_iskra_IskraNative_lastError(JNIEnv* env, jclass cls,
                                                               jlong handle) {
    (void)cls;
    VM* vm = VM_FROM_HANDLE(handle);
    if (vm == NULL) return new_utf8_string(env, "invalid VM handle", -1);
    return new_utf8_string(env, vm->error, -1);
}

JNIEXPORT jboolean JNICALL Java_org_iskra_IskraNative_loadPlugin(JNIEnv* env, jclass cls,
                                                                 jlong handle, jstring jpath) {
    (void)cls;
    VM* vm = VM_FROM_HANDLE(handle);
    if (vm == NULL) return JNI_FALSE;
    char* path = jstring_to_utf8(env, jpath, NULL);
    if (path == NULL) return JNI_FALSE;
    reset_error(vm);
    Value path_value = ISK_OBJ(isk_string_new(vm, path, (int)strlen(path)));
    Value result;
    bool ok = isk_embed_call(vm, "load_plugin", &path_value, 1, &result);
    free(path);
    return (ok && result.type == VAL_INT && result.as.integer == 0) ? JNI_TRUE : JNI_FALSE;
}
