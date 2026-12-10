# Iskra — полный справочник команд

## 1. Ключевые слова

| Слово | Назначение |
| --- | --- |
| `let` | объявить переменную |
| `fn` | объявить функцию |
| `if` / `elif` / `else` | условие |
| `while` | цикл с условием |
| `for` / `in` | цикл по коллекции |
| `return` | вернуть значение |
| `break` | выйти из цикла |
| `continue` | перейти к следующей итерации |
| `pass` | пустая инструкция |
| `import` | подключить модуль |
| `true` / `false` | логические значения |
| `nil` | пустое значение |
| `and` / `or` / `not` | логические операторы |

## 2. Литералы и типы

```python
nil                     # nil
true, false             # bool
42, -7, 0xFF, 0b1010    # int (64-бит)
3.14, 1e9, 2.0          # float (double)
"текст", 'текст'        # string (UTF-8)
f"x = {x}"              # f-строка
[1, 2, 3]               # list
{"a": 1, "b": 2}        # map
range(5)                # range
```

Типы, которые возвращает `type()`: `nil`, `bool`, `int`, `float`, `string`, `list`,
`map`, `range`, `function`, `native`, `iterator`.

## 3. Операторы

### Арифметика
`+` `-` `*` `/` `//` `%` `**`
(унарные `+` и `-` тоже есть)

### Сравнение
`==` `!=` `<` `<=` `>` `>=`

### Логика
`and` `or` `not`

### Битовые
`&` `|` `^` `~` `<<` `>>`

### Присваивание
`=` `+=` `-=` `*=` `/=` `//=` `%=` `**=`

### Доступ
```python
xs[0]          # индекс
xs[-1]         # с конца
xs[1:4]        # срез
xs[:2]         # срез с начала
xs[3:]         # срез до конца
m["key"]       # ключ словаря
m.key          # то же самое через точку
m.key = 10     # присваивание по атрибуту
f(a, b)        # вызов функции
(a + b) * c    # группировка
```

`+` также склеивает строки и списки.

## 4. Инструкции

```python
let x = 10

fn add(a, b):
    return a + b

if x > 10:
    print("большое")
elif x > 0:
    print("положительное")
else:
    print("другое")

while x > 0:
    x -= 1

for i in range(5):
    if i == 2:
        continue
    if i == 4:
        break
    print(i)

pass
```

- Блоки задаются отступом.
- `;` разделяет инструкции в одной строке.
- Комментарий начинается с `#`.
- Однострочный блок: `if x: print(x)`, `for i in range(3): print(i); print(i*i)`.

### Классы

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

- `class Имя:` объявляет класс, `class Имя(Базовый):` — наследование.
- `fn init(...)` — конструктор; `self` возвращается автоматически.
- `new Имя(...)` создаёт экземпляр.
- Методы и поля доступны через точку: `obj.method()`, `obj.field`.
- Внутри метода `self` — текущий экземпляр.

### Исключения

```python
try:
    throw "бум"
catch err:
    print("поймали:", err)
finally:
    print("готово")
```

- `throw значение` выбрасывает исключение.
- `catch err:` получает значение исключения.
- `finally:` выполняется всегда: при нормальном выходе, `catch`, `return`,
  `break` и `continue`.
- Ошибки времени выполнения (деление на ноль, отсутствующий ключ словаря,
  неизвестная переменная) тоже можно перехватить через `try / catch`.

## 5. Встроенные функции (120+)

### Вывод и ввод
| Команда | Описание |
| --- | --- |
| `print(...)` | вывести значения через пробел и перевод строки |
| `write(...)` | вывести значения без перевода строки |
| `input([prompt])` | прочитать строку из stdin |

