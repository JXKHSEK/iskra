#include "embed.h"
#include "api.h"

#include <inttypes.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ISK_EMBED_RESULT "__iskra_embed_result"

static void append_quoted(StringBuilder* sb, const char* text, int length) {
    isk_sb_append_char(sb, '"');
    for (int i = 0; i < length; i++) {
        unsigned char c = (unsigned char)text[i];
        switch (c) {
            case '"': isk_sb_append_cstr(sb, "\\\""); break;
            case '\\': isk_sb_append_cstr(sb, "\\\\"); break;
            case '\n': isk_sb_append_cstr(sb, "\\n"); break;
            case '\r': isk_sb_append_cstr(sb, "\\r"); break;
            case '\t': isk_sb_append_cstr(sb, "\\t"); break;
            default:
                if (c < 0x20 || c == 0x7F) {
                    char buffer[8];
                    snprintf(buffer, sizeof(buffer), "\\x%02x", (unsigned int)c);
                    isk_sb_append_cstr(sb, buffer);
                } else {
                    isk_sb_append_char(sb, (char)c);
                }
                break;
        }
    }
    isk_sb_append_char(sb, '"');
}

static void append_float(StringBuilder* sb, double value) {
    if (isnan(value) || isinf(value)) {
        /* Iskra has no inf/nan literals; fall back to zero. */
        isk_sb_append_cstr(sb, "0.0");
        return;
    }
    char buffer[64];
    int length = snprintf(buffer, sizeof(buffer), "%.17g", value);
    bool has_marker = false;
    for (int i = 0; i < length; i++) {
        if (buffer[i] == '.' || buffer[i] == 'e' || buffer[i] == 'E') { has_marker = true; break; }
    }
    isk_sb_append(sb, buffer, length);
    if (!has_marker) isk_sb_append_cstr(sb, ".0");
}

bool isk_embed_serialize(Value value, StringBuilder* sb) {
    switch (value.type) {
        case VAL_NIL:
            isk_sb_append_cstr(sb, "nil");
            return true;
        case VAL_BOOL:
            isk_sb_append_cstr(sb, ISK_AS_BOOL(value) ? "true" : "false");
            return true;
        case VAL_INT: {
            char buffer[32];
            int length = snprintf(buffer, sizeof(buffer), "%" PRId64, ISK_AS_INT(value));
            isk_sb_append(sb, buffer, length);
            return true;
        }
        case VAL_FLOAT:
            append_float(sb, ISK_AS_FLOAT(value));
            return true;
        case VAL_OBJ:
            break;
    }

    Obj* obj = ISK_AS_OBJ(value);
    switch (obj->type) {
        case OBJ_STRING: {
            ObjString* text = (ObjString*)obj;
            append_quoted(sb, text->chars, text->length);
            return true;
        }
        case OBJ_LIST: {
            ObjList* list = (ObjList*)obj;
            isk_sb_append_char(sb, '[');
            for (int i = 0; i < list->count; i++) {
                if (i > 0) isk_sb_append_cstr(sb, ", ");
                if (!isk_embed_serialize(list->items[i], sb)) return false;
            }
            isk_sb_append_char(sb, ']');
            return true;
        }
        case OBJ_MAP: {
            ObjMap* map = (ObjMap*)obj;
            isk_sb_append_char(sb, '{');
            bool first = true;
            for (int i = 0; i < map->count; i++) {
                MapEntry* entry = &map->entries[i];
                if (!entry->used) continue;
                if (!first) isk_sb_append_cstr(sb, ", ");
                first = false;
                if (!isk_embed_serialize(entry->key, sb)) return false;
                isk_sb_append_cstr(sb, ": ");
                if (!isk_embed_serialize(entry->value, sb)) return false;
            }
            isk_sb_append_char(sb, '}');
            return true;
        }
        case OBJ_RANGE: {
            ObjRange* range = (ObjRange*)obj;
            char buffer[96];
            if (range->step == 1) {
                snprintf(buffer, sizeof(buffer), "range(%" PRId64 ", %" PRId64 ")",
                         range->start, range->stop);
            } else {
                snprintf(buffer, sizeof(buffer), "range(%" PRId64 ", %" PRId64 ", %" PRId64 ")",
                         range->start, range->stop, range->step);
            }
            isk_sb_append_cstr(sb, buffer);
            return true;
        }
        default:
            return false;
    }
}

static void remove_global(VM* vm, const char* name) {
    ObjString* key = isk_string_new(vm, name, (int)strlen(name));
    isk_vm_push(vm, ISK_OBJ(key));
    isk_map_delete(vm, vm->globals, ISK_OBJ(key));
    isk_vm_pop(vm);
}

static bool run_and_take(VM* vm, StringBuilder* source, Value* out) {
    char* code = isk_sb_take(source, NULL);
    bool ok = false;
    if (code == NULL) return isk_vm_runtime_error(vm, "embed: out of memory");

    int status = isk_run_source(vm, code, "<embed>", false);
    free(code);
    if (status != 0) return false;

    Value result;
    if (!isk_vm_get_global(vm, ISK_EMBED_RESULT, &result)) {
        return isk_vm_runtime_error(vm, "embed: internal result missing");
    }
    isk_vm_push(vm, result);
    remove_global(vm, ISK_EMBED_RESULT);
    isk_vm_pop(vm);
    *out = result;
    ok = true;
    return ok;
}

bool isk_embed_eval(VM* vm, const char* expression, Value* out) {
    StringBuilder sb;
    isk_sb_init(&sb);
    isk_sb_append_cstr(&sb, "let " ISK_EMBED_RESULT " = (");
    isk_sb_append_cstr(&sb, expression);
    isk_sb_append_cstr(&sb, ")\n");
    return run_and_take(vm, &sb, out);
}

bool isk_embed_call(VM* vm, const char* function, Value* args, int argc, Value* out) {
    StringBuilder sb;
    isk_sb_init(&sb);
    isk_sb_append_cstr(&sb, "let " ISK_EMBED_RESULT " = ");
    isk_sb_append_cstr(&sb, function);
    isk_sb_append_char(&sb, '(');
    for (int i = 0; i < argc; i++) {
        if (i > 0) isk_sb_append_cstr(&sb, ", ");
        if (!isk_embed_serialize(args[i], &sb)) {
            isk_sb_free(&sb);
            return isk_vm_runtime_error(vm, "embed: cannot pass this value to Iskra");
        }
    }
    isk_sb_append_cstr(&sb, ")\n");
    return run_and_take(vm, &sb, out);
}
