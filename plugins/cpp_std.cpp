/* cpp_std: the C++ standard helper plugin for Iskra.
 *
 * Build (from the project root):
 *   g++ -std=c++17 -O2 -shared -static-libgcc -static-libstdc++ ^
 *       -Isrc plugins\cpp_std.cpp -o plugins\cpp_std.dll
 *
 * Use:
 *   load_plugin("plugins/cpp_std.dll")
 *   print(cpp.upper("iskra"))
 *   print(cpp.split("a,b,c", ","))
 *
 * Every function is also exported under the flat cpp_* name
 * (cpp_upper, cpp_split, ...) for compatibility with older scripts.
 */

#include "iskra_plugin.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <inttypes.h>
#include <numeric>
#include <string>
#include <vector>

static iskra::Plugin* P;

static const char* WS = " \t\r\n\v\f";

static bool num_list(int argc, Value* args, std::vector<double>* out, const char* name) {
    ObjList* list = NULL;
    if (!P->get_list(argc, args, 0, name, &list)) return false;
    out->clear();
    out->reserve((size_t)list->count);
    for (int i = 0; i < list->count; i++) {
        Value item = list->items[i];
        if (item.type == VAL_INT) out->push_back((double)item.as.integer);
        else if (item.type == VAL_FLOAT) out->push_back(item.as.floating);
        else {
            return P->error("%s() expects a list of numbers", name);
        }
    }
    return true;
}

static std::string value_text(VM* vm, Value value, int depth = 0) {
    (void)vm;
    if (depth > 16) return "...";
    switch (value.type) {
        case VAL_NIL: return "nil";
        case VAL_BOOL: return value.as.boolean ? "true" : "false";
        case VAL_INT: return std::to_string(value.as.integer);
        case VAL_FLOAT: {
            char buffer[64];
            snprintf(buffer, sizeof(buffer), "%.15g", value.as.floating);
            return buffer;
        }
        case VAL_OBJ: break;
    }
    Obj* obj = value.as.obj;
    if (obj->type == OBJ_STRING) {
        ObjString* text = (ObjString*)obj;
        return std::string(text->chars, (size_t)text->length);
    }
    if (obj->type == OBJ_LIST) {
        ObjList* list = (ObjList*)obj;
        std::string out = "[";
        for (int i = 0; i < list->count; i++) {
            if (i > 0) out += ", ";
            out += value_text(vm, list->items[i], depth + 1);
        }
        return out + "]";
    }
    if (obj->type == OBJ_MAP) {
        ObjMap* map = (ObjMap*)obj;
        std::string out = "{";
        bool first = true;
        for (int i = 0; i < map->count; i++) {
            MapEntry* entry = &map->entries[i];
            if (!entry->used) continue;
            if (!first) out += ", ";
            first = false;
            out += value_text(vm, entry->key, depth + 1) + ": " +
                   value_text(vm, entry->value, depth + 1);
        }
        return out + "}";
    }
    return "<object>";
}

static bool local_equal(Value a, Value b) {
    bool a_num = a.type == VAL_INT || a.type == VAL_FLOAT;
    bool b_num = b.type == VAL_INT || b.type == VAL_FLOAT;
    if (a_num && b_num) {
        double x = a.type == VAL_INT ? (double)a.as.integer : a.as.floating;
        double y = b.type == VAL_INT ? (double)b.as.integer : b.as.floating;
        return x == y;
    }
    if (a.type != b.type) return false;
    if (a.type == VAL_NIL) return true;
    if (a.type == VAL_BOOL) return a.as.boolean == b.as.boolean;
    if (a.type == VAL_OBJ) {
        Obj* x = a.as.obj;
        Obj* y = b.as.obj;
        if (x->type == OBJ_STRING && y->type == OBJ_STRING) {
            ObjString* s = (ObjString*)x;
            ObjString* t = (ObjString*)y;
            return s->length == t->length && memcmp(s->chars, t->chars, (size_t)s->length) == 0;
        }
        return x == y;
    }
    return false;
}

static Value strings_list(VM* vm, const std::vector<std::string>& items) {
    ObjList* list = P->api()->list_new(vm);
    Value list_value = iskra::detail::make_obj(list);
    P->api()->push(vm, list_value);
    for (const std::string& text : items) {
        Value item = P->string(text);
        P->api()->push(vm, item);
        P->api()->list_push(vm, list, item);
        P->api()->pop(vm);
    }
    P->api()->pop(vm);
    return list_value;
}

