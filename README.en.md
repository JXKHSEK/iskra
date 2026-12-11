<img src="assets/icon/iskra_icon_256.png" width="112" align="right" alt="Iskra icon">

# Iskra

[Русский](README.md) | **English**

A small, self-contained programming language written in C11 and built with GCC.
The syntax is as simple as Python's, while execution goes through a custom bytecode
and a stack-based virtual machine, so programs run fast. Graphics are built in
through raylib.

```
$ iskra examples\hello.isk
Hello, Iskra!
```

## Features

- Indentation instead of braces, like Python.
- `let`, `fn`, `if / elif / else`, `while`, `for ... in`, `return`, `break`, `continue`, `pass`.
- Dynamic values: `nil`, `bool`, `int` (64-bit), `float` (double), `string`, `list`, `map`, `range`, functions.
- Closures and recursion.
- Classes with inheritance, `new`, methods, `self`; exceptions `try / catch / finally / throw`.
- Multiline lists and maps, `!` as logical `not`.
- Modules: `import mathx`, `import "lib/util.isk"`, `import modules.helper`.
- 20 standard modules: `strings`, `collections`, `path`, `random`, `mathx`, `json`, `set`, `algo`, `os`, `codecs`, `crypto`, `datetime`, `stats`, `matrix`, `csv`, `ini`, `bigint`, `uuid`, `svg`, `table`.
- Cryptography and codecs in pure Iskra: SHA-256, HMAC, PBKDF2, Base64, hex, URL, CRC32.
- SVG charts and HTML dashboards without external libraries: `import svg`.
- Big integers (`bigint`), matrices (`matrix`), statistics (`stats`), CSV and INI.
- C standard library functions: strings, ctype, math, environment, files.
- Bytecode compiler + stack VM, mark-and-sweep garbage collector.
- UTF-8 strings, f-strings: `f"x = {x}"`.
- Built-in raylib graphics: window, shapes, text, input, time, FPS, **2D and 3D**.
- Music: `music.play`, `music.stop`, `music.volume`, `music.playing`.
- C/C++/Rust extensions via `load_plugin("plugin.dll")`; 31 Rust functions in `rust.*`.
- C++: a ready-made `cpp.*` set (93 functions), `algo.*` algorithms (27 functions) and interpreter embedding via `iskra.hpp`.
- Kotlin/JVM: JNI bindings, typed helpers, `IskraResult`, a DSL, collection wrappers and automated tests.
- Go: the standard library as the `go.*` plugin (28 functions: crypto, JSON, regexp, time),
  embedding Iskra in Go (`bindings/go`) and the Go-written `iskractl` CLI. Iskra syntax is unchanged.
- Embedded Lua 5.4: `lua.run`, `lua.eval`, `lua.call`, `lua.get`, `lua.set`,
  `lua.do_file` — with no Lua access to `io`, `os`, `package` or `debug`.
- Lightweight IDE `iskra_ide.exe`: syntax highlighting, run, check, console.
- Build a program into a standalone `.exe` (interpreter + script in one file).
- REPL, file execution, `-e "code"`, syntax check with `--check`.
- Android APK with the same editor, execution and music.

## Size

Iskra deliberately stays small:

- `iskra.exe` — about **1.75 MB** (interpreter + raylib + Lua, no external DLLs).
- The optional `plugins/go_std.dll` Go plugin is about **5.5 MB**; Iskra works
  exactly as before without it.
- Sources without `vendor/` — under 1 MB.
- Android APK — `arm64-v8a` only, no Gradle scaffolding and no Rust std
  (`no_std` component), about **0.55 MB**.

For comparison: the Python installer for Windows is tens of megabytes, and the
embeddable build is about 11 MB. Iskra does not drag Python's standard library along.

## Requirements

- Windows x64.
- GCC (the project is built and tested with w64devkit GCC 16.2.0).
- raylib is already in `vendor/raylib` (header, `libraylib.a`, `raylib.dll`).
  Linking is static, so `raylib.dll` next to `iskra.exe` is not needed.
