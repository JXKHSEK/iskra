/* Lua 5.4 bridge for Iskra.
 *
 * The embedded Lua runtime is deliberately sandboxed: only the pure libraries
 * (base, coroutine, table, string, math, utf8) are opened. File, OS, package
 * and debug libraries are not even compiled into the binary, and the file
 * loading helpers (`dofile`, `loadfile`) are removed from the globals table.
 *
 * Iskra -> Lua: nil, bool, int, float, string, list, map. Other objects are
 * converted to their textual representation. Cyclic values are cut off after
 * a small depth limit.
 * Lua -> Iskra: nil, bool, number, string, table. A table becomes a list when
 * it is a dense 1..n sequence, otherwise a map. An empty table becomes a map.
 */
#include "value.h"
#include "lua_bridge.h"

#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

#define LUA_BRIDGE_DEPTH 24
#define LUA_BRIDGE_MAX_FILE (16 * 1024 * 1024)

static lua_State* g_lua = NULL;
static VM* g_lua_vm = NULL;

/* ------------------------------------------------------------------ */
/* state management                                                    */
/* ------------------------------------------------------------------ */

static void lua_remove_global(lua_State* L, const char* name) {
    lua_pushnil(L);
    lua_setglobal(L, name);
}

static void lua_open_safe_libs(lua_State* L) {
    static const luaL_Reg libs[] = {
        { LUA_GNAME, luaopen_base },
        { LUA_COLIBNAME, luaopen_coroutine },
        { LUA_TABLIBNAME, luaopen_table },
        { LUA_STRLIBNAME, luaopen_string },
        { LUA_MATHLIBNAME, luaopen_math },
        { LUA_UTF8LIBNAME, luaopen_utf8 },
        { NULL, NULL }
    };

    for (int i = 0; libs[i].name != NULL; i++) {
        luaL_requiref(L, libs[i].name, libs[i].func, 1);
        lua_pop(L, 1);
    }

    /* File access is intentionally unavailable. */
    lua_remove_global(L, "dofile");
    lua_remove_global(L, "loadfile");
    lua_remove_global(L, "require");
    lua_remove_global(L, "package");
    lua_remove_global(L, "io");
    lua_remove_global(L, "os");
    lua_remove_global(L, "debug");
}

static lua_State* lua_state_for(VM* vm, bool* ok) {
    *ok = true;
    if (g_lua != NULL && g_lua_vm != vm) {
        lua_close(g_lua);
        g_lua = NULL;
        g_lua_vm = NULL;
    }
    if (g_lua == NULL) {
        g_lua = luaL_newstate();
        if (g_lua == NULL) {
            *ok = false;
            return NULL;
        }
        g_lua_vm = vm;
        lua_open_safe_libs(g_lua);
    }
    return g_lua;
}

void isk_lua_shutdown(VM* vm) {
    if (g_lua != NULL && g_lua_vm == vm) {
        lua_close(g_lua);
        g_lua = NULL;
        g_lua_vm = NULL;
    }
}

/* ------------------------------------------------------------------ */
/* error handling                                                      */
/* ------------------------------------------------------------------ */

static int lua_traceback_handler(lua_State* L) {
    const char* message = lua_tostring(L, 1);
    if (message == NULL) {
        if (luaL_callmeta(L, 1, "__tostring") &&
            lua_type(L, -1) == LUA_TSTRING) {
            return 1;
        }
        message = lua_pushfstring(L, "(error object is a %s value)",
                                  luaL_typename(L, 1));
    }
    luaL_traceback(L, L, message, 1);
    return 1;
}

static bool lua_report_error(VM* vm, lua_State* L) {
    const char* message = lua_tostring(L, -1);
    isk_vm_runtime_error(vm, "lua: %s", message ? message : "unknown error");
    return false;
}

/* ------------------------------------------------------------------ */
/* Iskra -> Lua                                                        */
/* ------------------------------------------------------------------ */

