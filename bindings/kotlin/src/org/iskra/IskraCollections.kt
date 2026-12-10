package org.iskra

/**
 * Safe, typed wrappers around an Iskra list or map.
 *
 * Values are still converted with the standard JNI mapping, but wrappers make
 * repeated access readable and give helpful errors instead of `null`s.
 */
@JvmInline
value class IskraList(private val raw: List<Any?>) {
    val size: Int get() = raw.size
    val isEmpty: Boolean get() = raw.isEmpty()

    operator fun get(index: Int): Any? = raw[index]

    fun int(index: Int): Long = raw[index].asLongValue
    fun double(index: Int): Double = raw[index].asDoubleValue
    fun string(index: Int): String = raw[index] as? String
        ?: throw IskraException("element $index is not a string: ${raw[index]}")

    fun list(index: Int): IskraList = IskraList(raw[index].asItems)
    fun map(index: Int): IskraMap = IskraMap(raw[index].asEntries)

    fun asList(): List<Any?> = raw
    override fun toString(): String = raw.toString()
}

@JvmInline
value class IskraMap(private val raw: Map<Any?, Any?>) {
    val size: Int get() = raw.size
    val isEmpty: Boolean get() = raw.isEmpty()

    operator fun get(key: Any?): Any? = raw[key]
    fun getOrNull(key: Any?): Any? = raw[key]
    fun contains(key: Any?): Boolean = raw.containsKey(key)

    fun int(key: Any?): Long = raw[key].asLongValue
    fun double(key: Any?): Double = raw[key].asDoubleValue
    fun string(key: Any?): String = raw[key] as? String
        ?: throw IskraException("value at $key is not a string: ${raw[key]}")
    fun list(key: Any?): IskraList = IskraList(raw[key].asItems)
    fun map(key: Any?): IskraMap = IskraMap(raw[key].asEntries)

    fun asMap(): Map<Any?, Any?> = raw
    override fun toString(): String = raw.toString()
}

/** Treat a converted value as an [IskraList]. */
fun Any?.asIskraList(): IskraList = IskraList(asItems)

/** Treat a converted value as an [IskraMap]. */
fun Any?.asIskraMap(): IskraMap = IskraMap(asEntries)
