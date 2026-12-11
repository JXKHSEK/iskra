package iskra

import (
	"path/filepath"
	"strings"
	"testing"
)

func newTestVM(t *testing.T) *VM {
	t.Helper()
	vm, err := New()
	if err != nil {
		t.Fatalf("New: %v", err)
	}
	t.Cleanup(vm.Close)
	return vm
}

func TestEvalAndRun(t *testing.T) {
	vm := newTestVM(t)
	if err := vm.Run("let base = 40", "test.isk"); err != nil {
		t.Fatalf("Run: %v", err)
	}
	got, err := vm.EvalInt("base + 2")
	if err != nil {
		t.Fatalf("EvalInt: %v", err)
	}
	if got != 42 {
		t.Fatalf("base + 2 = %d, want 42", got)
	}
}

func TestFunctions(t *testing.T) {
	vm := newTestVM(t)
	source := `
fn fib(n):
    if n < 2:
        return n
    return fib(n - 1) + fib(n - 2)

fn greet(name):
    return "Hello, " + name + "!"
`
	if err := vm.Run(source, "functions.isk"); err != nil {
		t.Fatalf("Run: %v", err)
	}
	fib, err := vm.CallInt("fib", 20)
	if err != nil {
		t.Fatalf("CallInt: %v", err)
	}
	if fib != 6765 {
		t.Fatalf("fib(20) = %d, want 6765", fib)
	}
	greeting, err := vm.CallString("greet", "Go")
	if err != nil {
		t.Fatalf("CallString: %v", err)
	}
	if greeting != "Hello, Go!" {
		t.Fatalf("greet = %q", greeting)
	}
}

func TestGlobalsAndCollections(t *testing.T) {
	vm := newTestVM(t)
	if err := vm.Set("answer", 42); err != nil {
		t.Fatalf("Set: %v", err)
	}
	if err := vm.Set("names", []string{"iskra", "go"}); err != nil {
		t.Fatalf("Set list: %v", err)
	}
	text, err := vm.Eval("names[0]")
	if err != nil {
		t.Fatalf("Eval: %v", err)
	}
	if text != `"iskra"` {
		t.Fatalf("names[0] = %s", text)
	}
	joined, err := vm.EvalString(`join(names, "+")`)
	if err != nil {
		t.Fatalf("join: %v", err)
	}
	if joined != "iskra+go" {
		t.Fatalf("join = %q", joined)
	}
}

func TestRuntimeError(t *testing.T) {
	vm := newTestVM(t)
	err := vm.Run("print(1 / 0)", "error.isk")
	if err == nil {
		t.Fatal("expected a runtime error")
	}
	var runtimeErr *RuntimeError
	if !errorAs(err, &runtimeErr) {
		t.Fatalf("error is %T, want *RuntimeError", err)
	}
	if !strings.Contains(runtimeErr.Message, "division by zero") {
		t.Fatalf("message = %q", runtimeErr.Message)
	}
	// The VM must stay usable after a caught-by-host error.
	if _, err := vm.EvalInt("1 + 1"); err != nil {
		t.Fatalf("VM unusable after error: %v", err)
	}
}

func TestCheck(t *testing.T) {
	vm := newTestVM(t)
	if err := vm.Check("fn ok(x): return x * 2", "check.isk"); err != nil {
		t.Fatalf("Check valid source: %v", err)
	}
	if err := vm.Check("fn broken(:", "check.isk"); err == nil {
		t.Fatal("expected a syntax error")
	}
}

func TestRunFile(t *testing.T) {
	vm := newTestVM(t)
	path := filepath.Join("..", "..", "tests", "classes.isk")
	if err := vm.RunFile(path); err != nil {
		t.Fatalf("RunFile(%s): %v", path, err)
	}
}

func TestGoPlugin(t *testing.T) {
	vm := newTestVM(t)
	plugin, err := filepath.Abs(filepath.Join("..", "..", "plugins", "go_std.dll"))
	if err != nil {
		t.Fatal(err)
	}
	plugin = strings.ReplaceAll(plugin, `\`, `\\`)
	script := `let loaded = load_plugin("` + plugin + `")
assert(loaded == 0)
let hashed = go.sha256("iskra")`
	if err := vm.Run(script, "plugin.isk"); err != nil {
		t.Fatalf("Run: %v", err)
	}
	hashed, err := vm.EvalString("hashed")
	if err != nil {
		t.Fatalf("EvalString: %v", err)
	}
	if len(hashed) != 64 {
		t.Fatalf("sha256 length = %d", len(hashed))
	}
	upper, err := vm.EvalString(`go.upper("iskra")`)
	if err != nil {
		t.Fatalf("go.upper: %v", err)
	}
	if upper != "ISKRA" {
		t.Fatalf("go.upper = %q", upper)
	}
}

func TestLiteral(t *testing.T) {
	cases := []struct {
		value any
		want  string
	}{
		{nil, "nil"},
		{true, "true"},
		{42, "42"},
		{3.5, "3.5"},
		{2.0, "2.0"},
		{"a\nb", `"a\nb"`},
		{[]int{3, 1}, "[3, 1]"},
		{map[string]any{"a": 1}, `{"a": 1}`},
	}
	for _, c := range cases {
		got, err := Literal(c.value)
		if err != nil {
			t.Fatalf("Literal(%v): %v", c.value, err)
		}
		if got != c.want {
			t.Fatalf("Literal(%v) = %q, want %q", c.value, got, c.want)
		}
	}
}

// errorAs avoids importing errors just for one assertion.
func errorAs(err error, target **RuntimeError) bool {
	for err != nil {
		if typed, ok := err.(*RuntimeError); ok {
			*target = typed
			return true
		}
		type unwrapper interface{ Unwrap() error }
		u, ok := err.(unwrapper)
		if !ok {
			return false
		}
		err = u.Unwrap()
	}
	return false
}
