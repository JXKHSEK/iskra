<img src="assets/icon/iskra_icon_256.png" width="112" align="right" alt="Iskra icon">

# Iskra (Искра)

**Русский** | [English](README.en.md)

Небольшой самостоятельный язык программирования, написанный на C11 и собираемый GCC.
Синтаксис — простой, как у Python, а исполнение идёт через собственный байткод и стековую
виртуальную машину, поэтому программы работают быстро. Есть встроенная графика через
raylib.

```
$ iskra examples\hello.isk
Привет, Искра!
```

## Возможности

- Отступы вместо фигурных скобок, как в Python.
- `let`, `fn`, `if / elif / else`, `while`, `for ... in`, `return`, `break`, `continue`, `pass`.
- Динамические значения: `nil`, `bool`, `int` (64-бит), `float` (double), `string`, `list`, `map`, `range`, функции.
- Замыкания и рекурсия.
- Классы с наследованием, `new`, методы, `self`; исключения `try / catch / finally / throw`.
- Многострочные списки и словари, `!` как логическое `not`.
- Модули: `import mathx`, `import "lib/util.isk"`, `import modules.helper`.
- 20 стандартных модулей: `strings`, `collections`, `path`, `random`, `mathx`, `json`, `set`, `algo`, `os`, `codecs`, `crypto`, `datetime`, `stats`, `matrix`, `csv`, `ini`, `bigint`, `uuid`, `svg`, `table`.
- Криптография и кодеки на чистой Iskra: SHA-256, HMAC, PBKDF2, Base64, hex, URL, CRC32.
- SVG-графики и HTML-дашборды без внешних библиотек: `import svg`.
- Большие числа (`bigint`), матрицы (`matrix`), статистика (`stats`), CSV и INI.
- Функции стандартной библиотеки C: строки, ctype, математика, окружение, файлы.
- Байткод-компилятор + стековая VM, mark-and-sweep сборщик мусора.
- Строки в UTF-8, f-строки: `f"x = {x}"`.
- Встроенная графика raylib: окно, фигуры, текст, ввод, время, FPS, **2D и 3D**.
- Музыка: `music.play`, `music.stop`, `music.volume`, `music.playing`.
- C/C++/Rust-расширения через `load_plugin("plugin.dll")`; 31 функция Rust в `rust.*`.
- C++: готовый набор `cpp.*` (93 функции), алгоритмы `algo.*` (27 функций) и встраивание интерпретатора через `iskra.hpp`.
- Kotlin/JVM: JNI-биндинги, typed-хелперы, `IskraResult`, DSL, обёртки коллекций и автотесты.
- Go: стандартная библиотека как плагин `go.*` (28 функций: crypto, JSON, regexp, time),
  встраивание Iskra в Go (`bindings/go`) и CLI `iskractl` на Go. Синтаксис Iskra не меняется.
- Встроенный Lua 5.4: `lua.run`, `lua.eval`, `lua.call`, `lua.get`, `lua.set`,
  `lua.do_file` — без доступа Lua к `io`, `os`, `package` и `debug`.
- Лёгкая IDE `iskra_ide.exe`: подсветка синтаксиса, запуск, проверка, консоль.
- Сборка программы в самостоятельный `.exe` (интерпретатор + скрипт в одном файле).
- REPL, запуск файлов, `-e "код"`, проверка синтаксиса `--check`.
- Android APK с тем же редактором, запуском и музыкой.

## Размер

Iskra сознательно остаётся лёгкой:

- `iskra.exe` — около **1.75 МБ** (интерпретатор + raylib + Lua, без внешних DLL).
- Go-плагин `plugins/go_std.dll` — около **5.5 МБ** и полностью опционален:
  без него Iskra работает как раньше.
- Исходники без `vendor/` — меньше 1 МБ.
- Android APK — только `arm64-v8a`, без Gradle-обвязки и без Rust std
  (`no_std`-компонент), около **0.55 МБ**.

Для сравнения: установщик Python для Windows — десятки мегабайт, а embeddable-
сборка — около 11 МБ. Iskra не тянет за собой стандартную библиотеку Python.

## Требования

