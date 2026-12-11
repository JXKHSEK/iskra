// Iskra Go standard-library plugin.
//
// This is a normal Go shared library (buildmode=c-shared) that plugs the Go
// runtime and parts of its standard library into Iskra.  Iskra itself gains
// no new syntax: the plugin registers native functions named go.*.
//
// Build:
//
//	powershell -ExecutionPolicy Bypass -File tools\build_go.ps1
//
// Use from Iskra:
//
//	load_plugin("plugins/go_std.dll")
//	print(go.sha256("iskra"))
//	print(go.split("a,b,c", ","))
//	print(go.version())
package main

/*
#cgo CFLAGS: -I${SRCDIR}/../../src
#include <stdlib.h>
#include "helpers.h"
*/
import "C"

import (
	"bytes"
	"crypto/md5"
	"crypto/rand"
	"crypto/sha1"
	"crypto/sha256"
	"encoding/base64"
	"encoding/hex"
	"encoding/json"
	"fmt"
	"math/big"
	"net/url"
	"regexp"
	"runtime"
	"sort"
	"strings"
	"time"
	"unsafe"
)

func main() {}

func argsOf(argc C.int, args *C.Value) []C.Value {
	return unsafe.Slice(args, int(argc))
}

func str(args []C.Value, i int) (string, bool) {
	if i >= len(args) || C.go_is_string(args[i]) == 0 {
		return "", false
	}
	return C.GoStringN(C.go_chars(args[i]), C.go_len(args[i])), true
}

func intOf(args []C.Value, i int) (int64, bool) {
	if i >= len(args) || C.go_item_kind(args[i]) != 0 {
		return 0, false
	}
	return int64(C.go_item_int(args[i])), true
}

func fail(vm *C.VM, out *C.Value, message string) C.int {
	p := C.CString(message)
	defer C.free(unsafe.Pointer(p))
	C.go_error(vm, p)
	C.go_set_nil(out)
	return 0
}

func setStr(vm *C.VM, out *C.Value, text string) C.int {
	p := C.CString(text)
	defer C.free(unsafe.Pointer(p))
	C.go_set_string(vm, out, p, C.int(len(text)))
	return 1
}

func setBool(out *C.Value, value bool) C.int {
	if value {
		C.go_set_bool(out, 1)
	} else {
		C.go_set_bool(out, 0)
	}
	return 1
}

func setList(vm *C.VM, out *C.Value, items []string) C.int {
	C.go_set_list(vm, out)
	for _, item := range items {
		p := C.CString(item)
		C.go_list_add_string(vm, *out, p, C.int(len(item)))
		C.free(unsafe.Pointer(p))
	}
	return 1
}

//export iskraGoVersion
func iskraGoVersion(vm *C.VM, argc C.int, args *C.Value, out *C.Value) C.int {
	return setStr(vm, out, runtime.Version()+" "+runtime.GOOS+"/"+runtime.GOARCH)
}

//export iskraGoUpper
func iskraGoUpper(vm *C.VM, argc C.int, args *C.Value, out *C.Value) C.int {
	a := argsOf(argc, args)
	s, ok := str(a, 0)
	if !ok {
		return fail(vm, out, "go.upper() expects a string")
	}
	return setStr(vm, out, strings.ToUpper(s))
}

//export iskraGoLower
func iskraGoLower(vm *C.VM, argc C.int, args *C.Value, out *C.Value) C.int {
	a := argsOf(argc, args)
	s, ok := str(a, 0)
	if !ok {
		return fail(vm, out, "go.lower() expects a string")
	}
	return setStr(vm, out, strings.ToLower(s))
}

//export iskraGoTrim
func iskraGoTrim(vm *C.VM, argc C.int, args *C.Value, out *C.Value) C.int {
	a := argsOf(argc, args)
	s, ok := str(a, 0)
	if !ok {
		return fail(vm, out, "go.trim() expects a string")
	}
	return setStr(vm, out, strings.TrimSpace(s))
}

//export iskraGoContains
func iskraGoContains(vm *C.VM, argc C.int, args *C.Value, out *C.Value) C.int {
	a := argsOf(argc, args)
	s, ok1 := str(a, 0)
	sub, ok2 := str(a, 1)
	if !ok1 || !ok2 {
		return fail(vm, out, "go.contains() expects two strings")
	}
	return setBool(out, strings.Contains(s, sub))
}