static bool value_less(VM* vm, Value a, Value b) {
    bool a_num = a.type == VAL_INT || a.type == VAL_FLOAT;
    bool b_num = b.type == VAL_INT || b.type == VAL_FLOAT;
    if (a_num && b_num) {
        double x = a.type == VAL_INT ? (double)a.as.integer : a.as.floating;
        double y = b.type == VAL_INT ? (double)b.as.integer : b.as.floating;
        return x < y;
    }
    bool a_str = a.type == VAL_OBJ && a.as.obj->type == OBJ_STRING;
    bool b_str = b.type == VAL_OBJ && b.as.obj->type == OBJ_STRING;
    if (a_str && b_str) {
        ObjString* x = (ObjString*)a.as.obj;
        ObjString* y = (ObjString*)b.as.obj;
        int len = x->length < y->length ? x->length : y->length;
        int cmp = memcmp(x->chars, y->chars, (size_t)len);
        if (cmp == 0) cmp = x->length - y->length;
        return cmp < 0;
    }
    (void)vm;
    return a.type < b.type;
}

/* ---------------------------------------------------------------- strings */

static bool f_upper(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    std::string text;
    if (!P->get_string(argc, args, 0, "cpp.upper", &text)) return false;
    for (char& c : text) c = (char)std::toupper((unsigned char)c);
    *out = P->string(text);
    return true;
}

static bool f_lower(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    std::string text;
    if (!P->get_string(argc, args, 0, "cpp.lower", &text)) return false;
    for (char& c : text) c = (char)std::tolower((unsigned char)c);
    *out = P->string(text);
    return true;
}

static bool f_trim(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    std::string text;
    if (!P->get_string(argc, args, 0, "cpp.trim", &text)) return false;
    size_t begin = text.find_first_not_of(WS);
    size_t end = text.find_last_not_of(WS);
    if (begin == std::string::npos) text.clear();
    else text = text.substr(begin, end - begin + 1);
    *out = P->string(text);
    return true;
}

static bool f_ltrim(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    std::string text;
    if (!P->get_string(argc, args, 0, "cpp.ltrim", &text)) return false;
    size_t begin = text.find_first_not_of(WS);
    text = begin == std::string::npos ? std::string() : text.substr(begin);
    *out = P->string(text);
    return true;
}

static bool f_rtrim(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    std::string text;
    if (!P->get_string(argc, args, 0, "cpp.rtrim", &text)) return false;
    size_t end = text.find_last_not_of(WS);
    text = end == std::string::npos ? std::string() : text.substr(0, end + 1);
    *out = P->string(text);
    return true;
}

static bool f_replace(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    std::string text, from, to;
    if (!P->get_string(argc, args, 0, "cpp.replace", &text)) return false;
    if (!P->get_string(argc, args, 1, "cpp.replace", &from)) return false;
    if (!P->get_string(argc, args, 2, "cpp.replace", &to)) return false;
    if (from.empty()) { *out = P->string(text); return true; }
    std::string result;
    size_t pos = 0;
    for (;;) {
        size_t found = text.find(from, pos);
        if (found == std::string::npos) { result.append(text, pos, std::string::npos); break; }
        result.append(text, pos, found - pos);
        result += to;
        pos = found + from.size();
    }
    *out = P->string(result);
    return true;
}

static bool f_split(VM* vm, int argc, Value* args, Value* out) {
    std::string text, separator;
    if (!P->get_string(argc, args, 0, "cpp.split", &text)) return false;
    if (!P->get_string(argc, args, 1, "cpp.split", &separator)) return false;
    std::vector<std::string> parts;
    if (text.empty()) { *out = strings_list(vm, parts); return true; }
    if (separator.empty()) {
        for (char c : text) parts.push_back(std::string(1, c));
    } else {
        size_t pos = 0;
        for (;;) {
            size_t found = text.find(separator, pos);
            if (found == std::string::npos) { parts.push_back(text.substr(pos)); break; }
            parts.push_back(text.substr(pos, found - pos));
            pos = found + separator.size();
        }
    }
    *out = strings_list(vm, parts);
    return true;
}