static bool lua_push_iskra(lua_State* L, VM* vm, Value value,
                           Obj** seen, int depth) {
    if (depth > LUA_BRIDGE_DEPTH) {
        lua_pushnil(L);
        return true;
    }

    switch (value.type) {
        case VAL_NIL:
            lua_pushnil(L);
            return true;
        case VAL_BOOL:
            lua_pushboolean(L, ISK_AS_BOOL(value) ? 1 : 0);
            return true;
        case VAL_INT:
            lua_pushinteger(L, (lua_Integer)ISK_AS_INT(value));
            return true;
        case VAL_FLOAT:
            lua_pushnumber(L, (lua_Number)ISK_AS_FLOAT(value));
            return true;
        case VAL_OBJ:
            break;
        default:
            lua_pushnil(L);
            return true;
    }

    Obj* object = ISK_AS_OBJ(value);
    if (object == NULL) {
        lua_pushnil(L);
        return true;
    }

    if (object->type == OBJ_STRING) {
        ObjString* text = (ObjString*)object;
        lua_pushlstring(L, text->chars, (size_t)text->length);
        return true;
    }

    for (int i = 0; i < depth; i++) {
        if (seen[i] == object) {
            lua_pushnil(L);
            return true;
        }
    }
    seen[depth] = object;

    if (object->type == OBJ_LIST) {
        ObjList* list = (ObjList*)object;
        lua_createtable(L, list->count > 0 ? list->count : 0, 0);
        for (int i = 0; i < list->count; i++) {
            if (!lua_push_iskra(L, vm, list->items[i], seen, depth + 1)) {
                lua_pop(L, 1);
                return false;
            }
            lua_rawseti(L, -2, (lua_Integer)i + 1);
        }
        return true;
    }

    if (object->type == OBJ_MAP) {
        ObjMap* map = (ObjMap*)object;
        lua_createtable(L, 0, map->count > 0 ? map->count : 0);
        for (int i = 0; i < map->capacity; i++) {
            MapEntry* entry = &map->entries[i];
            if (!entry->used) continue;
            if (!lua_push_iskra(L, vm, entry->key, seen, depth + 1)) {
                lua_pop(L, 1);
                return false;
            }
            if (!lua_push_iskra(L, vm, entry->value, seen, depth + 1)) {
                lua_pop(L, 2);
                return false;
            }
            lua_rawset(L, -3);
        }
        return true;
    }

    /* Functions, natives, ranges and iterators become readable text. */
    ObjString* text = isk_value_to_string(vm, value);
    if (text != NULL) {
        lua_pushlstring(L, text->chars, (size_t)text->length);
    } else {
        lua_pushfstring(L, "<%s>", isk_type_name(value));
    }
    return true;
}

/* ------------------------------------------------------------------ */
/* Lua -> Iskra                                                        */
/* ------------------------------------------------------------------ */

static bool lua_table_is_list(lua_State* L, int index, lua_Integer* out_length) {
    lua_Integer length = (lua_Integer)lua_rawlen(L, index);
    *out_length = length;
    if (length <= 0) return false;

    lua_Integer count = 0;
    bool dense = true;
    lua_pushnil(L);
    while (lua_next(L, index) != 0) {
        count++;
        if (!lua_isinteger(L, -2)) {
            dense = false;
        } else {
            lua_Integer key = lua_tointeger(L, -2);
            if (key < 1 || key > length) dense = false;
        }
        lua_pop(L, 1);
    }
    return dense && count == length;
}

static bool lua_to_iskra(VM* vm, lua_State* L, int index, Value* out,
                         const void** seen, int depth);