### Преобразование и типы
| Команда | Описание |
| --- | --- |
| `str(x)` | в строку |
| `int(x)` | в целое |
| `float(x)` | в дробное |
| `bool(x)` | в логическое |
| `type(x)` | имя типа |
| `chr(code)` | код → символ UTF-8 |
| `ord(s)` | первый символ → код |
| `bytes(s)` | строка → список байтов 0..255 |
| `string_from_bytes(list)` | список байтов → строка |
| `get(collection, key, fallback)` | безопасно взять элемент map/списка/строки |
| `atoi(s)` | строку в целое (`"42"` → `42`) |
| `atof(s)` | строку в дробное |
| `strtol(s [, base])` | целое с основанием (по умолчанию 10) |
| `strtod(s)` | дробное из строки |

### Списки
| Команда | Описание |
| --- | --- |
| `len(x)` | длина строки/списка/словаря/range |
| `push(list, value)` | добавить в конец |
| `pop(list [, index])` | удалить и вернуть элемент (по умолчанию последний) |
| `insert(list, index, value)` | вставить по индексу |
| `remove(list, index)` | удалить по индексу |
| `sort(list)` | отсортировать на месте |
| `reverse(list_or_string)` | вернуть развёрнутую копию |
| `slice(x [, start [, stop]])` | срез списка или строки |
| `list(iterable)` | собрать список из итерируемого |
| `sum(list)` | сумма чисел |
| `unique(list)` | уникальные элементы (с сохранением порядка) |
| `count(list, value)` | сколько раз встречается значение |
| `index_of(list, value)` | индекс первого вхождения или `-1` |

### Словари
| Команда | Описание |
| --- | --- |
| `keys(map)` | список ключей |
| `values(map)` | список значений |
| `has(container, value)` | есть ли ключ/элемент/подстрока |
| `contains(container, value)` | псевдоним `has` |
| `map_delete(map, key)` | удалить ключ, вернуть `true/false` |

### Строки
| Команда | Описание |
| --- | --- |
| `split(s [, sep])` | разбить строку; без `sep` — по символам |
| `join(list [, sep])` | склеить список; по умолчанию `""` |
| `replace(s, old, new)` | заменить подстроку |
| `find(s, sub [, start])` | индекс подстроки или `-1` |
| `upper(s)` | в верхний регистр (ASCII) |
| `lower(s)` | в нижний регистр (ASCII) |
| `trim(s)` | убрать пробелы по краям |

### Числа и математика
| Команда | Описание |
| --- | --- |
| `range(stop)` | `0 .. stop-1` |
| `range(start, stop)` | `start .. stop-1` |
| `range(start, stop, step)` | с шагом |
| `abs(x)` | модуль |
| `min(...)` / `min(list)` | минимум |
| `max(...)` / `max(list)` | максимум |
| `floor(x)` / `ceil(x)` / `round(x)` | округление |
| `sqrt(x)` | корень |
| `pow(x, y)` | степень |
| `sin(x)` / `cos(x)` / `tan(x)` | тригонометрия |
| `atan2(y, x)` | арктангенс |
| `log(x)` / `exp(x)` | логарифм и экспонента |

### Случайность и время
| Команда | Описание |
| --- | --- |
| `rand()` | число от 0.0 до 1.0 |
| `randint(a, b)` | целое от `a` до `b` включительно |
| `seed(n)` | инициализировать генератор |
| `clock()` | процессорное время в секундах |
| `time()` | Unix-время в секундах |

### Файлы
| Команда | Описание |
| --- | --- |
| `read_file(path)` | прочитать файл в строку |
| `write_file(path, text)` | записать строку, вернуть `true` |
| `file_exists(path)` | существует ли файл/папка |
| `file_size(path)` | размер файла в байтах |
| `remove_file(path)` | удалить файл |
| `rename_file(old, new)` | переименовать/переместить |
| `make_dir(path)` | создать папку |
| `list_dir(path)` | список имён в папке |

### Система
| Команда | Описание |
| --- | --- |
| `sleep(seconds)` | пауза (дробные секунды) |
| `date([format])` | текущая дата/время (`"%Y-%m-%d"`) |
| `date_at(format, ts)` | дата/время из timestamp в локальном времени |
| `gmdate(format, ts)` | дата/время из timestamp в UTC |
| `time_ms()` | Unix-время в миллисекундах |
| `os_name()` | `windows`, `linux`, `android`, `macos` |
| `arch()` | `x64`, `arm64`, `x86`, `arm` |
| `hash(x)` | стабильный 64-битный хеш значения |

