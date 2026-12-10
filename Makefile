CC ?= gcc
CFLAGS ?= -std=c11 -O2 -Wall -Wextra -Isrc -Ivendor/raylib -Ivendor/lua/src
LDFLAGS ?= -Lvendor/raylib -lraylib -lopengl32 -lgdi32 -lwinmm -lshell32 -lm -s
LUA_SRC = $(wildcard vendor/lua/src/*.c)
SRC = src/value.c src/lexer.c src/ast.c src/parser.c src/compiler.c src/vm.c src/builtins.c src/gfx.c src/audio_win.c src/plugin.c src/rust_bridge.c src/api.c src/lua_bridge.c src/builtin_modules.c src/main.c $(LUA_SRC)
RUSTLIB = rust/target/x86_64-pc-windows-gnu/release/libiskra_rust.a
RUSTFLAGS = $(if $(wildcard $(RUSTLIB)),-DISKRA_HAVE_RUST $(RUSTLIB),)
IDE_SRC = ide/main.c
IDE_CFLAGS = -std=c11 -O2 -Wall -Wextra -municode -Iide
IDE_LDFLAGS = -lcomdlg32 -lgdi32 -luser32 -lshell32 -s

all: iskra.exe iskra_ide.exe

build/iskra_icon.o: assets/iskra.rc assets/icon/iskra.ico
	mkdir -p build
	windres assets/iskra.rc -O coff -o $@

iskra.exe: $(SRC) build/iskra_icon.o
	$(CC) $(CFLAGS) $(SRC) build/iskra_icon.o $(RUSTFLAGS) $(LDFLAGS) -o $@

iskra_ide.exe: $(IDE_SRC) build/iskra_icon.o
	$(CC) $(IDE_CFLAGS) $(IDE_SRC) build/iskra_icon.o $(IDE_LDFLAGS) -o $@

IskraSetup.exe: setup.c build/iskra_icon.o
	$(CC) -std=c11 -O2 -municode setup.c build/iskra_icon.o -o $@ -lole32 -loleaut32 -luuid -lshell32 -lgdi32 -luser32 -s

installer: IskraSetup.exe

test: iskra.exe
	./iskra.exe tests/basics.isk

clean:
	rm -f iskra.exe iskra_ide.exe src/*.o

.PHONY: all test clean installer