static bool lua_table_to_iskra(VM* vm, lua_State* L, int index, Value* out,
                               const void** seen, int depth) {
    index = lua_absindex(L, index);
    if (depth > LUA_BRIDGE_DEPTH) {
        *out = ISK_NIL;
        return true;
    }

    const void* pointer = lua_topointer(L, index);
    for (int i = 0; i < depth; i++) {
        if (seen[i] == pointer) {
            *out = ISK_NIL;
            return true;
        }
    }
    seen[depth] = pointer;

    lua_Integer length = 0;
    if (lua_table_is_list(L, index, &length)) {
        ObjList* list = isk_list_new(vm);
        if (list == NULL) {
            *out = ISK_NIL;
            return true;
        }
        isk_vm_push(vm, ISK_OBJ(list));
        for (lua_Integer i = 1; i <= length; i++) {
            Value item = ISK_NIL;
            lua_rawgeti(L, index, i);
            bool ok = lua_to_iskra(vm, L, -1, &item, seen, depth + 1);
            lua_pop(L, 1);
            if (!ok) {
                isk_vm_pop(vm);
                return false;
            }
            isk_vm_push(vm, item);
            isk_list_push(vm, list, item);
            isk_vm_pop(vm);
        }
        isk_vm_pop(vm);
        *out = ISK_OBJ(list);
        return true;
    }

    ObjMap* map = isk_map_new(vm);
    if (map == NULL) {
        *out = ISK_NIL;
        return true;
    }
    isk_vm_push(vm, ISK_OBJ(map));
    lua_pushnil(L);
    while (lua_next(L, index) != 0) {
        Value key = ISK_NIL;
        Value value = ISK_NIL;
        bool ok = lua_to_iskra(vm, L, -2, &key, seen, depth + 1);
        bool key_pushed = false;
        if (ok) {
            isk_vm_push(vm, key);
            key_pushed = true;
        }
        if (ok) ok = lua_to_iskra(vm, L, -1, &value, seen, depth + 1);
        if (ok) isk_vm_push(vm, value);
        if (ok) {
            isk_map_set(vm, map, key, value);
            isk_vm_pop(vm);
            isk_vm_pop(vm);
        }
        lua_pop(L, 1); /* pop the value, keep the key for lua_next */
        if (!ok) {
            if (key_pushed) isk_vm_pop(vm);
            isk_vm_pop(vm);
            return false;
        }
    }
    isk_vm_pop(vm);
    *out = ISK_OBJ(map);
    return true;
}

static bool lua_to_iskra(VM* vm, lua_State* L, int index, Value* out,
                         const void** seen, int depth) {
    index = lua_absindex(L, index);
    switch (lua_type(L, index)) {
        case LUA_TNIL:
            *out = ISK_NIL;
            return true;
        case LUA_TBOOLEAN:
            *out = ISK_BOOL(lua_toboolean(L, index) != 0);
            return true;
        case LUA_TNUMBER: {
            if (lua_isinteger(L, index)) {
                *out = ISK_INT((int64_t)lua_tointeger(L, index));
                return true;
            }
            lua_Number number = lua_tonumber(L, index);
            if (number >= (lua_Number)INT64_MIN && number <= (lua_Number)INT64_MAX &&
                number == (lua_Number)(int64_t)number) {
                *out = ISK_INT((int64_t)number);
            } else {
                *out = ISK_FLOAT((double)number);
            }
            return true;
        }
        case LUA_TSTRING: {
            size_t length = 0;
            const char* text = lua_tolstring(L, index, &length);
            if (length > (size_t)INT_MAX) length = (size_t)INT_MAX;
            *out = ISK_OBJ(isk_string_new(vm, text, (int)length));
            return true;
        }
        case LUA_TTABLE:
            return lua_table_to_iskra(vm, L, index, out, seen, depth);
        default: {
            size_t length = 0;
            const char* text = luaL_tolstring(L, index, &length);
            if (length > (size_t)INT_MAX) length = (size_t)INT_MAX;
            *out = ISK_OBJ(isk_string_new(vm, text, (int)length));
            lua_pop(L, 1);
            return true;
        }
    }
}