### Служебные
| Команда | Описание |
| --- | --- |
| `assert(cond [, msg])` | ошибка, если условие ложно |
| `error(msg)` | прервать программу с сообщением |
| `exit([code])` | выйти с кодом |
| `gc()` | запустить сборку мусора вручную |

### Функции стандартной библиотеки C
| Группа | Команды |
| --- | --- |
| Строки | `strcmp(a,b)`, `strncmp(a,b,n)`, `strchr(s,ch)`, `strrchr(s,ch)`, `strstr(s,sub)` |
| Символы | `isalpha`, `isdigit`, `isalnum`, `isspace`, `isupper`, `islower`, `toupper`, `tolower` |
| Математика | `asin`, `acos`, `atan`, `sinh`, `cosh`, `tanh`, `log10`, `log2`, `trunc`, `cbrt`, `fmod`, `hypot`, `isnan`, `isinf` |
| Ввод-вывод | `puts(s)`, `putchar(code)`, `getchar()` |
| Окружение | `getenv(name)`, `system(cmd)` (на Android `system` отключён) |
| Пределы | `INT_MAX`, `INT_MIN`, `INT64_MAX`, `INT64_MIN`, `DBL_MAX`, `NAN` |

## 6. Модули

```python
import mathx              # mathx.isk рядом с программой
import geometry
import "lib/util.isk"     # явный путь
import modules.helper     # modules/helper.isk
```

- Расширение `.isk` можно не указывать.
- Поиск идёт относительно файла с `import`, затем в `modules/` рядом с программой, затем в `modules/` текущей папки.
- Модуль выполняется один раз, его `let` и `fn` доступны после импорта.
- Модули могут импортировать другие модули.
- Стандартные модули встроены в `iskra.exe`, поэтому работают даже в собранном `.exe` без папки `modules/`.

### Стандартные модули

Стандартная библиотека лежит в `modules/` и подключается по имени:

```python
import strings
import collections
import path
import random
import mathx
import json
import set
import algo
import os
import codecs
import crypto
import datetime
import stats
import matrix
import csv
import ini
import bigint
import uuid
import svg
import table
```

