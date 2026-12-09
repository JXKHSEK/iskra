package org.iskra

/**
 * Low-level JNI entry points. The native library is `iskra_jvm`
 * (`iskra_jvm.dll` on Windows, `libiskra_jvm.so` on Linux/Android).
 */
internal object IskraNative {
    init {
        System.loadLibrary("iskra_jvm")
    }

    external fun create(): Long
    external fun destroy(handle: Long)
    external fun run(handle: Long, source: String, name: String): Int
    external fun eval(handle: Long, expression: String): Any?
    external fun get(handle: Long, name: String): Any?
    external fun set(handle: Long, name: String, value: Any?)
    external fun call(handle: Long, name: String, args: Array<Any?>): Any?
    external fun lastError(handle: Long): String
    external fun loadPlugin(handle: Long, path: String): Boolean
}