- Windows x64.
- GCC (проект собран и проверен на w64devkit GCC 16.2.0).
- raylib уже лежит в `vendor/raylib` (заголовок, `libraylib.a`, `raylib.dll`).
  Линковка статическая, `raylib.dll` рядом с `iskra.exe` не нужен.
- Go 1.22+ — только для `tools\build_go.ps1` и плагина `go_std`.

## Сборка

```bat
build.bat
```

или вручную:

```bat
gcc -std=c11 -O2 -Wall -Wextra -Isrc -Ivendor\raylib -Ivendor\lua\src ^
  src\value.c src\lexer.c src\ast.c src\parser.c src\compiler.c ^
  src\vm.c src\builtins.c src\gfx.c src\audio_win.c src\plugin.c ^
  src\rust_bridge.c src\lua_bridge.c src\api.c src\builtin_modules.c src\embed.c src\main.c ^
  vendor\lua\src\*.c ^
  rust\target\x86_64-pc-windows-gnu\release\libiskra_rust.a ^
  -DISKRA_HAVE_RUST ^
  -Lvendor\raylib -lraylib -lopengl32 -lgdi32 -lwinmm -lshell32 -lm -s ^
  -o iskra.exe
```

Rust-компонент необязателен: без `libiskra_rust.a` и `-DISKRA_HAVE_RUST`
`rust_version()`/`rust_hash()` просто не регистрируются, остальное работает.

Если GCC не в `C:\Users\nikik\Downloads\w64devkit\bin`, поправьте `GCC` в `build.bat`
или используйте `make`.

Go-часть (плагин `go_std`, биндинги и `iskractl`) собирается отдельно:

```bat
powershell -ExecutionPolicy Bypass -File tools\build_go.ps1
```

Скрипт сам находит Go и GCC, обходит проблему cgo с пробелами в пути и
запускает Go-тесты. Подробности: `docs/GO.md`.

## Запуск

```bat
iskra.exe examples\hello.isk     :: выполнить файл
iskra.exe examples\fib.isk
iskra.exe examples\particles.isk :: демо с raylib
iskra.exe examples\lua.isk        :: встроенный Lua 5.4
iskra.exe -e "print(2 + 2)"      :: выполнить код из строки
iskra.exe --check file.isk       :: только проверить синтаксис
iskra.exe --build app.isk        :: собрать app.exe
iskra.exe                        :: REPL
iskra.exe -h                     :: справка
```

## IDE

`iskra_ide.exe` — лёгкий редактор в тёмной теме: подсветка синтаксиса, номера
строк, боковая панель с примерами, кнопки «Запуск / Проверка / Стоп» и консоль.
IDE запускает `iskra.exe` отдельным процессом, поэтому окна raylib и музыка
работают как обычно. Положите `iskra_ide.exe` рядом с `iskra.exe`.

```bat
iskra_ide.exe
iskra_ide.exe examples\3d.isk
```

Горячие клавиши: `F5` — запуск, `F6` — проверка, `Shift+F5` — стоп,
`Ctrl+S` — сохранить, `Ctrl+O` — открыть.

## 3D и музыка

```python
gfx.init(1100, 650, "3D")
music.play("music.wav", true)
music.volume(0.3)

while not gfx.should_close():
    let t = gfx.time()
    gfx.begin()
    gfx.clear(10, 12, 22)
    gfx.begin3d(cos(t) * 9.0, 5.0, sin(t) * 9.0, 0.0, 1.0, 0.0, 50.0)
    gfx.grid(24, 1.0)
    gfx.cube(0.0, 1.0, 0.0, 2.0, 2.0, 2.0, gfx.rgba(90, 160, 255))
    gfx.sphere(3.5, 1.2, 0.0, 1.2, gfx.rgba(255, 120, 150))
    gfx.end3d()
    gfx.end()

music.stop()
gfx.close()
```

Готовые демо: `examples\3d.isk` и `examples\particles.isk` (со звуком).
3D-функции: `begin3d`, `end3d`, `cube`, `cube_wires`, `sphere`, `sphere_wires`,
`cylinder`, `plane`, `line3d`, `grid`.

## C/C++/Rust-расширения

```python
print(load_plugin("plugins/cpp_demo.dll"))
print(cpp_upper("iskra"))
print(cpp_sort([3, 1, 2]))
```

