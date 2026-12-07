#include "value.h"
#include <stdlib.h>
#include <string.h>

#ifdef ISKRA_HAVE_RUST

/* ---- Rust ABI ---- */

extern const char* iskra_rust_version(void);
extern int64_t iskra_rust_sum(int64_t a, int64_t b);

typedef uint64_t (*RustHashFn)(const unsigned char* data, size_t length);
typedef uint64_t (*RustU64Fn)(uint64_t value);
typedef uint32_t (*RustU32Fn)(uint64_t value);
typedef int64_t (*RustI64Fn)(int64_t a, int64_t b);
typedef int64_t (*RustStrFn)(const unsigned char* data, size_t length,
                             unsigned char* output, size_t capacity);

extern uint64_t iskra_rust_hash(const unsigned char* data, size_t length);
extern uint32_t iskra_rust_crc32(const unsigned char* data, size_t length);
extern uint64_t iskra_rust_djb2(const unsigned char* data, size_t length);
extern uint64_t iskra_rust_sdbm(const unsigned char* data, size_t length);

extern int64_t iskra_rust_gcd(int64_t a, int64_t b);
extern int64_t iskra_rust_lcm(int64_t a, int64_t b);
extern uint64_t iskra_rust_factorial(uint64_t n);
extern uint64_t iskra_rust_fib(uint64_t n);
extern int32_t iskra_rust_is_prime(uint64_t n);
extern uint32_t iskra_rust_popcount(uint64_t value);
extern uint32_t iskra_rust_clz(uint64_t value);
extern uint32_t iskra_rust_ctz(uint64_t value);
extern uint64_t iskra_rust_next_pow2(uint64_t value);
extern int64_t iskra_rust_mulmod(int64_t a, int64_t b, int64_t modulus);
extern int64_t iskra_rust_powmod(int64_t base, uint64_t exponent, int64_t modulus);

extern int64_t iskra_rust_reverse(const unsigned char* data, size_t length,
                                  unsigned char* output, size_t capacity);
extern int64_t iskra_rust_upper(const unsigned char* data, size_t length,
                                unsigned char* output, size_t capacity);
extern int64_t iskra_rust_lower(const unsigned char* data, size_t length,
                                unsigned char* output, size_t capacity);
extern int64_t iskra_rust_trim(const unsigned char* data, size_t length,
                               unsigned char* output, size_t capacity);
extern int64_t iskra_rust_capitalize(const unsigned char* data, size_t length,
                                     unsigned char* output, size_t capacity);
extern int32_t iskra_rust_is_palindrome(const unsigned char* data, size_t length);
extern int64_t iskra_rust_count_byte(const unsigned char* data, size_t length, uint8_t needle);

extern int64_t iskra_rust_base64_encode(const unsigned char* data, size_t length,
                                        unsigned char* output, size_t capacity);
extern int64_t iskra_rust_base64_decode(const unsigned char* data, size_t length,
                                        unsigned char* output, size_t capacity);
extern int64_t iskra_rust_hex_encode(const unsigned char* data, size_t length,
                                     unsigned char* output, size_t capacity);
extern int64_t iskra_rust_hex_decode(const unsigned char* data, size_t length,
                                     unsigned char* output, size_t capacity);

extern void iskra_rust_sort_i64(int64_t* values, size_t length);
extern int64_t iskra_rust_binary_search_i64(const int64_t* values, size_t length, int64_t target);
extern void iskra_rust_reverse_i64(int64_t* values, size_t length);

/* ---- argument helpers ---- */

static bool rust_want_int(VM* vm, Value value, const char* name, int64_t* out) {
    if (value.type == VAL_INT) {
        *out = value.as.integer;
        return true;
    }
    if (value.type == VAL_FLOAT) {
        *out = (int64_t)value.as.floating;
        return true;
    }
    return isk_vm_runtime_error(vm, "rust.%s() expects an integer", name);
}