- Go 1.22+ — only for `tools\build_go.ps1` and the `go_std` plugin.

## Building

```bat
build.bat
```

or manually:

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

The Rust component is optional: without `libiskra_rust.a` and `-DISKRA_HAVE_RUST`
the `rust_version()` / `rust_hash()` functions are simply not registered, and
everything else works.

If GCC is not in `C:\Users\nikik\Downloads\w64devkit\bin`, adjust `GCC` in
`build.bat` or use `make`.

The Go part (the `go_std` plugin, bindings and `iskractl`) is built separately:

```bat
powershell -ExecutionPolicy Bypass -File tools\build_go.ps1
```

The script locates Go and GCC, works around cgo's problem with spaces in the
repository path, and runs the Go tests. See `docs/GO.md`.

## Running

```bat
iskra.exe examples\hello.isk     :: run a file
iskra.exe examples\fib.isk
iskra.exe examples\particles.isk :: raylib demo
iskra.exe examples\lua.isk        :: embedded Lua 5.4
iskra.exe -e "print(2 + 2)"      :: run code from a string
iskra.exe --check file.isk       :: syntax check only
iskra.exe --build app.isk        :: build app.exe
iskra.exe                        :: REPL
iskra.exe -h                     :: help
```

## IDE

`iskra_ide.exe` is a lightweight dark-theme editor: syntax highlighting, line
numbers, a sidebar with examples, Run / Check / Stop buttons and a console.
The IDE launches `iskra.exe` as a separate process, so raylib windows and music
work as usual. Put `iskra_ide.exe` next to `iskra.exe`.

```bat
iskra_ide.exe
iskra_ide.exe examples\3d.isk
```

Hotkeys: `F5` — run, `F6` — check, `Shift+F5` — stop,
`Ctrl+S` — save, `Ctrl+O` — open.

## 3D and music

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

Ready-made demos: `examples\3d.isk` and `examples\particles.isk` (with sound).
3D functions: `begin3d`, `end3d`, `cube`, `cube_wires`, `sphere`, `sphere_wires`,
`cylinder`, `plane`, `line3d`, `grid`.

## C/C++/Rust extensions

```python
print(load_plugin("plugins/cpp_demo.dll"))
print(cpp_upper("iskra"))
print(cpp_sort([3, 1, 2]))
```

A plugin is an ordinary DLL exporting `iskra_plugin_init(VM*, const IskraPluginApi*)`.
Example: `plugins/cpp_demo.cpp`, build with:

```bat
g++ -std=c++17 -O2 -shared -static-libgcc -static-libstdc++ ^
  -Isrc plugins\cpp_demo.cpp -o plugins\cpp_demo.dll
iskra.exe examples/plugin_demo.isk
```

### C++: the `cpp.*` set

`plugins/cpp_std.cpp` is an extended C++ library: strings, lists, statistics
and numbers. Build with:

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

93 functions in six groups:

| Group | Functions |
| --- | --- |
| Strings | `upper`, `lower`, `trim`, `ltrim`, `rtrim`, `capitalize`, `title`, `swap_case`, `replace`, `split`, `join`, `lines`, `words`, `repeat`, `reverse`, `pad_left`, `pad_right`, `center`, `strip_prefix`, `strip_suffix`, `truncate`, `chars`, `count`, `index_of`, `last_index_of`, `compare`, `levenshtein`, `slug` |
| Characters | `is_digit`, `is_alpha`, `is_space`, `starts_with`, `ends_with`, `contains` |
| Lists | `sort`, `unique`, `sum`, `product`, `min`, `max`, `mean`, `median`, `variance`, `stddev`, `percentile`, `gcd_list`, `slice`, `take`, `drop`, `flatten`, `chunk`, `zip`, `enumerate`, `index_of_item`, `compact`, `reverse_list`, `rotate`, `union`, `intersection`, `difference`, `range_list` |
| Numbers | `clamp`, `lerp`, `sign`, `is_even`, `is_odd`, `sum_digits`, `prime_factors`, `next_prime`, `round_to`, `gcd`, `lcm`, `is_prime`, `factorial`, `fibonacci`, `primes`, `deg`, `rad`, `hypot`, `log2`, `log10` |
| Codecs | `hex`, `bin`, `hex_encode`, `hex_decode`, `base64_encode`, `base64_decode`, `crc32`, `fnv1a`, `parse_int`, `parse_float`, `format_float` |
| Other | `version` |

