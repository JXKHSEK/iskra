#include "helpers.h"
#include <string.h>
#include <stdio.h>

extern int iskraGoVersion(VM*, int, Value*, Value*);
extern int iskraGoUpper(VM*, int, Value*, Value*);
extern int iskraGoLower(VM*, int, Value*, Value*);
extern int iskraGoTrim(VM*, int, Value*, Value*);
extern int iskraGoContains(VM*, int, Value*, Value*);
extern int iskraGoHasPrefix(VM*, int, Value*, Value*);
extern int iskraGoSplit(VM*, int, Value*, Value*);
extern int iskraGoJoin(VM*, int, Value*, Value*);
extern int iskraGoReplace(VM*, int, Value*, Value*);
extern int iskraGoRepeat(VM*, int, Value*, Value*);
extern int iskraGoSha256(VM*, int, Value*, Value*);
extern int iskraGoSha1(VM*, int, Value*, Value*);
extern int iskraGoMd5(VM*, int, Value*, Value*);
extern int iskraGoBase64(VM*, int, Value*, Value*);
extern int iskraGoUnbase64(VM*, int, Value*, Value*);
extern int iskraGoURLEncode(VM*, int, Value*, Value*);
extern int iskraGoURLDecode(VM*, int, Value*, Value*);
extern int iskraGoJSONValid(VM*, int, Value*, Value*);
extern int iskraGoJSONCompact(VM*, int, Value*, Value*);
extern int iskraGoJSONPretty(VM*, int, Value*, Value*);
extern int iskraGoRegex(VM*, int, Value*, Value*);
extern int iskraGoRegexFind(VM*, int, Value*, Value*);
extern int iskraGoTimeMs(VM*, int, Value*, Value*);
extern int iskraGoTimeNs(VM*, int, Value*, Value*);
extern int iskraGoNow(VM*, int, Value*, Value*);
extern int iskraGoSort(VM*, int, Value*, Value*);
extern int iskraGoRandInt(VM*, int, Value*, Value*);
extern int iskraGoUUID(VM*, int, Value*, Value*);