static bool f_join(VM* vm, int argc, Value* args, Value* out) {
    std::string separator;
    ObjList* list = NULL;
    /* Accept both join(list, sep) and join(sep, list). */
    if (argc >= 2 && args[0].type == VAL_OBJ && args[0].as.obj->type == OBJ_STRING) {
        if (!P->get_string(argc, args, 0, "cpp.join", &separator)) return false;
        if (!P->get_list(argc, args, 1, "cpp.join", &list)) return false;
    } else {
        if (!P->get_list(argc, args, 0, "cpp.join", &list)) return false;
        if (!P->get_string(argc, args, 1, "cpp.join", &separator)) return false;
    }
    std::string result;
    for (int i = 0; i < list->count; i++) {
        if (i > 0) result += separator;
        result += value_text(vm, list->items[i]);
    }
    *out = P->string(result);
    return true;
}

static bool f_starts_with(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    std::string text, prefix;
    if (!P->get_string(argc, args, 0, "cpp.starts_with", &text)) return false;
    if (!P->get_string(argc, args, 1, "cpp.starts_with", &prefix)) return false;
    *out = P->boolean(text.size() >= prefix.size() &&
                       text.compare(0, prefix.size(), prefix) == 0);
    return true;
}

static bool f_ends_with(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    std::string text, suffix;
    if (!P->get_string(argc, args, 0, "cpp.ends_with", &text)) return false;
    if (!P->get_string(argc, args, 1, "cpp.ends_with", &suffix)) return false;
    *out = P->boolean(text.size() >= suffix.size() &&
                       text.compare(text.size() - suffix.size(), suffix.size(), suffix) == 0);
    return true;
}

static bool f_contains(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    std::string text, needle;
    if (!P->get_string(argc, args, 0, "cpp.contains", &text)) return false;
    if (!P->get_string(argc, args, 1, "cpp.contains", &needle)) return false;
    *out = P->boolean(text.find(needle) != std::string::npos);
    return true;
}

static bool f_repeat(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    std::string text;
    int64_t count = 0;
    if (!P->get_string(argc, args, 0, "cpp.repeat", &text)) return false;
    if (!P->get_int(argc, args, 1, "cpp.repeat", &count)) return false;
    std::string result;
    for (int64_t i = 0; i < count; i++) result += text;
    *out = P->string(result);
    return true;
}

static bool f_reverse(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    std::string text;
    if (!P->get_string(argc, args, 0, "cpp.reverse", &text)) return false;
    std::reverse(text.begin(), text.end());
    *out = P->string(text);
    return true;
}

static bool pad(VM* vm, int argc, Value* args, Value* out, bool left) {
    std::string text, fill;
    int64_t width = 0;
    if (!P->get_string(argc, args, 0, left ? "cpp.pad_left" : "cpp.pad_right", &text)) return false;
    if (!P->get_int(argc, args, 1, left ? "cpp.pad_left" : "cpp.pad_right", &width)) return false;
    if (!P->get_string(argc, args, 2, left ? "cpp.pad_left" : "cpp.pad_right", &fill)) return false;
    (void)vm;
    if (fill.empty()) fill = " ";
    if (width <= (int64_t)text.size()) { *out = P->string(text); return true; }
    size_t need = (size_t)width - text.size();
    std::string padding;
    while (padding.size() < need) padding += fill;
    padding.resize(need);
    *out = P->string(left ? padding + text : text + padding);
    return true;
}

static bool f_pad_left(VM* vm, int argc, Value* args, Value* out) {
    return pad(vm, argc, args, out, true);
}

static bool f_pad_right(VM* vm, int argc, Value* args, Value* out) {
    return pad(vm, argc, args, out, false);
}

static bool f_count(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    std::string text, needle;
    if (!P->get_string(argc, args, 0, "cpp.count", &text)) return false;
    if (!P->get_string(argc, args, 1, "cpp.count", &needle)) return false;
    int64_t total = 0;
    if (!needle.empty()) {
        size_t pos = 0;
        for (;;) {
            size_t found = text.find(needle, pos);
            if (found == std::string::npos) break;
            total++;
            pos = found + needle.size();
        }
    }
    *out = P->integer(total);
    return true;
}

/* ------------------------------------------------------- lists and waves */

static bool f_sort(VM* vm, int argc, Value* args, Value* out) {
    ObjList* list = NULL;
    if (!P->get_list(argc, args, 0, "cpp.sort", &list)) return false;
    std::vector<Value> items;
    items.reserve((size_t)list->count);
    for (int i = 0; i < list->count; i++) items.push_back(list->items[i]);
    std::stable_sort(items.begin(), items.end(),
                     [vm](Value a, Value b) { return value_less(vm, a, b); });
    ObjList* result = P->api()->list_new(vm);
    Value result_value = iskra::detail::make_obj(result);
    P->api()->push(vm, result_value);
    for (Value item : items) P->api()->list_push(vm, result, item);
    P->api()->pop(vm);
    *out = result_value;
    return true;
}