Плагин — обычная DLL, экспортирующая `iskra_plugin_init(VM*, const IskraPluginApi*)`.
Пример: `plugins/cpp_demo.cpp`, сборка:

```bat
g++ -std=c++17 -O2 -shared -static-libgcc -static-libstdc++ ^
  -Isrc plugins\cpp_demo.cpp -o plugins\cpp_demo.dll
iskra.exe examples\plugin_demo.isk
```

### C++: набор `cpp.*`

`plugins/cpp_std.cpp` — расширенная C++-библиотека: строки, списки,
статистика и числа. Сборка:

```bat
g++ -std=c++17 -O2 -shared -static-libgcc -static-libstdc++ ^
  -Isrc plugins\cpp_std.cpp -o plugins\cpp_std.dll
```

```python
load_plugin("plugins/cpp_std.dll")

print(cpp.upper("iskra"))          # ISKRA
print(cpp.split("a,b,c", ","))     # ["a", "b", "c"]
print(cpp.sort([3, 1, 2]))         # [1, 2, 3]
print(cpp.median([4, 1, 3, 2]))    # 2.5
print(cpp.primes(20))              # [2, 3, 5, 7, 11, 13, 17, 19]
print(cpp.hex(255), cpp.bin(10))   # 0xff 0b1010
```

93 функции в шести группах:

| Группа | Функции |
| --- | --- |
| Строки | `upper`, `lower`, `trim`, `ltrim`, `rtrim`, `capitalize`, `title`, `swap_case`, `replace`, `split`, `join`, `lines`, `words`, `repeat`, `reverse`, `pad_left`, `pad_right`, `center`, `strip_prefix`, `strip_suffix`, `truncate`, `chars`, `count`, `index_of`, `last_index_of`, `compare`, `levenshtein`, `slug` |
| Символы | `is_digit`, `is_alpha`, `is_space`, `starts_with`, `ends_with`, `contains` |
| Списки | `sort`, `unique`, `sum`, `product`, `min`, `max`, `mean`, `median`, `variance`, `stddev`, `percentile`, `gcd_list`, `slice`, `take`, `drop`, `flatten`, `chunk`, `zip`, `enumerate`, `index_of_item`, `compact`, `reverse_list`, `rotate`, `union`, `intersection`, `difference`, `range_list` |
| Числа | `clamp`, `lerp`, `sign`, `is_even`, `is_odd`, `sum_digits`, `prime_factors`, `next_prime`, `round_to`, `gcd`, `lcm`, `is_prime`, `factorial`, `fibonacci`, `primes`, `deg`, `rad`, `hypot`, `log2`, `log10` |
| Кодеки | `hex`, `bin`, `hex_encode`, `hex_decode`, `base64_encode`, `base64_decode`, `crc32`, `fnv1a`, `parse_int`, `parse_float`, `format_float` |
| Прочее | `version` |

Демо: `examples/cpp_std.isk`, тест: `tests/cpp_std.isk`. Подробности: `docs/CPP.md`.

### C++: алгоритмы `algo.*`

`plugins/cpp_algo.cpp` — 27 алгоритмов и структур данных: поиск, динамическое
программирование, графы, матрицы и комбинаторика. Сборка:

```bat
g++ -std=c++17 -O2 -shared -static-libgcc -static-libstdc++ ^
  -Isrc plugins\cpp_algo.cpp -o plugins\cpp_algo.dll
```

```python
load_plugin("plugins/cpp_algo.dll")

print(algo.binary_search([1, 3, 5, 7, 9], 7))      # 3
print(algo.lcs("iskra", "spark"))                   # sk
print(algo.knapsack([1, 3, 4, 5], [1, 4, 5, 7], 7))# 9
print(algo.dijkstra(4, [[0,1,1],[1,2,2],[0,2,4],[2,3,1]], 0))
print(algo.n_queens(4))                             # 2
```

Функции: `binary_search`, `lower_bound`, `upper_bound`, `is_sorted`, `lcs`,
`lcs_length`, `knapsack`, `coin_change`, `lis`, `lis_sequence`, `bfs`, `dfs`,
`topological_sort`, `dijkstra`, `floyd_warshall`, `is_bipartite`,
`connected_components`, `matrix_mul`, `matrix_transpose`, `matrix_identity`,
`matrix_add`, `dot`, `hanoi`, `n_queens`, `combinations`, `permutations`,
`version`.

