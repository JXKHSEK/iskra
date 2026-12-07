-- hello.lua — первая программа на Lua.
-- Запуск: tools\lua\lua.exe tools\lua\examples\hello.lua

print("Привет, Lua!")

local name = "Iskra"
for i = 1, 5 do
    print(i, name, i * i)
end

local t = { 3, 1, 4, 1, 5 }
table.sort(t)
print("sorted:", table.concat(t, ", "))