static bool lua_results_to_iskra(VM* vm, lua_State* L, int first, int count,
                                 Value* out) {
    if (count <= 0) {
        *out = ISK_NIL;
        return true;
    }
    if (count == 1) {
        const void* seen[LUA_BRIDGE_DEPTH];
        memset(seen, 0, sizeof(seen));
        return lua_to_iskra(vm, L, first, out, seen, 0);
    }

    ObjList* list = isk_list_new(vm);
    if (list == NULL) {
        *out = ISK_NIL;
        return true;
    }
    isk_vm_push(vm, ISK_OBJ(list));
    for (int i = 0; i < count; i++) {
        const void* seen[LUA_BRIDGE_DEPTH];
        memset(seen, 0, sizeof(seen));
        Value item = ISK_NIL;
        if (!lua_to_iskra(vm, L, first + i, &item, seen, 0)) {
            isk_vm_pop(vm);
            return false;
        }
        isk_vm_push(vm, item);
        isk_list_push(vm, list, item);
        isk_vm_pop(vm);
    }
    isk_vm_pop(vm);
    *out = ISK_OBJ(list);
    return true;
}

/* ------------------------------------------------------------------ */
/* helpers                                                             */
/* ------------------------------------------------------------------ */

static bool lua_arg_string(VM* vm, int argc, Value* args, int index,
                           const char* name, const char** out_text,
                           size_t* out_length) {
    if (argc <= index || !ISK_IS_OBJ(args[index]) ||
        ISK_AS_OBJ(args[index])->type != OBJ_STRING) {
        return isk_vm_runtime_error(vm, "lua.%s() expects a string argument", name);
    }
    ObjString* text = ISK_AS_STRING(args[index]);
    *out_text = text->chars;
    *out_length = (size_t)text->length;
    return true;
}

static bool lua_begin(VM* vm, lua_State** out_state, int* out_base) {
    bool ok = true;
    lua_State* L = lua_state_for(vm, &ok);
    if (L == NULL) {
        return isk_vm_runtime_error(vm, "lua: cannot initialize runtime");
    }
    if (!lua_checkstack(L, 32)) {
        return isk_vm_runtime_error(vm, "lua: stack overflow");
    }
    *out_base = lua_gettop(L);
    lua_pushcfunction(L, lua_traceback_handler);
    *out_state = L;
    return true;
}

static bool lua_call_chunk(VM* vm, lua_State* L, int base,
                           const char* code, size_t length, const char* name,
                           int nresults, int* out_count) {
    /* "t" rejects precompiled Lua bytecode: only text chunks are accepted. */
    int status = luaL_loadbufferx(L, code, length, name, "t");
    if (status == LUA_OK) {
        status = lua_pcall(L, 0, nresults, base + 1);
    }
    if (status != LUA_OK) {
        lua_report_error(vm, L);
        lua_settop(L, base);
        return false;
    }
    *out_count = lua_gettop(L) - (base + 1);
    return true;
}

static char* lua_read_file(const char* path, size_t* out_length) {
    FILE* file = fopen(path, "rb");
    if (file == NULL) return NULL;

    size_t capacity = 8192;
    size_t length = 0;
    char* data = (char*)malloc(capacity);
    if (data == NULL) {
        fclose(file);
        return NULL;
    }

    for (;;) {
        if (length + 4096 + 1 > capacity) {
            if (capacity >= LUA_BRIDGE_MAX_FILE) {
                free(data);
                fclose(file);
                return NULL;
            }
            size_t next = capacity * 2;
            if (next > LUA_BRIDGE_MAX_FILE) next = LUA_BRIDGE_MAX_FILE;
            char* grown = (char*)realloc(data, next);
            if (grown == NULL) {
                free(data);
                fclose(file);
                return NULL;
            }
            data = grown;
            capacity = next;
        }
        size_t got = fread(data + length, 1, 4096, file);
        length += got;
        if (got < 4096) break;
    }

    bool failed = ferror(file) != 0;
    fclose(file);
    if (failed) {
        free(data);
        return NULL;
    }
    data[length] = '\0';
    *out_length = length;
    return data;
}

/* ------------------------------------------------------------------ */
/* lua.* API                                                           */
/* ------------------------------------------------------------------ */