static bool f_unique(VM* vm, int argc, Value* args, Value* out) {
    Value sorted;
    if (!f_sort(vm, argc, args, &sorted)) return false;
    ObjList* source = (ObjList*)sorted.as.obj;
    std::vector<Value> items;
    for (int i = 0; i < source->count; i++) {
        if (!items.empty() && local_equal(items.back(), source->items[i])) continue;
        items.push_back(source->items[i]);
    }
    ObjList* result = P->api()->list_new(vm);
    Value result_value = iskra::detail::make_obj(result);
    P->api()->push(vm, result_value);
    for (Value item : items) P->api()->list_push(vm, result, item);
    P->api()->pop(vm);
    *out = result_value;
    return true;
}

static bool f_sum(VM* vm, int argc, Value* args, Value* out) {
    std::vector<double> numbers;
    if (!num_list(argc, args, &numbers, "cpp.sum")) return false;
    (void)vm;
    bool all_int = args[0].type == VAL_OBJ && args[0].as.obj->type == OBJ_LIST;
    if (all_int) {
        ObjList* list = (ObjList*)args[0].as.obj;
        for (int i = 0; i < list->count; i++) if (list->items[i].type != VAL_INT) all_int = false;
    }
    if (all_int) {
        int64_t total = 0;
        for (double n : numbers) total += (int64_t)n;
        *out = P->integer(total);
    } else {
        double total = 0;
        for (double n : numbers) total += n;
        *out = P->number(total);
    }
    return true;
}

static bool f_product(VM* vm, int argc, Value* args, Value* out) {
    std::vector<double> numbers;
    if (!num_list(argc, args, &numbers, "cpp.product")) return false;
    (void)vm;
    bool all_int = true;
    ObjList* list = (ObjList*)args[0].as.obj;
    for (int i = 0; i < list->count; i++) if (list->items[i].type != VAL_INT) all_int = false;
    if (all_int) {
        int64_t total = 1;
        for (double n : numbers) total *= (int64_t)n;
        *out = P->integer(total);
    } else {
        double total = 1;
        for (double n : numbers) total *= n;
        *out = P->number(total);
    }
    return true;
}

static bool f_min(VM* vm, int argc, Value* args, Value* out) {
    ObjList* list = NULL;
    if (!P->get_list(argc, args, 0, "cpp.min", &list)) return false;
    if (list->count == 0) return P->error("cpp.min() expects a non-empty list");
    Value best = list->items[0];
    for (int i = 1; i < list->count; i++) {
        if (value_less(vm, list->items[i], best)) best = list->items[i];
    }
    *out = best;
    return true;
}

static bool f_max(VM* vm, int argc, Value* args, Value* out) {
    ObjList* list = NULL;
    if (!P->get_list(argc, args, 0, "cpp.max", &list)) return false;
    if (list->count == 0) return P->error("cpp.max() expects a non-empty list");
    Value best = list->items[0];
    for (int i = 1; i < list->count; i++) {
        if (value_less(vm, best, list->items[i])) best = list->items[i];
    }
    *out = best;
    return true;
}

static bool f_mean(VM* vm, int argc, Value* args, Value* out) {
    std::vector<double> numbers;
    if (!num_list(argc, args, &numbers, "cpp.mean")) return false;
    (void)vm;
    if (numbers.empty()) return P->error("cpp.mean() expects a non-empty list");
    double total = std::accumulate(numbers.begin(), numbers.end(), 0.0);
    *out = P->number(total / (double)numbers.size());
    return true;
}

static bool f_median(VM* vm, int argc, Value* args, Value* out) {
    std::vector<double> numbers;
    if (!num_list(argc, args, &numbers, "cpp.median")) return false;
    (void)vm;
    if (numbers.empty()) return P->error("cpp.median() expects a non-empty list");
    std::sort(numbers.begin(), numbers.end());
    size_t n = numbers.size();
    if (n % 2 == 1) *out = P->number(numbers[n / 2]);
    else *out = P->number((numbers[n / 2 - 1] + numbers[n / 2]) / 2.0);
    return true;
}

