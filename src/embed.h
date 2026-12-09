#ifndef ISKRA_EMBED_H
#define ISKRA_EMBED_H

#include "value.h"

/* Small embedding API used by the C++ header and the JVM/Kotlin bridge.
 *
 * Expressions are compiled and run as a tiny script, so an embedded Iskra
 * function can be called from C, C++ or Kotlin without touching VM internals.
 * The VM must not already be running.
 */

/* Evaluate one expression, e.g. isk_embed_eval(vm, "2 + 2", &out). */
bool isk_embed_eval(VM* vm, const char* expression, Value* out);

/* Call a global function or a dotted path such as "cpp.upper". */
bool isk_embed_call(VM* vm, const char* function, Value* args, int argc, Value* out);

/* Serialize a value to Iskra source. Returns false for functions/iterators. */
bool isk_embed_serialize(Value value, StringBuilder* sb);

#endif
