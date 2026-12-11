#include "value.h"
#include "opcodes.h"
#include "audio.h"
#include "plugin.h"
#include "rust_bridge.h"
#include "lua_bridge.h"
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <math.h>
#include <inttypes.h>

void isk_vm_push(VM* vm, Value value) {
    if (vm->stack_top >= vm->stack + ISK_STACK_MAX) {
        vm->has_error = true;
        snprintf(vm->error, sizeof(vm->error), "stack overflow");
        return;
    }
    *vm->stack_top++ = value;
}

Value isk_vm_pop(VM* vm) {
    return *--vm->stack_top;
}

Value isk_vm_peek(VM* vm, int distance) {
    return vm->stack_top[-1 - distance];
}

bool isk_vm_runtime_error(VM* vm, const char* fmt, ...) {
    if (vm->has_error) return false;
    vm->has_error = true;
    va_list args;
    va_start(args, fmt);
    vsnprintf(vm->error, sizeof(vm->error), fmt, args);
    va_end(args);
    return false;
}

void isk_define_global(VM* vm, const char* name, Value value) {
    isk_vm_push(vm, value);
    ObjString* key = isk_string_new(vm, name, (int)strlen(name));
    isk_vm_push(vm, ISK_OBJ(key));
    isk_map_set(vm, vm->globals, ISK_OBJ(key), value);
    isk_vm_pop(vm);
    isk_vm_pop(vm);
}

bool isk_vm_get_global(VM* vm, const char* name, Value* out) {
    ObjString* key = isk_string_new(vm, name, (int)strlen(name));
    isk_vm_push(vm, ISK_OBJ(key));
    bool found = isk_map_get(vm->globals, ISK_OBJ(key), out);
    isk_vm_pop(vm);
    return found;
}

void isk_define_native(VM* vm, const char* name, NativeFn fn, int arity) {
    ObjNative* native = isk_native_new(vm, name, fn, arity);
    isk_vm_push(vm, ISK_OBJ(native));
    isk_define_global(vm, name, ISK_OBJ(native));
    isk_vm_pop(vm);
}

void isk_vm_init(VM* vm) {
    memset(vm, 0, sizeof(VM));
    vm->stack_top = vm->stack;
    vm->gc_enabled = false;
    vm->next_gc = 1u << 20;
    vm->globals = isk_map_new(vm);
    isk_install_builtins(vm);
    isk_install_gfx(vm);
    isk_install_audio(vm);
    isk_install_plugin(vm);
    isk_install_rust(vm);
    isk_install_lua(vm);
    vm->gc_enabled = true;
}

void isk_vm_free(VM* vm) {
    isk_lua_shutdown(vm);
    isk_free_objects(vm);
    vm->stack_top = vm->stack;
    vm->frame_count = 0;
    vm->globals = NULL;
    vm->open_upvalues = NULL;
    memset(vm->global_cache, 0, sizeof(vm->global_cache));
}

static ObjUpvalue* capture_upvalue(VM* vm, Value* local) {
    ObjUpvalue* previous = NULL;
    ObjUpvalue* upvalue = vm->open_upvalues;
    while (upvalue && upvalue->location > local) {
        previous = upvalue;
        upvalue = upvalue->next;
    }
    if (upvalue && upvalue->location == local) return upvalue;
    ObjUpvalue* created = (ObjUpvalue*)isk_realloc(vm, NULL, 0, sizeof(ObjUpvalue));
    created->obj.type = OBJ_UPVALUE;
    created->obj.marked = false;
    created->obj.next = vm->objects;
    vm->objects = (Obj*)created;
    created->location = local;
    created->closed = ISK_NIL;
    created->next = upvalue;
    if (previous) previous->next = created;
    else vm->open_upvalues = created;
    return created;
}

static void close_upvalues(VM* vm, Value* last) {
    while (vm->open_upvalues && vm->open_upvalues->location >= last) {
        ObjUpvalue* upvalue = vm->open_upvalues;
        upvalue->closed = *upvalue->location;
        upvalue->location = &upvalue->closed;
        vm->open_upvalues = upvalue->next;
    }
}

static bool vm_throw(VM* vm, Value exception) {
    if (vm->try_count == 0) {
        ObjString* text = isk_value_to_string(vm, exception);
        isk_vm_runtime_error(vm, "uncaught exception: %s", text->chars);
        return false;
    }
    TryFrame target = vm->try_frames[--vm->try_count];
    while (vm->try_count > 0 &&
           vm->try_frames[vm->try_count - 1].frame_index > target.frame_index)
        vm->try_count--;
    Value* restore = vm->stack + target.stack_top;
    close_upvalues(vm, restore);
    vm->frame_count = target.frame_index + 1;
    vm->stack_top = restore;
    isk_vm_push(vm, exception);
    vm->frames[target.frame_index].ip = target.handler_ip;
    return true;
}

static inline bool fast_truthy(Value value) {
    if (value.type == VAL_BOOL) return value.as.boolean;
    if (value.type == VAL_INT) return value.as.integer != 0;
    if (value.type == VAL_FLOAT) return value.as.floating != 0.0;
    if (value.type == VAL_NIL) return false;
    return isk_is_truthy(value);
}

static bool as_index(Value value, int64_t* out) {
    if (value.type == VAL_INT) { *out = value.as.integer; return true; }
    if (value.type == VAL_FLOAT) {
        double d = value.as.floating;
        if (d == floor(d) && d >= -9.2e18 && d <= 9.2e18) {
            *out = (int64_t)d;
            return true;
        }
    }
    return false;
}

static bool numeric_pair(Value a, Value b, double* x, double* y) {
    if (!ISK_IS_NUM(a) || !ISK_IS_NUM(b)) return false;
    *x = ISK_IS_INT(a) ? (double)ISK_AS_INT(a) : ISK_AS_FLOAT(a);
    *y = ISK_IS_INT(b) ? (double)ISK_AS_INT(b) : ISK_AS_FLOAT(b);
    return true;
}