| Модуль | Что внутри |
| --- | --- |
| `strings` | `starts_with`, `ends_with`, `repeat`, `pad_left`, `pad_right`, `capitalize`, `title`, `count_char`, `lines`, `strip_prefix`, `strip_suffix` |
| `collections` | `chunk`, `flatten`, `zip`, `enumerate`, `take`, `drop`, `first`, `last`, `compact` |
| `path` | `normalize`, `join`, `join_all`, `basename`, `dirname`, `extension`, `stem`, `is_absolute` |
| `random` | `choice`, `shuffle`, `sample`, `chance` |
| `mathx` | `gcd`, `lcm`, `factorial`, `clamp`, `lerp`, `sign`, `is_prime`, `distance`, `deg`, `rad` |
| `json` | `encode(value)`, `decode(text)` |
| `set` | `add`, `remove`, `union`, `intersection`, `difference`, `symmetric_difference`, `is_subset`, `is_superset`, `is_disjoint` |
| `algo` | `map`, `filter`, `reject`, `reduce`, `any`, `all`, `find`, `find_index`, `binary_search`, `zip_with`, `sum_by` |
| `os` | `name`, `arch`, `is_windows`, `is_android`, `sep`, `env`, `home`, `info` |
| `codecs` | `base64_encode`, `base64_decode`, `base64url_encode`, `base64url_decode`, `hex_encode`, `hex_decode`, `url_encode`, `url_decode`, `html_escape`, `html_unescape`, `utf8_decode`, `utf8_encode`, `crc32`, `rot13` |
| `crypto` | `sha256`, `sha256_hex`, `hmac_sha256`, `hmac_sha256_hex`, `pbkdf2_sha256`, `xor_cipher`, `constant_time_equal`, `checksum` |
| `datetime` | `now`, `timestamp`, `local_timestamp`, `parse`, `format`, `format_date`, `format_time`, `format_iso`, `format_custom`, `year`, `month`, `day`, `hour`, `minute`, `second`, `weekday`, `weekday_name`, `month_name`, `is_leap`, `days_in_month`, `add_seconds`, `add_minutes`, `add_hours`, `add_days`, `add_months`, `add_years`, `start_of_day`, `start_of_month`, `start_of_year`, `days_between`, `duration`, `diff`, `relative`, `utc_offset`, `is_weekend` |
| `stats` | `mean`, `median`, `percentile`, `quartiles`, `min_max`, `range`, `variance`, `sample_variance`, `stddev`, `sample_stddev`, `mode`, `covariance`, `correlation`, `linear_regression`, `zscore`, `normalize`, `histogram`, `moving_average`, `geometric_mean`, `weighted_mean`, `describe` |
| `matrix` | `from_rows`, `zeros`, `ones`, `identity`, `rows`, `cols`, `add`, `sub`, `scale`, `hadamard`, `multiply`, `transpose`, `trace`, `determinant`, `inverse`, `solve`, `pow`, `dot`, `cross`, `close`, `map`, `to_string` |
| `csv` | `parse`, `encode`, `parse_maps`, `encode_maps`, `read`, `write` |
| `ini` | `parse`, `encode`, `get`, `has_section`, `has_key`, `keys`, `set`, `remove`, `read`, `write` |
| `bigint` | `add`, `sub`, `mul`, `div`, `mod`, `divmod`, `pow`, `powmod`, `factorial`, `gcd`, `lcm`, `compare`, `to_base`, `from_base`, `fib`, `to_int` |
| `uuid` | `v4`, `v4_upper`, `zero`, `is_valid`, `version`, `short`, `strip`, `compare` |
| `svg` | `bar`, `bar_title`, `line`, `line_title`, `pie`, `pie_labels`, `donut`, `sparkline`, `scatter`, `save`, `bar_to_file`, `line_to_file`, `pie_to_file`, `page`, `dashboard` |
| `table` | `render`, `render_maps`, `render_simple`, `markdown`, `print` |

Все функции модулей лежат в пространстве имён, например
`strings.capitalize("iskra")` или `algo.map(xs, double)`. Функции в `algo`
передаются по имени: `algo.filter(xs, is_even)`.

## 7. Глобальные значения

| Имя | Значение |
| --- | --- |
| `PI` | 3.141592653589793 |
| `E` | 2.718281828459045 |
| `TAU` | 6.283185307179586 |
| `INF` | бесконечность |
| `args` | список аргументов командной строки |

## 8. Графика: `gfx` (46 команд)

### Окно
| Команда | Описание |
| --- | --- |
| `gfx.init(w, h, title)` | создать окно |
| `gfx.close()` | закрыть окно |
| `gfx.begin()` | начать кадр |
| `gfx.end()` | закончить кадр |
| `gfx.frame()` | псевдоним `gfx.end()` |
| `gfx.should_close()` | нажато закрытие/ESC |
| `gfx.set_fps(n)` | ограничить FPS |
| `gfx.width()` / `gfx.height()` | размер окна |

### Рисование
| Команда | Описание |
| --- | --- |
| `gfx.clear(r, g, b)` | залить фон |
| `gfx.circle(x, y, r, color)` | круг |
| `gfx.circle_lines(x, y, r, color)` | контур круга |
| `gfx.rect(x, y, w, h, color)` | прямоугольник |
| `gfx.rect_lines(x, y, w, h, color)` | контур прямоугольника |
| `gfx.line(x1, y1, x2, y2, color)` | линия |
| `gfx.triangle(x1, y1, x2, y2, x3, y3, color)` | треугольник |
| `gfx.poly(cx, cy, sides, radius, rotation, color)` | многоугольник |
| `gfx.text(x, y, text, size, color)` | текст |
| `gfx.text_width(text, size)` | ширина текста |
| `gfx.draw_fps(x, y)` | счётчик FPS |
| `gfx.screenshot(path)` | сохранить скриншот |

