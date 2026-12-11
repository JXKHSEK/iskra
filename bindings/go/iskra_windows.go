//go:build windows

// Package iskra embeds the Iskra interpreter in Go programs.
//
// It talks to the flat C ABI exported by iskra_core.dll (see src/api.c), so no
// cgo and no C compiler are needed: plain `go build` is enough.
//
//	vm, err := iskra.New()
//	if err != nil { log.Fatal(err) }
//	defer vm.Close()
//	if err := vm.Run(`fn double(x): return x * 2`, "main.isk"); err != nil { log.Fatal(err) }
//	out, err := vm.CallInt("double", 21) // 42
package iskra

import (
	"errors"
	"fmt"
	"math"
	"os"
	"runtime"
	"strconv"
	"strings"
	"sync"
	"syscall"
	"unsafe"
)

// Version is the Go bindings version.
const Version = "1.0.0"

// RuntimeError is returned when Iskra reports a runtime, syntax or type error.
type RuntimeError struct {
	Message string
}

func (e *RuntimeError) Error() string { return e.Message }

// Library wraps iskra_core.dll and its exported entry points.
type Library struct {
	DLL *syscall.DLL

	newProc    *syscall.Proc
	freeProc   *syscall.Proc
	runProc    *syscall.Proc
	checkProc  *syscall.Proc
	errorProc  *syscall.Proc
	evalProc   *syscall.Proc
	freeString *syscall.Proc
	gcProc     *syscall.Proc
}

// Open loads an iskra core library from an explicit path.
func Open(path string) (*Library, error) {
	dll, err := syscall.LoadDLL(path)
	if err != nil {
		return nil, fmt.Errorf("iskra: cannot load %s: %w", path, err)
	}
	lib := &Library{DLL: dll}
	table := []struct {
		name string
		dest **syscall.Proc
	}{
		{"isk_host_new", &lib.newProc},
		{"isk_host_free", &lib.freeProc},
		{"isk_host_run", &lib.runProc},
		{"isk_host_check", &lib.checkProc},
		{"isk_host_error", &lib.errorProc},
		{"isk_host_eval", &lib.evalProc},
		{"isk_host_free_string", &lib.freeString},
		{"isk_host_gc", &lib.gcProc},
	}
	for _, item := range table {
		proc, findErr := dll.FindProc(item.name)
		if findErr != nil {
			dll.Release()
			return nil, fmt.Errorf("iskra: %s is missing from %s: %w", item.name, path, findErr)
		}
		*item.dest = proc
	}
	return lib, nil
}

// Close releases the DLL. Existing VMs must be closed first.
func (l *Library) Close() error {
	if l == nil || l.DLL == nil {
		return nil
	}
	err := l.DLL.Release()
	l.DLL = nil
	return err
}

var (
	defaultMu  sync.Mutex
	defaultLib *Library
	defaultErr error
)

// Default opens iskra_core.dll using the normal Windows search order and caches it.
func Default() (*Library, error) {
	defaultMu.Lock()
	defer defaultMu.Unlock()
	if defaultLib == nil && defaultErr == nil {
		defaultLib, defaultErr = Open("iskra_core.dll")
	}
	return defaultLib, defaultErr
}

// VM is one isolated Iskra interpreter instance.
type VM struct {
	lib    *Library
	handle uintptr
}

// New creates a VM using the default iskra_core.dll.
func New() (*VM, error) {
	lib, err := Default()
	if err != nil {
		return nil, err
	}
	return lib.New()
}

// New creates a VM from this library.
func (l *Library) New() (*VM, error) {
	r, _, callErr := l.newProc.Call()
	if r == 0 {
		if callErr == nil || callErr == syscall.Errno(0) {
			callErr = errors.New("out of memory")
		}
		return nil, fmt.Errorf("iskra: cannot create VM: %w", callErr)
	}
	return &VM{lib: l, handle: r}, nil
}

// Close frees the VM. The VM must not be used afterwards.
func (v *VM) Close() {
	if v == nil || v.handle == 0 {
		return
	}
	v.lib.freeProc.Call(v.handle)
	v.handle = 0
}

func (v *VM) lastError() error {
	ptr, _, _ := v.lib.errorProc.Call(v.handle)
	message := cString(ptr)
	if message == "" {
		message = "iskra: unknown error"
	}
	return &RuntimeError{Message: message}
}

