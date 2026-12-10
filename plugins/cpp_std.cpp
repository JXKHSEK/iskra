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
    *out = P->string("cpp_std 1.0 (GCC " __VERSION__ ")");
    return true;
}

/* ------------------------------------------------------- extended strings */

static bool f_index_of(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    std::string text, needle;
    if (!P->get_string(argc, args, 0, "cpp.index_of", &text)) return false;
    if (!P->get_string(argc, args, 1, "cpp.index_of", &needle)) return false;
    size_t found = text.find(needle);
    *out = P->integer(found == std::string::npos ? -1 : (int64_t)found);
    return true;
}

static bool f_last_index_of(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    std::string text, needle;
    if (!P->get_string(argc, args, 0, "cpp.last_index_of", &text)) return false;
    if (!P->get_string(argc, args, 1, "cpp.last_index_of", &needle)) return false;
    size_t found = text.rfind(needle);
    *out = P->integer(found == std::string::npos ? -1 : (int64_t)found);
    return true;
}

static bool f_capitalize(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    std::string text;
    if (!P->get_string(argc, args, 0, "cpp.capitalize", &text)) return false;
    if (!text.empty()) text[0] = (char)std::toupper((unsigned char)text[0]);
    *out = P->string(text);
    return true;
}

static bool f_title(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    std::string text;
    if (!P->get_string(argc, args, 0, "cpp.title", &text)) return false;
    bool start = true;
    for (char& c : text) {
        if (std::isalpha((unsigned char)c)) {
            c = (char)(start ? std::toupper((unsigned char)c) : std::tolower((unsigned char)c));
            start = false;
        } else {
            start = true;
        }
    }
    *out = P->string(text);
    return true;
}

static bool f_swap_case(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    std::string text;
    if (!P->get_string(argc, args, 0, "cpp.swap_case", &text)) return false;
    for (char& c : text) {
        if (std::islower((unsigned char)c)) c = (char)std::toupper((unsigned char)c);
        else if (std::isupper((unsigned char)c)) c = (char)std::tolower((unsigned char)c);
    }
    *out = P->string(text);
    return true;
}

static bool all_of_class(VM* vm, int argc, Value* args, Value* out,
                         const char* name, int (*predicate)(int)) {
    (void)vm;
    std::string text;
    if (!P->get_string(argc, args, 0, name, &text)) return false;
    bool ok = !text.empty();
    for (char c : text) if (!predicate((unsigned char)c)) { ok = false; break; }
    *out = P->boolean(ok);
    return true;
}

static bool f_is_digit(VM* vm, int argc, Value* args, Value* out) {
    return all_of_class(vm, argc, args, out, "cpp.is_digit", std::isdigit);
}

static bool f_is_alpha(VM* vm, int argc, Value* args, Value* out) {
    return all_of_class(vm, argc, args, out, "cpp.is_alpha", std::isalpha);
}

static bool f_is_space(VM* vm, int argc, Value* args, Value* out) {
    return all_of_class(vm, argc, args, out, "cpp.is_space", std::isspace);
}

static bool f_chars(VM* vm, int argc, Value* args, Value* out) {
    std::string text;
    if (!P->get_string(argc, args, 0, "cpp.chars", &text)) return false;
    std::vector<std::string> parts;
    for (char c : text) parts.push_back(std::string(1, c));
    *out = strings_list(vm, parts);
    return true;
}

static bool f_lines(VM* vm, int argc, Value* args, Value* out) {
    std::string text;
    if (!P->get_string(argc, args, 0, "cpp.lines", &text)) return false;
    std::vector<std::string> parts;
    if (!text.empty()) {
        size_t pos = 0;
        for (;;) {
            size_t found = text.find('\n', pos);
            std::string line = found == std::string::npos ? text.substr(pos)
                                                          : text.substr(pos, found - pos);
            if (!line.empty() && line.back() == '\r') line.pop_back();
            parts.push_back(line);
            if (found == std::string::npos) break;
            pos = found + 1;
        }
    }
    *out = strings_list(vm, parts);
    return true;
}

