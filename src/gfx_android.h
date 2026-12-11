#ifndef ISKRA_GFX_ANDROID_H
#define ISKRA_GFX_ANDROID_H

/* Hooks used by the JNI bridge and MainActivity.  Rendering itself lives in
 * gfx_android.c and uses raylib's rlgl renderer on top of EGL/OpenGL ES 2.0. */

void isk_android_gfx_surface(void* native_window, int width, int height);
void isk_android_gfx_resize(int width, int height);
void isk_android_gfx_touch(int x, int y, int down_id);
void isk_android_gfx_stop(void);
void isk_android_gfx_shutdown(void);

#endif
