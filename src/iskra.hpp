#ifndef ISKRA_HPP
#define ISKRA_HPP

/* Header-only C++17 embedding API for Iskra.
 *
 *   #include "iskra.hpp"
 *
 *   iskra::VM vm;
 *   vm.run("fn add(a, b): return a + b");
 *   std::cout << vm.call("add", {2, 3}).asInt() << "\n";
 *
 * Build: g++ -std=c++17 -O2 -Isrc app.cpp iskra.dll ... (see docs/CPP.md)
 */

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

extern "C" {
#include "value.h"
#include "api.h"
#include "embed.h"
#include "plugin.h"
}

namespace iskra {

class Error : public std::runtime_error {
public:
    explicit Error(const std::string& message) : std::runtime_error(message) {}
};

class VM;
class Value;

namespace detail {
inline ::Value make_nil() {
    ::Value v;
    v.type = VAL_NIL;
    v.as.integer = 0;
    return v;
}
inline ::Value make_bool(bool value) {
    ::Value v;
    v.type = VAL_BOOL;
    v.as.boolean = value;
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
inline ::Value make_obj(void* object) {
    ::Value v;
    v.type = VAL_OBJ;
    v.as.obj = (Obj*)object;
    return v;
}
} // namespace detail

class Value {
public:
    Value();
    Value(VM* vm, ::Value raw);

    static Value nil(VM* vm = nullptr);
    static Value boolean(VM* vm, bool value);
    static Value integer(VM* vm, int64_t value);
    static Value number(VM* vm, double value);
    static Value string(VM* vm, const std::string& text);
    static Value list(VM* vm, const std::vector<Value>& items = {});
    static Value map(VM* vm);

    bool isNil() const;
    bool isBool() const;
    bool isInt() const;
    bool isFloat() const;
    bool isNumber() const;
    bool isString() const;
    bool isList() const;
    bool isMap() const;

    bool asBool() const;
    int64_t asInt() const;
    double asNumber() const;
    std::string asString() const;

    std::vector<Value> elements() const;
    std::map<std::string, Value> entries() const;
    Value get(const std::string& key) const;
    Value at(int index) const;

    std::string repr() const;

    ::Value raw() const { return raw_; }
    VM* owner() const { return vm_; }

private:
    std::string repr(int depth) const;
    VM* vm_;
    ::Value raw_;
    friend class VM;
};

class VM {
public:
    VM() : vm_(new ::VM) { isk_vm_init(vm_); }
    ~VM() {
        isk_vm_free(vm_);
        delete vm_;
    }

    VM(const VM&) = delete;
    VM& operator=(const VM&) = delete;

    ::VM* raw() { return vm_; }

    bool run(const std::string& source, const std::string& name = "<embed>") {
        return isk_run_source(vm_, source.c_str(), name.c_str(), false) == 0;
    }

    Value eval(const std::string& expression) {
        ::Value result;
        if (!isk_embed_eval(vm_, expression.c_str(), &result)) throw Error(lastError());
        return Value(this, result);
    }

    bool tryEval(const std::string& expression, Value* out) {
        ::Value result;
        if (!isk_embed_eval(vm_, expression.c_str(), &result)) return false;
        *out = Value(this, result);
        return true;
    }

    bool has(const std::string& name) {
        ::Value value;
        return isk_vm_get_global(vm_, name.c_str(), &value);
    }

    Value get(const std::string& name) {
        ::Value value;
        if (!isk_vm_get_global(vm_, name.c_str(), &value)) {
            throw Error("undefined global: " + name);
        }
        return Value(this, value);
    }

    void set(const std::string& name, const Value& value) {
        isk_define_global(vm_, name.c_str(), value.raw());
    }
    void set(const std::string& name, int64_t value) { set(name, Value::integer(this, value)); }
    void set(const std::string& name, int value) { set(name, Value::integer(this, (int64_t)value)); }
    void set(const std::string& name, double value) { set(name, Value::number(this, value)); }
    void set(const std::string& name, const std::string& value) { set(name, Value::string(this, value)); }
    void set(const std::string& name, const char* value) { set(name, std::string(value)); }
    void set(const std::string& name, bool value) { set(name, Value::boolean(this, value)); }