static bool f_words(VM* vm, int argc, Value* args, Value* out) {
    std::string text;
    if (!P->get_string(argc, args, 0, "cpp.words", &text)) return false;
    std::vector<std::string> parts;
    size_t i = 0;
    while (i < text.size()) {
        while (i < text.size() && std::isspace((unsigned char)text[i])) i++;
        size_t start = i;
        while (i < text.size() && !std::isspace((unsigned char)text[i])) i++;
        if (i > start) parts.push_back(text.substr(start, i - start));
    }
    *out = strings_list(vm, parts);
    return true;
}

static bool strip_affix(VM* vm, int argc, Value* args, Value* out,
                        const char* name, bool prefix) {
    (void)vm;
    std::string text, affix;
    if (!P->get_string(argc, args, 0, name, &text)) return false;
    if (!P->get_string(argc, args, 1, name, &affix)) return false;
    if (!affix.empty() && text.size() >= affix.size()) {
        if (prefix && text.compare(0, affix.size(), affix) == 0)
            text.erase(0, affix.size());
        else if (!prefix && text.compare(text.size() - affix.size(), affix.size(), affix) == 0)
            text.erase(text.size() - affix.size());
    }
    *out = P->string(text);
    return true;
}

static bool f_strip_prefix(VM* vm, int argc, Value* args, Value* out) {
    return strip_affix(vm, argc, args, out, "cpp.strip_prefix", true);
}

static bool f_strip_suffix(VM* vm, int argc, Value* args, Value* out) {
    return strip_affix(vm, argc, args, out, "cpp.strip_suffix", false);
}

static bool f_truncate(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    std::string text, suffix;
    int64_t width = 0;
    if (!P->get_string(argc, args, 0, "cpp.truncate", &text)) return false;
    if (!P->get_int(argc, args, 1, "cpp.truncate", &width)) return false;
    if (!P->get_string(argc, args, 2, "cpp.truncate", &suffix)) return false;
    if (width < 0) width = 0;
    if ((int64_t)text.size() <= width) { *out = P->string(text); return true; }
    if ((int64_t)suffix.size() >= width) { *out = P->string(suffix.substr(0, (size_t)width)); return true; }
    text.resize((size_t)width - suffix.size());
    *out = P->string(text + suffix);
    return true;
}

static bool f_compare(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    std::string a, b;
    if (!P->get_string(argc, args, 0, "cpp.compare", &a)) return false;
    if (!P->get_string(argc, args, 1, "cpp.compare", &b)) return false;
    int cmp = a < b ? -1 : (a > b ? 1 : 0);
    *out = P->integer(cmp);
    return true;
}

static bool f_levenshtein(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    std::string a, b;
    if (!P->get_string(argc, args, 0, "cpp.levenshtein", &a)) return false;
    if (!P->get_string(argc, args, 1, "cpp.levenshtein", &b)) return false;
    std::vector<int64_t> previous(b.size() + 1), current(b.size() + 1);
    for (size_t j = 0; j <= b.size(); j++) previous[j] = (int64_t)j;
    for (size_t i = 1; i <= a.size(); i++) {
        current[0] = (int64_t)i;
        for (size_t j = 1; j <= b.size(); j++) {
            int64_t cost = a[i - 1] == b[j - 1] ? 0 : 1;
            int64_t del = previous[j] + 1;
            int64_t ins = current[j - 1] + 1;
            int64_t sub = previous[j - 1] + cost;
            current[j] = std::min(del, std::min(ins, sub));
        }
        previous.swap(current);
    }
    *out = P->integer(previous[b.size()]);
    return true;
}

static bool f_slug(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    std::string text;
    if (!P->get_string(argc, args, 0, "cpp.slug", &text)) return false;
    std::string result;
    bool dash = false;
    for (char c : text) {
        unsigned char u = (unsigned char)c;
        if (std::isalnum(u)) {
            if (dash && !result.empty()) result += '-';
            dash = false;
            result += (char)std::tolower(u);
        } else {
            dash = true;
        }
    }
    *out = P->string(result);
    return true;
}