//export iskraGoHasPrefix
func iskraGoHasPrefix(vm *C.VM, argc C.int, args *C.Value, out *C.Value) C.int {
	a := argsOf(argc, args)
	s, ok1 := str(a, 0)
	prefix, ok2 := str(a, 1)
	if !ok1 || !ok2 {
		return fail(vm, out, "go.has_prefix() expects two strings")
	}
	return setBool(out, strings.HasPrefix(s, prefix))
}

//export iskraGoSplit
func iskraGoSplit(vm *C.VM, argc C.int, args *C.Value, out *C.Value) C.int {
	a := argsOf(argc, args)
	s, ok1 := str(a, 0)
	sep, ok2 := str(a, 1)
	if !ok1 || !ok2 {
		return fail(vm, out, "go.split() expects two strings")
	}
	return setList(vm, out, strings.Split(s, sep))
}

//export iskraGoJoin
func iskraGoJoin(vm *C.VM, argc C.int, args *C.Value, out *C.Value) C.int {
	a := argsOf(argc, args)
	if C.go_is_list(a[0]) == 0 {
		return fail(vm, out, "go.join() expects a list as its first argument")
	}
	sep, ok := str(a, 1)
	if !ok {
		return fail(vm, out, "go.join() expects a string separator")
	}
	count := int(C.go_list_count(a[0]))
	parts := make([]string, 0, count)
	for i := 0; i < count; i++ {
		item := C.go_list_item(a[0], C.int(i))
		if C.go_item_kind(item) != 2 {
			return fail(vm, out, "go.join() expects a list of strings")
		}
		var length C.int
		chars := C.go_item_str(item, &length)
		parts = append(parts, C.GoStringN(chars, length))
	}
	return setStr(vm, out, strings.Join(parts, sep))
}

//export iskraGoReplace
func iskraGoReplace(vm *C.VM, argc C.int, args *C.Value, out *C.Value) C.int {
	a := argsOf(argc, args)
	s, ok1 := str(a, 0)
	old, ok2 := str(a, 1)
	repl, ok3 := str(a, 2)
	n, ok4 := intOf(a, 3)
	if !ok1 || !ok2 || !ok3 || !ok4 {
		return fail(vm, out, "go.replace() expects (string, string, string, int)")
	}
	return setStr(vm, out, strings.Replace(s, old, repl, int(n)))
}

//export iskraGoRepeat
func iskraGoRepeat(vm *C.VM, argc C.int, args *C.Value, out *C.Value) C.int {
	a := argsOf(argc, args)
	s, ok1 := str(a, 0)
	n, ok2 := intOf(a, 1)
	if !ok1 || !ok2 {
		return fail(vm, out, "go.repeat() expects (string, int)")
	}
	if n < 0 || n > 1_000_000 {
		return fail(vm, out, "go.repeat(): count out of range")
	}
	return setStr(vm, out, strings.Repeat(s, int(n)))
}

//export iskraGoSha256
func iskraGoSha256(vm *C.VM, argc C.int, args *C.Value, out *C.Value) C.int {
	a := argsOf(argc, args)
	s, ok := str(a, 0)
	if !ok {
		return fail(vm, out, "go.sha256() expects a string")
	}
	sum := sha256.Sum256([]byte(s))
	return setStr(vm, out, hex.EncodeToString(sum[:]))
}

//export iskraGoSha1
func iskraGoSha1(vm *C.VM, argc C.int, args *C.Value, out *C.Value) C.int {
	a := argsOf(argc, args)
	s, ok := str(a, 0)
	if !ok {
		return fail(vm, out, "go.sha1() expects a string")
	}
	sum := sha1.Sum([]byte(s))
	return setStr(vm, out, hex.EncodeToString(sum[:]))
}

//export iskraGoMd5
func iskraGoMd5(vm *C.VM, argc C.int, args *C.Value, out *C.Value) C.int {
	a := argsOf(argc, args)
	s, ok := str(a, 0)
	if !ok {
		return fail(vm, out, "go.md5() expects a string")
	}
	sum := md5.Sum([]byte(s))
	return setStr(vm, out, hex.EncodeToString(sum[:]))
}

//export iskraGoBase64
func iskraGoBase64(vm *C.VM, argc C.int, args *C.Value, out *C.Value) C.int {
	a := argsOf(argc, args)
	s, ok := str(a, 0)
	if !ok {
		return fail(vm, out, "go.base64() expects a string")
	}
	return setStr(vm, out, base64.StdEncoding.EncodeToString([]byte(s)))
}