static ObjString* rust_want_string(VM* vm, Value value, const char* name) {
    if (value.type == VAL_OBJ && value.as.obj->type == OBJ_STRING)
        return ISK_AS_STRING(value);
    isk_vm_runtime_error(vm, "rust.%s() expects a string", name);
    return NULL;
}

static ObjList* rust_want_list(VM* vm, Value value, const char* name) {
    if (value.type == VAL_OBJ && value.as.obj->type == OBJ_LIST)
        return ISK_AS_LIST(value);
    isk_vm_runtime_error(vm, "rust.%s() expects a list", name);
    return NULL;
}

/* ---- hashes ---- */

static bool rust_hash_call(VM* vm, int argc, Value* args, Value* out,
                           const char* name, RustHashFn fn) {
    if (argc != 1) return isk_vm_runtime_error(vm, "rust.%s() expects 1 argument", name);
    ObjString* text = rust_want_string(vm, args[0], name);
    if (!text) return false;
    *out = ISK_INT((int64_t)fn((const unsigned char*)text->chars, (size_t)text->length));
    return true;
}

static bool bi_rust_hash(VM* vm, int argc, Value* args, Value* out) {
    return rust_hash_call(vm, argc, args, out, "hash", iskra_rust_hash);
}

static bool bi_rust_crc32(VM* vm, int argc, Value* args, Value* out) {
    if (argc != 1) return isk_vm_runtime_error(vm, "rust.crc32() expects 1 argument");
    ObjString* text = rust_want_string(vm, args[0], "crc32");
    if (!text) return false;
    *out = ISK_INT((int64_t)iskra_rust_crc32((const unsigned char*)text->chars,
                                             (size_t)text->length));
    return true;
}

static bool bi_rust_djb2(VM* vm, int argc, Value* args, Value* out) {
    return rust_hash_call(vm, argc, args, out, "djb2", iskra_rust_djb2);
}

static bool bi_rust_sdbm(VM* vm, int argc, Value* args, Value* out) {
    return rust_hash_call(vm, argc, args, out, "sdbm", iskra_rust_sdbm);
}

/* ---- numeric ---- */

static bool rust_binary_call(VM* vm, int argc, Value* args, Value* out,
                             const char* name, RustI64Fn fn) {
    if (argc != 2) return isk_vm_runtime_error(vm, "rust.%s() expects 2 arguments", name);
    int64_t a = 0, b = 0;
    if (!rust_want_int(vm, args[0], name, &a)) return false;
    if (!rust_want_int(vm, args[1], name, &b)) return false;
    *out = ISK_INT(fn(a, b));
    return true;
}

static bool rust_unary_call(VM* vm, int argc, Value* args, Value* out,
                            const char* name, RustU64Fn fn) {
    if (argc != 1) return isk_vm_runtime_error(vm, "rust.%s() expects 1 argument", name);
    int64_t value = 0;
    if (!rust_want_int(vm, args[0], name, &value)) return false;
    *out = ISK_INT((int64_t)fn((uint64_t)value));
    return true;
}

static bool rust_unary_u32_call(VM* vm, int argc, Value* args, Value* out,
                                const char* name, RustU32Fn fn) {
    if (argc != 1) return isk_vm_runtime_error(vm, "rust.%s() expects 1 argument", name);
    int64_t value = 0;
    if (!rust_want_int(vm, args[0], name, &value)) return false;
    *out = ISK_INT((int64_t)fn((uint64_t)value));
    return true;
}

static bool bi_rust_sum(VM* vm, int argc, Value* args, Value* out) {
    return rust_binary_call(vm, argc, args, out, "sum", iskra_rust_sum);
}

static bool bi_rust_gcd(VM* vm, int argc, Value* args, Value* out) {
    return rust_binary_call(vm, argc, args, out, "gcd", iskra_rust_gcd);
}

static bool bi_rust_lcm(VM* vm, int argc, Value* args, Value* out) {
    return rust_binary_call(vm, argc, args, out, "lcm", iskra_rust_lcm);
}

