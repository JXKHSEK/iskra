# Kotlin и JVM

Iskra встраивается в Kotlin и Java через JNI. Один и тот же интерпретатор
работает на десктопной JVM и на Android (библиотека `libiskra.so`).

| Файл | Назначение |
| --- | --- |
| `bindings/kotlin/src/org/iskra/IskraNative.kt` | низкоуровневые `external fun` |
| `bindings/kotlin/src/org/iskra/Iskra.kt` | удобная обёртка `Iskra` + конвертеры |
| `bindings/kotlin/src/org/iskra/IskraResult.kt` | `Ok`/`Err`, `tryRun`, `tryEval`, `tryCall` |
| `bindings/kotlin/src/org/iskra/IskraExtensions.kt` | typed-хелперы, файлы, глобалы, callable-обёртки |
| `bindings/kotlin/src/org/iskra/IskraCollections.kt` | типизированные `IskraList` / `IskraMap` |
| `bindings/kotlin/src/org/iskra/IskraDsl.kt` | DSL для генерации исходников Iskra |
| `bindings/kotlin/demo/Demo.kt` | демо |
| `bindings/kotlin/demo/IskraTest.kt` | 53 автотеста |
| `bindings/kotlin/build.gradle.kts` | готовый Gradle-проект |
| `src/jvm_bridge.c` | JNI-мост |
| `tools/build_jvm.ps1` | сборка `dist/iskra_jvm.dll` и Java-тест |
| `tools/build_kotlin.ps1` | сборка всех Kotlin-модулей, тесты и демо |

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

### Результаты без исключений

```kotlin
import org.iskra.*

when (val r = iskra.tryEval("21 * 2")) {
    is IskraResult.Ok  -> println(r.value)      // 42
    is IskraResult.Err -> println(r.message)
}

val value = iskra.tryCall("add", 2, 40).getOrThrow()
val safe  = iskra.tryEval("1 / 0").getOrDefault(0L)
```

`IskraResult` умеет `map`, `flatMap`, `onOk`, `onErr`, `getOrNull`,
`getOrDefault` и `getOrThrow`. Обёртка `iskraCatching { ... }` превращает
`IskraException` в `IskraResult.Err`.

### Typed-хелперы

```kotlin
val n  = iskra.callInt("fib", 20)          // Long
val d  = iskra.evalDouble("7 / 2")         // Double
val s  = iskra.evalString("\"hi\"")        // String
val xs = iskra.evalList("[1, 2, 3]")       // IskraList
val m  = iskra.evalMap("{\"a\": 1}")       // IskraMap

iskra.setAll(mapOf("a" to 1, "b" to 2))
iskra.runFileOrThrow(Path.of("script.isk"))

val f = iskra.function("fib")              // (List<Any?>) -> Any?
println(f(listOf(10)))                     // 55
```

### Коллекции

```kotlin
val p = iskra.eval("{\"x\": 1, \"y\": [2, 3]}").asIskraMap()
println(p.int("x"))        // 1
println(p.list("y")[1])    // 3
```

`IskraList` и `IskraMap` дают `int`, `double`, `string`, `list`, `map` и
понятные ошибки вместо `null`.

### DSL

```kotlin
val source = iskraScript {
    let("base", 5)
    function("scale", "n") { line("return n * base") }
    `for`("i", "range(1, 4)") { print("scale(i)") }
}
iskra.runOrThrow(source)
```

DSL не парсит Iskra — он аккуратно собирает текст с отступами и экранирует
строки, поэтому подходит для генерации кода и шаблонов.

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

Скрипт компилирует все `.kt` из `bindings/kotlin/src` и `bindings/kotlin/demo`
в `build\kotlin\iskra-kotlin-demo.jar`, прогоняет 53 теста (`IskraTestKt`) и
запускает демо (`DemoKt`).

Вручную:

```bat
kotlinc -include-runtime -d build\kotlin\demo.jar ^
  bindings\kotlin\src\org\iskra\IskraNative.kt ^
  bindings\kotlin\src\org\iskra\Iskra.kt ^
  bindings\kotlin\src\org\iskra\IskraResult.kt ^
  bindings\kotlin\src\org\iskra\IskraExtensions.kt ^
  bindings\kotlin\src\org\iskra\IskraCollections.kt ^
  bindings\kotlin\src\org\iskra\IskraDsl.kt ^
  bindings\kotlin\demo\Demo.kt ^
  bindings\kotlin\demo\IskraTest.kt

java -Djava.library.path=dist -cp build\kotlin\demo.jar IskraTestKt
java -Djava.library.path=dist -cp build\kotlin\demo.jar DemoKt
```

## Gradle

Рядом лежит готовый проект `bindings/kotlin/build.gradle.kts` (Kotlin 2.5):

```bat
gradle -p bindings\kotlin iskraTest
gradle -p bindings\kotlin run
```

`iskraTest` запускает те же 53 проверки, `run` — демо. Перед этим соберите
`dist\iskra_jvm.dll` через `tools\build_jvm.ps1`.

## Android

В APK уже собирается `libiskra.so`, и в неё входит `jvm_bridge.c`. Чтобы
пользоваться Kotlin-обёрткой в своём Android-приложении:

1. Скопируйте все `.kt` из `bindings/kotlin/src/org/iskra` в проект
   (`Iskra.kt`, `IskraNative.kt`, `IskraResult.kt`, `IskraExtensions.kt`,
   `IskraCollections.kt`, `IskraDsl.kt`).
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
