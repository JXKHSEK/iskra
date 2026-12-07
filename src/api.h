#ifndef ISKRA_API_H
#define ISKRA_API_H

#include "value.h"

/* Shared entry point used by the CLI, REPL and the Android bridge. */
int isk_run_source(VM* vm, const char* source, const char* name, bool check_only);

#endif
