# C++ в Iskra

Iskra поддерживает C++ в трёх направлениях:

1. **Плагины** — `.dll`/`.so`, которые расширяют язык новыми функциями.
2. **Встраивание** — интерпретатор как библиотека внутри C++-программы.
3. **Готовые наборы** — 93 функции в `cpp.*` и 27 алгоритмов в `algo.*`.

Заголовочные файлы: `src/iskra.hpp` (встраивание) и `src/iskra_plugin.hpp` (плагины).
Оба header-only, C++17.

---

## 1. Плагин `cpp_std`

Исходник: `plugins/cpp_std.cpp`. Сборка:

```bat
g++ -std=c++17 -O2 -shared -static-libgcc -static-libstdc++ ^
  -Isrc plugins\cpp_std.cpp -o plugins\cpp_std.dll
```

Использование:

```python
load_plugin("plugins/cpp_std.dll")

print(cpp.upper("iskra"))           # ISKRA
print(cpp.split("a,b,c", ","))      # ["a", "b", "c"]
print(cpp.sort([3, 1, 2]))          # [1, 2, 3]
print(cpp.primes(20))               # [2, 3, 5, 7, 11, 13, 17, 19]
```

Полный список функций:

| Группа | Функции |
| --- | --- |
| Строки | `upper`, `lower`, `trim`, `ltrim`, `rtrim`, `capitalize`, `title`, `swap_case`, `replace`, `split`, `join`, `lines`, `words`, `repeat`, `reverse`, `pad_left`, `pad_right`, `center`, `strip_prefix`, `strip_suffix`, `truncate`, `chars`, `count`, `index_of`, `last_index_of`, `compare`, `levenshtein`, `slug` |
| Символы | `is_digit`, `is_alpha`, `is_space`, `starts_with`, `ends_with`, `contains` |
| Списки | `sort`, `unique`, `sum`, `product`, `min`, `max`, `mean`, `median`, `variance`, `stddev`, `percentile`, `gcd_list`, `slice`, `take`, `drop`, `flatten`, `chunk`, `zip`, `enumerate`, `index_of_item`, `compact`, `reverse_list`, `rotate`, `union`, `intersection`, `difference`, `range_list` |
| Числа | `clamp`, `lerp`, `sign`, `is_even`, `is_odd`, `sum_digits`, `prime_factors`, `next_prime`, `round_to`, `gcd`, `lcm`, `is_prime`, `factorial`, `fibonacci`, `primes`, `deg`, `rad`, `hypot`, `log2`, `log10` |
| Кодеки | `hex`, `bin`, `hex_encode`, `hex_decode`, `base64_encode`, `base64_decode`, `crc32`, `fnv1a`, `parse_int`, `parse_float`, `format_float` |
| Прочее | `version` |

Каждая функция доступна и как `cpp.имя(...)`, и как плоский алиас
`cpp_имя(...)` — старые скрипты продолжают работать.

Демо: `examples/cpp_std.isk`, тест: `tests/cpp_std.isk`.

### Плагин `cpp_algo`

`plugins/cpp_algo.cpp` — 27 алгоритмов и структур данных: поиск, динамическое
программирование, графы, матрицы и комбинаторика. Сборка:

```bat
g++ -std=c++17 -O2 -shared -static-libgcc -static-libstdc++ ^
  -Isrc plugins\cpp_algo.cpp -o plugins\cpp_algo.dll
```

```python
load_plugin("plugins/cpp_algo.dll")

print(algo.binary_search([1, 3, 5, 7, 9], 7))       # 3
print(algo.lcs("iskra", "spark"))                    # sk
print(algo.knapsack([1, 3, 4, 5], [1, 4, 5, 7], 7)) # 9
print(algo.dijkstra(4, [[0,1,1],[1,2,2],[0,2,4],[2,3,1]], 0))
print(algo.n_queens(4))                              # 2
```

| Группа | Функции |
| --- | --- |
| Поиск | `binary_search`, `lower_bound`, `upper_bound`, `is_sorted` |
| Динамика | `lcs`, `lcs_length`, `knapsack`, `coin_change`, `lis`, `lis_sequence` |
| Графы | `bfs`, `dfs`, `topological_sort`, `dijkstra`, `floyd_warshall`, `is_bipartite`, `connected_components` |
| Матрицы | `matrix_mul`, `matrix_transpose`, `matrix_identity`, `matrix_add`, `dot` |
| Комбинаторика | `hanoi`, `n_queens`, `combinations`, `permutations` |
| Прочее | `version` |

Демо: `examples/cpp_algo.isk`, тест: `tests/cpp_algo.isk`.

### Свой плагин

