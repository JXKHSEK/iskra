-- tour.lua — короткий обзор Lua: функции, таблицы, строки, корутины.
-- Запуск: tools\lua\lua.exe tools\lua\examples\tour.lua

-- функции и замыкания
local function make_counter(start)
    local n = start
    return function()
        n = n + 1
        return n
    end
end

local next_id = make_counter(100)
print("counter:", next_id(), next_id(), next_id())

-- таблицы как словари и массивы
local user = { name = "Iskra", version = 1.0, tags = { "fast", "small" } }
print("user:", user.name, user.version, #user.tags)

-- строковые шаблоны
local text = "date: 2026-12-07, code: 42"
local y, m, d = text:match("(%d%d%d%d)-(%d%d)-(%d%d)")
print("date:", y, m, d)
print("numbers:", text:gsub("%d+", function(n) return "[" .. n .. "]" end))

-- корутины
local co = coroutine.create(function(a)
    local b = coroutine.yield(a + 1)
    return b * 2
end)

print("resume1:", coroutine.resume(co, 10))
print("resume2:", coroutine.resume(co, 50))

-- защищённый вызов
local ok, err = pcall(function() error("boom") end)
print("pcall:", ok, err)