static bool go_cb_Version(VM* vm, int argc, Value* args, Value* out) { return iskraGoVersion(vm, argc, args, out) != 0; }
static bool go_cb_Upper(VM* vm, int argc, Value* args, Value* out) { return iskraGoUpper(vm, argc, args, out) != 0; }
static bool go_cb_Lower(VM* vm, int argc, Value* args, Value* out) { return iskraGoLower(vm, argc, args, out) != 0; }
static bool go_cb_Trim(VM* vm, int argc, Value* args, Value* out) { return iskraGoTrim(vm, argc, args, out) != 0; }
static bool go_cb_Contains(VM* vm, int argc, Value* args, Value* out) { return iskraGoContains(vm, argc, args, out) != 0; }
static bool go_cb_HasPrefix(VM* vm, int argc, Value* args, Value* out) { return iskraGoHasPrefix(vm, argc, args, out) != 0; }
static bool go_cb_Split(VM* vm, int argc, Value* args, Value* out) { return iskraGoSplit(vm, argc, args, out) != 0; }
static bool go_cb_Join(VM* vm, int argc, Value* args, Value* out) { return iskraGoJoin(vm, argc, args, out) != 0; }
static bool go_cb_Replace(VM* vm, int argc, Value* args, Value* out) { return iskraGoReplace(vm, argc, args, out) != 0; }
static bool go_cb_Repeat(VM* vm, int argc, Value* args, Value* out) { return iskraGoRepeat(vm, argc, args, out) != 0; }
static bool go_cb_Sha256(VM* vm, int argc, Value* args, Value* out) { return iskraGoSha256(vm, argc, args, out) != 0; }
static bool go_cb_Sha1(VM* vm, int argc, Value* args, Value* out) { return iskraGoSha1(vm, argc, args, out) != 0; }
static bool go_cb_Md5(VM* vm, int argc, Value* args, Value* out) { return iskraGoMd5(vm, argc, args, out) != 0; }
static bool go_cb_Base64(VM* vm, int argc, Value* args, Value* out) { return iskraGoBase64(vm, argc, args, out) != 0; }
static bool go_cb_Unbase64(VM* vm, int argc, Value* args, Value* out) { return iskraGoUnbase64(vm, argc, args, out) != 0; }
static bool go_cb_URLEncode(VM* vm, int argc, Value* args, Value* out) { return iskraGoURLEncode(vm, argc, args, out) != 0; }
static bool go_cb_URLDecode(VM* vm, int argc, Value* args, Value* out) { return iskraGoURLDecode(vm, argc, args, out) != 0; }
static bool go_cb_JSONValid(VM* vm, int argc, Value* args, Value* out) { return iskraGoJSONValid(vm, argc, args, out) != 0; }
static bool go_cb_JSONCompact(VM* vm, int argc, Value* args, Value* out) { return iskraGoJSONCompact(vm, argc, args, out) != 0; }
static bool go_cb_JSONPretty(VM* vm, int argc, Value* args, Value* out) { return iskraGoJSONPretty(vm, argc, args, out) != 0; }
static bool go_cb_Regex(VM* vm, int argc, Value* args, Value* out) { return iskraGoRegex(vm, argc, args, out) != 0; }
static bool go_cb_RegexFind(VM* vm, int argc, Value* args, Value* out) { return iskraGoRegexFind(vm, argc, args, out) != 0; }
static bool go_cb_TimeMs(VM* vm, int argc, Value* args, Value* out) { return iskraGoTimeMs(vm, argc, args, out) != 0; }
static bool go_cb_TimeNs(VM* vm, int argc, Value* args, Value* out) { return iskraGoTimeNs(vm, argc, args, out) != 0; }
static bool go_cb_Now(VM* vm, int argc, Value* args, Value* out) { return iskraGoNow(vm, argc, args, out) != 0; }
static bool go_cb_Sort(VM* vm, int argc, Value* args, Value* out) { return iskraGoSort(vm, argc, args, out) != 0; }
static bool go_cb_RandInt(VM* vm, int argc, Value* args, Value* out) { return iskraGoRandInt(vm, argc, args, out) != 0; }
static bool go_cb_UUID(VM* vm, int argc, Value* args, Value* out) { return iskraGoUUID(vm, argc, args, out) != 0; }

static const IskraPluginApi* g_api;
static VM* g_vm;

typedef struct GoEntry { const char* name; NativeFn fn; int arity; } GoEntry;

static const GoEntry go_entries[] = {
    {"version", go_cb_Version, 0}, {"upper", go_cb_Upper, 1}, {"lower", go_cb_Lower, 1},
    {"trim", go_cb_Trim, 1}, {"contains", go_cb_Contains, 2}, {"has_prefix", go_cb_HasPrefix, 2},
    {"split", go_cb_Split, 2}, {"join", go_cb_Join, 2}, {"replace", go_cb_Replace, 4},
    {"repeat", go_cb_Repeat, 2}, {"sha256", go_cb_Sha256, 1}, {"sha1", go_cb_Sha1, 1},
    {"md5", go_cb_Md5, 1}, {"base64", go_cb_Base64, 1}, {"unbase64", go_cb_Unbase64, 1},
    {"url_encode", go_cb_URLEncode, 1}, {"url_decode", go_cb_URLDecode, 1},
    {"json_valid", go_cb_JSONValid, 1}, {"json_compact", go_cb_JSONCompact, 1},
    {"json_pretty", go_cb_JSONPretty, 1}, {"regex", go_cb_Regex, 2},
    {"regex_find", go_cb_RegexFind, 2}, {"time_ms", go_cb_TimeMs, 0},
    {"time_ns", go_cb_TimeNs, 0}, {"now", go_cb_Now, 0}, {"sort", go_cb_Sort, 1},
    {"rand_int", go_cb_RandInt, 1}, {"uuid", go_cb_UUID, 0}
};