Demo: `examples/cpp_std.isk`, test: `tests/cpp_std.isk`. Details: `docs/CPP.md`.

### C++: `algo.*` algorithms

`plugins/cpp_algo.cpp` adds 27 algorithms and data structures: searching,
dynamic programming, graphs, matrices and combinatorics. Build:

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

Functions: `binary_search`, `lower_bound`, `upper_bound`, `is_sorted`, `lcs`,
`lcs_length`, `knapsack`, `coin_change`, `lis`, `lis_sequence`, `bfs`, `dfs`,
`topological_sort`, `dijkstra`, `floyd_warshall`, `is_bipartite`,
`connected_components`, `matrix_mul`, `matrix_transpose`, `matrix_identity`,
`matrix_add`, `dot`, `hanoi`, `n_queens`, `combinations`, `permutations`,
`version`.

Demo: `examples/cpp_algo.isk`, test: `tests/cpp_algo.isk`.

### Embedding in C++

```cpp
#include "iskra.hpp"

iskra::VM vm;
vm.run("fn add(a, b): return a + b");
int sum = vm.call("add", {
    iskra::Value::integer(&vm, 2),
    iskra::Value::integer(&vm, 40)
}).asInt();
```

`tools\build_cpp.ps1` builds `dist\iskra_core.dll`, `dist\cpp_embed.exe`
and `plugins\cpp_std.dll`. Example: `examples/cpp_embed.cpp`, docs:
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

Bindings live in `bindings/kotlin` (mirrored Java classes in `bindings/java`):

- `Iskra.kt` / `IskraNative.kt` — VM and JNI;
- `IskraResult.kt` — `Ok`/`Err`, `tryRun`, `tryEval`, `tryCall`;
- `IskraExtensions.kt` — `callInt`, `evalList`, `runFile`, `setAll`, `function`;
- `IskraCollections.kt` — typed `IskraList` / `IskraMap`;
- `IskraDsl.kt` — generate Iskra source from Kotlin;
- `demo/Demo.kt` and `demo/IskraTest.kt` — demo and 53 automated tests;
- `build.gradle.kts` — a ready Gradle project.

```kotlin
when (val r = iskra.tryEval("21 * 2")) {
    is IskraResult.Ok  -> println(r.value)
    is IskraResult.Err -> println(r.message)
}
```

`tools\build_jvm.ps1` builds `dist\iskra_jvm.dll` and runs the Java test,
`tools\build_kotlin.ps1` compiles every Kotlin module, runs the tests and the demo.
Docs: `docs/KOTLIN.md`.

### Go: standard library and tooling

Go is an external layer, not new Iskra syntax:

```python
load_plugin("plugins/go_std.dll")

print(go.version())                 # go1.27.5 windows/amd64
print(go.sha256("iskra"))           # hex SHA-256
print(go.split("a,b,c", ","))       # ["a", "b", "c"]
print(go.json_pretty("{\"a\":1}"))
print(go.regex_find("[0-9]+", "a1b22"))  # ["1", "22"]
```

28 functions cover strings, SHA-256/SHA-1/MD5, Base64/URL, JSON, regexp, time,
sorting, `uuid` and `rand_int`. The plugin is an ordinary c-shared DLL built by
the Go compiler; Iskra loads it through the same `load_plugin` as C/C++.