//export iskraGoUnbase64
func iskraGoUnbase64(vm *C.VM, argc C.int, args *C.Value, out *C.Value) C.int {
	a := argsOf(argc, args)
	s, ok := str(a, 0)
	if !ok {
		return fail(vm, out, "go.unbase64() expects a string")
	}
	decoded, err := base64.StdEncoding.DecodeString(s)
	if err != nil {
		return fail(vm, out, "go.unbase64(): "+err.Error())
	}
	return setStr(vm, out, string(decoded))
}

//export iskraGoURLEncode
func iskraGoURLEncode(vm *C.VM, argc C.int, args *C.Value, out *C.Value) C.int {
	a := argsOf(argc, args)
	s, ok := str(a, 0)
	if !ok {
		return fail(vm, out, "go.url_encode() expects a string")
	}
	return setStr(vm, out, url.QueryEscape(s))
}

//export iskraGoURLDecode
func iskraGoURLDecode(vm *C.VM, argc C.int, args *C.Value, out *C.Value) C.int {
	a := argsOf(argc, args)
	s, ok := str(a, 0)
	if !ok {
		return fail(vm, out, "go.url_decode() expects a string")
	}
	decoded, err := url.QueryUnescape(s)
	if err != nil {
		return fail(vm, out, "go.url_decode(): "+err.Error())
	}
	return setStr(vm, out, decoded)
}

//export iskraGoJSONValid
func iskraGoJSONValid(vm *C.VM, argc C.int, args *C.Value, out *C.Value) C.int {
	a := argsOf(argc, args)
	s, ok := str(a, 0)
	if !ok {
		return fail(vm, out, "go.json_valid() expects a string")
	}
	return setBool(out, json.Valid([]byte(s)))
}

//export iskraGoJSONCompact
func iskraGoJSONCompact(vm *C.VM, argc C.int, args *C.Value, out *C.Value) C.int {
	a := argsOf(argc, args)
	s, ok := str(a, 0)
	if !ok {
		return fail(vm, out, "go.json_compact() expects a string")
	}
	var buf bytes.Buffer
	if err := json.Compact(&buf, []byte(s)); err != nil {
		return fail(vm, out, "go.json_compact(): "+err.Error())
	}
	return setStr(vm, out, buf.String())
}

//export iskraGoJSONPretty
func iskraGoJSONPretty(vm *C.VM, argc C.int, args *C.Value, out *C.Value) C.int {
	a := argsOf(argc, args)
	s, ok := str(a, 0)
	if !ok {
		return fail(vm, out, "go.json_pretty() expects a string")
	}
	var buf bytes.Buffer
	if err := json.Indent(&buf, []byte(s), "", "  "); err != nil {
		return fail(vm, out, "go.json_pretty(): "+err.Error())
	}
	return setStr(vm, out, buf.String())
}

//export iskraGoRegex
func iskraGoRegex(vm *C.VM, argc C.int, args *C.Value, out *C.Value) C.int {
	a := argsOf(argc, args)
	pattern, ok1 := str(a, 0)
	s, ok2 := str(a, 1)
	if !ok1 || !ok2 {
		return fail(vm, out, "go.regex() expects (pattern, string)")
	}
	re, err := regexp.Compile(pattern)
	if err != nil {
		return fail(vm, out, "go.regex(): "+err.Error())
	}
	return setBool(out, re.MatchString(s))
}

//export iskraGoRegexFind
func iskraGoRegexFind(vm *C.VM, argc C.int, args *C.Value, out *C.Value) C.int {
	a := argsOf(argc, args)
	pattern, ok1 := str(a, 0)
	s, ok2 := str(a, 1)
	if !ok1 || !ok2 {
		return fail(vm, out, "go.regex_find() expects (pattern, string)")
	}
	re, err := regexp.Compile(pattern)
	if err != nil {
		return fail(vm, out, "go.regex_find(): "+err.Error())
	}
	return setList(vm, out, re.FindAllString(s, -1))
}

//export iskraGoTimeMs
func iskraGoTimeMs(vm *C.VM, argc C.int, args *C.Value, out *C.Value) C.int {
	C.go_set_int(out, C.int64_t(time.Now().UnixMilli()))
	return 1
}

//export iskraGoTimeNs
func iskraGoTimeNs(vm *C.VM, argc C.int, args *C.Value, out *C.Value) C.int {
	C.go_set_int(out, C.int64_t(time.Now().UnixNano()))
	return 1
}

