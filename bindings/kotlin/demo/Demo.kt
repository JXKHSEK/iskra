import org.iskra.Iskra
import org.iskra.asItems
import org.iskra.asLongValue
import org.iskra.asText

/**
 * Kotlin smoke test for the Iskra bindings.
 *
 * Build the native library first:
 *   powershell -ExecutionPolicy Bypass -File tools\build_jvm.ps1
 *
 * Then compile and run this demo:
 *   kotlinc -include-runtime -d build\kotlin\demo.jar `
 *       bindings\kotlin\src\org\iskra\Iskra.kt `
 *       bindings\kotlin\src\org\iskra\IskraNative.kt `
 *       bindings\kotlin\demo\Demo.kt
 *   java -Djava.library.path=dist -cp build\kotlin\demo.jar DemoKt
 */
fun main() {
    Iskra().use { iskra ->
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
            """.trimIndent(),
            "kotlin_demo.isk"
        )

        println("fib(20) = " + iskra.call("fib", 20))
        println(iskra.call("greet", "Kotlin"))
        println("eval 6 * 7 = " + iskra.evalOrThrow("6 * 7"))
        println("f-string = " + iskra.evalOrThrow("f\"2 + 2 = {2 + 2}\""))

        iskra.set("name", "Kotlin")
        println(iskra.evalOrThrow("\"Hello, \" + name").asText)

        iskra.set("xs", listOf(3, 1, 2))
        println("kotlin list -> iskra: " + iskra.eval("xs"))
        println("sum(xs) = " + iskra.evalOrThrow("sum(xs)").asLongValue)

        iskra.set("m", linkedMapOf("a" to 1L, "b" to 2L))
        println("kotlin map -> iskra: " + iskra.eval("m"))
        println("m[\"b\"] = " + iskra.evalOrThrow("m[\"b\"]"))

        println("iskra map -> kotlin: " + iskra.eval("pair(1, 2)"))
        println("items: " + iskra.eval("[1, 2, 3]").asItems)

        if (iskra.loadPlugin("plugins/cpp_std.dll")) {
            println("cpp.upper = " + iskra.call("cpp.upper", "iskra"))
            println("cpp.primes = " + iskra.call("cpp.primes", 20))
        } else {
            println("cpp_std plugin not loaded: " + iskra.lastError)
        }

        iskra.eval("undefined_variable + 1")
        println("expected error: " + iskra.lastError)

        println("kotlin bindings OK")
    }
}