static bool bi_rust_factorial(VM* vm, int argc, Value* args, Value* out) {
    return rust_unary_call(vm, argc, args, out, "factorial", iskra_rust_factorial);
}

static bool bi_rust_fib(VM* vm, int argc, Value* args, Value* out) {
    return rust_unary_call(vm, argc, args, out, "fib", iskra_rust_fib);
}

static bool bi_rust_popcount(VM* vm, int argc, Value* args, Value* out) {
    return rust_unary_u32_call(vm, argc, args, out, "popcount", iskra_rust_popcount);
}

static bool bi_rust_clz(VM* vm, int argc, Value* args, Value* out) {
    return rust_unary_u32_call(vm, argc, args, out, "clz", iskra_rust_clz);
}

static bool bi_rust_ctz(VM* vm, int argc, Value* args, Value* out) {
    return rust_unary_u32_call(vm, argc, args, out, "ctz", iskra_rust_ctz);
}

static bool bi_rust_next_pow2(VM* vm, int argc, Value* args, Value* out) {
    return rust_unary_call(vm, argc, args, out, "next_pow2", iskra_rust_next_pow2);
}

static bool bi_rust_is_prime(VM* vm, int argc, Value* args, Value* out) {
    if (argc != 1) return isk_vm_runtime_error(vm, "rust.is_prime() expects 1 argument");
    int64_t value = 0;
    if (!rust_want_int(vm, args[0], "is_prime", &value)) return false;
    *out = ISK_BOOL(iskra_rust_is_prime((uint64_t)value) != 0);
    return true;
}

static bool bi_rust_mulmod(VM* vm, int argc, Value* args, Value* out) {
    if (argc != 3) return isk_vm_runtime_error(vm, "rust.mulmod() expects 3 arguments");
    int64_t a = 0, b = 0, m = 0;
    if (!rust_want_int(vm, args[0], "mulmod", &a)) return false;
    if (!rust_want_int(vm, args[1], "mulmod", &b)) return false;
    if (!rust_want_int(vm, args[2], "mulmod", &m)) return false;
    *out = ISK_INT(iskra_rust_mulmod(a, b, m));
    return true;
}

static bool bi_rust_powmod(VM* vm, int argc, Value* args, Value* out) {
    if (argc != 3) return isk_vm_runtime_error(vm, "rust.powmod() expects 3 arguments");
    int64_t base = 0, exponent = 0, modulus = 0;
    if (!rust_want_int(vm, args[0], "powmod", &base)) return false;
    if (!rust_want_int(vm, args[1], "powmod", &exponent)) return false;
    if (!rust_want_int(vm, args[2], "powmod", &modulus)) return false;
    *out = ISK_INT(iskra_rust_powmod(base, (uint64_t)exponent, modulus));
    return true;
}

/* ---- string transforms ---- */

static bool rust_string_call(VM* vm, int argc, Value* args, Value* out,
                             const char* name, RustStrFn fn) {
    if (argc != 1) return isk_vm_runtime_error(vm, "rust.%s() expects 1 argument", name);
    ObjString* text = rust_want_string(vm, args[0], name);
    if (!text) return false;

    size_t capacity = (size_t)text->length + 1;
    unsigned char* buffer = (unsigned char*)malloc(capacity);
    if (!buffer) return isk_vm_runtime_error(vm, "rust.%s(): out of memory", name);

    int64_t written = fn((const unsigned char*)text->chars, (size_t)text->length,
                         buffer, capacity);
    if (written < 0) {
        free(buffer);
        return isk_vm_runtime_error(vm, "rust.%s(): string is too long", name);
    }
    Value result = ISK_OBJ(isk_string_new(vm, (const char*)buffer, (int)written));
    free(buffer);
    *out = result;
    return true;
}

static bool bi_rust_reverse(VM* vm, int argc, Value* args, Value* out) {
    return rust_string_call(vm, argc, args, out, "reverse", iskra_rust_reverse);
}

