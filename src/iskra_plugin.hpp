#ifndef ISKRA_PLUGIN_HPP
#define ISKRA_PLUGIN_HPP

/* Header-only helper kit for writing Iskra plugins in C++.
 *
 *   #include "iskra_plugin.hpp"
 *   static iskra::Plugin* P;
 *
 *   static bool hello(VM* vm, int argc, Value* args, Value* out) {
 *       (void)vm;
 *       if (argc != 1) return P->error("hello() expects 1 argument");
 *       std::string name;
 *       if (!P->get_string(argc, args, 0, "hello", &name)) return false;
 *       *out = P->string("Hello, " + name);
 *       return true;
 *   }
 *
 *   ISKRA_PLUGIN_EXPORT int iskra_plugin_init(VM* vm, const IskraPluginApi* api) {
 *       static iskra::Plugin plugin(vm, api);
 *       P = &plugin;
 *       plugin.def("hello", hello, 1);
 *       return 0;
 *   }
 */

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

extern "C" {
#include "plugin.h"
}

#ifndef ISKRA_PLUGIN_EXPORT
#  if defined(_WIN32)
#    define ISKRA_PLUGIN_EXPORT extern "C" __declspec(dllexport)
#  else
#    define ISKRA_PLUGIN_EXPORT extern "C" __attribute__((visibility("default")))
#  endif
#endif

namespace iskra {

namespace detail {
inline ::Value make_nil() {
    ::Value v;
    v.type = VAL_NIL;
    v.as.integer = 0;
    return v;
}
inline ::Value make_int(int64_t value) {
    ::Value v;
    v.type = VAL_INT;
    v.as.integer = value;
    return v;
}
inline ::Value make_float(double value) {
    ::Value v;
    v.type = VAL_FLOAT;
    v.as.floating = value;
    return v;
}
inline ::Value make_bool(bool value) {
    ::Value v;
    v.type = VAL_BOOL;
    v.as.boolean = value;
    return v;
}
inline ::Value make_obj(void* object) {
    ::Value v;
    v.type = VAL_OBJ;
    v.as.obj = (Obj*)object;
    return v;
}
} // namespace detail

class Plugin {
public:
    Plugin(::VM* vm, const IskraPluginApi* api) : vm_(vm), api_(api) {}

    ::VM* vm() const { return vm_; }
    const IskraPluginApi* api() const { return api_; }

    void def(const char* name, NativeFn fn, int arity) {
        api_->define_native(vm_, name, fn, arity);
    }

    void global(const char* name, ::Value value) {
        api_->define_global(vm_, name, value);
    }

    ::Value string(const std::string& text) const {
        return detail::make_obj(api_->string_new(vm_, text.data(), (int)text.size()));
    }

    ::Value integer(int64_t value) const { return detail::make_int(value); }
    ::Value number(double value) const { return detail::make_float(value); }
    ::Value boolean(bool value) const { return detail::make_bool(value); }
    ::Value nil() const { return detail::make_nil(); }

    ::Value native(const char* name, NativeFn fn, int arity) const {
        return detail::make_obj(api_->native_new(vm_, name, fn, arity));
    }

    ::Value list(const std::vector<::Value>& items) const {
        ObjList* result = api_->list_new(vm_);
        ::Value value = detail::make_obj(result);
        api_->push(vm_, value);
        for (const ::Value& item : items) api_->list_push(vm_, result, item);
        api_->pop(vm_);
        return value;
    }

    bool error(const char* format, ...) const {
        char buffer[1024];
        va_list args;
        va_start(args, format);
        vsnprintf(buffer, sizeof(buffer), format, args);
        va_end(args);
        api_->runtime_error(vm_, "%s", buffer);
        return false;
    }

    bool get_string(int argc, ::Value* args, int index, const char* function,
                    std::string* out) const {
        if (index >= argc || args[index].type != VAL_OBJ ||
            args[index].as.obj->type != OBJ_STRING) {
            return error("%s(): argument %d must be a string", function, index + 1);
        }
        ObjString* text = (ObjString*)args[index].as.obj;
        out->assign(text->chars, (size_t)text->length);
        return true;
    }

    bool get_number(int argc, ::Value* args, int index, const char* function,
                    double* out) const {
        if (index >= argc) return error("%s(): missing argument %d", function, index + 1);
        ::Value value = args[index];
        if (value.type == VAL_INT) { *out = (double)value.as.integer; return true; }
        if (value.type == VAL_FLOAT) { *out = value.as.floating; return true; }
        return error("%s(): argument %d must be a number", function, index + 1);
    }

    bool get_int(int argc, ::Value* args, int index, const char* function,
                 int64_t* out) const {
        if (index >= argc) return error("%s(): missing argument %d", function, index + 1);
        ::Value value = args[index];
        if (value.type == VAL_INT) { *out = value.as.integer; return true; }
        if (value.type == VAL_FLOAT) { *out = (int64_t)value.as.floating; return true; }
        return error("%s(): argument %d must be an integer", function, index + 1);
    }

    bool get_list(int argc, ::Value* args, int index, const char* function,
                  ObjList** out) const {
        if (index >= argc || args[index].type != VAL_OBJ ||
            args[index].as.obj->type != OBJ_LIST) {
            return error("%s(): argument %d must be a list", function, index + 1);
        }
        *out = (ObjList*)args[index].as.obj;
        return true;
    }

private:
    ::VM* vm_;
    const IskraPluginApi* api_;
};

} // namespace iskra

#endif
