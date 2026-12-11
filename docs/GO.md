# Go в Iskra

Go не добавляет в Iskra новый синтаксис и не заменяет виртуальную машину.
Он подключён как **внешняя функциональность** в трёх направлениях:

1. **Плагин `plugins/go_std.dll`** — стандартная библиотека Go доступна из
   Iskra как `go.*` (строки, хеши, JSON, regexp, время, сортировка, UUID).
2. **`bindings/go`** — пакет для встраивания интерпретатора Iskra в программы
   на Go. Чистый Go через `syscall`, без cgo и без C-компилятора.
3. **`iskractl`** — инструменты для Iskra, написанные на Go: запуск, проверка,
   REPL, бенчмарки и форматирование.

Так Iskra остаётся лёгким C11-интерпретатором, но получает доступ к зрелой
стандартной библиотеке Go и к Go-экосистеме.

## Быстрый старт

```bat
powershell -ExecutionPolicy Bypass -File tools\build_go.ps1
iskra.exe tests\go_std.isk
```

```python
load_plugin("plugins/go_std.dll")

print(go.version())                 # go1.27.5 windows/amd64
print(go.sha256("iskra"))           # 64 hex-символа
print(go.split("a,b,c", ","))       # ["a", "b", "c"]
print(go.json_pretty("{\"a\":1}"))
print(go.uuid())
```

## Установка Go

Нужен Go 1.22 или новее. Скачать: <https://go.dev/dl/>.

`tools\build_go.ps1` ищет `go.exe` в `PATH`, затем в
`%LOCALAPPDATA%\go-toolchain\go\bin` и `C:\Program Files\Go\bin`.
Для cgo-плагина нужен GCC (w64devkit). Скрипт также ищет его в
`C:\Users\<user>\Downloads\w64devkit\bin`.

Если репозиторий лежит в пути с пробелами или кириллицей (`Новая папка (3)`),
cgo ломается на `${SRCDIR}`. Скрипт сам копирует `plugins/go_std` и нужные
заголовки в `%TEMP%\iskra-go-plugin` и собирает там.

## Функции `go.*`

Плагин регистрирует 28 функций. Все имена — обычные поля глобального объекта
`go`, поэтому автодополнение и `go["upper"]` работают как для любого словаря.

| Группа | Функции |
| --- | --- |
| Строки | `upper(s)`, `lower(s)`, `trim(s)`, `contains(s, sub)`, `has_prefix(s, prefix)`, `split(s, sep)`, `join(list, sep)`, `replace(s, old, new, n)`, `repeat(s, n)` |
| Хеши | `sha256(s)`, `sha1(s)`, `md5(s)` — hex-строки |
| Кодировки | `base64(s)`, `unbase64(s)`, `url_encode(s)`, `url_decode(s)` |
| JSON | `json_valid(s)`, `json_compact(s)`, `json_pretty(s)` |
| Регулярные выражения | `regex(pattern, s)` → bool, `regex_find(pattern, s)` → список совпадений |
| Время | `time_ms()`, `time_ns()`, `now()` (RFC3339Nano) |
| Списки | `sort(list)` — новый отсортированный список (int/float/string), исходный не меняется |
| Прочее | `rand_int(n)` → [0, n), `uuid()`, `version()` |

Особенности:

- `join` принимает `(список, разделитель)`, а не наоборот.
- `replace` требует четвёртый аргумент `n`; `n = -1` заменяет всё.
- `sort` не мутирует список, в отличие от встроенного `sort`.
- Ошибки Go-функций становятся обычными ошибками Iskra и ловятся `try/catch`.
- Строки передаются как UTF-8. `len()` в Iskra считает байты, как и в Go.

## Встраивание Iskra в Go

`bindings/go` — отдельный Go-модуль. Он вызывает плоский C ABI
`iskra_core.dll` (`isk_host_*` из `src/api.c`) через `syscall`, поэтому
`CGO_ENABLED=0` и обычный `go build` достаточны.

```go
package main

import (
    "fmt"
    "log"

    iskra "github.com/JXKHSEK/iskra/bindings/go"
)

func main() {
    vm, err := iskra.New()
    if err != nil {
        log.Fatal(err)
    }
    defer vm.Close()

    if err := vm.Run(`
