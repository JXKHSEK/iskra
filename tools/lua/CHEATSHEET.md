# Lua 5.4 — краткая шпаргалка

## Переменные и типы

```lua
local x = 10          -- число
local s = "текст"     -- строка
local b = true        -- boolean
local n = nil         -- пусто
local t = { 1, 2, 3 } -- таблица-массив (индексы с 1)
local m = { a = 1 }   -- таблица-словарь
```

`local` — переменная в текущей области. Без `local` — глобальная.

## Строки

```lua
local name = "Iskra"
print("Привет, " .. name)          -- конкатенация
print(#name)                       -- длина
print(name:upper())                -- ISKRA
print(("x"):rep(5))                -- xxxxx
print(string.format("%d %.2f", 7, 3.14159))
print(name:sub(1, 3))              -- Isk
```

Шаблоны:

```lua
local y, m, d = ("2026-12-07"):match("(%d+)-(%d+)-(%d+)")
print(("a1b22"):gsub("%d+", "#"))  -- a#b#
print(("one two"):find("two"))     -- 5 7
```

## Таблицы

```lua
local xs = { 3, 1, 4 }
table.insert(xs, 5)          -- в конец
table.insert(xs, 1, 9)       -- в начало
table.sort(xs)
table.remove(xs, 1)
print(#xs, table.concat(xs, ", "))

local user = { name = "Ada", age = 36 }
print(user.name, user["age"])
user.email = "ada@example.com"
for key, value in pairs(user) do
    print(key, value)
end
for i, value in ipairs(xs) do
    print(i, value)
end
```

## Условия и циклы

```lua
if x > 10 then
    print("больше")
elseif x == 10 then
    print("равно")
else
    print("меньше")
end

for i = 1, 10 do print(i) end
for i = 10, 1, -1 do print(i) end

while x > 0 do
    x = x - 1
end

repeat
    x = x + 1
until x >= 3
```

## Функции

```lua
local function add(a, b)
    return a + b
end

local mul = function(a, b) return a * b end

local function sum(...)
    local total = 0
    for _, v in ipairs({ ... }) do total = total + v end
    return total
end

print(add(2, 3), mul(4, 5), sum(1, 2, 3))
```

Замыкания:

```lua
local function counter()
    local n = 0
    return function()
        n = n + 1
        return n
    end
end
local next = counter()
print(next(), next(), next())
```

## Модули

`mymod.lua`:

```lua
local M = {}
function M.hello(name)
    return "Привет, " .. name
end
return M
```

`main.lua`:

```lua
local mymod = require("mymod")
print(mymod.hello("Iskra"))
```

`require` ищет файл в текущей папке и в `package.path`.

## Файлы

```lua
local f = assert(io.open("note.txt", "w"))
f:write("привет\n")
f:close()

for line in io.lines("note.txt") do
    print(line)
end

local text = io.open("note.txt"):read("a")
print(text)
```

## ОС и время

```lua
print(os.date("%Y-%m-%d %H:%M:%S"))
print(os.time())
print(os.getenv("PATH"))
os.execute("dir")
```

## Корутины

```lua
local co = coroutine.create(function(a)
    local b = coroutine.yield(a + 1)
    return b * 2
end)
print(coroutine.resume(co, 10))  -- true 11
print(coroutine.resume(co, 50))  -- true 100
```

## Ошибки

```lua
local ok, err = pcall(function()
    error("что-то сломалось")
end)
print(ok, err)

assert(1 == 1, "это не сработает")
```

## Полезное

```lua
print(math.floor(3.7), math.ceil(3.2), math.abs(-5))
print(math.max(1, 9, 3), math.min(1, 9, 3))
print(math.random(1, 6))
print(tonumber("42"), tostring(42), type(42))
print(utf8.len("Привет"))
```

## Запуск

```bat
tools\lua\lua.exe my_script.lua
```