Демо: `examples/cpp_algo.isk`, тест: `tests/cpp_algo.isk`.

### Встраивание в C++

```cpp
#include "iskra.hpp"

iskra::VM vm;
vm.run("fn add(a, b): return a + b");
int sum = vm.call("add", {
    iskra::Value::integer(&vm, 2),
    iskra::Value::integer(&vm, 40)
}).asInt();
```

`tools\build_cpp.ps1` собирает `dist\iskra_core.dll`, `dist\cpp_embed.exe`
и `plugins\cpp_std.dll`. Пример: `examples/cpp_embed.cpp`, документация:
`docs/CPP.md`.

### Kotlin / JVM

```kotlin
import org.iskra.Iskra

Iskra().use { iskra ->
    iskra.run("fn add(a, b): return a + b")
    println(iskra.call("add", 2, 40))   // 42
    println(iskra.eval("6 * 7"))        // 42
    iskra.set("xs", listOf(3, 1, 2))
    println(iskra.eval("sum(xs)"))      // 6
}
```

Биндинги лежат в `bindings/kotlin` (и зеркальные Java-классы в `bindings/java`):

- `Iskra.kt` / `IskraNative.kt` — VM и JNI;
- `IskraResult.kt` — `Ok`/`Err`, `tryRun`, `tryEval`, `tryCall`;
- `IskraExtensions.kt` — `callInt`, `evalList`, `runFile`, `setAll`, `function`;
- `IskraCollections.kt` — типизированные `IskraList` / `IskraMap`;
- `IskraDsl.kt` — генерация исходников Iskra из Kotlin;
- `demo/Demo.kt` и `demo/IskraTest.kt` — демо и 53 автотеста;
- `build.gradle.kts` — готовый Gradle-проект.

```kotlin
when (val r = iskra.tryEval("21 * 2")) {
    is IskraResult.Ok  -> println(r.value)
    is IskraResult.Err -> println(r.message)
}
```

`tools\build_jvm.ps1` собирает `dist\iskra_jvm.dll` и прогоняет Java-тест,
`tools\build_kotlin.ps1` компилирует все Kotlin-модули, запускает тесты и демо.
Документация: `docs/KOTLIN.md`.

### Go: стандартная библиотека и инструменты

Go подключён как внешний слой, а не как новый синтаксис Iskra:

```python
load_plugin("plugins/go_std.dll")

print(go.version())                 # go1.27.5 windows/amd64
print(go.sha256("iskra"))           # SHA-256 в hex
print(go.split("a,b,c", ","))       # ["a", "b", "c"]
print(go.json_pretty("{\"a\":1}"))
print(go.regex_find("[0-9]+", "a1b22"))  # ["1", "22"]
```

28 функций: строки, SHA-256/SHA-1/MD5, Base64/URL, JSON, regexp, время,
сортировка, `uuid`, `rand_int`. Плагин — обычная c-shared DLL, собранная
компилятором Go; Iskra видит её через тот же `load_plugin`, что и C/C++.

Встраивание в Go — пакет `bindings/go`, чистый Go через `iskra_core.dll`
(без cgo):

```go
vm, _ := iskra.New()
defer vm.Close()
vm.Run("fn fib(n): ...", "main.isk")
value, _ := vm.CallInt("fib", 30)
```

`iskractl` — инструменты для Iskra, написанные на Go: `run`, `check`, `eval`,
`repl`, `bench`, `fmt`, `version`.

```bat
powershell -ExecutionPolicy Bypass -File tools\build_go.ps1
iskra.exe tests\go_std.isk
dist\iskractl.exe bench examples\fib.isk 10
```

Документация: `docs/GO.md`.

Rust-компонент (`rust/`, `no_std`) линкуется в `iskra.exe` и APK. Он даёт
пространство имён `rust` (31 функция):