### Ввод
| Команда | Описание |
| --- | --- |
| `gfx.key(name)` | клавиша удерживается |
| `gfx.key_pressed(name)` | клавиша нажата в этом кадре |
| `gfx.key_released(name)` | клавиша отпущена |
| `gfx.mouse_button(n)` | кнопка мыши удерживается |
| `gfx.mouse_pressed(n)` | кнопка нажата |
| `gfx.mouse_x()` / `gfx.mouse_y()` | позиция мыши |
| `gfx.wheel()` | колесо мыши |

### Время
| Команда | Описание |
| --- | --- |
| `gfx.time()` | секунды с запуска |
| `gfx.dt()` | время кадра |
| `gfx.fps()` | текущий FPS |

### Цвета
| Команда | Описание |
| --- | --- |
| `gfx.rgba(r, g, b [, a])` | цвет с прозрачностью |
| `gfx.color(r, g, b)` | цвет RGB |
| `gfx.random_color()` | случайный цвет |

### 3D
| Команда | Описание |
| --- | --- |
| `gfx.begin3d(px,py,pz, tx,ty,tz [, fovy])` | камера и начало 3D-режима |
| `gfx.end3d()` | закончить 3D-режим |
| `gfx.cube(x,y,z, w,h,d, color)` | куб |
| `gfx.cube_wires(x,y,z, w,h,d, color)` | каркас куба |
| `gfx.sphere(x,y,z, radius, color)` | сфера |
| `gfx.sphere_wires(x,y,z, radius, color)` | каркас сферы |
| `gfx.cylinder(x,y,z, r_top, r_bottom, height, slices, color)` | цилиндр |
| `gfx.plane(x,y,z, width, depth, color)` | плоскость |
| `gfx.line3d(x1,y1,z1, x2,y2,z2, color)` | линия в 3D |
| `gfx.grid(slices, spacing)` | сетка на полу |

Пример: `examples/3d.isk` — вращающаяся камера, куб, сфера, цилиндр и сетка.

## 9. Музыка
| Команда | Описание |
| --- | --- |
| `music.play(path [, loop])` | запустить WAV/MP3; `loop` — повтор |
| `music.stop()` | остановить |
| `music.pause()` / `music.resume()` | пауза и продолжение |
| `music.playing()` | играет ли сейчас |
| `music.volume(0.0..1.0)` | громкость |
| `music.position()` | текущая позиция, секунды |
| `music.length()` | длительность, секунды |

На Windows используется MCI, на Android — `MediaPlayer` (файл `music.wav`
копируется из assets в кэш при запуске). Демо: `examples/particles.isk`.

## 10. Плагины C/C++/Rust
| Команда | Описание |
| --- | --- |
| `load_plugin(path)` | загрузить DLL/SO и вызвать `iskra_plugin_init` |

Плагин экспортирует `int iskra_plugin_init(VM*, const IskraPluginApi*)` и
регистрирует функции через `api->define_native`. Готовый пример:
`plugins/cpp_demo.cpp` → `plugins/cpp_demo.dll`, запуск —
`examples/plugin_demo.isk`. На Android `load_plugin()` отключён ради
безопасности.

### C++-функции (`cpp.*`, `algo.*`)

`plugins/cpp_std.cpp` даёт 93 функции: строки, символы, списки, числа,
кодеки и контрольные суммы. `plugins/cpp_algo.cpp` добавляет 27 алгоритмов:
поиск, динамическое программирование, графы, матрицы и комбинаторику.

```python
load_plugin("plugins/cpp_std.dll")
print(cpp.upper("iskra"))
print(cpp.base64_encode("Iskra"))

load_plugin("plugins/cpp_algo.dll")
print(algo.dijkstra(4, [[0,1,1],[1,2,2],[0,2,4],[2,3,1]], 0))
print(algo.lcs("iskra", "spark"))
```

Подробные таблицы: `docs/CPP.md`. Тесты: `tests/cpp_std.isk`,
`tests/cpp_algo.isk`.