static bool value_compare(VM* vm, Value a, Value b, int* out, int depth) {
    if (depth > 100) { isk_vm_runtime_error(vm, "comparison nested too deeply"); return false; }
    if (ISK_IS_NUM(a) && ISK_IS_NUM(b)) {
        if (ISK_IS_INT(a) && ISK_IS_INT(b)) {
            int64_t x = ISK_AS_INT(a), y = ISK_AS_INT(b);
            *out = x < y ? -1 : (x > y ? 1 : 0);
            return true;
        }
        double x = ISK_IS_INT(a) ? (double)ISK_AS_INT(a) : ISK_AS_FLOAT(a);
        double y = ISK_IS_INT(b) ? (double)ISK_AS_INT(b) : ISK_AS_FLOAT(b);
        *out = x < y ? -1 : (x > y ? 1 : 0);
        return true;
    }
    if (a.type == VAL_OBJ && b.type == VAL_OBJ) {
        Obj* oa = ISK_AS_OBJ(a);
        Obj* ob = ISK_AS_OBJ(b);
        if (oa->type == OBJ_STRING && ob->type == OBJ_STRING) {
            ObjString* sa = (ObjString*)oa;
            ObjString* sb = (ObjString*)ob;
            int len = sa->length < sb->length ? sa->length : sb->length;
            int cmp = memcmp(sa->chars, sb->chars, (size_t)len);
            if (cmp == 0) cmp = sa->length < sb->length ? -1 : (sa->length > sb->length ? 1 : 0);
            *out = cmp < 0 ? -1 : (cmp > 0 ? 1 : 0);
            return true;
        }
        if (oa->type == OBJ_LIST && ob->type == OBJ_LIST) {
            ObjList* la = (ObjList*)oa;
            ObjList* lb = (ObjList*)ob;
            int n = la->count < lb->count ? la->count : lb->count;
            for (int i = 0; i < n; i++) {
                int cmp = 0;
                if (!value_compare(vm, la->items[i], lb->items[i], &cmp, depth + 1)) return false;
                if (cmp != 0) { *out = cmp; return true; }
            }
            *out = la->count < lb->count ? -1 : (la->count > lb->count ? 1 : 0);
            return true;
        }
    }
    isk_vm_runtime_error(vm, "cannot compare %s and %s", isk_type_name(a), isk_type_name(b));
    return false;
}

static void print_trace(VM* vm) {
    fprintf(stderr, "Runtime error: %s\n", vm->error);
    for (int i = vm->frame_count - 1; i >= 0; i--) {
        CallFrame* frame = &vm->frames[i];
        ObjFunction* fn = frame->closure->function;
        int line = 0;
        if (frame->ip > 0 && frame->ip - 1 < fn->chunk.count)
            line = fn->chunk.code[frame->ip - 1].line;
        fprintf(stderr, "  at %s (line %d)\n", fn->name ? fn->name->chars : "<script>", line);
    }
}