Embedding in Go is the `bindings/go` package — pure Go over `iskra_core.dll`,
no cgo:

```go
vm, _ := iskra.New()
defer vm.Close()
vm.Run("fn fib(n): ...", "main.isk")
value, _ := vm.CallInt("fib", 30)
```

`iskractl` is Iskra tooling written in Go: `run`, `check`, `eval`, `repl`,
`bench`, `fmt`, `version`.

```bat
powershell -ExecutionPolicy Bypass -File tools\build_go.ps1
iskra.exe tests\go_std.isk
dist\iskractl.exe bench examples\fib.isk 10
```

Docs: `docs/GO.md`.

The Rust component (`rust/`, `no_std`) is linked into `iskra.exe` and the APK. It
provides the `rust` namespace (31 functions):

```python
print(rust.version())                 # 0.2.0
print(rust.hash("abc"))               # FNV-1a
print(rust.crc32("123456789"))
print(rust.base64_encode("Iskra"))    # SXNrcmE=
print(rust.hex_encode("Iskra"))       # 49736b7261
print(rust.powmod(2, 10, 1000))       # 24
```

| Group | Functions |
| --- | --- |
| Hashes | `hash`, `crc32`, `djb2`, `sdbm` |
| Integers | `sum`, `gcd`, `lcm`, `factorial`, `fib`, `is_prime`, `popcount`, `clz`, `ctz`, `next_pow2`, `mulmod`, `powmod` |
| Strings | `reverse`, `upper`, `lower`, `trim`, `capitalize`, `is_palindrome`, `count_char` |
| Encodings | `base64_encode`, `base64_decode`, `hex_encode`, `hex_decode` |
| Lists | `sort_i64`, `reverse_i64`, `binary_search_i64` |
| Other | `version` |

`rust_hash()` and `rust_version()` remain as compatible global names.
Rust string functions work with bytes (ASCII), and the `*_i64` list functions work
only with integers.

## Lua 5.4

Lua 5.4.8 is compiled directly into `iskra.exe` and the Android library. No separate
DLL or Lua installation is required.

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

| Function | Description |
| --- | --- |
| `lua.run(code[, name])` | execute Lua code |
| `lua.eval(expr)` | evaluate an expression and return the value |
| `lua.call(name[, args])` | call a Lua function; multiple results become a list |
| `lua.get(name)` | read a global variable |
| `lua.set(name, value)` | write a global variable |
| `lua.do_file(path)` | execute a Lua file, the path is passed by Iskra itself |
| `lua.version()` | Lua version |
| `lua.reset()` | close the state and start from scratch |

Values are converted automatically: numbers, strings, lists, maps. A Lua table
becomes a list if it is a dense sequence `1..n`, otherwise a map. An empty table
becomes an empty map.

Security: only `base`, `coroutine`, `table`, `string`, `math` and `utf8` are open.
The `io`, `os`, `package`, `debug` libraries, as well as `dofile`, `loadfile` and
`require`, are unavailable. A file can only be executed explicitly with
`lua.do_file("path")`.

Demo: `examples/lua.isk`, test: `tests/lua.isk`.

For your own `.lua` programs there is a separate full interpreter:
`lua.bat my_script.lua` (Lua 5.4.8, all standard libraries).
Details and a cheat sheet: `tools/lua/README.md`, `tools/lua/CHEATSHEET.md`.

## Charts and reports (SVG)

The `svg` module draws real vector charts in pure Iskra — no raylib, no browser and
no third-party libraries. The output is ordinary `.svg` and `.html` files that open
anywhere.

```python
import svg
import stats

let sales = [12, 18, 15, 22, 28, 31, 27, 35]
let bar = svg.bar_title(sales, "Sales", 760, 400)
write_file("sales.svg", bar)
svg.dashboard("report.html", "Report", [bar, svg.line(sales, 760, 400)])
```