void go_register_all(const IskraPluginApi* api, VM* vm) {
    g_api = api;
    g_vm = vm;
    ObjMap* module = api->map_new(vm);
    Value module_value;
    module_value.type = VAL_OBJ;
    module_value.as.obj = (Obj*)module;
    api->push(vm, module_value);
    for (size_t i = 0; i < sizeof(go_entries) / sizeof(go_entries[0]); i++) {
        char full[64];
        snprintf(full, sizeof(full), "go.%s", go_entries[i].name);
        ObjNative* fn = api->native_new(vm, full, go_entries[i].fn, go_entries[i].arity);
        ObjString* key = api->string_new(vm, go_entries[i].name, (int)strlen(go_entries[i].name));
        Value fn_value;
        fn_value.type = VAL_OBJ;
        fn_value.as.obj = (Obj*)fn;
        api->map_set(vm, module, ISK_OBJ(key), fn_value);
    }
    api->define_global(vm, "go", module_value);
    api->pop(vm);
}

int go_argc(VM* vm, int argc, int want) {
    if (argc != want) {
        g_api->runtime_error(vm, "go.* expects %d argument(s), got %d", want, argc);
        return 0;
    }
    return 1;
}

int go_is_string(Value value) {
    return value.type == VAL_OBJ && value.as.obj && value.as.obj->type == OBJ_STRING;
}

const char* go_chars(Value value) {
    return ((ObjString*)value.as.obj)->chars;
}

int go_len(Value value) {
    return ((ObjString*)value.as.obj)->length;
}

int go_is_list(Value value) {
    return value.type == VAL_OBJ && value.as.obj && value.as.obj->type == OBJ_LIST;
}

int go_list_count(Value value) {
    return ((ObjList*)value.as.obj)->count;
}

Value go_list_item(Value list, int index) {
    return ((ObjList*)list.as.obj)->items[index];
}

int go_item_kind(Value value) {
    if (value.type == VAL_INT) return 0;
    if (value.type == VAL_FLOAT) return 1;
    if (value.type == VAL_OBJ && value.as.obj && value.as.obj->type == OBJ_STRING) return 2;
    return 3;
}

int64_t go_item_int(Value value) {
    return value.as.integer;
}

double go_item_float(Value value) {
    if (value.type == VAL_FLOAT) return value.as.floating;
    if (value.type == VAL_INT) return (double)value.as.integer;
    return 0.0;
}

const char* go_item_str(Value value, int* length) {
    ObjString* text = (ObjString*)value.as.obj;
    *length = text->length;
    return text->chars;
}

void go_set_nil(Value* out) {
    out->type = VAL_NIL;
    out->as.integer = 0;
}

void go_set_int(Value* out, int64_t value) {
    out->type = VAL_INT;
    out->as.integer = value;
}

void go_set_bool(Value* out, int value) {
    out->type = VAL_BOOL;
    out->as.boolean = value != 0;
}

void go_set_string(VM* vm, Value* out, const char* text, int length) {
    out->type = VAL_OBJ;
    out->as.obj = (Obj*)g_api->string_new(vm, text, length);
}

void go_set_list(VM* vm, Value* out) {
    out->type = VAL_OBJ;
    out->as.obj = (Obj*)g_api->list_new(vm);
}

void go_list_add(VM* vm, Value list, Value item) {
    g_api->list_push(vm, (ObjList*)list.as.obj, item);
}

void go_list_add_string(VM* vm, Value list, const char* text, int length) {
    Value item;
    go_set_string(vm, &item, text, length);
    go_list_add(vm, list, item);
}

void go_list_add_int(VM* vm, Value list, int64_t value) {
    Value item;
    go_set_int(&item, value);
    go_list_add(vm, list, item);
}

void go_list_add_float(VM* vm, Value list, double value) {
    Value item;
    item.type = VAL_FLOAT;
    item.as.floating = value;
    go_list_add(vm, list, item);
}

void go_list_add_bool(VM* vm, Value list, int value) {
    Value item;
    go_set_bool(&item, value);
    go_list_add(vm, list, item);
}

int go_error(VM* vm, const char* message) {
    g_api->runtime_error(vm, "%s", message);
    return 0;
}

/* Keep a strong reference to the VM so helpers that do not receive it can
 * still allocate.  Iskra is single-threaded, so this is safe. */
VM* go_current_vm(void) {
    return g_vm;
}
