#ifndef ISKRA_GO_STD_HELPERS_H
#define ISKRA_GO_STD_HELPERS_H

#include "value.h"
#include "plugin.h"

/* C helpers shared by the Go standard-library plugin.  Keeping all access to
 * Iskra structs and to IskraPluginApi function pointers in C means the Go
 * side never has to touch a C union or call a C function pointer directly. */

void go_register_all(const IskraPluginApi* api, VM* vm);

int go_argc(VM* vm, int argc, int want);
int go_is_string(Value value);
const char* go_chars(Value value);
int go_len(Value value);
int go_is_list(Value value);
int go_list_count(Value value);
Value go_list_item(Value list, int index);
int go_item_kind(Value value); /* 0 int, 1 float, 2 string, 3 other */
int64_t go_item_int(Value value);
double go_item_float(Value value);
const char* go_item_str(Value value, int* length);

void go_set_nil(Value* out);
void go_set_int(Value* out, int64_t value);
void go_set_bool(Value* out, int value);
void go_set_string(VM* vm, Value* out, const char* text, int length);
void go_set_list(VM* vm, Value* out);
void go_list_add(VM* vm, Value list, Value item);
void go_list_add_string(VM* vm, Value list, const char* text, int length);
void go_list_add_int(VM* vm, Value list, int64_t value);
void go_list_add_float(VM* vm, Value list, double value);
void go_list_add_bool(VM* vm, Value list, int value);

int go_error(VM* vm, const char* message);

/* Implemented in Go (main.go) and called by the C trampolines below. */
int iskraGoVersion(VM*, int, Value*, Value*);
int iskraGoUpper(VM*, int, Value*, Value*);
int iskraGoLower(VM*, int, Value*, Value*);
int iskraGoTrim(VM*, int, Value*, Value*);
int iskraGoContains(VM*, int, Value*, Value*);
int iskraGoHasPrefix(VM*, int, Value*, Value*);
int iskraGoSplit(VM*, int, Value*, Value*);
int iskraGoJoin(VM*, int, Value*, Value*);
int iskraGoReplace(VM*, int, Value*, Value*);
int iskraGoRepeat(VM*, int, Value*, Value*);
int iskraGoSha256(VM*, int, Value*, Value*);
int iskraGoSha1(VM*, int, Value*, Value*);
int iskraGoMd5(VM*, int, Value*, Value*);
int iskraGoBase64(VM*, int, Value*, Value*);
int iskraGoUnbase64(VM*, int, Value*, Value*);
int iskraGoURLEncode(VM*, int, Value*, Value*);
int iskraGoURLDecode(VM*, int, Value*, Value*);
int iskraGoJSONValid(VM*, int, Value*, Value*);
int iskraGoJSONCompact(VM*, int, Value*, Value*);
int iskraGoJSONPretty(VM*, int, Value*, Value*);
int iskraGoRegex(VM*, int, Value*, Value*);
int iskraGoRegexFind(VM*, int, Value*, Value*);
int iskraGoTimeMs(VM*, int, Value*, Value*);
int iskraGoTimeNs(VM*, int, Value*, Value*);
int iskraGoNow(VM*, int, Value*, Value*);
int iskraGoSort(VM*, int, Value*, Value*);
int iskraGoRandInt(VM*, int, Value*, Value*);
int iskraGoUUID(VM*, int, Value*, Value*);

#endif