```cpp
#include "iskra_plugin.hpp"

static iskra::Plugin* P;

static bool hello(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    if (argc != 1) return P->error("hello() expects 1 argument");
    std::string name;
    if (!P->get_string(argc, args, 0, "hello", &name)) return false;
    *out = P->string("Hello, " + name);
    return true;
}

ISKRA_PLUGIN_EXPORT int iskra_plugin_init(VM* vm, const IskraPluginApi* api) {
    static iskra::Plugin plugin(vm, api);
    P = &plugin;
    plugin.def("hello", hello, 1);
    return 0;
}
```

Сборка — как у `cpp_std`. Хелперы `Plugin`: `get_string`, `get_int`,
`get_number`, `get_list`, `string`, `integer`, `number`, `boolean`, `list`,
`native`, `error`, `def`, `global`.

---

## 2. Встраивание Iskra в C++

`src/iskra.hpp` даёт RAII-обёртки `iskra::VM` и `iskra::Value`.

```cpp
#include "iskra.hpp"
#include <iostream>

static bool twice(::VM* vm, int argc, ::Value* args, ::Value* out) {
    if (argc != 1 || args[0].type != VAL_INT) {
        return isk_vm_runtime_error(vm, "twice() expects one integer");
    }
    *out = iskra::detail::make_int(args[0].as.integer * 2);
    return true;
}

int main() {
    iskra::VM vm;
    vm.defineNative("twice", twice, 1);

    vm.run("fn add(a, b): return a + b\nlet x = 10");
    int sum = vm.call("add", {
        iskra::Value::integer(&vm, 2),
        iskra::Value::integer(&vm, 40)
    }).asInt();
    std::cout << sum << "\n";              // 42

    vm.set("name", "Iskra");
    std::cout << vm.eval("\"Hello, \" + name").asString() << "\n";

    iskra::Value xs = iskra::Value::list(&vm, {
        iskra::Value::integer(&vm, 3),
        iskra::Value::integer(&vm, 1),
        iskra::Value::integer(&vm, 2)
    });
    vm.set("xs", xs);
    std::cout << vm.eval("sum(xs)").asInt() << "\n";   // 6

    if (vm.loadPlugin("plugins/cpp_std.dll")) {
        std::cout << vm.call("cpp.upper", {
            iskra::Value::string(&vm, "iskra")
        }).asString() << "\n";             // ISKRA
    }
}
```

API `iskra::VM`:

| Метод | Назначение |
| --- | --- |
| `run(source, name)` | выполнить скрипт, `true` при успехе |
| `eval(expr)` | вычислить выражение, ошибка → исключение |
| `tryEval(expr, &value)` | то же без исключения |
| `get(name)`, `set(name, value)`, `has(name)` | глобальные переменные |
| `call(name, args)` | вызвать функцию (`cpp.upper` тоже работает) |
| `tryCall(name, args, &value)` | вызов без исключения |
| `defineNative(name, fn, arity)` | зарегистрировать C++-функцию |
| `loadPlugin(path)` | загрузить плагин |
| `collect()` | запустить GC |
| `lastError()`, `hasError()` | текст ошибки |

Значения: `Value::nil`, `boolean`, `integer`, `number`, `string`, `list`, `map`;
чтение: `isNil/isBool/isInt/isFloat/isString/isList/isMap`, `asBool`, `asInt`,
`asNumber`, `asString`, `elements()`, `entries()`, `get(key)`, `at(index)`,
`repr()`.

### Сборка примера

```bat
powershell -ExecutionPolicy Bypass -File tools\build_cpp.ps1
dist\cpp_embed.exe
```

Скрипт собирает:

- `dist\iskra_core.dll` — интерпретатор как DLL;
- `dist\libiskra_core.a` — import library для MinGW;
- `dist\cpp_embed.exe` — пример `examples/cpp_embed.cpp`;
- `plugins\cpp_std.dll` — стандартный плагин;
- `plugins\cpp_algo.dll` — плагин алгоритмов.

Своя программа:

```bat
g++ -std=c++17 -O2 -Isrc app.cpp -Ldist -liskra_core -o app.exe
```

`iskra_core.dll` должна лежать рядом с `app.exe` (или в `PATH`).

---

## 3. Значения и память

- `int` → `int64_t`, `float` → `double`, `string` → UTF-8 `std::string`.
- Списки и словари конвертируются в `std::vector<Value>` / `std::map<std::string, Value>`.
- `Value` — лёгкая копия; она не удерживает объект от сборки мусора.
  Не создавайте долгоживущие `Value` без необходимости и не держите их между
  большими аллокациями. Для типичного кода «создал → передал → прочитал»
  этого достаточно.
- VM не потокобезопасна: один `iskra::VM` — один поток.

## 4. C-API для других языков

`src/embed.h`:

```c
bool isk_embed_eval(VM* vm, const char* expression, Value* out);
bool isk_embed_call(VM* vm, const char* function, Value* args, int argc, Value* out);
bool isk_embed_serialize(Value value, StringBuilder* sb);
```

Этот же слой используют Kotlin/JVM-биндинги (`src/jvm_bridge.c`).
