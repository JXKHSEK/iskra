package org.iskra

/**
 * Small DSL for building Iskra source code from Kotlin.
 *
 * ```kotlin
 * val source = iskraScript {
 *     let("x", 10)
 *     function("double", "n") {
 *         line("return n * 2")
 *     }
 *     line("print(double(x))")
 * }
 * iskra.runOrThrow(source)
 * ```
 *
 * The builder does not parse Iskra: it only assembles text with consistent
 * indentation, so anything valid in Iskra is valid here.
 */
@DslMarker
annotation class IskraScriptDsl

@IskraScriptDsl
class IskraScriptBuilder internal constructor() {
    private val out = StringBuilder()
    private var indent = 0

    /** Append one raw line at the current indentation. Blank lines stay blank. */
    fun line(text: String = ""): IskraScriptBuilder {
        if (text.isEmpty()) {
            out.append('\n')
        } else {
            repeat(indent) { out.append("    ") }
            out.append(text).append('\n')
        }
        return this
    }

    /** Append several raw lines. */
    fun lines(vararg text: String): IskraScriptBuilder {
        text.forEach { line(it) }
        return this
    }

    /** Append an indented block. */
    fun block(body: IskraScriptBuilder.() -> Unit): IskraScriptBuilder {
        indent++
        body()
        indent--
        return this
    }

    /** `let name = value` with a Kotlin literal. */
    fun let(name: String, value: Any?): IskraScriptBuilder =
        line("let $name = ${literal(value)}")

    /** `name = value` with a Kotlin literal. */
    fun assign(name: String, value: Any?): IskraScriptBuilder =
        line("$name = ${literal(value)}")

    /** `fn name(params):` followed by a block. */
    fun function(name: String, params: String = "", body: IskraScriptBuilder.() -> Unit): IskraScriptBuilder {
        line("fn $name($params):")
        return block(body)
    }

    /** `if cond:` followed by a block. */
    fun `if`(condition: String, body: IskraScriptBuilder.() -> Unit): IskraScriptBuilder {
        line("if $condition:")
        return block(body)
    }

    /** `while cond:` followed by a block. */
    fun `while`(condition: String, body: IskraScriptBuilder.() -> Unit): IskraScriptBuilder {
        line("while $condition:")
        return block(body)
    }

    /** `for name in iterable:` followed by a block. */
    fun `for`(name: String, iterable: String, body: IskraScriptBuilder.() -> Unit): IskraScriptBuilder {
        line("for $name in $iterable:")
        return block(body)
    }

    /** `print(...)`. */
    fun print(expression: String): IskraScriptBuilder = line("print($expression)")

    /** `return ...`. */
    fun `return`(expression: String? = null): IskraScriptBuilder =
        line(if (expression == null) "return" else "return $expression")

    fun build(): String = out.toString()

    companion object {
        /** Convert a Kotlin value to an Iskra literal. */
        fun literal(value: Any?): String = when (value) {
            null -> "nil"
            is Boolean -> if (value) "true" else "false"
            is Int, is Long, is Short, is Byte -> value.toString()
            is Float, is Double -> value.toString()
            is String -> quote(value)
            is List<*> -> value.joinToString(prefix = "[", postfix = "]") { literal(it) }
            is Map<*, *> -> value.entries.joinToString(prefix = "{", postfix = "}") {
                "${quote(it.key.toString())}: ${literal(it.value)}"
            }
            else -> quote(value.toString())
        }

        private fun quote(text: String): String {
            val sb = StringBuilder("\"")
            for (ch in text) {
                when (ch) {
                    '\\' -> sb.append("\\\\")
                    '"' -> sb.append("\\\"")
                    '\n' -> sb.append("\\n")
                    '\t' -> sb.append("\\t")
                    '\r' -> sb.append("\\r")
                    else -> sb.append(ch)
                }
            }
            return sb.append('"').toString()
        }
    }
}

/** Build Iskra source with the Kotlin DSL. */
fun iskraScript(body: IskraScriptBuilder.() -> Unit): String =
    IskraScriptBuilder().apply(body).build()
