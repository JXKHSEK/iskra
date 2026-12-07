-- files.lua — работа с файлами и датой в обычном Lua.
-- Запуск: tools\lua\lua.exe tools\lua\examples\files.lua

local path = "lua_demo.txt"

local f = assert(io.open(path, "w"))
f:write("Искра\n")
f:write("Lua 5.4.8\n")
f:write(os.date("%Y-%m-%d %H:%M:%S") .. "\n")
f:close()

print("содержимое " .. path .. ":")
for line in io.lines(path) do
    print("  " .. line)
end

local size = 0
for _ in io.lines(path) do
    size = size + 1
end
print("строк:", size)

os.remove(path)
print("файл удалён:", io.open(path) == nil)