static bool bi_rust_upper(VM* vm, int argc, Value* args, Value* out) {
    return rust_string_call(vm, argc, args, out, "upper", iskra_rust_upper);
}

static bool bi_rust_lower(VM* vm, int argc, Value* args, Value* out) {
    return rust_string_call(vm, argc, args, out, "lower", iskra_rust_lower);
}

static bool bi_rust_trim(VM* vm, int argc, Value* args, Value* out) {
    return rust_string_call(vm, argc, args, out, "trim", iskra_rust_trim);
}

static bool bi_rust_capitalize(VM* vm, int argc, Value* args, Value* out) {
    return rust_string_call(vm, argc, args, out, "capitalize", iskra_rust_capitalize);
}

static bool bi_rust_is_palindrome(VM* vm, int argc, Value* args, Value* out) {
    if (argc != 1) return isk_vm_runtime_error(vm, "rust.is_palindrome() expects 1 argument");
    ObjString* text = rust_want_string(vm, args[0], "is_palindrome");
    if (!text) return false;
    *out = ISK_BOOL(iskra_rust_is_palindrome((const unsigned char*)text->chars,
                                             (size_t)text->length) != 0);
    return true;
}

static bool bi_rust_count_char(VM* vm, int argc, Value* args, Value* out) {
    if (argc != 2)
        return isk_vm_runtime_error(vm, "rust.count_char() expects 2 arguments");
    ObjString* text = rust_want_string(vm, args[0], "count_char");
    if (!text) return false;
    ObjString* needle = rust_want_string(vm, args[1], "count_char");
    if (!needle) return false;
    if (needle->length != 1)
        return isk_vm_runtime_error(vm, "rust.count_char() expects a single-byte character");
    *out = ISK_INT(iskra_rust_count_byte((const unsigned char*)text->chars,
                                         (size_t)text->length,
                                         (uint8_t)needle->chars[0]));
    return true;
}

/* ---- encodings ---- */

static bool rust_encoded_call(VM* vm, int argc, Value* args, Value* out,
                              const char* name, RustStrFn fn, size_t capacity) {
    if (argc != 1) return isk_vm_runtime_error(vm, "rust.%s() expects 1 argument", name);
    ObjString* text = rust_want_string(vm, args[0], name);
    if (!text) return false;

    unsigned char* buffer = (unsigned char*)malloc(capacity);
    if (!buffer) return isk_vm_runtime_error(vm, "rust.%s(): out of memory", name);

    int64_t written = fn((const unsigned char*)text->chars, (size_t)text->length,
                         buffer, capacity);
    if (written < 0) {
        free(buffer);
        return isk_vm_runtime_error(vm, "rust.%s(): invalid input or too long", name);
    }
    Value result = ISK_OBJ(isk_string_new(vm, (const char*)buffer, (int)written));
    free(buffer);
    *out = result;
    return true;
}

static bool bi_rust_base64_encode(VM* vm, int argc, Value* args, Value* out) {
    if (argc != 1) return isk_vm_runtime_error(vm, "rust.base64_encode() expects 1 argument");
    ObjString* text = rust_want_string(vm, args[0], "base64_encode");
    if (!text) return false;
    size_t capacity = ((size_t)text->length + 2) / 3 * 4 + 1;
    return rust_encoded_call(vm, argc, args, out, "base64_encode",
                             iskra_rust_base64_encode, capacity);
}

static bool bi_rust_base64_decode(VM* vm, int argc, Value* args, Value* out) {
    if (argc != 1) return isk_vm_runtime_error(vm, "rust.base64_decode() expects 1 argument");
    ObjString* text = rust_want_string(vm, args[0], "base64_decode");
    if (!text) return false;
    size_t capacity = (size_t)text->length + 1;
    return rust_encoded_call(vm, argc, args, out, "base64_decode",
                             iskra_rust_base64_decode, capacity);
}

