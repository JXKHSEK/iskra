# Kotlin и JVM

Iskra встраивается в Kotlin и Java через JNI. Один и тот же интерпретатор
работает на десктопной JVM и на Android (библиотека `libiskra.so`).

| Файл | Назначение |
| --- | --- |
| `bindings/kotlin/src/org/iskra/IskraNative.kt` | низкоуровневые `external fun` |
| `bindings/kotlin/src/org/iskra/Iskra.kt` | удобная обёртка `Iskra` + конвертеры |
| `bindings/kotlin/demo/Demo.kt` | пример |
| `src/jvm_bridge.c` | JNI-мост |
| `tools/build_jvm.ps1` | сборка `dist/iskra_jvm.dll` и Java-тест |
| `tools/build_kotlin.ps1` | сборка и запуск Kotlin-демо |

---

## Быстрый старт

Собрать нативную библиотеку:

```bat
powershell -ExecutionPolicy Bypass -File tools\build_jvm.ps1
```

Результат: `dist\iskra_jvm.dll`. Для Java/Kotlin:

```bat
java -Djava.library.path=dist ...
```

Или в коде:

```kotlin
import org.iskra.Iskra

fun main() {
    Iskra().use { iskra ->
        iskra.runOrThrow("""
            fn fib(n):
                if n < 2:
                    return n
                return fib(n - 1) + fib(n - 2)
        """.trimIndent())

        println(iskra.call("fib", 20))        // 6765
        println(iskra.eval("6 * 7"))          // 42
        iskra.set("name", "Kotlin")
        println(iskra.eval("\"Hello, \" + name"))
    }
}
```

`Iskra` реализует `AutoCloseable`, поэтому работает `use { ... }`.

## API

| Метод | Назначение |
| --- | --- |
| `run(source, name = "<kotlin>")` | выполнить скрипт, вернуть код (0 — успех) |
| `runOrThrow(source, name)` | выполнить и бросить `IskraException` при ошибке |
| `eval(expression)` | вычислить выражение (`null` — nil или ошибка) |
| `evalOrThrow(expression)` | вычислить и бросить при ошибке |
| `get(name)`, `set(name, value)` | глобальные переменные |
| `call(name, vararg args)` | вызвать функцию; `cpp.upper` тоже работает |
| `callOrThrow(name, vararg args)` | вызов с проверкой ошибки |
| `loadPlugin(path)` | загрузить `.dll`/`.so` |
| `lastError` | текст последней ошибки (пустая строка — всё хорошо) |
| `close()` | освободить VM |

Конвертеры значений (расширения):

```kotlin
import org.iskra.*

val n = iskra.eval("21 * 2").asIntValue      // Int
val big = iskra.eval("2 ** 40").asLongValue  // Long
val d = iskra.eval("1 / 2").asDoubleValue    // Double
val s = iskra.eval("\"hi\"").asText          // String
val xs = iskra.eval("[1, 2, 3]").asItems     // List<Any?>
val m = iskra.eval("{\"a\": 1}").asEntries   // Map<Any?, Any?>
```

## Преобразование типов

| Iskra | Kotlin/Java |
| --- | --- |
| `nil` | `null` |
| `bool` | `Boolean` |
| `int` (64 бита) | `Long` |
| `float` | `Double` |
| `string` | `String` (UTF-8, эмодзи поддерживаются) |
| `list` | `java.util.ArrayList` → `List<Any?>` |
| `map` | `java.util.LinkedHashMap` → `Map<Any?, Any?>` |

Работает в обе стороны:

```kotlin
iskra.set("xs", listOf(3, 1, 2))
println(iskra.eval("sum(xs)"))                 // 6

iskra.set("m", linkedMapOf("a" to 1L, "b" to 2L))
println(iskra.eval("m[\"b\"]"))                // 2
```

## Плагины

```kotlin
iskra.loadPlugin("plugins/cpp_std.dll")
println(iskra.call("cpp.upper", "iskra"))      // ISKRA
println(iskra.call("cpp.primes", 20))          // [2, 3, 5, 7, 11, 13, 17, 19]
```

## Ошибки

```kotlin
iskra.eval("undefined_variable + 1")
println(iskra.lastError)
// undefined variable 'undefined_variable'

try {
    iskra.evalOrThrow("1 / 0")
} catch (e: IskraException) {
    println("Iskra: ${e.message}")
}
```

`exit()` внутри встроенной VM запрещён и превращается в ошибку — JVM-процесс
не завершается.

## Java

В `bindings/java` лежит зеркальная обёртка на Java:

```java
try (Iskra iskra = new Iskra()) {
    iskra.run("fn add(a, b): return a + b");
    System.out.println(iskra.call("add", 2L, 3L));
}
```

`tools\build_jvm.ps1` собирает и прогоняет именно Java-демо — это проверка
нативного слоя. Kotlin-обёртка использует те же JNI-функции
(`org.iskra.IskraNative`).

## Сборка Kotlin-демо

Нужен `kotlinc` (Kotlin 2.x). Укажите `KOTLIN_HOME` или положите компилятор
в `%TEMP%\kotlinc`, затем:

```bat
powershell -ExecutionPolicy Bypass -File tools\build_kotlin.ps1
```

Скрипт компилирует `Iskra.kt`, `IskraNative.kt`, `Demo.kt` в
`build\kotlin\iskra-kotlin-demo.jar` и запускает `DemoKt`.

Вручную:

```bat
kotlinc -include-runtime -d build\kotlin\demo.jar ^
  bindings\kotlin\src\org\iskra\Iskra.kt ^
  bindings\kotlin\src\org\iskra\IskraNative.kt ^
  bindings\kotlin\demo\Demo.kt

java -Djava.library.path=dist -cp build\kotlin\demo.jar DemoKt
```

## Android

В APK уже собирается `libiskra.so`, и в неё входит `jvm_bridge.c`. Чтобы
пользоваться Kotlin-обёрткой в своём Android-приложении:

1. Скопируйте `IskraNative.kt` и `Iskra.kt` в проект.
2. Загружайте библиотеку `System.loadLibrary("iskra")` — это тот же
   `libiskra.so`, что и в APK.
3. Для Android-версии замените загрузку на `iskra`, например:

```kotlin
internal object IskraNative {
    init { System.loadLibrary("iskra") }
    // ... те же external fun
}
```

На Android доступны язык, модули, файлы и музыка; `gfx` — заглушка, окно
raylib не создаётся.

## Ограничения

- Одна `Iskra`-VM — один поток. Для параллельных вычислений создавайте
  отдельные экземпляры.
- `run`/`eval` печатают вывод программы в стандартный вывод JVM.
- Вызовы компилируют маленький скрипт-обёртку, поэтому `call`/`eval` — это
  удобство встраивания, а не горячий путь. Для циклов лучше писать код на
  Iskra целиком.
