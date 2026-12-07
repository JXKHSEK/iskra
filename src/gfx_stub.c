/* Graphics stub for Android.
 *
 * The desktop build links raylib and exposes the full `gfx` map. Android has no
 * raylib window in this port, so every drawing call becomes a no-op and the
 * `gfx` global still exists: scripts that import/use gfx do not crash, and
 * graphics loops finish immediately instead of hanging.
 */
#include "value.h"
#include <string.h>

static bool stub_noop(VM* vm, int argc, Value* args, Value* out) {
    (void)vm; (void)argc; (void)args;
    *out = ISK_NIL;
    return true;
}

static bool stub_false(VM* vm, int argc, Value* args, Value* out) {
    (void)vm; (void)argc; (void)args;
    *out = ISK_BOOL(false);
    return true;
}

static bool stub_true(VM* vm, int argc, Value* args, Value* out) {
    (void)vm; (void)argc; (void)args;
    *out = ISK_BOOL(true);
    return true;
}

static bool stub_zero(VM* vm, int argc, Value* args, Value* out) {
    (void)vm; (void)argc; (void)args;
    *out = ISK_INT(0);
    return true;
}

static bool stub_width(VM* vm, int argc, Value* args, Value* out) {
    (void)vm; (void)argc; (void)args;
    *out = ISK_INT(800);
    return true;
}

static bool stub_height(VM* vm, int argc, Value* args, Value* out) {
    (void)vm; (void)argc; (void)args;
    *out = ISK_INT(600);
    return true;
}

static bool stub_rgba(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    int64_t r = 255, g = 255, b = 255, a = 255;
    if (argc > 0 && ISK_IS_INT(args[0])) r = ISK_AS_INT(args[0]);
    if (argc > 1 && ISK_IS_INT(args[1])) g = ISK_AS_INT(args[1]);
    if (argc > 2 && ISK_IS_INT(args[2])) b = ISK_AS_INT(args[2]);
    if (argc > 3 && ISK_IS_INT(args[3])) a = ISK_AS_INT(args[3]);
    *out = ISK_INT(((a & 255) << 24) | ((r & 255) << 16) | ((g & 255) << 8) | (b & 255));
    return true;
}

static bool stub_text_width(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    int64_t len = 0;
    if (argc > 0 && args[0].type == VAL_OBJ && args[0].as.obj->type == OBJ_STRING)
        len = ISK_AS_STRING(args[0])->length;
    *out = ISK_INT(len * 10);
    return true;
}

static void add_gfx(VM* vm, ObjMap* map, const char* name, NativeFn fn, int arity) {
    ObjString* key = isk_string_new(vm, name, (int)strlen(name));
    ObjNative* native = isk_native_new(vm, name, fn, arity);
    isk_vm_push(vm, ISK_OBJ(key));
    isk_vm_push(vm, ISK_OBJ(native));
    isk_map_set(vm, map, ISK_OBJ(key), ISK_OBJ(native));
    isk_vm_pop(vm);
    isk_vm_pop(vm);
}

void isk_install_gfx(VM* vm) {
    ObjMap* map = isk_map_new(vm);
    isk_vm_push(vm, ISK_OBJ(map));
    add_gfx(vm, map, "init", stub_noop, -1);
    add_gfx(vm, map, "close", stub_noop, 0);
    add_gfx(vm, map, "begin", stub_noop, 0);
    add_gfx(vm, map, "end", stub_noop, 0);
    add_gfx(vm, map, "frame", stub_noop, 0);
    add_gfx(vm, map, "should_close", stub_true, 0);
    add_gfx(vm, map, "clear", stub_noop, -1);
    add_gfx(vm, map, "circle", stub_noop, -1);
    add_gfx(vm, map, "circle_lines", stub_noop, -1);
    add_gfx(vm, map, "rect", stub_noop, -1);
    add_gfx(vm, map, "rect_lines", stub_noop, -1);
    add_gfx(vm, map, "line", stub_noop, -1);
    add_gfx(vm, map, "triangle", stub_noop, -1);
    add_gfx(vm, map, "poly", stub_noop, -1);
    add_gfx(vm, map, "text", stub_noop, -1);
    add_gfx(vm, map, "text_width", stub_text_width, -1);
    add_gfx(vm, map, "draw_fps", stub_noop, -1);
    add_gfx(vm, map, "key", stub_false, -1);
    add_gfx(vm, map, "key_pressed", stub_false, -1);
    add_gfx(vm, map, "key_released", stub_false, -1);
    add_gfx(vm, map, "mouse_button", stub_false, -1);
    add_gfx(vm, map, "mouse_pressed", stub_false, -1);
    add_gfx(vm, map, "mouse_x", stub_zero, 0);
    add_gfx(vm, map, "mouse_y", stub_zero, 0);
    add_gfx(vm, map, "wheel", stub_zero, 0);
    add_gfx(vm, map, "time", stub_zero, 0);
    add_gfx(vm, map, "dt", stub_zero, 0);
    add_gfx(vm, map, "fps", stub_zero, 0);
    add_gfx(vm, map, "set_fps", stub_noop, -1);
    add_gfx(vm, map, "width", stub_width, 0);
    add_gfx(vm, map, "height", stub_height, 0);
    add_gfx(vm, map, "rgba", stub_rgba, -1);
    add_gfx(vm, map, "color", stub_rgba, -1);
    add_gfx(vm, map, "random_color", stub_rgba, 0);
    add_gfx(vm, map, "screenshot", stub_noop, -1);
    add_gfx(vm, map, "begin3d", stub_noop, -1);
    add_gfx(vm, map, "end3d", stub_noop, 0);
    add_gfx(vm, map, "cube", stub_noop, -1);
    add_gfx(vm, map, "cube_wires", stub_noop, -1);
    add_gfx(vm, map, "sphere", stub_noop, -1);
    add_gfx(vm, map, "sphere_wires", stub_noop, -1);
    add_gfx(vm, map, "cylinder", stub_noop, -1);
    add_gfx(vm, map, "plane", stub_noop, -1);
    add_gfx(vm, map, "line3d", stub_noop, -1);
    add_gfx(vm, map, "grid", stub_noop, -1);
    isk_define_global(vm, "gfx", ISK_OBJ(map));
    isk_vm_pop(vm);
}