static bool f_center(VM* vm, int argc, Value* args, Value* out) {
    std::string text, fill;
    int64_t width = 0;
    if (!P->get_string(argc, args, 0, "cpp.center", &text)) return false;
    if (!P->get_int(argc, args, 1, "cpp.center", &width)) return false;
    if (!P->get_string(argc, args, 2, "cpp.center", &fill)) return false;
    if (fill.empty()) fill = " ";
    if (width <= (int64_t)text.size()) { *out = P->string(text); return true; }
    int64_t total = width - (int64_t)text.size();
    int64_t left = total / 2;
    int64_t right = total - left;
    std::string lp, rp;
    while ((int64_t)lp.size() < left) lp += fill;
    while ((int64_t)rp.size() < right) rp += fill;
    lp.resize((size_t)left);
    rp.resize((size_t)right);
    *out = P->string(lp + text + rp);
    return true;
}

/* ------------------------------------------------------ extended numbers */

static bool f_sign(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    double value;
    if (!P->get_number(argc, args, 0, "cpp.sign", &value)) return false;
    *out = P->integer(value < 0 ? -1 : (value > 0 ? 1 : 0));
    return true;
}

static bool f_is_even(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    int64_t value;
    if (!P->get_int(argc, args, 0, "cpp.is_even", &value)) return false;
    *out = P->boolean(value % 2 == 0);
    return true;
}

static bool f_is_odd(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    int64_t value;
    if (!P->get_int(argc, args, 0, "cpp.is_odd", &value)) return false;
    *out = P->boolean(value % 2 != 0);
    return true;
}

static bool f_sum_digits(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    int64_t value;
    if (!P->get_int(argc, args, 0, "cpp.sum_digits", &value)) return false;
    uint64_t digits = value < 0 ? (uint64_t)(-value) : (uint64_t)value;
    int64_t total = 0;
    while (digits > 0) { total += (int64_t)(digits % 10); digits /= 10; }
    *out = P->integer(total);
    return true;
}

static bool f_prime_factors(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    int64_t value;
    if (!P->get_int(argc, args, 0, "cpp.prime_factors", &value)) return false;
    if (value < 2) { *out = P->list({}); return true; }
    std::vector<Value> factors;
    int64_t n = value;
    for (int64_t d = 2; d <= n / d; d++) {
        while (n % d == 0) { factors.push_back(P->integer(d)); n /= d; }
    }
    if (n > 1) factors.push_back(P->integer(n));
    *out = P->list(factors);
    return true;
}

static bool f_next_prime(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    int64_t value;
    if (!P->get_int(argc, args, 0, "cpp.next_prime", &value)) return false;
    int64_t n = value < 2 ? 2 : value + 1;
    for (;; n++) {
        bool prime = n >= 2;
        for (int64_t d = 2; prime && d <= n / d; d++) if (n % d == 0) prime = false;
        if (prime) { *out = P->integer(n); return true; }
    }
}

static bool f_round_to(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    double value;
    int64_t digits;
    if (!P->get_number(argc, args, 0, "cpp.round_to", &value)) return false;
    if (!P->get_int(argc, args, 1, "cpp.round_to", &digits)) return false;
    if (digits < 0) digits = 0;
    if (digits > 15) digits = 15;
    double factor = std::pow(10.0, (double)digits);
    double scaled = value * factor;
    double rounded = scaled < 0 ? -std::floor(-scaled + 0.5) : std::floor(scaled + 0.5);
    *out = P->number(rounded / factor);
    return true;
}

static bool f_deg(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    double value;
    if (!P->get_number(argc, args, 0, "cpp.deg", &value)) return false;
    *out = P->number(value * 180.0 / 3.14159265358979323846);
    return true;
}

static bool f_rad(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    double value;
    if (!P->get_number(argc, args, 0, "cpp.rad", &value)) return false;
    *out = P->number(value * 3.14159265358979323846 / 180.0);
    return true;
}

static bool f_hypot(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    double a, b;
    if (!P->get_number(argc, args, 0, "cpp.hypot", &a)) return false;
    if (!P->get_number(argc, args, 1, "cpp.hypot", &b)) return false;
    *out = P->number(std::hypot(a, b));
    return true;
}