```python
print(rust.version())                 # 0.2.0
print(rust.hash("abc"))               # FNV-1a
print(rust.crc32("123456789"))
print(rust.base64_encode("Iskra"))    # SXNrcmE=
print(rust.hex_encode("Iskra"))       # 49736b7261
print(rust.powmod(2, 10, 1000))       # 24
```

| Группа | Функции |
| --- | --- |
| Хэши | `hash`, `crc32`, `djb2`, `sdbm` |
| Целые | `sum`, `gcd`, `lcm`, `factorial`, `fib`, `is_prime`, `popcount`, `clz`, `ctz`, `next_pow2`, `mulmod`, `powmod` |
| Строки | `reverse`, `upper`, `lower`, `trim`, `capitalize`, `is_palindrome`, `count_char` |
| Кодировки | `base64_encode`, `base64_decode`, `hex_encode`, `hex_decode` |
| Списки | `sort_i64`, `reverse_i64`, `binary_search_i64` |
| Прочее | `version` |

`rust_hash()` и `rust_version()` остались как совместимые глобальные имена.
Строковые функции Rust работают с байтами (ASCII), а списки `*_i64` — только
с целыми числами.

## Lua 5.4

Lua 5.4.8 собран прямо в `iskra.exe` и в Android-библиотеку. Отдельная DLL или
установка Lua не нужны.

```python
print(lua.version())                     # Lua 5.4.8

lua.run("x = 6 * 7")
print(lua.get("x"))                      # 42

print(lua.eval("2 ^ 10"))                # 1024
print(lua.eval("string.upper('iskra')")) # ISKRA

lua.run("function add(a, b) return a + b end")
print(lua.call("add", [20, 22]))         # 42

lua.set("values", [3, 1, 2])
lua.run("table.sort(values)")
print(lua.get("values"))                 # [1, 2, 3]
```

| Функция | Описание |
| --- | --- |
| `lua.run(code[, name])` | выполнить Lua-код |
| `lua.eval(expr)` | вычислить выражение и вернуть значение |
| `lua.call(name[, args])` | вызвать Lua-функцию; несколько результатов станут списком |
| `lua.get(name)` | прочитать глобальную переменную |
| `lua.set(name, value)` | записать глобальную переменную |
| `lua.do_file(path)` | выполнить Lua-файл, путь передаёт сама Iskra |
| `lua.version()` | версия Lua |
| `lua.reset()` | закрыть состояние и начать с чистого листа |

Значения конвертируются автоматически: числа, строки, списки, map. Таблица Lua
становится списком, если это плотная последовательность `1..n`, иначе — map.
Пустая таблица становится пустым map.

Безопасность: открыты только `base`, `coroutine`, `table`, `string`, `math` и
`utf8`. Библиотеки `io`, `os`, `package`, `debug`, а также `dofile`,
`loadfile` и `require` недоступны. Файл можно выполнить только явным
`lua.do_file("path")`.

Демо: `examples/lua.isk`, тест: `tests/lua.isk`.

Для своих `.lua`-программ есть отдельный полноценный интерпретатор:
`lua.bat my_script.lua` (Lua 5.4.8, все стандартные библиотеки).
Подробности и шпаргалка: `tools/lua/README.md`, `tools/lua/CHEATSHEET.md`.

## Графики и отчёты (SVG)

Модуль `svg` рисует настоящие векторные графики на чистой Iskra — без raylib,
браузера и сторонних библиотек. Результат — обычные `.svg` и `.html`, которые
открываются где угодно.

```python
import svg
import stats

let sales = [12, 18, 15, 22, 28, 31, 27, 35]
let bar = svg.bar_title(sales, "Продажи", 760, 400)
write_file("sales.svg", bar)
svg.dashboard("report.html", "Отчёт", [bar, svg.line(sales, 760, 400)])
```

Доступны `bar`, `bar_title`, `line`, `line_title`, `pie`, `pie_labels`,
`donut`, `sparkline`, `scatter`, `page` и `dashboard`.

Полный пример: `iskra.exe examples\charts.isk` создаёт `charts/report.html`
и четыре SVG-файла с аналитикой, таблицей, SHA-256 и большими числами.

## Сборка программы в .exe

```bat
iskra.exe --build examples\hello.isk
iskra.exe --build examples\particles.isk -o particles.exe
```