    Value call(const std::string& function, const std::vector<Value>& args = {}) {
        ::Value result;
        std::vector<::Value> raw_args;
        raw_args.reserve(args.size());
        for (const Value& arg : args) {
            raw_args.push_back(arg.raw());
            isk_vm_push(vm_, arg.raw());
        }
        bool ok = isk_embed_call(vm_, function.c_str(),
                                 raw_args.empty() ? nullptr : raw_args.data(),
                                 (int)raw_args.size(), &result);
        if (!ok) throw Error(lastError());
        return Value(this, result);
    }

    bool tryCall(const std::string& function, const std::vector<Value>& args, Value* out) {
        ::Value result;
        std::vector<::Value> raw_args;
        raw_args.reserve(args.size());
        for (const Value& arg : args) {
            raw_args.push_back(arg.raw());
            isk_vm_push(vm_, arg.raw());
        }
        if (!isk_embed_call(vm_, function.c_str(),
                            raw_args.empty() ? nullptr : raw_args.data(),
                            (int)raw_args.size(), &result)) {
            return false;
        }
        *out = Value(this, result);
        return true;
    }

    void defineNative(const std::string& name, NativeFn fn, int arity) {
        isk_define_native(vm_, name.c_str(), fn, arity);
    }

    bool loadPlugin(const std::string& path) {
        Value path_value = Value::string(this, path);
        ::Value args[1] = { path_value.raw() };
        ::Value result;
        bool ok = isk_embed_call(vm_, "load_plugin", args, 1, &result);
        return ok && result.type == VAL_INT && result.as.integer == 0;
    }

    void collect() { isk_gc(vm_); }

    std::string lastError() const {
        return vm_->error[0] ? std::string(vm_->error) : std::string("unknown Iskra error");
    }