static bool run_binary(VM* vm, OpCode op, int line) {
    (void)line;
    Value a = isk_vm_peek(vm, 1);
    Value b = isk_vm_peek(vm, 0);
    Value result = ISK_NIL;

    switch (op) {
        case OP_ADD:
            if (ISK_IS_INT(a) && ISK_IS_INT(b)) {
                result = ISK_INT((int64_t)((uint64_t)ISK_AS_INT(a) + (uint64_t)ISK_AS_INT(b)));
            } else if (ISK_IS_NUM(a) && ISK_IS_NUM(b)) {
                double x, y; numeric_pair(a, b, &x, &y);
                result = ISK_FLOAT(x + y);
            } else if (a.type == VAL_OBJ && b.type == VAL_OBJ &&
                       ISK_AS_OBJ(a)->type == OBJ_STRING && ISK_AS_OBJ(b)->type == OBJ_STRING) {
                ObjString* sa = ISK_AS_STRING(a);
                ObjString* sb = ISK_AS_STRING(b);
                StringBuilder sbld;
                isk_sb_init(&sbld);
                isk_sb_append(&sbld, sa->chars, sa->length);
                isk_sb_append(&sbld, sb->chars, sb->length);
                int len;
                char* chars = isk_sb_take(&sbld, &len);
                result = ISK_OBJ(isk_string_take(vm, chars, len));
            } else if (a.type == VAL_OBJ && b.type == VAL_OBJ &&
                       ISK_AS_OBJ(a)->type == OBJ_LIST && ISK_AS_OBJ(b)->type == OBJ_LIST) {
                ObjList* la = ISK_AS_LIST(a);
                ObjList* lb = ISK_AS_LIST(b);
                ObjList* list = isk_list_new(vm);
                isk_vm_push(vm, ISK_OBJ(list));
                for (int i = 0; i < la->count; i++) isk_list_push(vm, list, la->items[i]);
                for (int i = 0; i < lb->count; i++) isk_list_push(vm, list, lb->items[i]);
                result = isk_vm_peek(vm, 0);
                isk_vm_pop(vm);
            } else {
                isk_vm_runtime_error(vm, "cannot add %s and %s", isk_type_name(a), isk_type_name(b));
                return false;
            }
            break;
        case OP_SUB: {
            double x, y;
            if (!numeric_pair(a, b, &x, &y)) {
                isk_vm_runtime_error(vm, "cannot subtract %s and %s", isk_type_name(a), isk_type_name(b));
                return false;
            }
            if (ISK_IS_INT(a) && ISK_IS_INT(b)) result = ISK_INT((int64_t)((uint64_t)ISK_AS_INT(a) - (uint64_t)ISK_AS_INT(b)));
            else result = ISK_FLOAT(x - y);
            break;
        }
        case OP_MUL: {
            if (ISK_IS_INT(a) && ISK_IS_INT(b)) {
                result = ISK_INT((int64_t)((uint64_t)ISK_AS_INT(a) * (uint64_t)ISK_AS_INT(b)));
            } else if (ISK_IS_NUM(a) && ISK_IS_NUM(b)) {
                double x, y; numeric_pair(a, b, &x, &y);
                result = ISK_FLOAT(x * y);
            } else if (a.type == VAL_OBJ && ISK_AS_OBJ(a)->type == OBJ_STRING && ISK_IS_INT(b)) {
                ObjString* s = ISK_AS_STRING(a);
                int64_t count = ISK_AS_INT(b);
                if (count < 0) count = 0;
                StringBuilder sbld;
                isk_sb_init(&sbld);
                for (int64_t i = 0; i < count; i++) isk_sb_append(&sbld, s->chars, s->length);
                int len; char* chars = isk_sb_take(&sbld, &len);
                result = ISK_OBJ(isk_string_take(vm, chars, len));
            } else if (b.type == VAL_OBJ && ISK_AS_OBJ(b)->type == OBJ_STRING && ISK_IS_INT(a)) {
                ObjString* s = ISK_AS_STRING(b);
                int64_t count = ISK_AS_INT(a);
                if (count < 0) count = 0;
                StringBuilder sbld;
                isk_sb_init(&sbld);
                for (int64_t i = 0; i < count; i++) isk_sb_append(&sbld, s->chars, s->length);
                int len; char* chars = isk_sb_take(&sbld, &len);
                result = ISK_OBJ(isk_string_take(vm, chars, len));
            } else if (a.type == VAL_OBJ && ISK_AS_OBJ(a)->type == OBJ_LIST && ISK_IS_INT(b)) {
                ObjList* src = ISK_AS_LIST(a);
                int64_t count = ISK_AS_INT(b);
                ObjList* list = isk_list_new(vm);
                isk_vm_push(vm, ISK_OBJ(list));
                for (int64_t n = 0; n < count; n++)
                    for (int i = 0; i < src->count; i++) isk_list_push(vm, list, src->items[i]);
                result = isk_vm_peek(vm, 0);
                isk_vm_pop(vm);
            } else {
                isk_vm_runtime_error(vm, "cannot multiply %s and %s", isk_type_name(a), isk_type_name(b));
                return false;
            }
            break;
        }
        case OP_DIV: {
            double x, y;
            if (!numeric_pair(a, b, &x, &y)) {
                isk_vm_runtime_error(vm, "cannot divide %s by %s", isk_type_name(a), isk_type_name(b));
                return false;
            }
            if (y == 0.0) { isk_vm_runtime_error(vm, "division by zero"); return false; }
            result = ISK_FLOAT(x / y);
            break;
        }
        case OP_FLOORDIV: {
            if (ISK_IS_INT(a) && ISK_IS_INT(b)) {
                int64_t x = ISK_AS_INT(a), y = ISK_AS_INT(b);
                if (y == 0) { isk_vm_runtime_error(vm, "division by zero"); return false; }
                int64_t q = x / y;
                int64_t r = x % y;
                if (r != 0 && ((r < 0) != (y < 0))) q--;
                result = ISK_INT(q);
            } else {
                double x, y;
                if (!numeric_pair(a, b, &x, &y)) {
                    isk_vm_runtime_error(vm, "cannot floor-divide %s by %s", isk_type_name(a), isk_type_name(b));
                    return false;
                }
                if (y == 0.0) { isk_vm_runtime_error(vm, "division by zero"); return false; }
                result = ISK_FLOAT(floor(x / y));
            }
            break;
        }
        case OP_MOD: {
            if (ISK_IS_INT(a) && ISK_IS_INT(b)) {
                int64_t x = ISK_AS_INT(a), y = ISK_AS_INT(b);
                if (y == 0) { isk_vm_runtime_error(vm, "modulo by zero"); return false; }
                int64_t r = x % y;
                if (r != 0 && ((r < 0) != (y < 0))) r += y;
                result = ISK_INT(r);
            } else {
                double x, y;
                if (!numeric_pair(a, b, &x, &y)) {
                    isk_vm_runtime_error(vm, "cannot modulo %s by %s", isk_type_name(a), isk_type_name(b));
                    return false;
                }
                if (y == 0.0) { isk_vm_runtime_error(vm, "modulo by zero"); return false; }
                double r = fmod(x, y);
                if (r != 0.0 && ((r < 0) != (y < 0))) r += y;
                result = ISK_FLOAT(r);
            }
            break;
        }
        case OP_POW: {
            if (ISK_IS_INT(a) && ISK_IS_INT(b) && ISK_AS_INT(b) >= 0) {
                uint64_t base = (uint64_t)ISK_AS_INT(a);
                uint64_t exp = (uint64_t)ISK_AS_INT(b);
                uint64_t out = 1;
                while (exp) {
                    if (exp & 1) out *= base;
                    base *= base;
                    exp >>= 1;
                }
                result = ISK_INT((int64_t)out);
            } else {
                double x, y;
                if (!numeric_pair(a, b, &x, &y)) {
                    isk_vm_runtime_error(vm, "cannot exponentiate %s and %s", isk_type_name(a), isk_type_name(b));
                    return false;
                }
                result = ISK_FLOAT(pow(x, y));
            }
            break;
        }
        case OP_EQ: result = ISK_BOOL(isk_values_equal(a, b)); break;
        case OP_NEQ: result = ISK_BOOL(!isk_values_equal(a, b)); break;
        case OP_LT: case OP_LE: case OP_GT: case OP_GE: {
            int cmp = 0;
            if (!value_compare(vm, a, b, &cmp, 0)) return false;
            if (op == OP_LT) result = ISK_BOOL(cmp < 0);
            else if (op == OP_LE) result = ISK_BOOL(cmp <= 0);
            else if (op == OP_GT) result = ISK_BOOL(cmp > 0);
            else result = ISK_BOOL(cmp >= 0);
            break;
        }
        case OP_BAND: case OP_BOR: case OP_BXOR: case OP_SHL: case OP_SHR: {
            if (!ISK_IS_INT(a) || !ISK_IS_INT(b)) {
                isk_vm_runtime_error(vm, "bitwise operators need integers");
                return false;
            }
            int64_t x = ISK_AS_INT(a), y = ISK_AS_INT(b);
            if (op == OP_BAND) result = ISK_INT(x & y);
            else if (op == OP_BOR) result = ISK_INT(x | y);
            else if (op == OP_BXOR) result = ISK_INT(x ^ y);
            else if (op == OP_SHL) {
                if (y < 0 || y > 63) { isk_vm_runtime_error(vm, "shift count out of range"); return false; }
                result = ISK_INT((int64_t)((uint64_t)x << y));
            } else {
                if (y < 0 || y > 63) { isk_vm_runtime_error(vm, "shift count out of range"); return false; }
                result = ISK_INT(x >> y);
            }
            break;
        }
        default: break;
    }
    vm->stack_top -= 2;
    isk_vm_push(vm, result);
    return true;
}