static bool f_log2(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    double value;
    if (!P->get_number(argc, args, 0, "cpp.log2", &value)) return false;
    *out = P->number(std::log2(value));
    return true;
}

static bool f_log10(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    double value;
    if (!P->get_number(argc, args, 0, "cpp.log10", &value)) return false;
    *out = P->number(std::log10(value));
    return true;
}

static bool f_percentile(VM* vm, int argc, Value* args, Value* out) {
    std::vector<double> numbers;
    if (!num_list(argc, args, &numbers, "cpp.percentile")) return false;
    double p = 0;
    if (!P->get_number(argc, args, 1, "cpp.percentile", &p)) return false;
    if (numbers.empty()) return P->error("cpp.percentile() expects a non-empty list");
    if (p < 0) p = 0;
    if (p > 100) p = 100;
    std::sort(numbers.begin(), numbers.end());
    double rank = (p / 100.0) * (double)(numbers.size() - 1);
    size_t low = (size_t)std::floor(rank);
    size_t high = (size_t)std::ceil(rank);
    double t = rank - (double)low;
    *out = P->number(numbers[low] + (numbers[high] - numbers[low]) * t);
    (void)vm;
    return true;
}

static bool f_gcd_list(VM* vm, int argc, Value* args, Value* out) {
    ObjList* list = NULL;
    if (!P->get_list(argc, args, 0, "cpp.gcd_list", &list)) return false;
    if (list->count == 0) { *out = P->integer(0); return true; }
    int64_t result = 0;
    for (int i = 0; i < list->count; i++) {
        if (list->items[i].type != VAL_INT) return P->error("cpp.gcd_list() expects integers");
        result = gcd64(result, list->items[i].as.integer);
    }
    *out = P->integer(result);
    (void)vm;
    return true;
}

/* -------------------------------------------------- extended collections */

static bool f_slice_list(VM* vm, int argc, Value* args, Value* out) {
    ObjList* list = NULL;
    int64_t start, stop;
    if (!P->get_list(argc, args, 0, "cpp.slice", &list)) return false;
    if (!P->get_int(argc, args, 1, "cpp.slice", &start)) return false;
    if (!P->get_int(argc, args, 2, "cpp.slice", &stop)) return false;
    int64_t n = list->count;
    if (start < 0) start += n;
    if (stop < 0) stop += n;
    if (start < 0) start = 0;
    if (stop > n) stop = n;
    if (stop < start) stop = start;
    std::vector<Value> items;
    for (int64_t i = start; i < stop; i++) items.push_back(list->items[i]);
    *out = P->list(items);
    (void)vm;
    return true;
}

static bool f_take(VM* vm, int argc, Value* args, Value* out) {
    ObjList* list = NULL;
    int64_t count;
    if (!P->get_list(argc, args, 0, "cpp.take", &list)) return false;
    if (!P->get_int(argc, args, 1, "cpp.take", &count)) return false;
    if (count < 0) count = 0;
    if (count > list->count) count = list->count;
    std::vector<Value> items(list->items, list->items + count);
    *out = P->list(items);
    (void)vm;
    return true;
}

static bool f_drop(VM* vm, int argc, Value* args, Value* out) {
    ObjList* list = NULL;
    int64_t count;
    if (!P->get_list(argc, args, 0, "cpp.drop", &list)) return false;
    if (!P->get_int(argc, args, 1, "cpp.drop", &count)) return false;
    if (count < 0) count = 0;
    if (count > list->count) count = list->count;
    std::vector<Value> items(list->items + count, list->items + list->count);
    *out = P->list(items);
    (void)vm;
    return true;
}

static void flatten_into(VM* vm, ObjList* list, ObjList* result) {
    for (int i = 0; i < list->count; i++) {
        Value item = list->items[i];
        if (item.type == VAL_OBJ && item.as.obj->type == OBJ_LIST)
            flatten_into(vm, (ObjList*)item.as.obj, result);
        else
            P->api()->list_push(vm, result, item);
    }
}

