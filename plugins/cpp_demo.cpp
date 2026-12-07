/* Example C++ plugin for Iskra.
 *
 * Build (from the project root):
 *   g++ -std=c++17 -O2 -shared -static-libgcc -static-libstdc++ ^
 *       -Isrc plugins\cpp_demo.cpp -o plugins\cpp_demo.dll
 *
 * Use:
 *   load_plugin("plugins/cpp_demo.dll")
 *   print(cpp_upper("iskra"))
 *   print(cpp_sort([3, 1, 2]))
 */
#include "plugin.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <string>
#include <vector>

static const IskraPluginApi* g_api;

static bool as_string(VM* vm, Value value, std::string* out, const char* name) {
    if (value.type != VAL_OBJ || value.as.obj->type != OBJ_STRING) {
        g_api->runtime_error(vm, "%s() expects a string", name);
        return false;
    }
    ObjString* text = ISK_AS_STRING(value);
    out->assign(text->chars, (size_t)text->length);
    return true;
}

static bool cpp_upper(VM* vm, int argc, Value* args, Value* out) {
    if (argc != 1) { g_api->runtime_error(vm, "cpp_upper() expects 1 argument"); return false; }
    std::string text;
    if (!as_string(vm, args[0], &text, "cpp_upper")) return false;
    for (char& c : text) c = (char)std::toupper((unsigned char)c);
    *out = ISK_OBJ(g_api->string_new(vm, text.c_str(), (int)text.size()));
    return true;
}

static bool cpp_lower(VM* vm, int argc, Value* args, Value* out) {
    if (argc != 1) { g_api->runtime_error(vm, "cpp_lower() expects 1 argument"); return false; }
    std::string text;
    if (!as_string(vm, args[0], &text, "cpp_lower")) return false;
    for (char& c : text) c = (char)std::tolower((unsigned char)c);
    *out = ISK_OBJ(g_api->string_new(vm, text.c_str(), (int)text.size()));
    return true;
}

static bool cpp_reverse(VM* vm, int argc, Value* args, Value* out) {
    if (argc != 1) { g_api->runtime_error(vm, "cpp_reverse() expects 1 argument"); return false; }
    std::string text;
    if (!as_string(vm, args[0], &text, "cpp_reverse")) return false;
    std::reverse(text.begin(), text.end());
    *out = ISK_OBJ(g_api->string_new(vm, text.c_str(), (int)text.size()));
    return true;
}

static bool cpp_sort(VM* vm, int argc, Value* args, Value* out) {
    if (argc != 1 || args[0].type != VAL_OBJ || args[0].as.obj->type != OBJ_LIST) {
        g_api->runtime_error(vm, "cpp_sort() expects a list of numbers");
        return false;
    }
    ObjList* list = ISK_AS_LIST(args[0]);
    std::vector<double> numbers;
    bool all_int = true;
    for (int i = 0; i < list->count; i++) {
        Value value = list->items[i];
        if (value.type == VAL_INT) numbers.push_back((double)ISK_AS_INT(value));
        else if (value.type == VAL_FLOAT) { numbers.push_back(ISK_AS_FLOAT(value)); all_int = false; }
        else {
            g_api->runtime_error(vm, "cpp_sort() expects only numbers");
            return false;
        }
    }
    std::sort(numbers.begin(), numbers.end());

    ObjList* result = g_api->list_new(vm);
    g_api->push(vm, ISK_OBJ(result));
    for (double number : numbers) {
        Value item = all_int ? ISK_INT((int64_t)number) : ISK_FLOAT(number);
        g_api->list_push(vm, result, item);
    }
    g_api->pop(vm);
    *out = ISK_OBJ(result);
    return true;
}

static bool cpp_unique(VM* vm, int argc, Value* args, Value* out) {
    if (argc != 1 || args[0].type != VAL_OBJ || args[0].as.obj->type != OBJ_LIST) {
        g_api->runtime_error(vm, "cpp_unique() expects a list of numbers");
        return false;
    }
    ObjList* list = ISK_AS_LIST(args[0]);
    std::vector<double> numbers;
    for (int i = 0; i < list->count; i++) {
        Value value = list->items[i];
        if (value.type == VAL_INT) numbers.push_back((double)ISK_AS_INT(value));
        else if (value.type == VAL_FLOAT) numbers.push_back(ISK_AS_FLOAT(value));
        else { g_api->runtime_error(vm, "cpp_unique() expects only numbers"); return false; }
    }
    std::sort(numbers.begin(), numbers.end());
    numbers.erase(std::unique(numbers.begin(), numbers.end()), numbers.end());

    ObjList* result = g_api->list_new(vm);
    g_api->push(vm, ISK_OBJ(result));
    for (double number : numbers) {
        Value item = (number == (double)(int64_t)number) ? ISK_INT((int64_t)number) : ISK_FLOAT(number);
        g_api->list_push(vm, result, item);
    }
    g_api->pop(vm);
    *out = ISK_OBJ(result);
    return true;
}

static bool cpp_version(VM* vm, int argc, Value* args, Value* out) {
    (void)argc; (void)args;
    const char* text = "C++ plugin 0.1 (GCC " __VERSION__ ")";
    *out = ISK_OBJ(g_api->string_new(vm, text, (int)strlen(text)));
    return true;
}

extern "C" __declspec(dllexport)
int iskra_plugin_init(VM* vm, const IskraPluginApi* api) {
    g_api = api;
    api->define_native(vm, "cpp_upper", cpp_upper, 1);
    api->define_native(vm, "cpp_lower", cpp_lower, 1);
    api->define_native(vm, "cpp_reverse", cpp_reverse, 1);
    api->define_native(vm, "cpp_sort", cpp_sort, 1);
    api->define_native(vm, "cpp_unique", cpp_unique, 1);
    api->define_native(vm, "cpp_version", cpp_version, 0);
    return 0;
}