Получается самостоятельный исполняемый файл: внутри него уже есть интерпретатор
Iskra и raylib, а исходник дописан в конец файла. Для запуска собранного `.exe`
не нужны ни `iskra.exe`, ни `.isk`, ни GCC.

Стандартные модули (`strings`, `json`, `mathx`, `algo`, `os` и остальные)
встроены в сам интерпретатор, поэтому `import strings` работает и в собранном
`.exe` без папки `modules/`.

```bat
examples\hello.exe
particles.exe
```

Аргументы командной строки попадают в глобальный список `args`:

```bat
tests\args_app.exe alpha beta
:: ["alpha", "beta"]
```

## Android

Готовый APK лежит в **`dist\iskra-android.apk`** (и копируется в release-архивы).
Это порт «как на ПК»: тёмный редактор кода, кнопка запуска и консоль вывода.
Внутри APK работает тот же интерпретатор Iskra, скомпилированный NDK под
`arm64-v8a`; в нативную библиотеку также линкуется маленький Rust-компонент
(`rust/`). Библиотека собрана с выравниванием 16 КБ и грузится на Android 15+.

```powershell
# один раз: Android SDK + NDK
sdkmanager "platform-tools" "platforms;android-34" "build-tools;34.0.0" "ndk;26.1.10909125"

# сборка APK одной командой (из корня проекта)
build_apk.bat
# или: powershell -ExecutionPolicy Bypass -File android\build_apk.ps1
# результат: dist\iskra-android.apk
```

Установка на телефон:

```bat
adb install -r dist\iskra-android.apk
```

На Android доступны язык, модули, файлы, C-функции и музыка (`music.play`);
`music.wav` лежит в assets и копируется в кэш при старте. Графика `gfx.*`
работает по-настоящему: raylib-рендерер (`rlgl`) рисует через EGL/OpenGL ES 2.0
на `SurfaceView`, поэтому 2D, текст, FPS и 3D-демо запускаются на телефоне.
Скрипт с `gfx.` скрывает редактор; кнопка **Назад** останавливает цикл, касания
экрана доступны как `gfx.mouse_*`.

## Синтаксис

### Переменные и значения

```python
let x = 10
let name = "Iskra"
let xs = [1, 2, 3]
let m = {"a": 1, "b": 2}
let nothing = nil
```

### Функции и замыкания

```python
fn add(a, b):
    return a + b

fn make_counter():
    let n = 0
    fn step():
        n += 1
        return n
    return step

let counter = make_counter()
print(counter())  # 1
print(counter())  # 2
```

### Классы и объекты

```python
class Animal:
    fn init(name):
        self.name = name

    fn speak():
        return self.name + " издаёт звук"

class Dog(Animal):
    fn speak():
        return self.name + " лает"

let d = new Dog("Рекс")
print(d.speak())   # Рекс лает
print(d.name)      # Рекс
```

`new` создаёт экземпляр, `init` — конструктор, `self` возвращается автоматически.
Методы ищутся по классу и привязываются к экземпляру.

### Исключения

```python
try:
    throw "бум"
catch err:
    print("поймали:", err)
finally:
    print("готово")

try:
    let x = 1 / 0
catch err:
    print("ошибка времени выполнения:", err)
```

`try / catch / finally`, `throw` и ошибки времени выполнения (деление на ноль,
отсутствующий ключ словаря, неизвестная переменная) раскручиваются одним
механизмом. `finally` выполняется при нормальном выходе, `catch`, `return`,
`break` и `continue`.

### Условия и циклы

```python
if x > 10:
    print("большое")
elif x > 0:
    print("положительное")
else:
    print("не положительное")

for i in range(5):
    if i == 2:
        continue
    if i == 4:
        break
    print(i)

let i = 0
while i < 3:
    print(i)
    i += 1
```

Однострочные блоки тоже работают, оператор `;` разделяет инструкции:

```python
for i in range(3): print(i); print(i * i)
```

### f-строки

```python
let x = 42
print(f"x = {x}, квадрат = {x * x}")
```

### Операторы

