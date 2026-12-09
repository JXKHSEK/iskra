package org.iskra;

/** Raw JNI entry points; prefer the {@link Iskra} wrapper. */
public final class IskraNative {
    static {
        System.loadLibrary("iskra_jvm");
    }

    private IskraNative() {}

    public static native long create();
    public static native void destroy(long handle);
    public static native int run(long handle, String source, String name);
    public static native Object eval(long handle, String expression);
    public static native Object get(long handle, String name);
    public static native void set(long handle, String name, Object value);
    public static native Object call(long handle, String name, Object[] args);
    public static native String lastError(long handle);
    public static native boolean loadPlugin(long handle, String path);
}