static bool variance(VM* vm, int argc, Value* args, Value* out, bool square) {
    std::vector<double> numbers;
    if (!num_list(argc, args, &numbers, square ? "cpp.stddev" : "cpp.variance")) return false;
    (void)vm;
    if (numbers.empty()) return P->error("cpp.variance() expects a non-empty list");
    double mean = std::accumulate(numbers.begin(), numbers.end(), 0.0) / (double)numbers.size();
    double total = 0;
    for (double n : numbers) total += (n - mean) * (n - mean);
    double value = total / (double)numbers.size();
    *out = P->number(square ? std::sqrt(value) : value);
    return true;
}

static bool f_variance(VM* vm, int argc, Value* args, Value* out) {
    return variance(vm, argc, args, out, false);
}

static bool f_stddev(VM* vm, int argc, Value* args, Value* out) {
    return variance(vm, argc, args, out, true);
}

/* --------------------------------------------------------------- numbers */

static bool f_clamp(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    double value, low, high;
    if (!P->get_number(argc, args, 0, "cpp.clamp", &value)) return false;
    if (!P->get_number(argc, args, 1, "cpp.clamp", &low)) return false;
    if (!P->get_number(argc, args, 2, "cpp.clamp", &high)) return false;
    if (low > high) std::swap(low, high);
    *out = P->number(value < low ? low : (value > high ? high : value));
    return true;
}

static bool f_lerp(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    double a, b, t;
    if (!P->get_number(argc, args, 0, "cpp.lerp", &a)) return false;
    if (!P->get_number(argc, args, 1, "cpp.lerp", &b)) return false;
    if (!P->get_number(argc, args, 2, "cpp.lerp", &t)) return false;
    *out = P->number(a + (b - a) * t);
    return true;
}

static int64_t gcd64(int64_t a, int64_t b) {
    if (a < 0) a = -a;
    if (b < 0) b = -b;
    while (b != 0) {
        int64_t t = a % b;
        a = b;
        b = t;
    }
    return a;
}

static bool f_gcd(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    int64_t a, b;
    if (!P->get_int(argc, args, 0, "cpp.gcd", &a)) return false;
    if (!P->get_int(argc, args, 1, "cpp.gcd", &b)) return false;
    *out = P->integer(gcd64(a, b));
    return true;
}

static bool f_lcm(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    int64_t a, b;
    if (!P->get_int(argc, args, 0, "cpp.lcm", &a)) return false;
    if (!P->get_int(argc, args, 1, "cpp.lcm", &b)) return false;
    if (a == 0 || b == 0) { *out = P->integer(0); return true; }
    *out = P->integer((a / gcd64(a, b)) * b);
    return true;
}

static bool f_is_prime(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    int64_t n;
    if (!P->get_int(argc, args, 0, "cpp.is_prime", &n)) return false;
    if (n < 2) { *out = P->boolean(false); return true; }
    if (n < 4) { *out = P->boolean(true); return true; }
    if (n % 2 == 0) { *out = P->boolean(false); return true; }
    for (int64_t d = 3; d <= n / d; d += 2) {
        if (n % d == 0) { *out = P->boolean(false); return true; }
    }
    *out = P->boolean(true);
    return true;
}

static bool f_factorial(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    int64_t n;
    if (!P->get_int(argc, args, 0, "cpp.factorial", &n)) return false;
    if (n < 0) return P->error("cpp.factorial() expects a non-negative integer");
    uint64_t total = 1;
    for (int64_t i = 2; i <= n; i++) total *= (uint64_t)i;
    *out = P->integer((int64_t)total);
    return true;
}

static bool f_fibonacci(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    int64_t n;
    if (!P->get_int(argc, args, 0, "cpp.fibonacci", &n)) return false;
    if (n < 0) return P->error("cpp.fibonacci() expects a non-negative integer");
    uint64_t a = 0, b = 1;
    for (int64_t i = 0; i < n; i++) {
        uint64_t t = a + b;
        a = b;
        b = t;
    }
    *out = P->integer((int64_t)a);
    return true;
}

static bool f_primes(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    int64_t limit;
    if (!P->get_int(argc, args, 0, "cpp.primes", &limit)) return false;
    if (limit < 2) { *out = P->list({}); return true; }
    std::vector<bool> sieve((size_t)limit, true);
    sieve[0] = sieve[1] = false;
    for (int64_t i = 2; i * i < limit; i++) {
        if (!sieve[(size_t)i]) continue;
        for (int64_t j = i * i; j < limit; j += i) sieve[(size_t)j] = false;
    }
    std::vector<Value> primes;
    for (int64_t i = 2; i < limit; i++) if (sieve[(size_t)i]) primes.push_back(P->integer(i));
    *out = P->list(primes);
    return true;
}