static bool bi_rust_hex_encode(VM* vm, int argc, Value* args, Value* out) {
    if (argc != 1) return isk_vm_runtime_error(vm, "rust.hex_encode() expects 1 argument");
    ObjString* text = rust_want_string(vm, args[0], "hex_encode");
    if (!text) return false;
    size_t capacity = (size_t)text->length * 2 + 1;
    return rust_encoded_call(vm, argc, args, out, "hex_encode",
                             iskra_rust_hex_encode, capacity);
}

static bool bi_rust_hex_decode(VM* vm, int argc, Value* args, Value* out) {
    if (argc != 1) return isk_vm_runtime_error(vm, "rust.hex_decode() expects 1 argument");
    ObjString* text = rust_want_string(vm, args[0], "hex_decode");
    if (!text) return false;
    size_t capacity = (size_t)text->length / 2 + 1;
    return rust_encoded_call(vm, argc, args, out, "hex_decode",
                             iskra_rust_hex_decode, capacity);
}

/* ---- integer lists ---- */

static bool rust_list_to_i64(VM* vm, Value value, const char* name,
                             int64_t** out_data, int* out_count) {
    ObjList* list = rust_want_list(vm, value, name);
    if (!list) return false;
    int64_t* data = NULL;
    if (list->count > 0) {
        data = (int64_t*)malloc(sizeof(int64_t) * (size_t)list->count);
        if (!data) return isk_vm_runtime_error(vm, "rust.%s(): out of memory", name);
    }
    for (int i = 0; i < list->count; i++) {
        Value item = list->items[i];
        if (item.type != VAL_INT) {
            free(data);
            return isk_vm_runtime_error(vm, "rust.%s() expects a list of integers", name);
        }
        data[i] = item.as.integer;
    }
    *out_data = data;
    *out_count = list->count;
    return true;
}

static bool bi_rust_sort_i64(VM* vm, int argc, Value* args, Value* out) {
    if (argc != 1) return isk_vm_runtime_error(vm, "rust.sort_i64() expects 1 argument");
    ObjList* list = rust_want_list(vm, args[0], "sort_i64");
    if (!list) return false;
    int64_t* data = NULL;
    int count = 0;
    if (!rust_list_to_i64(vm, args[0], "sort_i64", &data, &count)) return false;
    if (count > 1) iskra_rust_sort_i64(data, (size_t)count);
    for (int i = 0; i < count; i++) list->items[i] = ISK_INT(data[i]);
    free(data);
    *out = ISK_NIL;
    return true;
}

static bool bi_rust_reverse_i64(VM* vm, int argc, Value* args, Value* out) {
    if (argc != 1) return isk_vm_runtime_error(vm, "rust.reverse_i64() expects 1 argument");
    ObjList* list = rust_want_list(vm, args[0], "reverse_i64");
    if (!list) return false;
    int64_t* data = NULL;
    int count = 0;
    if (!rust_list_to_i64(vm, args[0], "reverse_i64", &data, &count)) return false;
    if (count > 1) iskra_rust_reverse_i64(data, (size_t)count);
    for (int i = 0; i < count; i++) list->items[i] = ISK_INT(data[i]);
    free(data);
    *out = ISK_NIL;
    return true;
}

static bool bi_rust_binary_search_i64(VM* vm, int argc, Value* args, Value* out) {
    if (argc != 2)
        return isk_vm_runtime_error(vm, "rust.binary_search_i64() expects 2 arguments");
    int64_t target = 0;
    if (!rust_want_int(vm, args[1], "binary_search_i64", &target)) return false;
    int64_t* data = NULL;
    int count = 0;
    if (!rust_list_to_i64(vm, args[0], "binary_search_i64", &data, &count)) return false;
    *out = ISK_INT(iskra_rust_binary_search_i64(data, (size_t)count, target));
    free(data);
    return true;
}

/* ---- registration ---- */