static bool f_flatten(VM* vm, int argc, Value* args, Value* out) {
    ObjList* list = NULL;
    if (!P->get_list(argc, args, 0, "cpp.flatten", &list)) return false;
    ObjList* result = P->api()->list_new(vm);
    Value result_value = iskra::detail::make_obj(result);
    P->api()->push(vm, result_value);
    flatten_into(vm, list, result);
    P->api()->pop(vm);
    *out = result_value;
    return true;
}

static Value nested_lists(VM* vm, const std::vector<std::vector<Value>>& groups) {
    ObjList* outer = P->api()->list_new(vm);
    Value outer_value = iskra::detail::make_obj(outer);
    P->api()->push(vm, outer_value);
    for (const std::vector<Value>& group : groups) {
        ObjList* inner = P->api()->list_new(vm);
        Value inner_value = iskra::detail::make_obj(inner);
        P->api()->push(vm, inner_value);
        for (Value item : group) P->api()->list_push(vm, inner, item);
        P->api()->pop(vm);
        P->api()->push(vm, inner_value);
        P->api()->list_push(vm, outer, inner_value);
        P->api()->pop(vm);
    }
    P->api()->pop(vm);
    return outer_value;
}

static bool f_chunk(VM* vm, int argc, Value* args, Value* out) {
    ObjList* list = NULL;
    int64_t size;
    if (!P->get_list(argc, args, 0, "cpp.chunk", &list)) return false;
    if (!P->get_int(argc, args, 1, "cpp.chunk", &size)) return false;
    if (size <= 0) return P->error("cpp.chunk() expects a positive chunk size");
    std::vector<std::vector<Value>> groups;
    for (int i = 0; i < list->count; i += (int)size) {
        int end = i + (int)size;
        if (end > list->count) end = list->count;
        groups.emplace_back(list->items + i, list->items + end);
    }
    *out = nested_lists(vm, groups);
    return true;
}

static bool f_zip(VM* vm, int argc, Value* args, Value* out) {
    ObjList* a = NULL;
    ObjList* b = NULL;
    if (!P->get_list(argc, args, 0, "cpp.zip", &a)) return false;
    if (!P->get_list(argc, args, 1, "cpp.zip", &b)) return false;
    int n = a->count < b->count ? a->count : b->count;
    std::vector<std::vector<Value>> groups;
    for (int i = 0; i < n; i++) groups.push_back({ a->items[i], b->items[i] });
    *out = nested_lists(vm, groups);
    return true;
}

static bool f_enumerate(VM* vm, int argc, Value* args, Value* out) {
    ObjList* list = NULL;
    if (!P->get_list(argc, args, 0, "cpp.enumerate", &list)) return false;
    std::vector<std::vector<Value>> groups;
    for (int i = 0; i < list->count; i++)
        groups.push_back({ P->integer(i), list->items[i] });
    *out = nested_lists(vm, groups);
    return true;
}

static bool f_index_of_item(VM* vm, int argc, Value* args, Value* out) {
    ObjList* list = NULL;
    if (!P->get_list(argc, args, 0, "cpp.index_of_item", &list)) return false;
    if (argc < 2) return P->error("cpp.index_of_item(): missing value");
    for (int i = 0; i < list->count; i++) {
        if (local_equal(list->items[i], args[1])) { *out = P->integer(i); (void)vm; return true; }
    }
    *out = P->integer(-1);
    (void)vm;
    return true;
}

static bool f_compact(VM* vm, int argc, Value* args, Value* out) {
    ObjList* list = NULL;
    if (!P->get_list(argc, args, 0, "cpp.compact", &list)) return false;
    std::vector<Value> items;
    for (int i = 0; i < list->count; i++) {
        Value item = list->items[i];
        if (item.type != VAL_NIL) items.push_back(item);
    }
    *out = P->list(items);
    (void)vm;
    return true;
}

static bool f_reverse_list(VM* vm, int argc, Value* args, Value* out) {
    ObjList* list = NULL;
    if (!P->get_list(argc, args, 0, "cpp.reverse_list", &list)) return false;
    std::vector<Value> items(list->items, list->items + list->count);
    std::reverse(items.begin(), items.end());
    *out = P->list(items);
    (void)vm;
    return true;
}