static bool f_hex(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    int64_t value;
    if (!P->get_int(argc, args, 0, "cpp.hex", &value)) return false;
    char buffer[32];
    if (value < 0) snprintf(buffer, sizeof(buffer), "-0x%" PRIx64, (uint64_t)(-value));
    else snprintf(buffer, sizeof(buffer), "0x%" PRIx64, (uint64_t)value);
    *out = P->string(buffer);
    return true;
}

static bool f_bin(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    int64_t value;
    if (!P->get_int(argc, args, 0, "cpp.bin", &value)) return false;
    char buffer[80];
    uint64_t bits = value < 0 ? (uint64_t)(-value) : (uint64_t)value;
    char digits[65];
    int count = 0;
    if (bits == 0) digits[count++] = '0';
    while (bits != 0) { digits[count++] = (char)('0' + (bits & 1)); bits >>= 1; }
    std::string text = value < 0 ? "-0b" : "0b";
    while (count > 0) text += digits[--count];
    snprintf(buffer, sizeof(buffer), "%s", text.c_str());
    *out = P->string(buffer);
    return true;
}

static bool f_version(VM* vm, int argc, Value* args, Value* out) {
    (void)vm; (void)argc; (void)args;
    *out = P->string("cpp_std 0.2 (GCC " __VERSION__ ")");
    return true;
}

/* ------------------------------------------------------------ registration */

struct Entry {
    const char* name;
    NativeFn fn;
    int arity;
};

static const Entry ENTRIES[] = {
    { "upper", f_upper, 1 },
    { "lower", f_lower, 1 },
    { "trim", f_trim, 1 },
    { "ltrim", f_ltrim, 1 },
    { "rtrim", f_rtrim, 1 },
    { "replace", f_replace, 3 },
    { "split", f_split, 2 },
    { "join", f_join, 2 },
    { "starts_with", f_starts_with, 2 },
    { "ends_with", f_ends_with, 2 },
    { "contains", f_contains, 2 },
    { "repeat", f_repeat, 2 },
    { "reverse", f_reverse, 1 },
    { "pad_left", f_pad_left, 3 },
    { "pad_right", f_pad_right, 3 },
    { "count", f_count, 2 },
    { "sort", f_sort, 1 },
    { "unique", f_unique, 1 },
    { "sum", f_sum, 1 },
    { "product", f_product, 1 },
    { "min", f_min, 1 },
    { "max", f_max, 1 },
    { "mean", f_mean, 1 },
    { "median", f_median, 1 },
    { "variance", f_variance, 1 },
    { "stddev", f_stddev, 1 },
    { "clamp", f_clamp, 3 },
    { "lerp", f_lerp, 3 },
    { "gcd", f_gcd, 2 },
    { "lcm", f_lcm, 2 },
    { "is_prime", f_is_prime, 1 },
    { "factorial", f_factorial, 1 },
    { "fibonacci", f_fibonacci, 1 },
    { "primes", f_primes, 1 },
    { "hex", f_hex, 1 },
    { "bin", f_bin, 1 },
    { "version", f_version, 0 },
};

ISKRA_PLUGIN_EXPORT int iskra_plugin_init(VM* vm, const IskraPluginApi* api) {
    static iskra::Plugin plugin(vm, api);
    static std::string flat_names[sizeof(ENTRIES) / sizeof(ENTRIES[0])];
    P = &plugin;

    ObjMap* map = api->map_new(vm);
    Value map_value = iskra::detail::make_obj(map);
    api->push(vm, map_value);

    const int total = (int)(sizeof(ENTRIES) / sizeof(ENTRIES[0]));
    for (int i = 0; i < total; i++) {
        const Entry& entry = ENTRIES[i];
        Value key = plugin.string(entry.name);
        api->push(vm, key);
        Value fn = plugin.native(entry.name, entry.fn, entry.arity);
        api->push(vm, fn);
        api->map_set(vm, map, key, fn);
        api->pop(vm);
        api->pop(vm);

        flat_names[i] = std::string("cpp_") + entry.name;
        api->define_native(vm, flat_names[i].c_str(), entry.fn, entry.arity);
    }

    api->pop(vm);
    api->define_global(vm, "cpp", map_value);
    return 0;
}
