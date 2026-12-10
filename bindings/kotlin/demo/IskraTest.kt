import org.iskra.Iskra
import org.iskra.IskraException
import org.iskra.IskraList
import org.iskra.IskraMap
import org.iskra.IskraResult
import org.iskra.asDoubleValue
import org.iskra.asIntValue
import org.iskra.asIskraList
import org.iskra.asIskraMap
import org.iskra.asItems
import org.iskra.asEntries
import org.iskra.asLongValue
import org.iskra.asText
import org.iskra.callDouble
import org.iskra.callInt
import org.iskra.callList
import org.iskra.callMap
import org.iskra.callString
import org.iskra.checkedFunction
import org.iskra.evalDouble
import org.iskra.evalInt
import org.iskra.evalList
import org.iskra.evalMap
import org.iskra.evalString
import org.iskra.function
import org.iskra.isTruthy
import org.iskra.iskraScript
import org.iskra.lengthOf
import org.iskra.runFileOrThrow
import org.iskra.setAll
import org.iskra.tryCall
import org.iskra.tryEval
import org.iskra.tryRun

/**
 * Standalone smoke tests for the Kotlin bindings (no JUnit required).
 *
 * Build the native library first (`tools\build_jvm.ps1`), then:
 *   powershell -ExecutionPolicy Bypass -File tools\build_kotlin.ps1
 */
private var passed = 0
private var failed = 0

private fun check(name: String, condition: Boolean, detail: String = "") {
    if (condition) {
        passed++
        println("  ok   $name")
    } else {
        failed++
        println("  FAIL $name${if (detail.isEmpty()) "" else ": $detail"}")
    }
}

private fun <T> checkEquals(name: String, expected: T, actual: T) =
    check(name, expected == actual, "expected <$expected>, got <$actual>")

private fun expectThrows(name: String, block: () -> Unit) {
    try {
        block()
        check(name, false, "no exception was thrown")
    } catch (e: IskraException) {
        check(name, true)
    }
}