static bool f_rotate(VM* vm, int argc, Value* args, Value* out) {
    ObjList* list = NULL;
    int64_t shift;
    if (!P->get_list(argc, args, 0, "cpp.rotate", &list)) return false;
    if (!P->get_int(argc, args, 1, "cpp.rotate", &shift)) return false;
    std::vector<Value> items;
    if (list->count > 0) {
        shift %= list->count;
        if (shift < 0) shift += list->count;
        for (int i = 0; i < list->count; i++)
            items.push_back(list->items[(i + list->count - (int)shift) % list->count]);
    }
    *out = P->list(items);
    (void)vm;
    return true;
}

static bool set_operation(VM* vm, int argc, Value* args, Value* out,
                          const char* name, int mode) {
    ObjList* a = NULL;
    ObjList* b = NULL;
    if (!P->get_list(argc, args, 0, name, &a)) return false;
    if (!P->get_list(argc, args, 1, name, &b)) return false;
    std::vector<Value> items;
    for (int i = 0; i < a->count; i++) {
        bool in_b = false, seen = false;
        for (int j = 0; j < b->count && !in_b; j++) in_b = local_equal(a->items[i], b->items[j]);
        for (Value v : items) if (local_equal(v, a->items[i])) { seen = true; break; }
        if (mode == 2) {
            if (!seen) items.push_back(a->items[i]);
        } else if (mode == 1 ? in_b : !in_b) {
            if (!seen) items.push_back(a->items[i]);
        }
    }
    if (mode == 0) {
        for (int i = 0; i < b->count; i++) {
            bool seen = false;
            for (Value v : items) if (local_equal(v, b->items[i])) { seen = true; break; }
            if (!seen) items.push_back(b->items[i]);
        }
    }
    *out = P->list(items);
    (void)vm;
    return true;
}

static bool f_union(VM* vm, int argc, Value* args, Value* out) {
    return set_operation(vm, argc, args, out, "cpp.union", 0);
}

static bool f_intersection(VM* vm, int argc, Value* args, Value* out) {
    return set_operation(vm, argc, args, out, "cpp.intersection", 1);
}

static bool f_difference(VM* vm, int argc, Value* args, Value* out) {
    return set_operation(vm, argc, args, out, "cpp.difference", 2);
}

static bool f_range_list(VM* vm, int argc, Value* args, Value* out) {
    int64_t start, stop, step;
    if (!P->get_int(argc, args, 0, "cpp.range_list", &start)) return false;
    if (!P->get_int(argc, args, 1, "cpp.range_list", &stop)) return false;
    if (!P->get_int(argc, args, 2, "cpp.range_list", &step)) return false;
    if (step == 0) return P->error("cpp.range_list() step cannot be zero");
    std::vector<Value> items;
    if (step > 0) for (int64_t i = start; i < stop; i += step) items.push_back(P->integer(i));
    else for (int64_t i = start; i > stop; i += step) items.push_back(P->integer(i));
    *out = P->list(items);
    (void)vm;
    return true;
}

/* ------------------------------------------------- encoding and checksums */

static bool f_hex_encode(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    std::string text;
    if (!P->get_string(argc, args, 0, "cpp.hex_encode", &text)) return false;
    static const char* digits = "0123456789abcdef";
    std::string result;
    result.reserve(text.size() * 2);
    for (unsigned char c : text) {
        result += digits[c >> 4];
        result += digits[c & 15];
    }
    *out = P->string(result);
    return true;
}

static bool f_hex_decode(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    std::string text;
    if (!P->get_string(argc, args, 0, "cpp.hex_decode", &text)) return false;
    auto nibble = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    std::string result;
    if (text.size() % 2 != 0) return P->error("cpp.hex_decode() expects an even number of digits");
    for (size_t i = 0; i < text.size(); i += 2) {
        int hi = nibble(text[i]), lo = nibble(text[i + 1]);
        if (hi < 0 || lo < 0) return P->error("cpp.hex_decode() found a non-hex digit");
        result += (char)((hi << 4) | lo);
    }
    *out = P->string(result);
    return true;
}

static const char* BASE64_ALPHABET =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

