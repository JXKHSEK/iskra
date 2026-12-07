-- simple.lua — самый простой пример на Lua.
-- Запуск: lua.bat tools\lua\examples\simple.lua

print("Привет, Lua!")

local name = "Искра"
print("Меня зовут " .. name)

local function square(x)
    return x * x
end

for i = 1, 5 do
    print(i, "в квадрате =", square(i))
end

local fruits = { "яблоко", "банан", "апельсин" }
for i, fruit in ipairs(fruits) do
    print(i, fruit)
end

local total = 0
for _, value in ipairs({ 10, 20, 30 }) do
    total = total + value
end
print("сумма:", total)