// Run executes Iskra source code. name is used in error messages and traces.
func (v *VM) Run(source, name string) error {
	if v.handle == 0 {
		return errors.New("iskra: VM is closed")
	}
	code, err := syscall.BytePtrFromString(source)
	if err != nil {
		return err
	}
	label, err := syscall.BytePtrFromString(name)
	if err != nil {
		return err
	}
	r, _, _ := v.lib.runProc.Call(v.handle,
		uintptr(unsafe.Pointer(code)),
		uintptr(unsafe.Pointer(label)))
	runtime.KeepAlive(code)
	runtime.KeepAlive(label)
	if r != 0 {
		return v.lastError()
	}
	return nil
}

// RunFile reads and executes a .isk file.
func (v *VM) RunFile(path string) error {
	data, err := os.ReadFile(path)
	if err != nil {
		return err
	}
	return v.Run(string(data), path)
}

// Check parses and compiles source without executing it.
func (v *VM) Check(source, name string) error {
	if v.handle == 0 {
		return errors.New("iskra: VM is closed")
	}
	code, err := syscall.BytePtrFromString(source)
	if err != nil {
		return err
	}
	label, err := syscall.BytePtrFromString(name)
	if err != nil {
		return err
	}
	r, _, _ := v.lib.checkProc.Call(v.handle,
		uintptr(unsafe.Pointer(code)),
		uintptr(unsafe.Pointer(label)))
	runtime.KeepAlive(code)
	runtime.KeepAlive(label)
	if r != 0 {
		return v.lastError()
	}
	return nil
}

// CheckFile parses and compiles a .isk file without executing it.
func (v *VM) CheckFile(path string) error {
	data, err := os.ReadFile(path)
	if err != nil {
		return err
	}
	return v.Check(string(data), path)
}

// GC forces a garbage collection. Normally the VM collects automatically.
func (v *VM) GC() {
	if v != nil && v.handle != 0 {
		v.lib.gcProc.Call(v.handle)
	}
}

// Eval evaluates one Iskra expression and returns it serialized as Iskra source.
func (v *VM) Eval(expression string) (string, error) {
	if v.handle == 0 {
		return "", errors.New("iskra: VM is closed")
	}
	code, err := syscall.BytePtrFromString(expression)
	if err != nil {
		return "", err
	}
	r, _, _ := v.lib.evalProc.Call(v.handle, uintptr(unsafe.Pointer(code)))
	runtime.KeepAlive(code)
	if r == 0 {
		return "", v.lastError()
	}
	// cString points into memory owned by the DLL, so copy before freeing it.
	text := strings.Clone(cString(r))
	v.lib.freeString.Call(r)
	return text, nil
}

// Call invokes a global Iskra function with Go arguments.
func (v *VM) Call(name string, args ...any) (string, error) {
	parts := make([]string, len(args))
	for i, arg := range args {
		literal, err := Literal(arg)
		if err != nil {
			return "", fmt.Errorf("iskra: argument %d: %w", i+1, err)
		}
		parts[i] = literal
	}
	return v.Eval(name + "(" + strings.Join(parts, ", ") + ")")
}

// CallInt invokes an Iskra function and returns an integer.
func (v *VM) CallInt(name string, args ...any) (int64, error) {
	text, err := v.Call(name, args...)
	if err != nil {
		return 0, err
	}
	return strconv.ParseInt(strings.TrimSpace(text), 10, 64)
}

// CallFloat invokes an Iskra function and returns a float.
func (v *VM) CallFloat(name string, args ...any) (float64, error) {
	text, err := v.Call(name, args...)
	if err != nil {
		return 0, err
	}
	return strconv.ParseFloat(strings.TrimSpace(text), 64)
}

// CallString invokes an Iskra function and decodes a string result.
func (v *VM) CallString(name string, args ...any) (string, error) {
	text, err := v.Call(name, args...)
	if err != nil {
		return "", err
	}
	return Unquote(text)
}

// Set assigns a Go value to an Iskra global.
func (v *VM) Set(name string, value any) error {
	literal, err := Literal(value)
	if err != nil {
		return err
	}
	return v.Run("let "+name+" = "+literal, "<set>")
}

// Get reads a global as serialized Iskra source.
func (v *VM) Get(name string) (string, error) {
	return v.Eval(name)
}

// EvalInt evaluates an expression and returns an integer.
func (v *VM) EvalInt(expression string) (int64, error) {
	text, err := v.Eval(expression)
	if err != nil {
		return 0, err
	}
	return strconv.ParseInt(strings.TrimSpace(text), 10, 64)
}

// EvalFloat evaluates an expression and returns a float.
func (v *VM) EvalFloat(expression string) (float64, error) {
	text, err := v.Eval(expression)
	if err != nil {
		return 0, err
	}
	return strconv.ParseFloat(strings.TrimSpace(text), 64)
}