static bool f_base64_encode(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    std::string text;
    if (!P->get_string(argc, args, 0, "cpp.base64_encode", &text)) return false;
    std::string result;
    size_t i = 0;
    while (i + 2 < text.size()) {
        uint32_t bits = ((uint32_t)(unsigned char)text[i] << 16) |
                        ((uint32_t)(unsigned char)text[i + 1] << 8) |
                        (uint32_t)(unsigned char)text[i + 2];
        result += BASE64_ALPHABET[(bits >> 18) & 63];
        result += BASE64_ALPHABET[(bits >> 12) & 63];
        result += BASE64_ALPHABET[(bits >> 6) & 63];
        result += BASE64_ALPHABET[bits & 63];
        i += 3;
    }
    if (i < text.size()) {
        uint32_t bits = (uint32_t)(unsigned char)text[i] << 16;
        bool two = i + 1 < text.size();
        if (two) bits |= (uint32_t)(unsigned char)text[i + 1] << 8;
        result += BASE64_ALPHABET[(bits >> 18) & 63];
        result += BASE64_ALPHABET[(bits >> 12) & 63];
        result += two ? BASE64_ALPHABET[(bits >> 6) & 63] : '=';
        result += '=';
    }
    *out = P->string(result);
    return true;
}

static bool f_base64_decode(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    std::string text;
    if (!P->get_string(argc, args, 0, "cpp.base64_decode", &text)) return false;
    auto value_of = [](char c) -> int {
        if (c >= 'A' && c <= 'Z') return c - 'A';
        if (c >= 'a' && c <= 'z') return c - 'a' + 26;
        if (c >= '0' && c <= '9') return c - '0' + 52;
        if (c == '+') return 62;
        if (c == '/') return 63;
        return -1;
    };
    std::string result;
    uint32_t bits = 0;
    int count = 0;
    for (char c : text) {
        if (c == '=') break;
        int value = value_of(c);
        if (value < 0) {
            if (std::isspace((unsigned char)c)) continue;
            return P->error("cpp.base64_decode() found an invalid character");
        }
        bits = (bits << 6) | (uint32_t)value;
        count += 6;
        if (count >= 8) {
            count -= 8;
            result += (char)((bits >> count) & 0xFF);
        }
    }
    *out = P->string(result);
    return true;
}

static uint32_t crc32_bytes(const std::string& text) {
    uint32_t crc = 0xFFFFFFFFu;
    for (unsigned char c : text) {
        crc ^= c;
        for (int i = 0; i < 8; i++)
            crc = (crc >> 1) ^ (0xEDB88320u & (uint32_t)(-(int32_t)(crc & 1)));
    }
    return ~crc;
}

static bool f_crc32(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    std::string text;
    if (!P->get_string(argc, args, 0, "cpp.crc32", &text)) return false;
    *out = P->integer((int64_t)crc32_bytes(text));
    return true;
}

static bool f_fnv1a(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    std::string text;
    if (!P->get_string(argc, args, 0, "cpp.fnv1a", &text)) return false;
    uint64_t hash = 1469598103934665603ULL;
    for (unsigned char c : text) {
        hash ^= (uint64_t)c;
        hash *= 1099511628211ULL;
    }
    *out = P->integer((int64_t)hash);
    return true;
}

/* ---------------------------------------------------- parsing / formatting */

static bool f_parse_int(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    std::string text;
    if (!P->get_string(argc, args, 0, "cpp.parse_int", &text)) return false;
    int64_t base = 10;
    if (argc >= 2 && !P->get_int(argc, args, 1, "cpp.parse_int", &base)) return false;
    const char* begin = text.c_str();
    while (*begin == ' ' || *begin == '\t') begin++;
    int sign = 1;
    if (*begin == '-') { sign = -1; begin++; }
    else if (*begin == '+') begin++;
    if (base == 0) {
        if (begin[0] == '0' && (begin[1] == 'x' || begin[1] == 'X')) { base = 16; begin += 2; }
        else if (begin[0] == '0' && (begin[1] == 'b' || begin[1] == 'B')) { base = 2; begin += 2; }
        else if (begin[0] == '0') { base = 8; begin++; }
        else base = 10;
    } else if (base == 16 && begin[0] == '0' && (begin[1] == 'x' || begin[1] == 'X')) {
        begin += 2;
    } else if (base == 2 && begin[0] == '0' && (begin[1] == 'b' || begin[1] == 'B')) {
        begin += 2;
    }
    char* end = NULL;
    long long value = strtoll(begin, &end, (int)base);
    if (end == begin) return P->error("cpp.parse_int() cannot parse '%s'", text.c_str());
    *out = P->integer((int64_t)value * sign);
    return true;
}

