package org.iskra;

/**
 * Small Java wrapper around the embedded Iskra interpreter.
 *
 * <pre>
 * try (Iskra iskra = new Iskra()) {
 *     iskra.run("fn add(a, b): return a + b");
 *     System.out.println(iskra.call("add", 2L, 3L));
 * }
 * </pre>
 */
public final class Iskra implements AutoCloseable {
    private long handle;

    public Iskra() {
        handle = IskraNative.create();
        if (handle == 0) throw new IllegalStateException("cannot allocate the Iskra VM");
    }

    public int run(String source) {
        return run(source, "<java>");
    }

    public int run(String source, String name) {
        return IskraNative.run(handle, source, name);
    }

    public Object eval(String expression) {
        return IskraNative.eval(handle, expression);
    }

    public Object get(String name) {
        return IskraNative.get(handle, name);
    }

    public void set(String name, Object value) {
        IskraNative.set(handle, name, value);
    }

    public Object call(String name, Object... args) {
        return IskraNative.call(handle, name, args == null ? new Object[0] : args);
    }

    public boolean loadPlugin(String path) {
        return IskraNative.loadPlugin(handle, path);
    }

    public String lastError() {
        return handle == 0 ? "" : IskraNative.lastError(handle);
    }

    @Override
    public void close() {
        if (handle != 0) {
            IskraNative.destroy(handle);
            handle = 0;
        }
    }
}