fn fib(n):
    if n < 2:
        return n
    return fib(n - 1) + fib(n - 2)
`, "main.isk"); err != nil {
        log.Fatal(err)
    }

    value, err := vm.CallInt("fib", 30)
    if err != nil {
        log.Fatal(err)
    }
    fmt.Println(value) // 832040
}
```

Локальная сборка без публикации модуля:

```bat
cd bindings\go
go mod edit -replace github.com/JXKHSEK/iskra/bindings/go=.
go build -o demo.exe .\cmd\iskractl
```

Пакет предоставляет:

- `New`, `Open`, `Default`, `(*VM).Close`;
- `Run`, `RunFile`, `Check`, `CheckFile`;
- `Eval`, `EvalInt`, `EvalFloat`, `EvalString`, `EvalBool`;
- `Call`, `CallInt`, `CallFloat`, `CallString`;
- `Set`, `Get`, `GC`;
- `Literal`, `Unquote` для преобразования значений.

`iskra_core.dll` должен лежать рядом с `.exe`, в текущем каталоге или в `PATH`.
Путь можно задать явно через `iskra.Open("D:\\iskra\\iskra_core.dll")` или
переменную окружения `ISKRA_CORE` (её понимает `iskractl`).

## `iskractl` — инструменты на Go

```bat
dist\iskractl.exe run examples\hello.isk
dist\iskractl.exe check examples\fib.isk
dist\iskractl.exe eval "2 + 2 * 10"
dist\iskractl.exe repl
dist\iskractl.exe bench examples\fib.isk 10
dist\iskractl.exe fmt -w app.isk
dist\iskractl.exe version
```

`bench` запускает файл несколько раз в свежих VM и печатает лучшее и среднее
время. `fmt` меняет только пробелы и переводы строк, не трогая токены.

## Сборка и тесты

```bat
powershell -ExecutionPolicy Bypass -File tools\build_go.ps1
```

Скрипт:

1. собирает `plugins\go_std.dll` (c-shared, cgo);
2. копирует `dist\iskra_core.dll` в `bindings\go` для тестов;
3. запускает `go vet` и `go test`;
4. собирает `dist\iskractl.exe`.

Проверка плагина из Iskra:

```bat
iskra.exe tests\go_std.isk
```

## Архитектура

```
Iskra VM ──load_plugin──> go_std.dll
                             │  C-обёртки (helpers.c)
                             │  IskraPluginApi: define_native, string_new, ...
                             ▼
                        Go runtime + stdlib
                        (strings, crypto, json, regexp, time, sort)

Go program ──syscall──> iskra_core.dll ──> Iskra VM
```

Плагинный ABI Iskra — это C-указатели на функции. Go не может передавать
Go-функции как C-колбэки, поэтому `helpers.c` содержит C-трамплины
(`go_cb_*`), которые вызывают `//export`-функции из `main.go`. Вся работа с
`Value`, `ObjString`, `ObjList` и `ObjMap` тоже остаётся в C.

## Ограничения

- `load_plugin` отключён на Android.
- Плагин `go_std.dll` весит около 5.5 МБ — это рантайм Go. Без него Iskra
  остаётся компактной.
- Go-функции не принимают и не возвращают произвольные Go-объекты: только
  `nil`, bool, int, float, string, list и map.
- Один VM — один поток. Не вызывайте одну VM из нескольких горутин.
- На Windows путь к `iskra_core.dll` не должен содержать `..` после загрузки:
  используйте `iskra.Open` с абсолютным путём.

## Сравнение с C++/Kotlin-слоями

| Слой | Язык | Как подключён | Для чего |
| --- | --- | --- | --- |
| `cpp.*`, `algo.*` | C++ | DLL-плагины | алгоритмы, строки, структуры данных |
| Kotlin/JVM | Kotlin + JNI | `iskra_jvm.dll` | JVM-приложения и корутины |
| `go.*` | Go | c-shared DLL-плагин | stdlib Go: crypto, JSON, regexp, time |
| `bindings/go` | Go | `iskra_core.dll` | Iskra внутри Go-сервисов |
| `iskractl` | Go | `iskra_core.dll` | CLI, REPL, бенчмарки, форматирование |
