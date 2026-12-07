# Стандартные модули Iskra

Импорт по имени из любой программы:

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

print(strings.capitalize("iskra"))
print(json.encode({"ok": true}))
```

Модули ищутся в таком порядке:

1. папка рядом с импортирующим файлом;
2. `modules/` рядом с импортирующим файлом;
3. `modules/` в текущей рабочей папке (удобно при запуске из корня проекта);
4. встроенная копия модуля внутри `iskra.exe` / `libiskra.so`.

Благодаря шагу 4 стандартные модули работают даже в самостоятельном `.exe`
и на Android без папки `modules/`. Локальный файл с тем же именем имеет
приоритет, поэтому свой `strings.isk` рядом с программой переопределит
встроенный.

## Список модулей

| Файл | Пространство имён | Возможности |
| --- | --- | --- |
| `strings.isk` | `strings` | префиксы/суффиксы, паддинг, регистр, строки |
| `collections.isk` | `collections` | `chunk`, `flatten`, `zip`, `enumerate`, `take`, `drop` |
| `path.isk` | `path` | `join`, `basename`, `dirname`, `extension`, `stem` |
| `random.isk` | `random` | `choice`, `shuffle`, `sample`, `chance` |
| `mathx.isk` | `mathx` | `gcd`, `lcm`, `factorial`, `clamp`, `is_prime`, `distance` |
| `json.isk` | `json` | `encode`, `decode` без внешних библиотек |
| `set.isk` | `set` | объединение, пересечение, разность, подмножества |
| `algo.isk` | `algo` | `map`, `filter`, `reduce`, `any`, `all`, `binary_search` |
| `os.isk` | `os` | ОС, архитектура, разделитель путей, переменные среды |
| `codecs.isk` | `codecs` | Base64/Base64URL, hex, URL, HTML, UTF-8, CRC32, ROT13 |
| `crypto.isk` | `crypto` | SHA-256, HMAC-SHA256, PBKDF2, XOR, сравнение за постоянное время |
| `datetime.isk` | `datetime` | разбор и форматирование дат, часовые пояса, арифметика, `relative` |
| `stats.isk` | `stats` | среднее, медиана, квантили, дисперсия, корреляция, регрессия, гистограмма |
| `matrix.isk` | `matrix` | сложение, умножение, определитель, обратная матрица, `solve`, `pow` |
| `csv.isk` | `csv` | разбор и запись CSV, кавычки, `parse_maps` / `encode_maps` |
| `ini.isk` | `ini` | чтение и запись INI, секции, значения по умолчанию |
| `bigint.isk` | `bigint` | длинная арифметика: `pow`, `factorial`, `gcd`, `powmod`, основания 2..36 |
| `uuid.isk` | `uuid` | UUID v4, проверка, версия, короткая форма |
| `svg.isk` | `svg` | bar/line/pie/donut/sparkline/scatter, HTML-страница и дашборд |
| `table.isk` | `table` | ASCII-таблицы, Markdown, таблицы из map |

## Пример

```python
import algo
import set

fn double(x):
    return x * 2

let xs = [1, 2, 3, 4]
print(algo.map(xs, double))          # [2, 4, 6, 8]
print(set.union([1, 2], [2, 3]))     # [1, 2, 3]
```

Тест всех модулей: `iskra.exe tests\stdmodules.isk`, тест новых модулей:
`iskra.exe tests\newmodules.isk` из корня проекта. Наглядный пример —
`examples/charts.isk`: он создаёт `charts/report.html` и несколько `.svg`.

После изменения этих файлов пересоберите встроенную копию:

```powershell
powershell -ExecutionPolicy Bypass -File tools\gen_modules.ps1
build.bat
```

`tools/gen_modules.ps1` создаёт `src/builtin_modules.c` — его использует
интерпретатор, Android-сборка и самостоятельные `.exe`.

## Свои модули

Создайте `mymodule.isk` рядом с программой и напишите `import mymodule`.
Всё, что объявлено через `let` и `fn`, станет доступно после импорта.
Чтобы не засорять глобальные имена, складывайте функции в map:

```python
fn _hello(name):
    return "Привет, " + name

let mymodule = {
    "hello": _hello
}
```

```python
import mymodule
print(mymodule.hello("Iskra"))
```