### Rust-функции (`rust.*`)

Rust-компонент (`no_std`) встроен в `iskra.exe` и Android-библиотеку.

| Группа | Функции |
| --- | --- |
| Хэши | `rust.hash`, `rust.crc32`, `rust.djb2`, `rust.sdbm` |
| Целые | `rust.sum`, `rust.gcd`, `rust.lcm`, `rust.factorial`, `rust.fib`, `rust.is_prime`, `rust.popcount`, `rust.clz`, `rust.ctz`, `rust.next_pow2`, `rust.mulmod`, `rust.powmod` |
| Строки | `rust.reverse`, `rust.upper`, `rust.lower`, `rust.trim`, `rust.capitalize`, `rust.is_palindrome`, `rust.count_char` |
| Кодировки | `rust.base64_encode`, `rust.base64_decode`, `rust.hex_encode`, `rust.hex_decode` |
| Списки | `rust.sort_i64`, `rust.reverse_i64`, `rust.binary_search_i64` |
| Прочее | `rust.version` |

Совместимые глобальные имена: `rust_version()`, `rust_hash(s)`.
Тест: `tests/rust.isk`.

## 11. Lua 5.4
| Команда | Описание |
| --- | --- |
| `lua.run(code[, name])` | выполнить Lua-код |
| `lua.eval(expr)` | вычислить выражение |
| `lua.call(name[, args])` | вызвать Lua-функцию |
| `lua.get(name)` | прочитать глобальную переменную |
| `lua.set(name, value)` | записать глобальную переменную |
| `lua.do_file(path)` | выполнить Lua-файл |
| `lua.version()` | версия Lua |
| `lua.reset()` | сбросить состояние Lua |

```python
lua.run("function add(a, b) return a + b end")
print(lua.call("add", [20, 22]))   # 42
print(lua.eval("2 ^ 10"))          # 1024
```

Iskra и Lua обмениваются значениями автоматически. Плотная таблица Lua
становится списком Iskra, остальные таблицы — `map`. Открыты только
`base`, `coroutine`, `table`, `string`, `math`, `utf8`; `io`, `os`,
`package`, `debug`, `dofile`, `loadfile` и `require` отключены.
Демо: `examples/lua.isk`, тест: `tests/lua.isk`.

## 12. IDE
`iskra_ide.exe` — тёмный редактор с подсветкой, номерами строк, списком
примеров, консолью и кнопками запуска/проверки/остановки. Запускает
`iskra.exe` отдельным процессом, поэтому графика и музыка работают.

| Клавиша | Действие |
| --- | --- |
| `F5` | запустить |
| `F6` | проверить синтаксис |
| `Shift+F5` | остановить |
| `Ctrl+S` | сохранить |
| `Ctrl+O` | открыть |

Имена клавиш: `a`–`z`, `0`–`9`, `space`, `enter`, `escape`/`esc`, `left`, `right`,
`up`, `down`, `shift`, `ctrl`, `alt`, `tab`, `backspace`, `delete`, `home`, `end`,
`pageup`, `pagedown`.

Кнопки мыши: `0` — левая, `1` — правая, `2` — средняя.

## 12. Команды CLI

| Команда | Описание |
| --- | --- |
| `iskra.exe file.isk [args...]` | выполнить файл |
| `iskra.exe -e "код" [args...]` | выполнить код из строки |
| `iskra.exe --eval "код"` | то же самое |
| `iskra.exe --check file.isk` | только проверить синтаксис |
| `iskra.exe --build file.isk [-o app.exe]` | собрать самостоятельный `.exe` |
| `iskra.exe` | REPL |
| `iskra.exe -h` / `--help` | справка |
| `iskra.exe -v` / `--version` | версия |

В REPL: `:help` — справка, `:quit` или `:q` — выход.

`--build` кладёт в `.exe` интерпретатор и скрипт. Стандартные модули уже
встроены в интерпретатор, поэтому собранная программа может делать
`import strings`, `import json` и т.п. без внешних файлов.