Available: `bar`, `bar_title`, `line`, `line_title`, `pie`, `pie_labels`,
`donut`, `sparkline`, `scatter`, `page` and `dashboard`.

Full example: `iskra.exe examples\charts.isk` creates `charts/report.html`
and four SVG files with analytics, a table, SHA-256 and big integers.

## Building a program into .exe

```bat
iskra.exe --build examples\hello.isk
iskra.exe --build examples\particles.isk -o particles.exe
```

The result is a standalone executable: the Iskra interpreter and raylib are already
inside it, and the source is appended to the end of the file. Running the built
`.exe` needs neither `iskra.exe`, nor the `.isk` file, nor GCC.

The standard modules (`strings`, `json`, `mathx`, `algo`, `os` and the rest) are
embedded in the interpreter itself, so `import strings` works in a built `.exe`
without a `modules/` folder.

```bat
examples\hello.exe
particles.exe
```

Command-line arguments go into the global `args` list:

```bat
tests\args_app.exe alpha beta
:: ["alpha", "beta"]
```

## Android

The ready-made APK is in **`dist\iskra-android.apk`** (and is copied into the release
archives). It is a desktop-like port: dark code editor, run button and output console.
Inside the APK runs the same Iskra interpreter, compiled with the NDK for
`arm64-v8a`; a small Rust component (`rust/`) is linked into the native library too.
The library is built with 16 KB alignment and loads on Android 15+.

```powershell
# once: Android SDK + NDK
sdkmanager "platform-tools" "platforms;android-34" "build-tools;34.0.0" "ndk;26.1.10909125"

# build the APK with one command (from the project root)
build_apk.bat
# or: powershell -ExecutionPolicy Bypass -File android\build_apk.ps1
# result: dist\iskra-android.apk
```

Installing on a phone:

```bat
adb install -r dist\iskra-android.apk
```

On Android the language, modules, files, C functions and music (`music.play`) are
available; `music.wav` lives in assets and is copied to the cache on start. Graphics
through `gfx.*` are real: raylib's renderer (`rlgl`) draws with EGL/OpenGL ES 2.0 on
a `SurfaceView`, so 2D, text, FPS and 3D demos run on the phone. A script that uses
`gfx.` hides the editor; the **Back** button stops the loop, and screen touches are
exposed as `gfx.mouse_*`.

## Syntax

### Variables and values

```python
let x = 10
let name = "Iskra"
let xs = [1, 2, 3]
let m = {"a": 1, "b": 2}
let nothing = nil
```

### Functions and closures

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

### Classes and objects

```python
class Animal:
    fn init(name):
        self.name = name

    fn speak():
        return self.name + " makes a sound"

class Dog(Animal):
    fn speak():
        return self.name + " barks"

let d = new Dog("Rex")
print(d.speak())   # Rex barks
print(d.name)      # Rex
```

`new` creates an instance, `init` is the constructor, and `self` is returned
automatically. Methods are looked up on the class and bound to the instance.

### Exceptions

```python
try:
    throw "boom"
catch err:
    print("caught:", err)
finally:
    print("done")

try:
    let x = 1 / 0
catch err:
    print("runtime error:", err)
```

`try / catch / finally`, `throw`, and runtime errors (division by zero, a missing
map key, an unknown variable) unwind through the same mechanism. `finally` runs on
normal exit, `catch`, `return`, `break` and `continue`.

### Conditions and loops

```python
if x > 10:
    print("big")
elif x > 0:
    print("positive")
else:
    print("not positive")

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

Single-line blocks work too, and `;` separates statements:

```python
for i in range(3): print(i); print(i * i)
```

### f-strings

```python
let x = 42
print(f"x = {x}, square = {x * x}")
```

### Operators

`+  -  *  /  //  %  **`, comparisons `==  !=  <  <=  >  >=`, logic `and  or  not`,
bitwise `&  |  ^  ~  <<  >>`, assignments `=  +=  -=  *=  /=  //=  %=  **=`.
Indexing: `xs[0]`, `xs[-1]`, `m["key"]`. List and string slices: `xs[1:4]`.

