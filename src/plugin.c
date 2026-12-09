#include "plugin.h"
#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif

static bool bi_load_plugin(VM* vm, int argc, Value* args, Value* out) {
    if (argc != 1) return isk_vm_runtime_error(vm, "load_plugin() expects 1 argument");
    if (!(args[0].type == VAL_OBJ && args[0].as.obj->type == OBJ_STRING))
        return isk_vm_runtime_error(vm, "load_plugin() expects a library path");
#ifdef __ANDROID__
    (void)out;
    return isk_vm_runtime_error(vm, "load_plugin() is disabled on Android");
#else
    const char* path = ISK_AS_STRING(args[0])->chars;
    IskraPluginInit init = NULL;

#ifdef _WIN32
    wchar_t wide[2048];
    MultiByteToWideChar(CP_UTF8, 0, path, -1, wide, 2048);
    wide[2047] = L'\0';
    HMODULE module = LoadLibraryW(wide);
    if (!module)
        return isk_vm_runtime_error(vm, "cannot load plugin '%s' (error %lu)",
                                    path, (unsigned long)GetLastError());
    init = (IskraPluginInit)(void*)GetProcAddress(module, "iskra_plugin_init");
    if (!init) {
        FreeLibrary(module);
        return isk_vm_runtime_error(vm, "plugin '%s' has no iskra_plugin_init", path);
    }
#else
    void* library = dlopen(path, RTLD_NOW | RTLD_LOCAL);
    if (!library) {
        const char* message = dlerror();
        return isk_vm_runtime_error(vm, "cannot load plugin '%s': %s", path,
                                    message ? message : "unknown error");
    }
    init = (IskraPluginInit)dlsym(library, "iskra_plugin_init");
    if (!init) {
        dlclose(library);
        return isk_vm_runtime_error(vm, "plugin '%s' has no iskra_plugin_init", path);
    }
#endif

    static IskraPluginApi api;
    memset(&api, 0, sizeof(api));
    api.version = ISKRA_PLUGIN_VERSION;
    api.define_native = isk_define_native;
    api.define_global = isk_define_global;
    api.string_new = isk_string_new;
    api.native_new = isk_native_new;
    api.list_new = isk_list_new;
    api.map_new = isk_map_new;
    api.push = isk_vm_push;
    api.pop = isk_vm_pop;
    api.list_push = isk_list_push;
    api.map_set = isk_map_set;
    api.runtime_error = isk_vm_runtime_error;

    int result = init(vm, &api);
    *out = ISK_INT((int64_t)result);
    return true;
#endif
}

void isk_install_plugin(VM* vm) {
    isk_define_native(vm, "load_plugin", bi_load_plugin, 1);
}