    bool hasError() const { return vm_->has_error; }

private:
    ::VM* vm_;
};

inline Value::Value() : vm_(nullptr), raw_(detail::make_nil()) {}
inline Value::Value(VM* vm, ::Value raw) : vm_(vm), raw_(raw) {}

inline Value Value::nil(VM* vm) { return Value(vm, detail::make_nil()); }
inline Value Value::boolean(VM* vm, bool value) { return Value(vm, detail::make_bool(value)); }
inline Value Value::integer(VM* vm, int64_t value) { return Value(vm, detail::make_int(value)); }
inline Value Value::number(VM* vm, double value) { return Value(vm, detail::make_float(value)); }

inline Value Value::string(VM* vm, const std::string& text) {
    ObjString* s = isk_string_new(vm->raw(), text.data(), (int)text.size());
    return Value(vm, detail::make_obj(s));
}

inline Value Value::list(VM* vm, const std::vector<Value>& items) {
    ::VM* raw = vm->raw();
    ObjList* list = isk_list_new(raw);
    ::Value list_value = detail::make_obj(list);
    isk_vm_push(raw, list_value);
    for (const Value& item : items) isk_list_push(raw, list, item.raw_);
    isk_vm_pop(raw);
    return Value(vm, list_value);
}

inline Value Value::map(VM* vm) {
    ObjMap* map = isk_map_new(vm->raw());
    return Value(vm, detail::make_obj(map));
}

inline bool Value::isNil() const { return raw_.type == VAL_NIL; }
inline bool Value::isBool() const { return raw_.type == VAL_BOOL; }
inline bool Value::isInt() const { return raw_.type == VAL_INT; }
inline bool Value::isFloat() const { return raw_.type == VAL_FLOAT; }
inline bool Value::isNumber() const { return isInt() || isFloat(); }
inline bool Value::isString() const {
    return raw_.type == VAL_OBJ && raw_.as.obj->type == OBJ_STRING;
}
inline bool Value::isList() const {
    return raw_.type == VAL_OBJ && raw_.as.obj->type == OBJ_LIST;
}
inline bool Value::isMap() const {
    return raw_.type == VAL_OBJ && raw_.as.obj->type == OBJ_MAP;
}

inline bool Value::asBool() const { return raw_.type != VAL_NIL && isk_is_truthy(raw_); }

inline int64_t Value::asInt() const {
    if (raw_.type == VAL_INT) return raw_.as.integer;
    if (raw_.type == VAL_FLOAT) return (int64_t)raw_.as.floating;
    if (raw_.type == VAL_BOOL) return raw_.as.boolean ? 1 : 0;
    throw Error("value is not a number");
}

inline double Value::asNumber() const {
    if (raw_.type == VAL_INT) return (double)raw_.as.integer;
    if (raw_.type == VAL_FLOAT) return raw_.as.floating;
    throw Error("value is not a number");
}

inline std::string Value::asString() const {
    if (!isString()) throw Error("value is not a string");
    ObjString* s = (ObjString*)raw_.as.obj;
    return std::string(s->chars, (size_t)s->length);
}

inline std::vector<Value> Value::elements() const {
    if (!isList()) throw Error("value is not a list");
    ObjList* list = (ObjList*)raw_.as.obj;
    std::vector<Value> out;
    out.reserve((size_t)list->count);
    for (int i = 0; i < list->count; i++) out.push_back(Value(vm_, list->items[i]));
    return out;
}

inline std::map<std::string, Value> Value::entries() const {
    if (!isMap()) throw Error("value is not a map");
    ObjMap* map = (ObjMap*)raw_.as.obj;
    std::map<std::string, Value> out;
    for (int i = 0; i < map->count; i++) {
        MapEntry* entry = &map->entries[i];
        if (!entry->used) continue;
        out[Value(vm_, entry->key).repr()] = Value(vm_, entry->value);
    }
    return out;
}

inline Value Value::get(const std::string& key) const {
    if (!isMap()) throw Error("value is not a map");
    ObjString* text = isk_string_new(vm_->raw(), key.data(), (int)key.size());
    ::Value result;
    if (!isk_map_get((ObjMap*)raw_.as.obj, detail::make_obj(text), &result)) {
        throw Error("map key not found: " + key);
    }
    return Value(vm_, result);
}

inline Value Value::at(int index) const {
    if (!isList()) throw Error("value is not a list");
    ObjList* list = (ObjList*)raw_.as.obj;
    if (index < 0) index += list->count;
    if (index < 0 || index >= list->count) throw Error("list index out of range");
    return Value(vm_, list->items[index]);
}

inline std::string Value::repr() const { return repr(0); }

inline std::string Value::repr(int depth) const {
    if (depth > 16) return "...";
    switch (raw_.type) {
        case VAL_NIL: return "nil";
        case VAL_BOOL: return raw_.as.boolean ? "true" : "false";
        case VAL_INT: return std::to_string(raw_.as.integer);
        case VAL_FLOAT: {
            char buffer[64];
            std::snprintf(buffer, sizeof(buffer), "%.15g", raw_.as.floating);
            return buffer;
        }
        case VAL_OBJ: break;
    }
    Obj* obj = raw_.as.obj;
    switch (obj->type) {
        case OBJ_STRING: {
            ObjString* s = (ObjString*)obj;
            return std::string(s->chars, (size_t)s->length);
        }
        case OBJ_LIST: {
            ObjList* list = (ObjList*)obj;
            std::string out = "[";
            for (int i = 0; i < list->count; i++) {
                if (i > 0) out += ", ";
                out += Value(vm_, list->items[i]).repr(depth + 1);
            }
            return out + "]";
        }
        case OBJ_MAP: {
            ObjMap* map = (ObjMap*)obj;
            std::string out = "{";
            bool first = true;
            for (int i = 0; i < map->count; i++) {
                MapEntry* entry = &map->entries[i];
                if (!entry->used) continue;
                if (!first) out += ", ";
                first = false;
                out += Value(vm_, entry->key).repr(depth + 1) + ": " +
                       Value(vm_, entry->value).repr(depth + 1);
            }
            return out + "}";
        }
        case OBJ_RANGE: {
            ObjRange* range = (ObjRange*)obj;
            return "range(" + std::to_string(range->start) + ", " +
                   std::to_string(range->stop) + ", " +
                   std::to_string(range->step) + ")";
        }
        default:
            return "<" + std::string(isk_type_name(raw_)) + ">";
    }
}

} // namespace iskra

#endif