### Modules

```python
import mathdemo           # examples/mathdemo.isk next to the program
import geometry           # a module can import other modules
import "lib/util.isk"     # explicit path
import modules.helper     # dots turn into folders: modules/helper.isk
```

- The `.isk` extension is optional.
- The path is resolved relative to the file that does the `import`, then in `modules/`.
- The same module is executed only once.
- All `let` and `fn` of the module become available after `import`.
- The `modules/` folder holds the standard library: `strings`, `collections`,
  `path`, `random`, `mathx`, `json`, `set`, `algo`, `os`.

```python
# examples/use_module.isk
import mathdemo
import geometry

print(square(7))
print(circle_area(2))
```

## Built-in functions

| Group | Functions |
| --- | --- |
| Output | `print(...)`, `write(...)`, `input([prompt])` |
| Conversion | `str`, `int`, `float`, `bool`, `type`, `chr`, `ord` |
| Lists | `len`, `push`, `pop`, `insert`, `remove`, `sort`, `reverse`, `slice`, `list`, `sum` |
| Maps | `keys`, `values`, `has` / `contains`, `map_delete` |
| Strings | `split`, `join`, `replace`, `find`, `upper`, `lower`, `trim` |
| Numbers | `range`, `abs`, `min`, `max`, `floor`, `ceil`, `round`, `sqrt`, `pow`, `sin`, `cos`, `tan`, `atan2`, `log`, `exp` |
| Randomness | `rand()`, `randint(a, b)`, `seed(n)` |
| Time | `clock()`, `time()` |
| Files | `read_file(path)`, `write_file(path, text)` |
| Other | `assert(cond, [msg])`, `error(msg)`, `exit([code])`, `gc()` |

Constants: `PI`, `E`, `TAU`, `INF`. The global variable `args` holds the
command-line arguments after the file name.

### C standard library functions

| Group | Functions |
| --- | --- |
| Strings | `strcmp`, `strncmp`, `strchr`, `strrchr`, `strstr` |
| Characters (ctype) | `isalpha`, `isdigit`, `isalnum`, `isspace`, `isupper`, `islower`, `toupper`, `tolower` |
| Math | `asin`, `acos`, `atan`, `sinh`, `cosh`, `tanh`, `log10`, `log2`, `trunc`, `cbrt`, `fmod`, `hypot`, `isnan`, `isinf` |
| I/O | `puts`, `putchar`, `getchar` |
| Environment | `getenv`, `system` |
| Limits | `INT_MAX`, `INT_MIN`, `INT64_MAX`, `INT64_MIN`, `DBL_MAX`, `NAN` |

`strchr`, `strrchr`, `strstr` return an index or `-1`. `toupper`/`tolower` accept
a character code or a string and return a code. Functions with pointers and file
descriptors (`malloc`, `fopen`, `printf` and the like) are intentionally not
exposed — use the safe wrappers `read_file`, `write_file`, `print`.

## Graphics (raylib)

Graphics are available through the global `gfx` dictionary:

```python
gfx.init(960, 540, "Window")
while not gfx.should_close():
    gfx.begin()
    gfx.clear(10, 12, 24)
    gfx.circle(480, 270, 80, gfx.rgba(255, 180, 80))
    gfx.text(20, 20, "Hello!", 24, gfx.rgba(230, 240, 255))
    gfx.end()
gfx.close()
```

Main functions:

- Window: `gfx.init(w, h, title)`, `gfx.close()`, `gfx.should_close()`, `gfx.begin()`, `gfx.end()`,
  `gfx.set_fps(n)`, `gfx.width()`, `gfx.height()`.
