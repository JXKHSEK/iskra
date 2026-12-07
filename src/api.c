#include "api.h"
#include "lexer.h"
#include "parser.h"
#include "compiler.h"
#include <stdio.h>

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