static bool bi_lua_run(VM* vm, int argc, Value* args, Value* out) {
    const char* code = NULL;
    size_t length = 0;
    if (!lua_arg_string(vm, argc, args, 0, "run", &code, &length)) return false;
    if (argc > 1 &&
        !(ISK_IS_OBJ(args[1]) && ISK_AS_OBJ(args[1])->type == OBJ_STRING)) {
        return isk_vm_runtime_error(vm, "lua.run() expects an optional string name");
    }
    const char* name = (argc > 1) ? ISK_AS_STRING(args[1])->chars : "=iskra";

    lua_State* L = NULL;
    int base = 0;
    if (!lua_begin(vm, &L, &base)) return false;

    int count = 0;
    bool ok = lua_call_chunk(vm, L, base, code, length, name, 0, &count);
    lua_settop(L, base);
    *out = ISK_NIL;
    return ok;
}

static bool bi_lua_eval(VM* vm, int argc, Value* args, Value* out) {
    const char* expression = NULL;
    size_t length = 0;
    if (!lua_arg_string(vm, argc, args, 0, "eval", &expression, &length))
        return false;

    if (length > (size_t)INT_MAX - 8) {
        return isk_vm_runtime_error(vm, "lua.eval(): expression is too long");
    }
    size_t total = length + 8;
    char* code = (char*)malloc(total);
    if (code == NULL) {
        return isk_vm_runtime_error(vm, "lua.eval(): out of memory");
    }
    memcpy(code, "return ", 7);
    memcpy(code + 7, expression, length + 1);

    lua_State* L = NULL;
    int base = 0;
    if (!lua_begin(vm, &L, &base)) {
        free(code);
        return false;
    }

    int count = 0;
    bool ok = lua_call_chunk(vm, L, base, code, length + 7, "=eval",
                             LUA_MULTRET, &count);
    free(code);
    if (!ok) {
        *out = ISK_NIL;
        return false;
    }
    ok = lua_results_to_iskra(vm, L, base + 2, count, out);
    lua_settop(L, base);
    return ok;
}

static bool bi_lua_do_file(VM* vm, int argc, Value* args, Value* out) {
    const char* path = NULL;
    size_t path_length = 0;
    if (!lua_arg_string(vm, argc, args, 0, "do_file", &path, &path_length))
        return false;
    (void)path_length;

    size_t length = 0;
    char* code = lua_read_file(path, &length);
    if (code == NULL) {
        return isk_vm_runtime_error(vm, "lua.do_file(): cannot read '%s'", path);
    }

    lua_State* L = NULL;
    int base = 0;
    if (!lua_begin(vm, &L, &base)) {
        free(code);
        return false;
    }

    int count = 0;
    bool ok = lua_call_chunk(vm, L, base, code, length, path, 0, &count);
    free(code);
    lua_settop(L, base);
    *out = ISK_NIL;
    return ok;
}

static bool bi_lua_get(VM* vm, int argc, Value* args, Value* out) {
    const char* name = NULL;
    size_t length = 0;
    if (!lua_arg_string(vm, argc, args, 0, "get", &name, &length))
        return false;
    (void)length;

    lua_State* L = NULL;
    int base = 0;
    if (!lua_begin(vm, &L, &base)) return false;

    lua_getglobal(L, name);
    const void* seen[LUA_BRIDGE_DEPTH];
    memset(seen, 0, sizeof(seen));
    bool ok = lua_to_iskra(vm, L, -1, out, seen, 0);
    lua_settop(L, base);
    return ok;
}

static bool bi_lua_set(VM* vm, int argc, Value* args, Value* out) {
    const char* name = NULL;
    size_t length = 0;
    if (!lua_arg_string(vm, argc, args, 0, "set", &name, &length))
        return false;
    (void)length;
    if (argc < 2) {
        return isk_vm_runtime_error(vm, "lua.set() expects a name and a value");
    }

    lua_State* L = NULL;
    int base = 0;
    if (!lua_begin(vm, &L, &base)) return false;

    Obj* seen[LUA_BRIDGE_DEPTH];
    memset(seen, 0, sizeof(seen));
    bool ok = lua_push_iskra(L, vm, args[1], seen, 0);
    if (ok) lua_setglobal(L, name);
    lua_settop(L, base);
    *out = ISK_NIL;
    return ok;
}

