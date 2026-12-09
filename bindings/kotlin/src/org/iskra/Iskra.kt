package org.iskra

/** Raised when an embedded Iskra program reports an error. */
class IskraException(message: String) : RuntimeException(message)

/**
 * An embedded Iskra interpreter.
 *
 * ```kotlin
 * Iskra().use { iskra ->
 *     iskra.run("fn add(a, b): return a + b")
 *     println(iskra.call("add", 2, 3))  // 5
 *     println(iskra.eval("\"Hello\".upper()"))
 * }
 * ```
 *
 * Values are converted automatically:
 * `nil -> null`, `bool -> Boolean`, `int -> Long`, `float -> Double`,
 * `string -> String`, `list -> ArrayList`, `map -> LinkedHashMap`.
 */
class Iskra : AutoCloseable {
    private var handle: Long = IskraNative.create()
    private var closed: Boolean = false

    init {
        if (handle == 0L) throw IskraException("cannot allocate the Iskra VM")
    }

    /** Run a script. Returns 0 on success. */
    fun run(source: String, name: String = "<kotlin>"): Int {
        if (closed) throw IskraException("Iskra instance is closed")
        return IskraNative.run(handle, source, name)
    }

    /** Run a script and throw [IskraException] on failure. */
    fun runOrThrow(source: String, name: String = "<kotlin>"): Iskra {
        if (run(source, name) != 0) {
            throw IskraException(lastError.ifEmpty { "Iskra script failed" })
        }
        return this
    }

    /** Evaluate an expression. Returns `null` for nil and on error (see [lastError]). */
    fun eval(expression: String): Any? {
        if (closed) throw IskraException("Iskra instance is closed")
        return IskraNative.eval(handle, expression)
    }

    /** Evaluate an expression and throw [IskraException] on a runtime or syntax error. */
    fun evalOrThrow(expression: String): Any? {
        val value = eval(expression)
        val error = lastError
        if (error.isNotEmpty()) throw IskraException(error)
        return value
    }

    /** Read a global variable. */
    fun get(name: String): Any? = IskraNative.get(handle, name)

    /** Write a global variable. */
    fun set(name: String, value: Any?) = IskraNative.set(handle, name, value)

    /** Call a global function (dotted names such as `cpp.upper` work too). */
    fun call(name: String, vararg args: Any?): Any? =
        IskraNative.call(handle, name, arrayOf(*args))

    /** Call a global function and throw [IskraException] on failure. */
    fun callOrThrow(name: String, vararg args: Any?): Any? {
        val value = call(name, *args)
        val error = lastError
        if (error.isNotEmpty()) throw IskraException(error)
        return value
    }

    /** Load a native plugin (`.dll` / `.so`). */
    fun loadPlugin(path: String): Boolean = IskraNative.loadPlugin(handle, path)

    /** Text of the last error, or an empty string when everything is fine. */
    val lastError: String
        get() = if (closed) "" else IskraNative.lastError(handle)

    override fun close() {
        if (!closed) {
            closed = true
            IskraNative.destroy(handle)
            handle = 0
        }
    }
}

/* --------------------------------------------------------- value helpers */

/** Convert an embedded value to Long (numbers and booleans are accepted). */
val Any?.asLongValue: Long
    get() = when (this) {
        is Long -> this
        is Int -> toLong()
        is Short -> toLong()
        is Byte -> toLong()
        is Double -> toLong()
        is Float -> toLong()
        is Boolean -> if (this) 1L else 0L
        else -> throw IskraException("not a number: $this")
    }

val Any?.asIntValue: Int
    get() = asLongValue.toInt()

val Any?.asDoubleValue: Double
    get() = when (this) {
        is Double -> this
        is Float -> toDouble()
        is Long -> toDouble()
        is Int -> toDouble()
        is Short -> toDouble()
        is Byte -> toDouble()
        else -> throw IskraException("not a number: $this")
    }

/** Convert a value to its Iskra text form. */
val Any?.asText: String
    get() = when (this) {
        null -> "nil"
        is Double -> if (this == this.toLong().toDouble()) "${toLong()}.0" else toString()
        else -> toString()
    }

@Suppress("UNCHECKED_CAST")
val Any?.asItems: List<Any?>
    get() = (this as? List<Any?>) ?: throw IskraException("not a list: $this")

@Suppress("UNCHECKED_CAST")
val Any?.asEntries: Map<Any?, Any?>
    get() = (this as? Map<Any?, Any?>) ?: throw IskraException("not a map: $this")