- Drawing: `gfx.clear(r, g, b)`, `gfx.circle(x, y, r, color)`, `gfx.circle_lines`,
  `gfx.rect(x, y, w, h, color)`, `gfx.rect_lines`, `gfx.line`, `gfx.triangle`, `gfx.poly`,
  `gfx.text(x, y, text, size, color)`, `gfx.draw_fps(x, y)`, `gfx.screenshot(path)`.
- Input: `gfx.key("a")`, `gfx.key_pressed("space")`, `gfx.key_released("esc")`,
  `gfx.mouse_button(0)`, `gfx.mouse_pressed(0)`, `gfx.mouse_x()`, `gfx.mouse_y()`, `gfx.wheel()`.
- Time: `gfx.time()`, `gfx.dt()`, `gfx.fps()`.
- Colors: `gfx.rgba(r, g, b, [a])`, `gfx.color(r, g, b)`, `gfx.random_color()`.

Key names: `a`–`z`, `0`–`9`, `space`, `enter`, `escape` / `esc`, `left`, `right`, `up`,
`down`, `shift`, `ctrl`, `alt`, `tab`, `backspace`, `delete`, `home`, `end`, `pageup`, `pagedown`.

## Examples

- `examples/hello.isk` — basic language overview.
- `examples/fib.isk` — recursion, loops, timing.
- `examples/particles.isk` — interactive particles with raylib.
- `examples/3d.isk` — 3D: cube, sphere, cylinder, camera.
- `examples/music.isk` — music and sound.
- `examples/plugin_demo.isk` — C++ plugin.
- `examples/cpp_std.isk` — the `cpp.*` set (93 functions).
- `examples/cpp_algo.isk` — `algo.*` algorithms (27 functions).
- `examples/cpp_embed.cpp` — embedding Iskra in C++ (`iskra.hpp`).
- `examples/mathdemo.isk`, `examples/geometry.isk` — custom modules.
- `examples/use_module.isk` — importing your own modules.
- `examples/stdlib.isk` — standard modules overview.
- `examples/charts.isk` — SVG dashboard: charts, statistics, SHA-256 and bigint.
- `tests/stdmodules.isk` — standard modules test.
- `tests/newmodules.isk` — new modules test (codecs, crypto, datetime, stats, matrix, csv, ini, bigint, uuid, svg, table).
- `tests/basics.isk` — language test suite.
- `tests/classes.isk` — classes, inheritance, `new`, methods.
- `tests/exceptions.isk` — `try / catch / finally / throw`.
- `tests/cpp_std.isk`, `tests/cpp_algo.isk` — C++ plugins.

## Architecture

```
src/
  value.h/.c     values, objects, heap, GC
  lexer.h/.c     indentation-aware tokenizer
  ast.h/.c       AST nodes
  parser.h/.c    recursive parser
  opcodes.h      bytecode instruction set
  compiler.h/.c  AST -> bytecode, scopes, closures
  vm.c           stack VM, calls, iteration, GC
  builtins.c     built-in functions
  gfx.c          raylib bindings
  gfx_android.c  Android gfx on EGL + raylib renderer (rlgl)
  api.h/.c       shared source runner (CLI and Android)
  embed.h/.c     C embedding API: eval/call/value serialization
  iskra.hpp      header-only C++17: iskra::VM and iskra::Value
  iskra_plugin.hpp  header-only C++ plugin helper kit
  jvm_bridge.c   JNI bridge for Kotlin/Java
  main.c         CLI and REPL
android/         Android project, JNI bridge and APK build
bindings/        Kotlin and Java wrappers (org.iskra)
plugins/         C/C++ plugins, including cpp_std (cpp.*)
tools/           C++/JVM/Kotlin builds, releases and installer
rust/            Rust component linked into the Android build
vendor/raylib/   raylib 6.2.0 (header and static libraries)
```

## Limitations

- Dynamic typing: type errors are detected at run time.
- No classes; functions, lists, maps and modules cover most tasks.
- Single-line compound blocks after `:` are parsed as one block until the end of the
  line; for nested conditions and loops, prefer indentation.
