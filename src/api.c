#include "api.h"
#include "lexer.h"
#include "parser.h"
#include "compiler.h"
#include "embed.h"
#include <stdio.h>
#include <stdlib.h>

int isk_run_source(VM* vm, const char* source, const char* name, bool check_only) {
    vm->gc_enabled = false;
    TokenArray tokens;
    if (!isk_tokenize(vm, source, &tokens)) {
        isk_tokens_free(&tokens);
        vm->gc_enabled = true;
        return 1;
    }
    bool ok = false;
    Node* program = isk_parse_ex(vm, &tokens, name, &ok);
    isk_tokens_free(&tokens);
    if (!ok) {
        isk_node_free(program);
        vm->gc_enabled = true;
        return 1;
    }
    ObjFunction* script = isk_compile(vm, program, &ok);
    isk_node_free(program);
    if (!ok) {
        vm->gc_enabled = true;
        return 1;
    }
    if (check_only) {
        printf("%s: syntax OK\n", name);
        vm->gc_enabled = true;
        return 0;
    }
    bool ran = isk_vm_run(vm, script);
    vm->gc_enabled = true;
    return ran ? 0 : 1;
}

/* ------------------------------------------------------------------ */
/* Small flat C ABI for foreign hosts such as the Go bindings.        */
/* ------------------------------------------------------------------ */

void* isk_host_new(void) {
    VM* vm = (VM*)calloc(1, sizeof(VM));
    if (!vm) return NULL;
    isk_vm_init(vm);
    return vm;
}

void isk_host_free(void* host) {
    if (!host) return;
    isk_vm_free((VM*)host);
    free(host);
}

int isk_host_run(void* host, const char* source, const char* name) {
    if (!host) return 1;
    return isk_run_source((VM*)host, source, name ? name : "<host>", false);
}

int isk_host_check(void* host, const char* source, const char* name) {
    if (!host) return 1;
    return isk_run_source((VM*)host, source, name ? name : "<host>", true);
}

const char* isk_host_error(void* host) {
    VM* vm = (VM*)host;
    return vm && vm->has_error ? vm->error : "";
}

int isk_host_has_error(void* host) {
    VM* vm = (VM*)host;
    return vm && vm->has_error;
}

char* isk_host_eval(void* host, const char* expression) {
    if (!host || !expression) return NULL;
    VM* vm = (VM*)host;
    Value result;
    if (!isk_embed_eval(vm, expression, &result)) return NULL;
    StringBuilder sb;
    isk_sb_init(&sb);
    if (!isk_embed_serialize(result, &sb)) {
        isk_sb_free(&sb);
        return NULL;
    }
    return isk_sb_take(&sb, NULL);
}

void isk_host_free_string(char* text) {
    free(text);
}

/* Force a collection; useful for testing host/GC interactions. */
void isk_host_gc(void* host) {
    if (host) isk_gc((VM*)host);
}
