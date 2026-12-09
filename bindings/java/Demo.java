import org.iskra.Iskra;

import java.util.ArrayList;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;

/** Java/JVM smoke test for the Kotlin bindings' native layer. */
public final class Demo {
    public static void main(String[] args) {
        try (Iskra iskra = new Iskra()) {
            String script =
                "fn fib(n):\n" +
                "    if n < 2:\n" +
                "        return n\n" +
                "    return fib(n - 1) + fib(n - 2)\n" +
                "\n" +
                "fn greet(name):\n" +
                "    return f\"Hello, {name}!\"\n";
            if (iskra.run(script, "demo.isk") != 0) {
                throw new IllegalStateException(iskra.lastError());
            }

            System.out.println("fib(20) = " + iskra.call("fib", 20L));
            System.out.println(iskra.call("greet", "Kotlin"));
            System.out.println("eval 6 * 7 = " + iskra.eval("6 * 7"));
            System.out.println("eval f-string = " + iskra.eval("f\"2 + 2 = {2 + 2}\""));

            iskra.set("name", "JVM");
            System.out.println("global: " + iskra.eval("\"Hello, \" + name"));

            List<Object> xs = new ArrayList<>();
            xs.add(3L);
            xs.add(1L);
            xs.add(2L);
            iskra.set("xs", xs);
            System.out.println("java list -> iskra: " + iskra.eval("xs"));
            System.out.println("sum(xs) = " + iskra.eval("sum(xs)"));

            Map<Object, Object> map = new LinkedHashMap<>();
            map.put("a", 1L);
            map.put("b", 2L);
            iskra.set("m", map);
            System.out.println("java map -> iskra: " + iskra.eval("m"));
            System.out.println("m[\"b\"] = " + iskra.eval("m[\"b\"]"));
            System.out.println("iskra map -> java: " + iskra.eval("{\"x\": 1, \"y\": [2, 3]}"));

            if (iskra.loadPlugin("plugins/cpp_std.dll")) {
                System.out.println("cpp.upper = " + iskra.call("cpp.upper", "iskra"));
                System.out.println("cpp.primes = " + iskra.call("cpp.primes", 20L));
            } else {
                System.out.println("cpp_std plugin not loaded: " + iskra.lastError());
            }

            iskra.eval("undefined_variable + 1");
            System.out.println("expected error: " + iskra.lastError());

            System.out.println("jvm bindings OK");
        }
    }
}