/* Dispatch-loop stack accessors.  Keeping these as macros avoids a function
 * call per push/pop/peek, which dominates arithmetic-heavy code. */
#define RUN_PUSH(value) do { \
    if (vm->stack_top >= vm->stack + ISK_STACK_MAX) { \
        vm->has_error = true; \
        snprintf(vm->error, sizeof(vm->error), "stack overflow"); \
    } else { \
        *vm->stack_top++ = (value); \
    } \
} while (0)
#define RUN_POP() (*--vm->stack_top)
#define RUN_PEEK(distance) (vm->stack_top[-1 - (distance)])

bool isk_vm_run(VM* vm, ObjFunction* script) {
    vm->stack_top = vm->stack;
    vm->frame_count = 0;
    vm->has_error = false;
    vm->error[0] = '\0';
    vm->open_upvalues = NULL;
    vm->try_count = 0;
    vm->gc_enabled = false;
    ObjClosure* closure = isk_closure_new(vm, script);
    RUN_PUSH(ISK_OBJ(closure));
    CallFrame* frame = &vm->frames[vm->frame_count++];
    frame->closure = closure;
    frame->ip = 0;
    frame->slots = vm->stack;
    Instruction* code = closure->function->chunk.code;
    Instruction* ip = code;
    Value* slots = frame->slots;
    Value* consts = closure->function->chunk.constants;
    ObjMap* globals = vm->globals;
    vm->gc_enabled = true;

    for (;;) {
        const Instruction* ins = ip++;
        switch ((OpCode)ins->op) {
            case OP_CONST:
                RUN_PUSH(consts[ins->a]);
                break;
            case OP_NIL: RUN_PUSH(ISK_NIL); break;
            case OP_TRUE: RUN_PUSH(ISK_BOOL(true)); break;
            case OP_FALSE: RUN_PUSH(ISK_BOOL(false)); break;
            case OP_POP: if (vm->stack_top > vm->stack) vm->stack_top--; break;
            case OP_DUP: {
                Value top = RUN_PEEK(0);
                RUN_PUSH(top);
                break;
            }
            case OP_DUP2: {
                Value a = RUN_PEEK(1);
                Value b = RUN_PEEK(0);
                RUN_PUSH(a);
                RUN_PUSH(b);
                break;
            }
            case OP_GET_LOCAL: RUN_PUSH(slots[ins->a]); break;
            case OP_SET_LOCAL: slots[ins->a] = RUN_PEEK(0); break;
            case OP_GET_GLOBAL: {
                ObjString* name = ISK_AS_STRING(consts[ins->a]);
                uint32_t ci = ((uint32_t)(uintptr_t)name >> 4) & (ISK_GLOBAL_CACHE_SIZE - 1);
                GlobalCache* gc = &vm->global_cache[ci];
                if (gc->name == name && gc->version == globals->version) {
                    RUN_PUSH(globals->entries[gc->entry].value);
                    break;
                }
                Value value;
                int entry = 0;
                if (!isk_map_lookup(globals, ISK_OBJ(name), &value, &entry)) {
                    isk_vm_runtime_error(vm, "undefined variable '%s'", name->chars);
                    break;
                }
                gc->name = name;
                gc->entry = entry;
                gc->version = globals->version;
                RUN_PUSH(value);
                break;
            }
            case OP_DEFINE_GLOBAL: {
                Value name = consts[ins->a];
                Value value = RUN_PEEK(0);
                if (!isk_map_set(vm, globals, name, value)) {
                    isk_vm_runtime_error(vm, "invalid global name");
                    break;
                }
                vm->stack_top--;
                break;
            }
            case OP_SET_GLOBAL: {
                ObjString* name = ISK_AS_STRING(consts[ins->a]);
                Value value = RUN_PEEK(0);
                uint32_t ci = ((uint32_t)(uintptr_t)name >> 4) & (ISK_GLOBAL_CACHE_SIZE - 1);
                GlobalCache* gc = &vm->global_cache[ci];
                if (gc->name == name && gc->version == globals->version) {
                    globals->entries[gc->entry].value = value;
                    break;
                }
                Value old;
                int entry = 0;
                if (!isk_map_lookup(globals, ISK_OBJ(name), &old, &entry)) {
                    isk_vm_runtime_error(vm, "undefined variable '%s'", name->chars);
                    break;
                }
                globals->entries[entry].value = value;
                gc->name = name;
                gc->entry = entry;
                gc->version = globals->version;
                break;
            }
            case OP_GET_UPVAL:
                RUN_PUSH(*frame->closure->upvalues[ins->a]->location);
                break;
            case OP_SET_UPVAL:
                *frame->closure->upvalues[ins->a]->location = RUN_PEEK(0);
                break;
            case OP_GET_INDEX: {
                Value object = RUN_PEEK(1);
                Value index = RUN_PEEK(0);
                Value result = ISK_NIL;
                if (object.type == VAL_OBJ && ISK_AS_OBJ(object)->type == OBJ_MAP) {
                    if (!isk_map_get(ISK_AS_MAP(object), index, &result)) {
                        isk_vm_runtime_error(vm, "key not found in map");
                        break;
                    }
                } else if (object.type == VAL_OBJ && ISK_AS_OBJ(object)->type == OBJ_LIST) {
                    int64_t i;
                    if (!as_index(index, &i)) { isk_vm_runtime_error(vm, "list index must be an integer"); break; }
                    if (!isk_list_get(ISK_AS_LIST(object), i, &result)) {
                        isk_vm_runtime_error(vm, "list index out of range");
                        break;
                    }
                } else if (object.type == VAL_OBJ && ISK_AS_OBJ(object)->type == OBJ_STRING) {
                    int64_t i;
                    if (!as_index(index, &i)) { isk_vm_runtime_error(vm, "string index must be an integer"); break; }
                    ObjString* s = ISK_AS_STRING(object);
                    if (i < 0) i += s->length;
                    if (i < 0 || i >= s->length) { isk_vm_runtime_error(vm, "string index out of range"); break; }
                    result = ISK_OBJ(isk_string_new(vm, &s->chars[i], 1));
                } else if (object.type == VAL_OBJ && ISK_AS_OBJ(object)->type == OBJ_INSTANCE) {
                    ObjInstance* inst = (ObjInstance*)ISK_AS_OBJ(object);
                    if (isk_map_get(inst->fields, index, &result)) {
                        /* field hit */
                    } else if (index.type == VAL_OBJ && ISK_AS_OBJ(index)->type == OBJ_STRING) {
                        ObjClosure* method = isk_class_find_method(inst->klass, ISK_AS_STRING(index));
                        if (!method) {
                            isk_vm_runtime_error(vm, "instance of '%s' has no attribute '%s'",
                                inst->klass->name ? inst->klass->name->chars : "?",
                                ISK_AS_STRING(index)->chars);
                            break;
                        }
                        result = ISK_OBJ(isk_bound_method_new(vm, object, method));
                    } else {
                        isk_vm_runtime_error(vm, "instance field name must be a string");
                        break;
                    }
                } else if (object.type == VAL_OBJ && ISK_AS_OBJ(object)->type == OBJ_CLASS) {
                    if (index.type == VAL_OBJ && ISK_AS_OBJ(index)->type == OBJ_STRING) {
                        ObjClosure* method = isk_class_find_method((ObjClass*)ISK_AS_OBJ(object),
                                                                   ISK_AS_STRING(index));
                        if (!method) {
                            isk_vm_runtime_error(vm, "class has no method '%s'", ISK_AS_STRING(index)->chars);
                            break;
                        }
                        result = ISK_OBJ(method);
                    } else {
                        isk_vm_runtime_error(vm, "class method name must be a string");
                        break;
                    }
                } else if (object.type == VAL_OBJ && ISK_AS_OBJ(object)->type == OBJ_RANGE) {
                    int64_t i;
                    if (!as_index(index, &i)) { isk_vm_runtime_error(vm, "range index must be an integer"); break; }
                    ObjRange* r = (ObjRange*)ISK_AS_OBJ(object);
                    int64_t count = r->step > 0 ? (r->stop - r->start + r->step - 1) / r->step
                                                : (r->start - r->stop - r->step - 1) / (-r->step);
                    if (count < 0) count = 0;
                    if (i < 0) i += count;
                    if (i < 0 || i >= count) { isk_vm_runtime_error(vm, "range index out of range"); break; }
                    result = ISK_INT(r->start + i * r->step);
                } else {
                    isk_vm_runtime_error(vm, "%s is not indexable", isk_type_name(object));
                    break;
                }
                vm->stack_top -= 2;
                RUN_PUSH(result);
                break;
            }
            case OP_SET_INDEX: {
                Value object = RUN_PEEK(2);
                Value index = RUN_PEEK(1);
                Value value = RUN_PEEK(0);
                if (object.type == VAL_OBJ && ISK_AS_OBJ(object)->type == OBJ_MAP) {
                    if (!isk_map_set(vm, ISK_AS_MAP(object), index, value)) {
                        isk_vm_runtime_error(vm, "map keys must be nil, bool, int, float or string");
                        break;
                    }
                } else if (object.type == VAL_OBJ && ISK_AS_OBJ(object)->type == OBJ_LIST) {
                    int64_t i;
                    if (!as_index(index, &i)) { isk_vm_runtime_error(vm, "list index must be an integer"); break; }
                    ObjList* list = ISK_AS_LIST(object);
                    if (i < 0) i += list->count;
                    if (i < 0 || i >= list->count) { isk_vm_runtime_error(vm, "list index out of range"); break; }
                    list->items[i] = value;
                } else if (object.type == VAL_OBJ && ISK_AS_OBJ(object)->type == OBJ_INSTANCE) {
                    ObjInstance* inst = (ObjInstance*)ISK_AS_OBJ(object);
                    if (!(index.type == VAL_OBJ && ISK_AS_OBJ(index)->type == OBJ_STRING)) {
                        isk_vm_runtime_error(vm, "instance field name must be a string");
                        break;
                    }
                    if (!isk_map_set(vm, inst->fields, index, value)) {
                        isk_vm_runtime_error(vm, "invalid field name");
                        break;
                    }
                } else {
                    isk_vm_runtime_error(vm, "%s does not support item assignment", isk_type_name(object));
                    break;
                }
                vm->stack_top -= 3;
                RUN_PUSH(value);
                break;
            }
            /* Integer fast paths: skip the run_binary call for the most common case. */
            case OP_ADD: {
                Value a = vm->stack_top[-2];
                Value b = vm->stack_top[-1];
                if (a.type == VAL_INT && b.type == VAL_INT) {
                    vm->stack_top[-2] = ISK_INT((int64_t)((uint64_t)a.as.integer + (uint64_t)b.as.integer));
                    vm->stack_top--;
                    break;
                }
                if (!run_binary(vm, OP_ADD, ins->line)) break;
                break;
            }
            case OP_SUB: {
                Value a = vm->stack_top[-2];
                Value b = vm->stack_top[-1];
                if (a.type == VAL_INT && b.type == VAL_INT) {
                    vm->stack_top[-2] = ISK_INT((int64_t)((uint64_t)a.as.integer - (uint64_t)b.as.integer));
                    vm->stack_top--;
                    break;
                }
                if (!run_binary(vm, OP_SUB, ins->line)) break;
                break;
            }
            case OP_MUL: {
                Value a = vm->stack_top[-2];
                Value b = vm->stack_top[-1];
                if (a.type == VAL_INT && b.type == VAL_INT) {
                    vm->stack_top[-2] = ISK_INT((int64_t)((uint64_t)a.as.integer * (uint64_t)b.as.integer));
                    vm->stack_top--;
                    break;
                }
                if (!run_binary(vm, OP_MUL, ins->line)) break;
                break;
            }
            case OP_LT: {
                Value a = vm->stack_top[-2];
                Value b = vm->stack_top[-1];
                if (a.type == VAL_INT && b.type == VAL_INT) {
                    vm->stack_top[-2] = ISK_BOOL(a.as.integer < b.as.integer);
                    vm->stack_top--;
                    break;
                }
                if (!run_binary(vm, OP_LT, ins->line)) break;
                break;
            }
            case OP_LE: {
                Value a = vm->stack_top[-2];
                Value b = vm->stack_top[-1];
                if (a.type == VAL_INT && b.type == VAL_INT) {
                    vm->stack_top[-2] = ISK_BOOL(a.as.integer <= b.as.integer);
                    vm->stack_top--;
                    break;
                }
                if (!run_binary(vm, OP_LE, ins->line)) break;
                break;
            }
            case OP_GT: {
                Value a = vm->stack_top[-2];
                Value b = vm->stack_top[-1];
                if (a.type == VAL_INT && b.type == VAL_INT) {
                    vm->stack_top[-2] = ISK_BOOL(a.as.integer > b.as.integer);
                    vm->stack_top--;
                    break;
                }
                if (!run_binary(vm, OP_GT, ins->line)) break;
                break;
            }
            case OP_GE: {
                Value a = vm->stack_top[-2];
                Value b = vm->stack_top[-1];
                if (a.type == VAL_INT && b.type == VAL_INT) {
                    vm->stack_top[-2] = ISK_BOOL(a.as.integer >= b.as.integer);
                    vm->stack_top--;
                    break;
                }
                if (!run_binary(vm, OP_GE, ins->line)) break;
                break;
            }
            case OP_EQ: {
                Value a = vm->stack_top[-2];
                Value b = vm->stack_top[-1];
                if (a.type == VAL_INT && b.type == VAL_INT) {
                    vm->stack_top[-2] = ISK_BOOL(a.as.integer == b.as.integer);
                    vm->stack_top--;
                    break;
                }
                if (!run_binary(vm, OP_EQ, ins->line)) break;
                break;
            }
            case OP_NEQ: {
                Value a = vm->stack_top[-2];
                Value b = vm->stack_top[-1];
                if (a.type == VAL_INT && b.type == VAL_INT) {
                    vm->stack_top[-2] = ISK_BOOL(a.as.integer != b.as.integer);
                    vm->stack_top--;
                    break;
                }
                if (!run_binary(vm, OP_NEQ, ins->line)) break;
                break;
            }
            case OP_FLOORDIV: {
                Value a = vm->stack_top[-2];
                Value b = vm->stack_top[-1];
                if (a.type == VAL_INT && b.type == VAL_INT) {
                    int64_t x = a.as.integer, y = b.as.integer;
                    if (y == 0) { isk_vm_runtime_error(vm, "division by zero"); break; }
                    int64_t q = x / y;
                    int64_t r = x % y;
                    if (r != 0 && ((r < 0) != (y < 0))) q--;
                    vm->stack_top[-2] = ISK_INT(q);
                    vm->stack_top--;
                    break;
                }
                if (!run_binary(vm, OP_FLOORDIV, ins->line)) break;
                break;
            }
            case OP_MOD: {
                Value a = vm->stack_top[-2];
                Value b = vm->stack_top[-1];
                if (a.type == VAL_INT && b.type == VAL_INT) {
                    int64_t x = a.as.integer, y = b.as.integer;
                    if (y == 0) { isk_vm_runtime_error(vm, "modulo by zero"); break; }
                    int64_t r = x % y;
                    if (r != 0 && ((r < 0) != (y < 0))) r += y;
                    vm->stack_top[-2] = ISK_INT(r);
                    vm->stack_top--;
                    break;
                }
                if (!run_binary(vm, OP_MOD, ins->line)) break;
                break;
            }
            case OP_DIV: case OP_POW: case OP_BAND: case OP_BOR:
            case OP_BXOR: case OP_SHL: case OP_SHR:
                if (!run_binary(vm, (OpCode)ins->op, ins->line)) break;
                break;
            case OP_NEG: {
                Value value = RUN_PEEK(0);
                if (ISK_IS_INT(value)) value = ISK_INT((int64_t)(0 - (uint64_t)ISK_AS_INT(value)));
                else if (ISK_IS_FLOAT(value)) value = ISK_FLOAT(-ISK_AS_FLOAT(value));
                else { isk_vm_runtime_error(vm, "cannot negate %s", isk_type_name(value)); break; }
                vm->stack_top[-1] = value;
                break;
            }
            case OP_NOT: vm->stack_top[-1] = ISK_BOOL(!fast_truthy(vm->stack_top[-1])); break;
            case OP_BNOT: {
                Value value = RUN_PEEK(0);
                if (!ISK_IS_INT(value)) { isk_vm_runtime_error(vm, "bitwise not needs an integer"); break; }
                vm->stack_top[-1] = ISK_INT(~ISK_AS_INT(value));
                break;
            }
            case OP_JUMP: ip += ins->a; break;
            case OP_JUMP_IF_FALSE:
                if (!fast_truthy(RUN_PEEK(0))) ip += ins->a;
                break;
            case OP_JUMP_IF_TRUE:
                if (fast_truthy(RUN_PEEK(0))) ip += ins->a;
                break;
            case OP_CALL: {
                int argc = ins->a;
                Value callee = vm->stack_top[-argc - 1];
                if (callee.type == VAL_OBJ && ISK_AS_OBJ(callee)->type == OBJ_CLOSURE) {
                    ObjClosure* cl = ISK_AS_CLOSURE(callee);
                    if (argc != cl->function->arity) {
                        isk_vm_runtime_error(vm, "function '%s' expects %d arguments, got %d",
                            cl->function->name ? cl->function->name->chars : "?", cl->function->arity, argc);
                        break;
                    }
                    if (vm->frame_count >= ISK_MAX_FRAMES) {
                        isk_vm_runtime_error(vm, "call stack overflow");
                        break;
                    }
                    if (vm->stack_top - vm->stack + ISK_MAX_LOCALS >= ISK_STACK_MAX) {
                        isk_vm_runtime_error(vm, "value stack overflow");
                        break;
                    }
                    frame->ip = (int)(ip - code);
                    CallFrame* new_frame = &vm->frames[vm->frame_count++];
                    new_frame->closure = cl;
                    new_frame->ip = 0;
                    new_frame->slots = vm->stack_top - argc - 1;
                    frame = new_frame;
                    slots = new_frame->slots;
                    consts = cl->function->chunk.constants;
                    code = cl->function->chunk.code;
                    ip = code;
                } else if (callee.type == VAL_OBJ && ISK_AS_OBJ(callee)->type == OBJ_NATIVE) {
                    ObjNative* native = ISK_AS_NATIVE(callee);
                    if (native->arity >= 0 && argc != native->arity) {
                        isk_vm_runtime_error(vm, "%s() expects %d arguments, got %d",
                            native->name, native->arity, argc);
                        break;
                    }
                    Value result = ISK_NIL;
                    if (!native->fn(vm, argc, vm->stack_top - argc, &result)) {
                        if (!vm->has_error) isk_vm_runtime_error(vm, "native function failed");
                        break;
                    }
                    vm->stack_top -= argc + 1;
                    RUN_PUSH(result);
                } else if (callee.type == VAL_OBJ && ISK_AS_OBJ(callee)->type == OBJ_BOUND_METHOD) {
                    ObjBoundMethod* bound = (ObjBoundMethod*)ISK_AS_OBJ(callee);
                    ObjClosure* cl = bound->method;
                    if (argc + 1 != cl->function->arity) {
                        isk_vm_runtime_error(vm, "method '%s' expects %d arguments, got %d",
                            cl->function->name ? cl->function->name->chars : "?",
                            cl->function->arity - 1, argc);
                        break;
                    }
                    if (vm->frame_count >= ISK_MAX_FRAMES) {
                        isk_vm_runtime_error(vm, "call stack overflow");
                        break;
                    }
                    Value* base = vm->stack_top - argc - 1;
                    memmove(base + 2, base + 1, sizeof(Value) * (size_t)argc);
                    base[0] = ISK_OBJ(cl);
                    base[1] = bound->receiver;
                    vm->stack_top++;
                    frame->ip = (int)(ip - code);
                    CallFrame* new_frame = &vm->frames[vm->frame_count++];
                    new_frame->closure = cl;
                    new_frame->ip = 0;
                    new_frame->slots = base;
                    frame = new_frame;
                    slots = new_frame->slots;
                    consts = cl->function->chunk.constants;
                    code = cl->function->chunk.code;
                    ip = code;
                } else {
                    isk_vm_runtime_error(vm, "%s is not callable", isk_type_name(callee));
                    break;
                }
                break;
            }
            case OP_CLOSURE: {
                ObjFunction* function = (ObjFunction*)ISK_AS_OBJ(consts[ins->a]);
                ObjClosure* closure = isk_closure_new(vm, function);
                RUN_PUSH(ISK_OBJ(closure));
                for (int i = 0; i < function->upvalue_count; i++) {
                    if (function->upvalue_is_local[i]) {
                        closure->upvalues[i] = capture_upvalue(vm, slots + function->upvalue_index[i]);
                    } else {
                        closure->upvalues[i] = frame->closure->upvalues[function->upvalue_index[i]];
                    }
                }
                break;
            }
            case OP_RETURN: {
                Value* return_slots = slots;
                Value result = RUN_POP();
                close_upvalues(vm, return_slots);
                vm->frame_count--;
                if (vm->frame_count == 0) {
                    vm->stack_top = vm->stack;
                    RUN_PUSH(result);
                    return true;
                }
                vm->stack_top = return_slots;
                RUN_PUSH(result);
                frame = &vm->frames[vm->frame_count - 1];
                slots = frame->slots;
                consts = frame->closure->function->chunk.constants;
                code = frame->closure->function->chunk.code;
                ip = code + frame->ip;
                break;
            }
            case OP_BUILD_LIST: {
                int count = ins->a;
                ObjList* list = isk_list_new(vm);
                RUN_PUSH(ISK_OBJ(list));
                Value* first = vm->stack_top - count - 1;
                for (int i = 0; i < count; i++) isk_list_push(vm, list, first[i]);
                Value result = RUN_PEEK(0);
                vm->stack_top -= count + 1;
                RUN_PUSH(result);
                break;
            }
            case OP_BUILD_MAP: {
                int count = ins->a;
                ObjMap* map = isk_map_new(vm);
                RUN_PUSH(ISK_OBJ(map));
                Value* first = vm->stack_top - count * 2 - 1;
                for (int i = 0; i < count; i++) {
                    if (!isk_map_set(vm, map, first[i * 2], first[i * 2 + 1])) {
                        isk_vm_runtime_error(vm, "map keys must be nil, bool, int, float or string");
                        break;
                    }
                }
                if (vm->has_error) break;
                Value result = RUN_PEEK(0);
                vm->stack_top -= count * 2 + 1;
                RUN_PUSH(result);
                break;
            }
            case OP_ITER_NEW: {
                Value iterable = RUN_PEEK(0);
                ObjIterator* it = isk_iterator_new(vm, iterable);
                if (!it) {
                    isk_vm_runtime_error(vm, "%s is not iterable", isk_type_name(iterable));
                    break;
                }
                vm->stack_top[-1] = ISK_OBJ(it);
                break;
            }
            case OP_ITER_NEXT: {
                ObjIterator* it = (ObjIterator*)ISK_AS_OBJ(RUN_PEEK(0));
                if (it->kind == ITER_RANGE) {
                    if (it->step > 0 ? it->current >= it->stop : it->current <= it->stop) {
                        vm->stack_top--;
                        ip += ins->a;
                    } else {
                        *vm->stack_top++ = ISK_INT(it->current);
                        it->current += it->step;
                    }
                    break;
                }
                if (it->kind == ITER_LIST) {
                    ObjList* list = ISK_AS_LIST(it->source);
                    if (it->index >= list->count) {
                        vm->stack_top--;
                        ip += ins->a;
                    } else {
                        *vm->stack_top++ = list->items[it->index++];
                    }
                    break;
                }
                Value value;
                if (!isk_iterator_next(vm, it, &value)) {
                    vm->stack_top--;
                    ip += ins->a;
                } else {
                    RUN_PUSH(value);
                }
                break;
            }
            case OP_CLOSE_UPVALUE:
                close_upvalues(vm, vm->stack_top - 1);
                vm->stack_top--;
                break;
            case OP_CLASS: {
                ObjString* name = ISK_AS_STRING(consts[ins->a]);
                Value base_value = RUN_PEEK(0);
                ObjClass* base = NULL;
                if (base_value.type == VAL_OBJ && ISK_AS_OBJ(base_value)->type == OBJ_CLASS) {
                    base = (ObjClass*)ISK_AS_OBJ(base_value);
                } else if (!ISK_IS_NIL(base_value)) {
                    isk_vm_runtime_error(vm, "base class must be a class");
                    break;
                }
                ObjClass* klass = isk_class_new(vm, name, base);
                vm->stack_top[-1] = ISK_OBJ(klass);
                break;
            }
            case OP_METHOD: {
                ObjString* name = ISK_AS_STRING(frame->closure->function->chunk.constants[ins->a]);
                Value method = RUN_PEEK(0);
                Value class_value = RUN_PEEK(1);
                if (!(class_value.type == VAL_OBJ && ISK_AS_OBJ(class_value)->type == OBJ_CLASS)) {
                    isk_vm_runtime_error(vm, "cannot define a method outside a class");
                    break;
                }
                if (!isk_map_set(vm, ((ObjClass*)ISK_AS_OBJ(class_value))->methods, ISK_OBJ(name), method)) {
                    isk_vm_runtime_error(vm, "invalid method name");
                    break;
                }
                vm->stack_top--;
                break;
            }
            case OP_NEW: {
                int argc = ins->a;
                Value class_value = vm->stack_top[-argc - 1];
                if (!(class_value.type == VAL_OBJ && ISK_AS_OBJ(class_value)->type == OBJ_CLASS)) {
                    isk_vm_runtime_error(vm, "can only instantiate classes");
                    break;
                }
                ObjClass* klass = (ObjClass*)ISK_AS_OBJ(class_value);
                ObjInstance* instance = isk_instance_new(vm, klass);
                ObjClosure* init = isk_class_find_method_cstr(klass, "init", 4);
                if (!init) {
                    if (argc != 0) {
                        isk_vm_runtime_error(vm, "class '%s' takes no constructor arguments",
                            klass->name ? klass->name->chars : "?");
                        break;
                    }
                    vm->stack_top[-1] = ISK_OBJ(instance);
                    break;
                }
                if (init->function->arity != argc + 1) {
                    isk_vm_runtime_error(vm, "constructor of '%s' expects %d arguments, got %d",
                        klass->name ? klass->name->chars : "?", init->function->arity - 1, argc);
                    break;
                }
                if (vm->frame_count >= ISK_MAX_FRAMES) {
                    isk_vm_runtime_error(vm, "call stack overflow");
                    break;
                }
                Value* base = vm->stack_top - argc - 1;
                memmove(base + 2, base + 1, sizeof(Value) * (size_t)argc);
                base[0] = ISK_OBJ(init);
                base[1] = ISK_OBJ(instance);
                vm->stack_top++;
                frame->ip = (int)(ip - code);
                CallFrame* new_frame = &vm->frames[vm->frame_count++];
                new_frame->closure = init;
                new_frame->ip = 0;
                new_frame->slots = base;
                frame = new_frame;
                slots = new_frame->slots;
                consts = init->function->chunk.constants;
                code = init->function->chunk.code;
                ip = code;
                break;
            }
            case OP_TRY_BEGIN: {
                if (vm->try_count >= ISK_MAX_TRY) {
                    isk_vm_runtime_error(vm, "too many nested try blocks");
                    break;
                }
                TryFrame* tf = &vm->try_frames[vm->try_count++];
                tf->frame_index = vm->frame_count - 1;
                tf->stack_top = (int)(vm->stack_top - vm->stack);
                tf->handler_ip = (int)(ip - code) + ins->a;
                break;
            }
            case OP_TRY_END:
                if (vm->try_count > 0) vm->try_count--;
                break;
            case OP_THROW: {
                Value exception = RUN_POP();
                if (vm_throw(vm, exception)) {
                    frame = &vm->frames[vm->frame_count - 1];
                    slots = frame->slots;
                    consts = frame->closure->function->chunk.constants;
                    code = frame->closure->function->chunk.code;
                    ip = code + frame->ip;
                }
                break;
            }
            case OP_TO_STR: {
                Value value = RUN_PEEK(0);
                vm->stack_top[-1] = ISK_OBJ(isk_value_to_string(vm, value));
                break;
            }
        }
        if (vm->has_error) {
            frame->ip = (int)(ip - code);
            if (vm->try_count > 0) {
                char message[1024];
                memcpy(message, vm->error, sizeof(message));
                message[sizeof(message) - 1] = '\0';
                vm->has_error = false;
                vm->error[0] = '\0';
                ObjString* text = isk_string_new(vm, message, (int)strlen(message));
                if (!vm_throw(vm, ISK_OBJ(text))) {
                    print_trace(vm);
                    return false;
                }
                frame = &vm->frames[vm->frame_count - 1];
                slots = frame->slots;
                consts = frame->closure->function->chunk.constants;
                code = frame->closure->function->chunk.code;
                ip = code + frame->ip;
                continue;
            }
            print_trace(vm);
            return false;
        }
    }
}
