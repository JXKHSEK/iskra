# Lua 5.4.8 для Windows

Здесь лежит **настоящий стандартный Lua 5.4.8**, собранный из официальных
исходников с lua.org. Это не переписанный язык и не подмножество: работает
обычный синтаксис Lua, все стандартные библиотеки (`string`, `table`, `math`,
`io`, `os`, `coroutine`, `utf8`, `require`) и любой код из учебников.

## Быстрый старт

Запустить готовый пример:

```bat
lua.bat tools\lua\examples\hello.lua
```

`lua.bat` из корня проекта — короткий путь к `tools\lua\lua.exe`.

Создать новый файл и сразу открыть его в блокноте:

```bat
tools\lua\new.bat my_script.lua
```

Запустить свой файл:

```bat
tools\lua\run.bat my_script.lua
```

Или напрямую:

```bat
tools\lua\lua.exe my_script.lua
```

Интерактивный режим (REPL):

```bat
tools\lua\lua.exe
```

Выход из REPL: `Ctrl+Z`, затем Enter (Windows).

## Что внутри

| Файл | Назначение |
| --- | --- |
| `lua.exe` | интерпретатор Lua 5.4.8 |
| `luac.exe` | компилятор Lua в байткод |
| `src/` | полные официальные исходники Lua 5.4.8 |
| `examples/hello.lua` | первая программа |
| `examples/tour.lua` | функции, таблицы, строковые шаблоны, корутины |
| `examples/files.lua` | чтение и запись файлов, дата, `io.lines` |
| `CHEATSHEET.md` | краткий справочник по синтаксису Lua |
| `build.ps1` | пересборка `lua.exe` и `luac.exe` |

Проверка версии:

```bat
tools\lua\lua.exe -v
```

Компиляция в байткод:

```bat
tools\lua\luac.exe -o hello.luac tools\lua\examples\hello.lua
tools\lua\lua.exe hello.luac
```

## Где писать код

Создай `*.lua` где удобно — например, в `tools\lua\examples\` — и открывай
любым редактором: блокнот, Notepad++, VS Code, Sublime Text. Специальная
установка не нужна.

Минимальный файл:

```lua
print("Привет, Lua!")

local xs = { 3, 1, 4, 1, 5 }
table.sort(xs)
print(table.concat(xs, ", "))
```

## Отдельный Lua и Lua внутри Iskra

- `tools\lua\lua.exe` — обычный полноценный Lua для твоих `.lua`-программ.
- Lua внутри `iskra.exe` — песочница: доступны только `base`, `coroutine`,
  `table`, `string`, `math`, `utf8`; нет `io`, `os`, `package`, `debug`.
  Вызов из Iskra:

```python
lua.do_file("tools/lua/examples/hello.lua")
print("из Lua:", lua.eval("2 ^ 10"))
```