`+  -  *  /  //  %  **`, сравнения `==  !=  <  <=  >  >=`, логика `and  or  not`,
битовые `&  |  ^  ~  <<  >>`, присваивания `=  +=  -=  *=  /=  //=  %=  **=`.
Индексация: `xs[0]`, `xs[-1]`, `m["key"]`. Срезы списков и строк: `xs[1:4]`.

### Модули

```python
import mathdemo           # examples/mathdemo.isk рядом с программой
import geometry           # модуль может импортировать другие модули
import "lib/util.isk"     # явный путь
import modules.helper     # точки превращаются в папки: modules/helper.isk
```

- Расширение `.isk` можно не писать.
- Путь ищется относительно файла, который делает `import`, затем в `modules/`.
- Один и тот же модуль выполняется только один раз.
- Все `let` и `fn` модуля становятся доступны после `import`.
- В папке `modules/` лежит стандартная библиотека: `strings`, `collections`,
  `path`, `random`, `mathx`, `json`, `set`, `algo`, `os`.

```python
# examples/use_module.isk
import mathdemo
import geometry

print(square(7))
print(circle_area(2))
```

## Встроенные функции

| Группа | Функции |
| --- | --- |
| Вывод | `print(...)`, `write(...)`, `input([prompt])` |
| Преобразование | `str`, `int`, `float`, `bool`, `type`, `chr`, `ord` |
| Списки | `len`, `push`, `pop`, `insert`, `remove`, `sort`, `reverse`, `slice`, `list`, `sum` |
| Словари | `keys`, `values`, `has` / `contains`, `map_delete` |
| Строки | `split`, `join`, `replace`, `find`, `upper`, `lower`, `trim` |
| Числа | `range`, `abs`, `min`, `max`, `floor`, `ceil`, `round`, `sqrt`, `pow`, `sin`, `cos`, `tan`, `atan2`, `log`, `exp` |
| Случайность | `rand()`, `randint(a, b)`, `seed(n)` |
| Время | `clock()`, `time()` |
| Файлы | `read_file(path)`, `write_file(path, text)` |
| Прочее | `assert(cond, [msg])`, `error(msg)`, `exit([code])`, `gc()` |

Константы: `PI`, `E`, `TAU`, `INF`. Глобальная переменная `args` содержит аргументы
командной строки после имени файла.

### Функции стандартной библиотеки C

| Группа | Функции |
| --- | --- |
| Строки | `strcmp`, `strncmp`, `strchr`, `strrchr`, `strstr` |
| Символы (ctype) | `isalpha`, `isdigit`, `isalnum`, `isspace`, `isupper`, `islower`, `toupper`, `tolower` |
| Математика | `asin`, `acos`, `atan`, `sinh`, `cosh`, `tanh`, `log10`, `log2`, `trunc`, `cbrt`, `fmod`, `hypot`, `isnan`, `isinf` |
| Ввод-вывод | `puts`, `putchar`, `getchar` |
| Окружение | `getenv`, `system` |
| Пределы | `INT_MAX`, `INT_MIN`, `INT64_MAX`, `INT64_MIN`, `DBL_MAX`, `NAN` |

`strchr`, `strrchr`, `strstr` возвращают индекс или `-1`. `toupper`/`tolower` принимают
код символа или строку и возвращают код. Функции с указателями и файловыми
дескрипторами (`malloc`, `fopen`, `printf` и т.п.) намеренно не выставлены — для них
есть безопасные обёртки `read_file`, `write_file`, `print`.

## Графика (raylib)

Графика доступна через глобальный словарь `gfx`:

```python
gfx.init(960, 540, "Окно")
while not gfx.should_close():
    gfx.begin()
    gfx.clear(10, 12, 24)
    gfx.circle(480, 270, 80, gfx.rgba(255, 180, 80))
    gfx.text(20, 20, "Привет!", 24, gfx.rgba(230, 240, 255))
    gfx.end()
gfx.close()
```

Основные функции:

- Окно: `gfx.init(w, h, title)`, `gfx.close()`, `gfx.should_close()`, `gfx.begin()`, `gfx.end()`,
  `gfx.set_fps(n)`, `gfx.width()`, `gfx.height()`.
