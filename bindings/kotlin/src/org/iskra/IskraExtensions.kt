package org.iskra

import java.nio.file.Files
import java.nio.file.Path

/* ----------------------------------------------------------- file helpers */

/** Read and run an Iskra file; returns the interpreter status code. */
fun Iskra.runFile(path: Path, name: String = path.toString()): Int =
    run(Files.readString(path), name)

/** Read and run an Iskra file, throwing [IskraException] on failure. */
fun Iskra.runFileOrThrow(path: Path, name: String = path.toString()): Iskra {
    if (runFile(path, name) != 0) {
        throw IskraException(lastError.ifEmpty { "cannot run $path" })
    }
    return this
}

/** Evaluate text from a file. */
fun Iskra.evalFile(path: Path): Any? = eval(Files.readString(path))

/* ------------------------------------------------------- callable helpers */

/** Wrap a global Iskra function as a Kotlin lambda taking a list of arguments. */
fun Iskra.function(name: String): (List<Any?>) -> Any? = { args ->
    call(name, *args.toTypedArray())
}

/** Wrap a global Iskra function as a Kotlin lambda that throws on error. */
fun Iskra.checkedFunction(name: String): (List<Any?>) -> Any? = { args ->
    callOrThrow(name, *args.toTypedArray())
}

/** Set several globals in one call. */
fun Iskra.setAll(values: Map<String, Any?>) {
    for ((key, value) in values) set(key, value)
}

/** Read several globals; missing names become `null`. */
fun Iskra.getAll(vararg names: String): List<Any?> = names.map { get(it) }

/* ------------------------------------------------------- typed invocation */

/** Call a function and convert the result to [Long]. */
fun Iskra.callInt(name: String, vararg args: Any?): Long = callOrThrow(name, *args).asLongValue

/** Call a function and convert the result to [Double]. */
fun Iskra.callDouble(name: String, vararg args: Any?): Double =
    callOrThrow(name, *args).asDoubleValue

/** Call a function and convert the result to [String]. */
fun Iskra.callString(name: String, vararg args: Any?): String =
    (callOrThrow(name, *args) as? String)
        ?: throw IskraException("$name did not return a string")

/** Call a function and convert the result to a list wrapper. */
fun Iskra.callList(name: String, vararg args: Any?): IskraList =
    callOrThrow(name, *args).asIskraList()

/** Call a function and convert the result to a map wrapper. */
fun Iskra.callMap(name: String, vararg args: Any?): IskraMap =
    callOrThrow(name, *args).asIskraMap()

/** Eval and convert to [Long]. */
fun Iskra.evalInt(expression: String): Long = evalOrThrow(expression).asLongValue

/** Eval and convert to [Double]. */
fun Iskra.evalDouble(expression: String): Double = evalOrThrow(expression).asDoubleValue

/** Eval and convert to [String]. */
fun Iskra.evalString(expression: String): String =
    (evalOrThrow(expression) as? String) ?: throw IskraException("not a string: $expression")

/** Eval and convert to a list wrapper. */
fun Iskra.evalList(expression: String): IskraList = evalOrThrow(expression).asIskraList()

/** Eval and convert to a map wrapper. */
fun Iskra.evalMap(expression: String): IskraMap = evalOrThrow(expression).asIskraMap()

/* ------------------------------------------------------------- predicates */

/** Truthiness with the same rules as Iskra (`nil` and `false` are falsy). */
fun Any?.isTruthy(): Boolean = when (this) {
    null -> false
    is Boolean -> this
    else -> true
}

/** Shortcut for `iskra.eval("len(x)")` on a converted value. */
fun Iskra.lengthOf(value: Any?): Long = callOrThrow("len", value).asLongValue
