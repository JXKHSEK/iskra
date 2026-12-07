#ifndef ISKRA_PLUGIN_H
#define ISKRA_PLUGIN_H

#include "value.h"

#define ISKRA_PLUGIN_VERSION 1

/* Stable C ABI for native extensions written in C, C++ or Rust.
 *
 * A plugin is a shared library exporting:
 *     int iskra_plugin_init(VM* vm, const IskraPluginApi* api);
 * It registers natives with api->define_native and returns 0 on success.
 */
typedef struct IskraPluginApi {
    int version;
    void (*define_native)(VM* vm, const char* name, NativeFn fn, int arity);
    void (*define_global)(VM* vm, const char* name, Value value);
    ObjString* (*string_new)(VM* vm, const char* chars, int length);
    ObjNative* (*native_new)(VM* vm, const char* name, NativeFn fn, int arity);
    ObjList* (*list_new)(VM* vm);
    ObjMap* (*map_new)(VM* vm);
    void (*push)(VM* vm, Value value);
    Value (*pop)(VM* vm);
    void (*list_push)(VM* vm, ObjList* list, Value value);
    bool (*map_set)(VM* vm, ObjMap* map, Value key, Value value);
    bool (*runtime_error)(VM* vm, const char* fmt, ...);
} IskraPluginApi;

typedef int (*IskraPluginInit)(VM* vm, const IskraPluginApi* api);

void isk_install_plugin(VM* vm);

#endif