static bool bi_lua_call(VM* vm, int argc, Value* args, Value* out) {
    const char* name = NULL;
    size_t name_length = 0;
    if (!lua_arg_string(vm, argc, args, 0, "call", &name, &name_length))
        return false;
    (void)name_length;

    ObjList* list = NULL;
    if (argc > 1 && !ISK_IS_NIL(args[1])) {
        if (!ISK_IS_OBJ(args[1]) || ISK_AS_OBJ(args[1])->type != OBJ_LIST) {
            return isk_vm_runtime_error(vm, "lua.call() expects a list of arguments");
        }
        list = ISK_AS_LIST(args[1]);
    }

    lua_State* L = NULL;
    int base = 0;
    if (!lua_begin(vm, &L, &base)) return false;

    lua_getglobal(L, name);
    if (!lua_isfunction(L, -1)) {
        isk_vm_runtime_error(vm, "lua.call(): '%s' is not a function", name);
        lua_settop(L, base);
        return false;
    }

    int nargs = 0;
    if (list != NULL) {
        for (int i = 0; i < list->count; i++) {
            Obj* seen[LUA_BRIDGE_DEPTH];
            memset(seen, 0, sizeof(seen));
            if (!lua_push_iskra(L, vm, list->items[i], seen, 0)) {
                lua_settop(L, base);
                return isk_vm_runtime_error(vm, "lua.call(): cannot convert argument");
            }
            nargs++;
        }
    }

    int status = lua_pcall(L, nargs, LUA_MULTRET, base + 1);
    if (status != LUA_OK) {
        lua_report_error(vm, L);
        lua_settop(L, base);
        return false;
    }

    int count = lua_gettop(L) - (base + 1);
    bool ok = lua_results_to_iskra(vm, L, base + 2, count, out);
    lua_settop(L, base);
    return ok;
}

static bool bi_lua_version(VM* vm, int argc, Value* args, Value* out) {
    (void)args;
    if (argc != 0) {
        return isk_vm_runtime_error(vm, "lua.version() expects no arguments");
    }
    const char* version = LUA_RELEASE;
    *out = ISK_OBJ(isk_string_new(vm, version, (int)strlen(version)));
    return true;
}

static bool bi_lua_reset(VM* vm, int argc, Value* args, Value* out) {
    (void)args;
    if (argc != 0) {
        return isk_vm_runtime_error(vm, "lua.reset() expects no arguments");
    }
    if (g_lua != NULL && g_lua_vm == vm) {
        lua_close(g_lua);
        g_lua = NULL;
        g_lua_vm = NULL;
    }
    *out = ISK_NIL;
    return true;
}

/* ------------------------------------------------------------------ */
/* registration                                                        */
/* ------------------------------------------------------------------ */

static void add_lua(VM* vm, ObjMap* map, const char* name, NativeFn fn, int arity) {
    ObjString* key = isk_string_new(vm, name, (int)strlen(name));
    ObjNative* native = isk_native_new(vm, name, fn, arity);
    isk_vm_push(vm, ISK_OBJ(key));
    isk_vm_push(vm, ISK_OBJ(native));
    isk_map_set(vm, map, ISK_OBJ(key), ISK_OBJ(native));
    isk_vm_pop(vm);
    isk_vm_pop(vm);
}

void isk_install_lua(VM* vm) {
    ObjMap* map = isk_map_new(vm);
    isk_vm_push(vm, ISK_OBJ(map));

    add_lua(vm, map, "run", bi_lua_run, -1);
    add_lua(vm, map, "eval", bi_lua_eval, 1);
    add_lua(vm, map, "do_file", bi_lua_do_file, 1);
    add_lua(vm, map, "get", bi_lua_get, 1);
    add_lua(vm, map, "set", bi_lua_set, 2);
    add_lua(vm, map, "call", bi_lua_call, -1);
    add_lua(vm, map, "version", bi_lua_version, 0);
    add_lua(vm, map, "reset", bi_lua_reset, 0);

    isk_define_global(vm, "lua", ISK_OBJ(map));
    isk_vm_pop(vm);
}