static bool f_parse_float(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    std::string text;
    if (!P->get_string(argc, args, 0, "cpp.parse_float", &text)) return false;
    char* end = NULL;
    double value = strtod(text.c_str(), &end);
    if (end == text.c_str()) return P->error("cpp.parse_float() cannot parse '%s'", text.c_str());
    *out = P->number(value);
    return true;
}

static bool f_format_float(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    double value;
    int64_t digits;
    if (!P->get_number(argc, args, 0, "cpp.format_float", &value)) return false;
    if (!P->get_int(argc, args, 1, "cpp.format_float", &digits)) return false;
    if (digits < 0) digits = 0;
    if (digits > 17) digits = 17;
    char buffer[128];
    snprintf(buffer, sizeof(buffer), "%.*f", (int)digits, value);
    *out = P->string(buffer);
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
    /* extended strings */
    { "index_of", f_index_of, 2 },
    { "last_index_of", f_last_index_of, 2 },
    { "capitalize", f_capitalize, 1 },
    { "title", f_title, 1 },
    { "swap_case", f_swap_case, 1 },
    { "is_digit", f_is_digit, 1 },
    { "is_alpha", f_is_alpha, 1 },
    { "is_space", f_is_space, 1 },
    { "chars", f_chars, 1 },
    { "lines", f_lines, 1 },
    { "words", f_words, 1 },
    { "strip_prefix", f_strip_prefix, 2 },
    { "strip_suffix", f_strip_suffix, 2 },
    { "truncate", f_truncate, 3 },
    { "compare", f_compare, 2 },
    { "levenshtein", f_levenshtein, 2 },
    { "slug", f_slug, 1 },
    { "center", f_center, 3 },
    /* extended numbers */
    { "sign", f_sign, 1 },
    { "is_even", f_is_even, 1 },
    { "is_odd", f_is_odd, 1 },
    { "sum_digits", f_sum_digits, 1 },
    { "prime_factors", f_prime_factors, 1 },
    { "next_prime", f_next_prime, 1 },
    { "round_to", f_round_to, 2 },
    { "deg", f_deg, 1 },
    { "rad", f_rad, 1 },
    { "hypot", f_hypot, 2 },
    { "log2", f_log2, 1 },
    { "log10", f_log10, 1 },
    { "percentile", f_percentile, 2 },
    { "gcd_list", f_gcd_list, 1 },
    /* extended collections */
    { "slice", f_slice_list, 3 },
    { "take", f_take, 2 },
    { "drop", f_drop, 2 },
    { "flatten", f_flatten, 1 },
    { "chunk", f_chunk, 2 },
    { "zip", f_zip, 2 },
    { "enumerate", f_enumerate, 1 },
    { "index_of_item", f_index_of_item, 2 },
    { "compact", f_compact, 1 },
    { "reverse_list", f_reverse_list, 1 },
    { "rotate", f_rotate, 2 },
    { "union", f_union, 2 },
    { "intersection", f_intersection, 2 },
    { "difference", f_difference, 2 },
    { "range_list", f_range_list, 3 },
    /* encoding and checksums */
    { "hex_encode", f_hex_encode, 1 },
    { "hex_decode", f_hex_decode, 1 },
    { "base64_encode", f_base64_encode, 1 },
    { "base64_decode", f_base64_decode, 1 },
    { "crc32", f_crc32, 1 },
    { "fnv1a", f_fnv1a, 1 },
    /* parsing and formatting */
    { "parse_int", f_parse_int, 2 },
    { "parse_float", f_parse_float, 1 },
    { "format_float", f_format_float, 2 },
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
