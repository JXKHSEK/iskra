package org.iskra

/**
 * Result of an embedded Iskra operation that may fail.
 *
 * ```kotlin
 * when (val r = iskra.tryCall("divide", 10, 0)) {
 *     is IskraResult.Ok  -> println(r.value)
 *     is IskraResult.Err -> println("error: ${r.message}")
 * }
 * ```
 *
 * [isErr] never throws; use [getOrThrow] when an exception is more convenient.
 */
sealed class IskraResult<out T> {
    /** Successful value. */
    data class Ok<out T>(val value: T) : IskraResult<T>()

    /** Failed operation with the interpreter error text. */
    data class Err(val message: String) : IskraResult<Nothing>()

    val isOk: Boolean get() = this is Ok
    val isErr: Boolean get() = this is Err

    /** Value or `null` on error. */
    fun getOrNull(): T? = (this as? Ok)?.value

    /** Value or [default] on error. */
    fun getOrDefault(default: @UnsafeVariance T): T = getOrNull() ?: default

    /** Value, or throw [IskraException] with the stored message. */
    fun getOrThrow(): T = when (this) {
        is Ok -> value
        is Err -> throw IskraException(message)
    }

    /** Transform a successful value, keeping an error unchanged. */
    fun <R> map(transform: (T) -> R): IskraResult<R> = when (this) {
        is Ok -> Ok(transform(value))
        is Err -> this
    }

    /** Chain another fallible operation. */
    fun <R> flatMap(transform: (T) -> IskraResult<R>): IskraResult<R> = when (this) {
        is Ok -> transform(value)
        is Err -> this
    }

    /** Run [action] only on success. */
    fun onOk(action: (T) -> Unit): IskraResult<T> {
        if (this is Ok) action(value)
        return this
    }

    /** Run [action] only on failure. */
    fun onErr(action: (String) -> Unit): IskraResult<T> {
        if (this is Err) action(message)
        return this
    }

    companion object {
        /** Wrap a value produced by a block that throws [IskraException]. */
        inline fun <T> catching(block: () -> T): IskraResult<T> =
            try {
                Ok(block())
            } catch (e: IskraException) {
                Err(e.message ?: "Iskra error")
            }
    }
}

/** Run a fallible block and capture an [IskraException] as [IskraResult.Err]. */
inline fun <T> iskraCatching(block: () -> T): IskraResult<T> =
    try {
        IskraResult.Ok(block())
    } catch (e: IskraException) {
        IskraResult.Err(e.message ?: "Iskra error")
    }

/* --------------------------------------------------- result-returning API */

/** Execute a script and capture the result instead of throwing. */
fun Iskra.tryRun(source: String, name: String = "<kotlin>"): IskraResult<Unit> =
    iskraCatching {
        if (run(source, name) != 0) {
            throw IskraException(lastError.ifEmpty { "Iskra script failed" })
        }
    }

/** Evaluate an expression and capture the result instead of throwing. */
fun Iskra.tryEval(expression: String): IskraResult<Any?> =
    iskraCatching {
        val value = eval(expression)
        val error = lastError
        if (error.isNotEmpty()) throw IskraException(error)
        value
    }

/** Call a global function and capture the result instead of throwing. */
fun Iskra.tryCall(name: String, vararg args: Any?): IskraResult<Any?> =
    iskraCatching {
        val value = call(name, *args)
        val error = lastError
        if (error.isNotEmpty()) throw IskraException(error)
        value
    }

/** Read a global and capture the result instead of returning `null` blindly. */
fun Iskra.tryGet(name: String): IskraResult<Any?> =
    iskraCatching {
        val value = get(name)
        val error = lastError
        if (error.isNotEmpty()) throw IskraException(error)
        value
    }
