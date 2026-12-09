// Embedding Iskra into a C++ program.
//
// Build (from the project root):
//   powershell -ExecutionPolicy Bypass -File tools\build_cpp.ps1
// Run:
//   dist\cpp_embed.exe
//
// This example shows: running a script, calling Iskra functions with
// arguments, reading and writing globals, passing C++ values, registering
// a native C++ function and loading the cpp_std plugin.

#include "iskra.hpp"

#include <iostream>
#include <string>

static bool cpp_double(::VM* raw, int argc, ::Value* args, ::Value* out) {
    if (argc != 1 || args[0].type != VAL_INT) {
        return isk_vm_runtime_error(raw, "cpp_double() expects one integer");
    }
    *out = iskra::detail::make_int(args[0].as.integer * 2);
    return true;
}

int main(int argc, char** argv) {
    iskra::VM vm;
    vm.defineNative("cpp_double", cpp_double, 1);

    const char* script =
        "fn fib(n):\n"
        "    if n < 2:\n"
        "        return n\n"
        "    return fib(n - 1) + fib(n - 2)\n"
        "\n"
        "fn greet(name):\n"
        "    return f\"Hello, {name}!\"\n"
        "\n"
        "let base = 40\n";

    if (!vm.run(script, "embed.isk")) {
        std::cerr << "script error: " << vm.lastError() << "\n";
        return 1;
    }

    std::cout << "fib(20): "
              << vm.call("fib", { iskra::Value::integer(&vm, 20) }).asInt() << "\n";
    std::cout << vm.call("greet", { iskra::Value::string(&vm, "C++") }).asString() << "\n";
    std::cout << "eval base + 2: " << vm.eval("base + 2").asInt() << "\n";

    vm.set("answer", 42);
    std::cout << "global answer: " << vm.eval("answer").asInt() << "\n";

    iskra::Value xs = iskra::Value::list(&vm, {
        iskra::Value::integer(&vm, 3),
        iskra::Value::integer(&vm, 1),
        iskra::Value::integer(&vm, 2),
    });
    vm.set("xs", xs);
    std::cout << "sum(xs): " << vm.eval("sum(xs)").asInt() << "\n";

    std::cout << "native cpp_double(21): "
              << vm.call("cpp_double", { iskra::Value::integer(&vm, 21) }).asInt() << "\n";

    std::string plugin = argc > 1 ? argv[1] : "plugins/cpp_std.dll";
    if (vm.loadPlugin(plugin)) {
        std::cout << "cpp.upper: "
                  << vm.call("cpp.upper", { iskra::Value::string(&vm, "iskra") }).asString()
                  << "\n";
        std::cout << "cpp.sort: "
                  << vm.call("cpp.sort", { iskra::Value::list(&vm, {
                         iskra::Value::integer(&vm, 3),
                         iskra::Value::integer(&vm, 1),
                         iskra::Value::integer(&vm, 2),
                     }) }).repr()
                  << "\n";
    } else {
        std::cout << "plugin not loaded (build plugins/cpp_std.dll)\n";
    }

    std::cout << "cpp embed OK\n";
    return 0;
}