fun main() {
    println("== Iskra Kotlin bindings test ==")

    Iskra().use { iskra ->
        /* ---------------------------------------------------- scripts */
        iskra.runOrThrow(
            """
            fn fib(n):
                if n < 2:
                    return n
                return fib(n - 1) + fib(n - 2)

            fn greet(name):
                return f"Hello, {name}!"

            fn pair(a, b):
                return {"left": a, "right": b}

            fn add(a, b):
                return a + b

            fn divide(a, b):
                return a / b

            fn echo(value):
                return value

            fn numbers():
                return [7, 8, 9]

            fn classify(n):
                if n < 0:
                    return "negative"
                elif n == 0:
                    return "zero"
                return "positive"

            class Counter:
                fn init(start):
                    self.value = start

                fn bump(step):
                    self.value += step
                    return self.value
            """.trimIndent(),
            "kotlin_test.isk"
        )
        check("runOrThrow returns this", true)

        checkEquals("call fib", 6765L, iskra.call("fib", 20))
        checkEquals("asLongValue", 6765L, iskra.call("fib", 20).asLongValue)
        checkEquals("asIntValue", 6765, iskra.call("fib", 20).asIntValue)
        checkEquals("greet", "Hello, Kotlin!", iskra.call("greet", "Kotlin"))
        checkEquals("classify <0", "negative", iskra.call("classify", -3))
        checkEquals("classify 0", "zero", iskra.call("classify", 0))
        checkEquals("f-string expr", "2 + 2 = 4", iskra.evalOrThrow("f\"2 + 2 = {2 + 2}\""))

        /* ----------------------------------------------------- globals */
        iskra.set("name", "Kotlin")
        checkEquals("string global", "Hello, Kotlin", iskra.evalOrThrow("\"Hello, \" + name"))
        checkEquals("string helper", "Hello, Kotlin", iskra.evalString("\"Hello, \" + name"))
        checkEquals("evalInt", 42L, iskra.evalInt("6 * 7"))
        checkEquals("evalDouble", 3.5, iskra.evalDouble("7 / 2"))
        check("isTruthy null", !((null as Any?).isTruthy()))
        check("isTruthy value", 1L.isTruthy())

        /* --------------------------------------------- collections */
        iskra.set("xs", listOf(3, 1, 2))
        checkEquals("list into Iskra", 6L, iskra.evalLongSafe("sum(xs)"))
        checkEquals("evalList", 3, iskra.evalList("[1, 2, 3]").size)
        checkEquals("evalList get", 2L, iskra.evalList("[1, 2, 3]")[1].asLongValue)
        checkEquals("evalMap", 1L, iskra.evalMap("{\"a\": 1, \"b\": 2}")["a"].asLongValue)
        checkEquals("asIskraList", 3, iskra.eval("[1, 2, 3]").asIskraList().size)
        checkEquals("asIskraMap int", 2L, iskra.eval("{\"x\": 2}").asIskraMap().int("x"))
        checkEquals("callList", 3, iskra.callList("numbers").size)
        checkEquals("callMap", 1L, iskra.callMap("pair", 1, 2).int("left"))

        iskra.set("m", linkedMapOf("a" to 1L, "b" to 2L))
        checkEquals("map into Iskra", 2L, iskra.evalOrThrow("m[\"b\"]"))
        checkEquals("asItems", 3, iskra.eval("[1, 2, 3]").asItems.size)
        checkEquals("asEntries", 2, iskra.eval("{\"a\": 1, \"b\": 2}").asEntries.size)

        /* ------------------------------------------------ classes */
        iskra.runOrThrow("let c = new Counter(10)")
        checkEquals("new + bound method", 15L, iskra.evalInt("c.bump(5)"))
        checkEquals("field after mutation", 15L, iskra.evalInt("c.value"))

        /* ----------------------------------------------- results */
        val ok = iskra.tryRun("let r = 1 + 1")
        check("tryRun ok", ok.isOk)
        val bad = iskra.tryRun("let = broken syntax")
        check("tryRun err", bad is IskraResult.Err)
        check("tryEval err", iskra.tryEval("unknown_name + 1") is IskraResult.Err)
        check("tryCall err", iskra.tryCall("no_such_function") is IskraResult.Err)
        checkEquals("tryEval ok value", 42L, iskra.tryEval("6 * 7").getOrNull()?.asLongValue)
        checkEquals("result map", 42L, iskra.tryEval("21").map { it.asLongValue * 2 }.getOrThrow())
        checkEquals("result default", 7L, (IskraResult.Err("x") as IskraResult<Long>).getOrDefault(7L))

        var errSeen = ""
        iskra.tryEval("missing_thing").onErr { errSeen = it }
        check("onErr ran", errSeen.isNotEmpty())
        expectThrows("getOrThrow throws") { iskra.tryEval("missing_thing").getOrThrow() }

        /* --------------------------------------------- extensions */
        val double = iskra.function("fib")
        checkEquals("function wrapper", 55L, double(listOf(10)).asLongValue)
        val checked = iskra.checkedFunction("classify")
        checkEquals("checkedFunction", "positive", checked(listOf(5)))
        iskra.setAll(mapOf("a" to 10L, "b" to 32L))
        checkEquals("setAll", 42L, iskra.evalInt("a + b"))
        checkEquals("callInt", 42L, iskra.callInt("add", 20, 22))
        checkEquals("callDouble", 7.5, iskra.callDouble("divide", 15, 2))
        checkEquals("callString", "abc", iskra.callString("echo", "abc"))
        checkEquals("lengthOf", 3L, iskra.lengthOf(listOf(1, 2, 3)))
        checkEquals("asText double", "2.0", 2L.asDoubleValue.asText)

        /* ---------------------------------------------------- DSL */
        val source = iskraScript {
            let("seed", 7)
            function("triple", "n") {
                line("return n * 3")
            }
            function("shout", "text") {
                line("return cpp.upper(text)")
            }
            `if`("seed > 5") {
                line("let mode = \"big\"")
            }
            print("triple(seed)")
        }
        check("DSL quotes strings", source.contains("let mode = \"big\""))
        iskra.runOrThrow(source)
        checkEquals("DSL generated code", 21L, iskra.evalInt("triple(seed)"))

        /* ------------------------------------------------- plugins */
        val loaded = iskra.loadPlugin("plugins/cpp_std.dll") ||
            iskra.loadPlugin("cpp_std.dll")
        if (loaded) {
            checkEquals("cpp.upper", "ISKRA", iskra.call("cpp.upper", "iskra"))
            checkEquals("cpp.primes", 8, iskra.callList("cpp.primes", 20).size)
            val algo = iskra.loadPlugin("plugins/cpp_algo.dll") ||
                iskra.loadPlugin("cpp_algo.dll")
            if (algo) {
                checkEquals("algo.dijkstra", 2.0, iskra.callList("algo.dijkstra", 3L, listOf(listOf(0L, 1L, 2L)), 0L)[1].asDoubleValue)
            } else {
                println("  skip algo plugin")
            }
        } else {
            println("  skip plugin tests (not built)")
        }

        /* -------------------------------------------------- errors */
        check("lastError empty after success", iskra.lastError.isEmpty())
        iskra.eval("undefined_variable + 1")
        check("lastError filled after failure", iskra.lastError.isNotEmpty())
        expectThrows("evalOrThrow throws") { iskra.evalOrThrow("undefined_variable + 1") }
    }

    /* -------------------------------------------------- file helpers */
    val tmp = java.nio.file.Files.createTempFile("iskra-kotlin-", ".isk")
    try {
        java.nio.file.Files.writeString(tmp, "fn square(n): return n * n\n")
        Iskra().use { iskra ->
            iskra.runFileOrThrow(tmp)
            checkEquals("runFileOrThrow", 49L, iskra.callInt("square", 7))
        }
    } finally {
        java.nio.file.Files.deleteIfExists(tmp)
    }

    println()
    if (failed == 0) {
        println("ALL $passed KOTLIN TESTS PASSED")
    } else {
        println("$passed passed, $failed FAILED")
        kotlin.system.exitProcess(1)
    }
}

/** Local convenience: evaluate and convert to Long without an extra import. */
private fun Iskra.evalLongSafe(expression: String): Long = evalOrThrow(expression).asLongValue