- Рисование: `gfx.clear(r, g, b)`, `gfx.circle(x, y, r, color)`, `gfx.circle_lines`,
  `gfx.rect(x, y, w, h, color)`, `gfx.rect_lines`, `gfx.line`, `gfx.triangle`, `gfx.poly`,
  `gfx.text(x, y, text, size, color)`, `gfx.draw_fps(x, y)`, `gfx.screenshot(path)`.
- Ввод: `gfx.key("a")`, `gfx.key_pressed("space")`, `gfx.key_released("esc")`,
  `gfx.mouse_button(0)`, `gfx.mouse_pressed(0)`, `gfx.mouse_x()`, `gfx.mouse_y()`, `gfx.wheel()`.
- Время: `gfx.time()`, `gfx.dt()`, `gfx.fps()`.
- Цвета: `gfx.rgba(r, g, b, [a])`, `gfx.color(r, g, b)`, `gfx.random_color()`.

Имена клавиш: `a`–`z`, `0`–`9`, `space`, `enter`, `escape` / `esc`, `left`, `right`, `up`,
`down`, `shift`, `ctrl`, `alt`, `tab`, `backspace`, `delete`, `home`, `end`, `pageup`, `pagedown`.

## Примеры

- `examples/hello.isk` — базовый обзор языка.
- `examples/fib.isk` — рекурсия, циклы, замер времени.
- `examples/particles.isk` — интерактивные частицы на raylib.
- `examples/3d.isk` — 3D: куб, сфера, цилиндр, камера.
- `examples/music.isk` — музыка и звук.
- `examples/plugin_demo.isk` — C++-плагин.
- `examples/cpp_std.isk` — набор `cpp.*` (93 функции).
- `examples/cpp_algo.isk` — алгоритмы `algo.*` (27 функций).
- `examples/cpp_embed.cpp` — встраивание Iskra в C++ (`iskra.hpp`).
- `examples/mathdemo.isk`, `examples/geometry.isk` — свои модули.
- `examples/use_module.isk` — импорт своих модулей.
- `examples/stdlib.isk` — обзор стандартных модулей.
- `examples/charts.isk` — SVG-дашборд: графики, статистика, SHA-256 и bigint.
- `tests/stdmodules.isk` — проверка стандартных модулей.
- `tests/newmodules.isk` — проверка новых модулей (codecs, crypto, datetime, stats, matrix, csv, ini, bigint, uuid, svg, table).
- `tests/basics.isk` — набор проверок языка.
- `tests/classes.isk` — классы, наследование, `new`, методы.
- `tests/exceptions.isk` — `try / catch / finally / throw`.
- `tests/cpp_std.isk`, `tests/cpp_algo.isk` — C++-плагины.

## Устройство

```
src/
  value.h/.c     значения, объекты, куча, GC
  lexer.h/.c     токенизация с учётом отступов
  ast.h/.c       узлы AST
  parser.h/.c    рекурсивный парсер
  opcodes.h      набор байткод-инструкций
  compiler.h/.c  AST -> байткод, области видимости, замыкания
  vm.c           стековая VM, вызовы, итерация, GC
  builtins.c     встроенные функции
  gfx.c          привязки raylib
  gfx_android.c  gfx на EGL + рендерер raylib (rlgl) для Android
  api.h/.c       общий запуск исходника (CLI и Android)
  embed.h/.c     C-API встраивания: eval/call/сериализация значений
  iskra.hpp      header-only C++17: iskra::VM и iskra::Value
  iskra_plugin.hpp  header-only набор для C++-плагинов
  jvm_bridge.c   JNI-мост для Kotlin/Java
  main.c         CLI и REPL
android/         Android-проект, JNI-мост и сборка APK
bindings/        Kotlin- и Java-обёртки (org.iskra)
plugins/         C/C++-плагины, включая cpp_std (cpp.*)
tools/           сборка C++/JVM/Kotlin, релизы и установщик
rust/            Rust-компонент, линкуемый в Android-сборку
vendor/raylib/   raylib 6.2.0 (заголовок и статические библиотеки)
```

## Ограничения

- Динамическая типизация: ошибки типов обнаруживаются во время выполнения.
- Нет классов; функции, списки, словари и модули покрывают большинство задач.
- Однострочные составные блоки после `:` разбираются как единый блок до конца строки;
  для вложенных условий и циклов лучше использовать отступы.
