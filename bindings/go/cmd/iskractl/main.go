// iskractl is the Iskra toolbox written in Go.
//
// It embeds the interpreter through bindings/go and adds commands that are
// deliberately implemented in Go: run, check, eval, repl, bench and fmt.
//
// Build:
//
//	cd bindings/go
//	go build -o bin/iskractl.exe ./cmd/iskractl
package main

import (
	"bufio"
	"fmt"
	"os"
	"runtime"
	"strings"
	"time"

	iskra "github.com/JXKHSEK/iskra/bindings/go"
)

func usage() {
	fmt.Fprintf(os.Stderr, `iskractl - Iskra toolbox (Go)

Usage:
  iskractl run <file.isk>          run a script
  iskractl check <file.isk>        parse and compile without running
  iskractl eval "<expression>"     evaluate one expression
  iskractl repl                    interactive session
  iskractl bench <file.isk> [n]    run n times and report timings
  iskractl fmt [-w] <file.isk>     normalize formatting (print by default)
  iskractl version                 show versions

Set ISKRA_CORE to override the path of iskra_core.dll.
`)
}

func openVM() (*iskra.VM, error) {
	libPath := os.Getenv("ISKRA_CORE")
	if libPath != "" {
		lib, err := iskra.Open(libPath)
		if err != nil {
			return nil, err
		}
		return lib.New()
	}
	return iskra.New()
}

func main() {
	if len(os.Args) < 2 {
		usage()
		os.Exit(2)
	}
	switch os.Args[1] {
	case "run":
		requireArgs(2)
		if err := runFile(os.Args[2]); err != nil {
			fail(err)
		}
	case "check":
		requireArgs(2)
		if err := checkFile(os.Args[2]); err != nil {
			fail(err)
		}
	case "eval":
		requireArgs(2)
		if err := eval(os.Args[2]); err != nil {
			fail(err)
		}
	case "repl":
		if err := repl(); err != nil {
			fail(err)
		}
	case "bench":
		requireArgs(2)
		count := 5
		if len(os.Args) > 3 {
			if _, err := fmt.Sscanf(os.Args[3], "%d", &count); err != nil || count < 1 {
				fail(fmt.Errorf("bench: invalid count %q", os.Args[3]))
			}
		}
		if err := bench(os.Args[2], count); err != nil {
			fail(err)
		}
	case "fmt":
		args := os.Args[2:]
		write := false
		if len(args) > 0 && args[0] == "-w" {
			write = true
			args = args[1:]
		}
		if len(args) != 1 {
			usage()
			os.Exit(2)
		}
		if err := formatFile(args[0], write); err != nil {
			fail(err)
		}
	case "version":
		fmt.Printf("iskractl %s\n", iskra.Version)
		fmt.Printf("go        %s %s/%s\n", runtime.Version(), runtime.GOOS, runtime.GOARCH)
	case "-h", "--help", "help":
		usage()
	default:
		fmt.Fprintf(os.Stderr, "unknown command %q\n\n", os.Args[1])
		usage()
		os.Exit(2)
	}
}

func requireArgs(n int) {
	if len(os.Args) < n+1 {
		usage()
		os.Exit(2)
	}
}

func fail(err error) {
	fmt.Fprintln(os.Stderr, "iskractl:", err)
	os.Exit(1)
}

func runFile(path string) error {
	vm, err := openVM()
	if err != nil {
		return err
	}
	defer vm.Close()
	return vm.RunFile(path)
}

func checkFile(path string) error {
	vm, err := openVM()
	if err != nil {
		return err
	}
	defer vm.Close()
	if err := vm.CheckFile(path); err != nil {
		return err
	}
	fmt.Printf("%s: syntax OK\n", path)
	return nil
}

func eval(expression string) error {
	vm, err := openVM()
	if err != nil {
		return err
	}
	defer vm.Close()
	result, err := vm.Eval(expression)
	if err != nil {
		return err
	}
	fmt.Println(result)
	return nil
}

func repl() error {
	vm, err := openVM()
	if err != nil {
		return err
	}
	defer vm.Close()
	scanner := bufio.NewScanner(os.Stdin)
	scanner.Buffer(make([]byte, 0, 64*1024), 1024*1024)
	fmt.Println("Iskra REPL (Go). Empty line or Ctrl+Z exits.")
	for {
		fmt.Print("isk> ")
		if !scanner.Scan() {
			fmt.Println()
			return scanner.Err()
		}
		line := strings.TrimSpace(scanner.Text())
		if line == "" {
			return nil
		}
		result, err := vm.Eval(line)
		if err != nil {
			fmt.Fprintln(os.Stderr, err)
			continue
		}
		fmt.Println(result)
	}
}

func bench(path string, count int) error {
	source, err := os.ReadFile(path)
	if err != nil {
		return err
	}
	var best time.Duration
	var total time.Duration
	for i := 0; i < count; i++ {
		vm, err := openVM()
		if err != nil {
			return err
		}
		start := time.Now()
		err = vm.Run(string(source), path)
		elapsed := time.Since(start)
		vm.Close()
		if err != nil {
			return err
		}
		total += elapsed
		if best == 0 || elapsed < best {
			best = elapsed
		}
		fmt.Printf("run %d: %s\n", i+1, elapsed.Round(time.Microsecond))
	}
	fmt.Printf("best: %s   average: %s\n", best.Round(time.Microsecond),
		(total / time.Duration(count)).Round(time.Microsecond))
	return nil
}

func formatFile(path string, write bool) error {
	data, err := os.ReadFile(path)
	if err != nil {
		return err
	}
	formatted := formatSource(string(data))
	if write {
		if err := os.WriteFile(path, []byte(formatted), 0o644); err != nil {
			return err
		}
		fmt.Printf("%s: formatted\n", path)
		return nil
	}
	fmt.Print(formatted)
	return nil
}

// formatSource is intentionally conservative: it never changes tokens, only
// trailing whitespace, tabs used as indentation and excessive blank lines.
// That makes it safe to run over existing Iskra code.
func formatSource(source string) string {
	source = strings.ReplaceAll(source, "\r\n", "\n")
	source = strings.ReplaceAll(source, "\r", "\n")
	lines := strings.Split(source, "\n")
	out := make([]string, 0, len(lines))
	blank := 0
	for _, line := range lines {
		line = strings.TrimRight(line, " \t")
		indentEnd := 0
		for indentEnd < len(line) && (line[indentEnd] == ' ' || line[indentEnd] == '\t') {
			indentEnd++
		}
		indent := strings.ReplaceAll(line[:indentEnd], "\t", "    ")
		line = indent + line[indentEnd:]
		if line == "" {
			blank++
			if blank > 1 {
				continue
			}
		} else {
			blank = 0
		}
		out = append(out, line)
	}
	result := strings.TrimRight(strings.Join(out, "\n"), "\n")
	if result == "" {
		return ""
	}
	return result + "\n"
}