// EvalString evaluates an expression and decodes a string result.
func (v *VM) EvalString(expression string) (string, error) {
	text, err := v.Eval(expression)
	if err != nil {
		return "", err
	}
	return Unquote(text)
}

// EvalBool evaluates an expression and returns a bool.
func (v *VM) EvalBool(expression string) (bool, error) {
	text, err := v.Eval(expression)
	if err != nil {
		return false, err
	}
	switch strings.TrimSpace(text) {
	case "true":
		return true, nil
	case "false":
		return false, nil
	}
	return false, fmt.Errorf("iskra: %q is not a bool", text)
}

func cString(ptr uintptr) string {
	if ptr == 0 {
		return ""
	}
	start := *(*unsafe.Pointer)(unsafe.Pointer(&ptr))
	length := 0
	for *(*byte)(unsafe.Add(start, length)) != 0 {
		length++
	}
	return unsafe.String((*byte)(start), length)
}

// Unquote decodes a serialized Iskra string literal.
func Unquote(literal string) (string, error) {
	literal = strings.TrimSpace(literal)
	if literal == "nil" {
		return "", nil
	}
	return strconv.Unquote(literal)
}

// Literal converts a Go value to an Iskra source literal.
func Literal(value any) (string, error) {
	switch v := value.(type) {
	case nil:
		return "nil", nil
	case bool:
		if v {
			return "true", nil
		}
		return "false", nil
	case string:
		return quote(v), nil
	case int:
		return strconv.FormatInt(int64(v), 10), nil
	case int8:
		return strconv.FormatInt(int64(v), 10), nil
	case int16:
		return strconv.FormatInt(int64(v), 10), nil
	case int32:
		return strconv.FormatInt(int64(v), 10), nil
	case int64:
		return strconv.FormatInt(v, 10), nil
	case uint:
		return strconv.FormatUint(uint64(v), 10), nil
	case uint8:
		return strconv.FormatUint(uint64(v), 10), nil
	case uint16:
		return strconv.FormatUint(uint64(v), 10), nil
	case uint32:
		return strconv.FormatUint(uint64(v), 10), nil
	case uint64:
		return strconv.FormatUint(v, 10), nil
	case float32:
		return floatLiteral(float64(v)), nil
	case float64:
		return floatLiteral(v), nil
	case []any:
		parts := make([]string, len(v))
		for i, item := range v {
			literal, err := Literal(item)
			if err != nil {
				return "", err
			}
			parts[i] = literal
		}
		return "[" + strings.Join(parts, ", ") + "]", nil
	case []string:
		parts := make([]string, len(v))
		for i, item := range v {
			parts[i] = quote(item)
		}
		return "[" + strings.Join(parts, ", ") + "]", nil
	case []int:
		parts := make([]string, len(v))
		for i, item := range v {
			parts[i] = strconv.Itoa(item)
		}
		return "[" + strings.Join(parts, ", ") + "]", nil
	case []int64:
		parts := make([]string, len(v))
		for i, item := range v {
			parts[i] = strconv.FormatInt(item, 10)
		}
		return "[" + strings.Join(parts, ", ") + "]", nil
	case []float64:
		parts := make([]string, len(v))
		for i, item := range v {
			parts[i] = floatLiteral(item)
		}
		return "[" + strings.Join(parts, ", ") + "]", nil
	case map[string]any:
		parts := make([]string, 0, len(v))
		for key, item := range v {
			literal, err := Literal(item)
			if err != nil {
				return "", err
			}
			parts = append(parts, quote(key)+": "+literal)
		}
		return "{" + strings.Join(parts, ", ") + "}", nil
	default:
		return "", fmt.Errorf("unsupported Go value of type %T", value)
	}
}

func floatLiteral(value float64) string {
	if math.IsNaN(value) || math.IsInf(value, 0) {
		return "0.0"
	}
	text := strconv.FormatFloat(value, 'g', -1, 64)
	if !strings.ContainsAny(text, ".eE") {
		text += ".0"
	}
	return text
}

func quote(text string) string {
	var b strings.Builder
	b.WriteByte('"')
	for i := 0; i < len(text); i++ {
		c := text[i]
		switch c {
		case '"':
			b.WriteString(`\"`)
		case '\\':
			b.WriteString(`\\`)
		case '\n':
			b.WriteString(`\n`)
		case '\r':
			b.WriteString(`\r`)
		case '\t':
			b.WriteString(`\t`)
		default:
			if c < 0x20 || c == 0x7f {
				fmt.Fprintf(&b, `\x%02x`, c)
			} else {
				b.WriteByte(c)
			}
		}
	}
	b.WriteByte('"')
	return b.String()
}
