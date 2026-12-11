# Iskra benchmarks

Two workloads, identical in every language:

| Workload | What it measures |
| --- | --- |
| `fib` | `fib(30)` — 2.7 million recursive calls, call/return overhead |
| `loop` | 10,000,000 iterations with a dependent `(sum + i) % 1000000007` |

Run:

```bat
powershell -ExecutionPolicy Bypass -File benchmarks\run.ps1
```

The script compiles `fib.c`, `fib.cpp`, `fib.rs`, `fib.go` with `-O2`/`-O` and
times every program, including process startup. For Iskra that also includes
reading, parsing and compiling the script. Best of 7 runs is reported.

## Results (Windows x64, w64devkit GCC 16.2.0, Rust 1.97.1, Go 1.27.5)

| Program | fib(30) | loop 10M |
| --- | ---: | ---: |
| Iskra 0.1.0 | 187 ms | 988 ms |
| C (GCC -O2) | 8 ms | 34 ms |
| C++ (G++ -O2) | 9 ms | 34 ms |
| Rust (-O) | 10 ms | 51 ms |
| Go 1.27 | 16 ms | 44 ms |

## How to read this

Iskra is a bytecode interpreter with a mark-and-sweep GC. It is **not** a
native-code compiler and it is not 1:1 comparable to C, C++, Rust or Go:
those compile the whole program ahead of time, while Iskra parses and executes
bytecode at runtime.

- Iskra is roughly **24–28× slower** than optimized native code on these
  arithmetic/recursion workloads.
- It is in the same class as CPython for `fib`, and faster than a naive
  tree-walking interpreter because of bytecode, integer fast paths and a
  global-variable cache.
- Startup is small: the whole `fib` run, including compilation, is under a
  quarter of a second.
- The gap is smallest on string/JSON/crypto work delegated to native plugins
  (`cpp.*`, `go.*`, `rust.*`), where the heavy lifting happens outside the VM.

## What was optimized in 0.1.0

- The dispatch loop keeps `ip`, `code`, `slots` and `constants` in locals and
  refreshes them only on call/return/throw.
- `push`/`pop`/`peek` in the hot loop are macros, not function calls.
- Integer `+`, `-`, `*`, comparisons, `%` and `//` have inline fast paths.
- Global lookup uses a versioned cache invalidated on map mutation.

Measured effect versus the pre-optimization build on the same machine:
`loop` best time dropped from about 1.4 s to about 0.99 s, and `fib(30)` from
about 226 ms to about 187 ms. Results vary by 10–20% on a busy desktop; use
`run.ps1` on your own machine for stable numbers.

## Fairness notes

- Native binaries print a result and exit; Iskra additionally compiles its
  source every run. That is intentional: it reflects normal Iskra usage.
- `%` on negative numbers is floored in Iskra (Python semantics) and truncated
  in C/Rust/Go. Both workloads use non-negative values, so results match.
- No `-march=native`, LTO or PGO is used for Iskra; the published `iskra.exe`
  is built with `-O2` for portability.
- APK timings are not included because no Android device was attached to the
  build machine.