//export iskraGoNow
func iskraGoNow(vm *C.VM, argc C.int, args *C.Value, out *C.Value) C.int {
	return setStr(vm, out, time.Now().Format(time.RFC3339Nano))
}

type sortableInts []int64

func (s sortableInts) Len() int           { return len(s) }
func (s sortableInts) Less(i, j int) bool { return s[i] < s[j] }
func (s sortableInts) Swap(i, j int)      { s[i], s[j] = s[j], s[i] }

type sortableFloats []float64

func (s sortableFloats) Len() int           { return len(s) }
func (s sortableFloats) Less(i, j int) bool { return s[i] < s[j] }
func (s sortableFloats) Swap(i, j int)      { s[i], s[j] = s[j], s[i] }

//export iskraGoSort
func iskraGoSort(vm *C.VM, argc C.int, args *C.Value, out *C.Value) C.int {
	a := argsOf(argc, args)
	if C.go_is_list(a[0]) == 0 {
		return fail(vm, out, "go.sort() expects a list")
	}
	count := int(C.go_list_count(a[0]))
	if count == 0 {
		C.go_set_list(vm, out)
		return 1
	}
	kind := int(C.go_item_kind(C.go_list_item(a[0], 0)))
	if kind != 0 && kind != 1 && kind != 2 {
		return fail(vm, out, "go.sort() supports ints, floats or strings")
	}
	C.go_set_list(vm, out)
	switch kind {
	case 0:
		items := make([]int64, count)
		for i := 0; i < count; i++ {
			item := C.go_list_item(a[0], C.int(i))
			if C.go_item_kind(item) != 0 {
				return fail(vm, out, "go.sort(): mixed item types")
			}
			items[i] = int64(C.go_item_int(item))
		}
		sort.Sort(sortableInts(items))
		for _, value := range items {
			C.go_list_add_int(vm, *out, C.int64_t(value))
		}
	case 1:
		items := make([]float64, count)
		for i := 0; i < count; i++ {
			item := C.go_list_item(a[0], C.int(i))
			k := int(C.go_item_kind(item))
			if k != 0 && k != 1 {
				return fail(vm, out, "go.sort(): mixed item types")
			}
			items[i] = float64(C.go_item_float(item))
		}
		sort.Sort(sortableFloats(items))
		for _, value := range items {
			C.go_list_add_float(vm, *out, C.double(value))
		}
	case 2:
		items := make([]string, count)
		for i := 0; i < count; i++ {
			item := C.go_list_item(a[0], C.int(i))
			if C.go_item_kind(item) != 2 {
				return fail(vm, out, "go.sort(): mixed item types")
			}
			var length C.int
			chars := C.go_item_str(item, &length)
			items[i] = C.GoStringN(chars, length)
		}
		sort.Strings(items)
		for _, value := range items {
			p := C.CString(value)
			C.go_list_add_string(vm, *out, p, C.int(len(value)))
			C.free(unsafe.Pointer(p))
		}
	}
	return 1
}

//export iskraGoRandInt
func iskraGoRandInt(vm *C.VM, argc C.int, args *C.Value, out *C.Value) C.int {
	a := argsOf(argc, args)
	n, ok := intOf(a, 0)
	if !ok || n <= 0 {
		return fail(vm, out, "go.rand_int() expects a positive integer")
	}
	max := big.NewInt(n)
	value, err := rand.Int(rand.Reader, max)
	if err != nil {
		return fail(vm, out, "go.rand_int(): "+err.Error())
	}
	C.go_set_int(out, C.int64_t(value.Int64()))
	return 1
}

//export iskraGoUUID
func iskraGoUUID(vm *C.VM, argc C.int, args *C.Value, out *C.Value) C.int {
	var b [16]byte
	if _, err := rand.Read(b[:]); err != nil {
		return fail(vm, out, "go.uuid(): "+err.Error())
	}
	b[6] = (b[6] & 0x0f) | 0x40
	b[8] = (b[8] & 0x3f) | 0x80
	return setStr(vm, out, fmt.Sprintf("%x-%x-%x-%x-%x", b[0:4], b[4:6], b[6:8], b[8:10], b[10:16]))
}

//export iskra_plugin_init
func iskra_plugin_init(vm *C.VM, api *C.IskraPluginApi) C.int {
	if api == nil || vm == nil {
		return 1
	}
	C.go_register_all(api, vm)
	return 0
}