static void add_rust(VM* vm, ObjMap* map, const char* name, NativeFn fn, int arity) {
    ObjString* key = isk_string_new(vm, name, (int)strlen(name));
    ObjNative* native = isk_native_new(vm, name, fn, arity);
    isk_vm_push(vm, ISK_OBJ(key));
    isk_vm_push(vm, ISK_OBJ(native));
    isk_map_set(vm, map, ISK_OBJ(key), ISK_OBJ(native));
    isk_vm_pop(vm);
    isk_vm_pop(vm);
}

static bool bi_rust_version(VM* vm, int argc, Value* args, Value* out) {
    (void)args;
    if (argc != 0) return isk_vm_runtime_error(vm, "rust.version() expects no arguments");
    const char* version = iskra_rust_version();
    *out = ISK_OBJ(isk_string_new(vm, version, (int)strlen(version)));
    return true;
}

static bool bi_rust_hash_top(VM* vm, int argc, Value* args, Value* out) {
    return bi_rust_hash(vm, argc, args, out);
}

void isk_install_rust(VM* vm) {
    ObjMap* map = isk_map_new(vm);
    isk_vm_push(vm, ISK_OBJ(map));

    add_rust(vm, map, "version", bi_rust_version, 0);
    add_rust(vm, map, "sum", bi_rust_sum, 2);
    add_rust(vm, map, "hash", bi_rust_hash, 1);
    add_rust(vm, map, "crc32", bi_rust_crc32, 1);
    add_rust(vm, map, "djb2", bi_rust_djb2, 1);
    add_rust(vm, map, "sdbm", bi_rust_sdbm, 1);

    add_rust(vm, map, "gcd", bi_rust_gcd, 2);
    add_rust(vm, map, "lcm", bi_rust_lcm, 2);
    add_rust(vm, map, "factorial", bi_rust_factorial, 1);
    add_rust(vm, map, "fib", bi_rust_fib, 1);
    add_rust(vm, map, "is_prime", bi_rust_is_prime, 1);
    add_rust(vm, map, "popcount", bi_rust_popcount, 1);
    add_rust(vm, map, "clz", bi_rust_clz, 1);
    add_rust(vm, map, "ctz", bi_rust_ctz, 1);
    add_rust(vm, map, "next_pow2", bi_rust_next_pow2, 1);
    add_rust(vm, map, "mulmod", bi_rust_mulmod, 3);
    add_rust(vm, map, "powmod", bi_rust_powmod, 3);

    add_rust(vm, map, "reverse", bi_rust_reverse, 1);
    add_rust(vm, map, "upper", bi_rust_upper, 1);
    add_rust(vm, map, "lower", bi_rust_lower, 1);
    add_rust(vm, map, "trim", bi_rust_trim, 1);
    add_rust(vm, map, "capitalize", bi_rust_capitalize, 1);
    add_rust(vm, map, "is_palindrome", bi_rust_is_palindrome, 1);
    add_rust(vm, map, "count_char", bi_rust_count_char, 2);

    add_rust(vm, map, "base64_encode", bi_rust_base64_encode, 1);
    add_rust(vm, map, "base64_decode", bi_rust_base64_decode, 1);
    add_rust(vm, map, "hex_encode", bi_rust_hex_encode, 1);
    add_rust(vm, map, "hex_decode", bi_rust_hex_decode, 1);

    add_rust(vm, map, "sort_i64", bi_rust_sort_i64, 1);
    add_rust(vm, map, "reverse_i64", bi_rust_reverse_i64, 1);
    add_rust(vm, map, "binary_search_i64", bi_rust_binary_search_i64, 2);

    isk_define_global(vm, "rust", ISK_OBJ(map));
    isk_vm_pop(vm);

    /* Backwards compatible top-level names. */
    isk_define_native(vm, "rust_version", bi_rust_version, 0);
    isk_define_native(vm, "rust_hash", bi_rust_hash_top, 1);
}

#else

void isk_install_rust(VM* vm) {
    (void)vm;
}

#endif
