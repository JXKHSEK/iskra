/* Android graphics backend for Iskra.
 *
 * The desktop build links raylib directly.  The Android port cannot use
 * raylib's InitWindow() because that expects a NativeActivity and would take
 * over the whole application.  Instead this file uses raylib's renderer
 * (rlgl) on an EGL surface owned by a Java SurfaceView.  The Iskra-visible
 * gfx.* API is exactly the same as on desktop.
 */
#include "value.h"
#include "gfx_android.h"

#include <android/native_window.h>
#include <EGL/egl.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define GRAPHICS_API_OPENGL_ES2
#define RLGL_IMPLEMENTATION
#include "rlgl.h"

typedef struct Rgba { unsigned char r, g, b, a; } Rgba;
typedef struct Vec3 { float x, y, z; } Vec3;

static EGLDisplay g_display = EGL_NO_DISPLAY;
static EGLContext g_context = EGL_NO_CONTEXT;
static EGLSurface g_egl_surface = EGL_NO_SURFACE;
static EGLConfig g_config = NULL;
static ANativeWindow* g_window = NULL;
static ANativeWindow* g_retired_window = NULL;
static int g_window_epoch = 0;
static int g_run_epoch = 0;
static int g_width = 800;
static int g_height = 600;
static int g_requested_width = 800;
static int g_requested_height = 600;
static int g_rl_ready = 0;
static int g_active = 0;
static int g_stop = 0;
static int g_in_3d = 0;

static int g_touch_down = 0;
static int g_touch_pressed = 0;
static int g_mouse_x = 0;
static int g_mouse_y = 0;

static double g_start_time = 0.0;
static double g_last_time = 0.0;
static double g_dt = 0.0;
static int g_frames = 0;
static int g_fps = 0;
static double g_fps_time = 0.0;

static double now_seconds(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec / 1e9;
}

static double num(Value v) {
    if (v.type == VAL_INT) return (double)ISK_AS_INT(v);
    if (v.type == VAL_FLOAT) return ISK_AS_FLOAT(v);
    if (v.type == VAL_BOOL) return ISK_AS_BOOL(v) ? 1.0 : 0.0;
    return 0.0;
}

static int inum(Value v) { return (int)num(v); }

static const char* text_arg(Value v) {
    if (v.type == VAL_OBJ && ISK_AS_OBJ(v)->type == OBJ_STRING) return ISK_AS_STRING(v)->chars;
    return "";
}

static Rgba color_from(Value v) {
    int64_t raw = ISK_IS_INT(v) ? ISK_AS_INT(v) : (int64_t)num(v);
    Rgba c = { 255, 255, 255, 255 };
    if (raw > 0xFFFFFF) {
        int64_t t = raw & 0xFFFFFFFFLL;
        c.r = (unsigned char)((t >> 16) & 255);
        c.g = (unsigned char)((t >> 8) & 255);
        c.b = (unsigned char)(t & 255);
        c.a = (unsigned char)((t >> 24) & 255);
    } else {
        c.r = (unsigned char)((raw >> 16) & 255);
        c.g = (unsigned char)((raw >> 8) & 255);
        c.b = (unsigned char)(raw & 255);
    }
    return c;
}

/* ---------------- EGL lifecycle ---------------- */

static int egl_ready(void) {
    if (g_window == NULL) return 0;
    if (g_display == EGL_NO_DISPLAY) {
        g_display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
        if (g_display == EGL_NO_DISPLAY) return 0;
        if (!eglInitialize(g_display, NULL, NULL)) { g_display = EGL_NO_DISPLAY; return 0; }
        EGLint config_attrs[] = {
            EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,
            EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
            EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8,
            EGL_DEPTH_SIZE, 16,
            EGL_NONE
        };
        EGLint count = 0;
        if (!eglChooseConfig(g_display, config_attrs, &g_config, 1, &count) || count < 1)
            return 0;
    }
    if (g_context == EGL_NO_CONTEXT) {
        EGLint context_attrs[] = { EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE };
        g_context = eglCreateContext(g_display, g_config, EGL_NO_CONTEXT, context_attrs);
        if (g_context == EGL_NO_CONTEXT) return 0;
    }
    if (g_egl_surface == EGL_NO_SURFACE) {
        if (g_width <= 0) g_width = g_requested_width;
        if (g_height <= 0) g_height = g_requested_height;
        g_egl_surface = eglCreateWindowSurface(g_display, g_config, g_window, NULL);
        if (g_egl_surface == EGL_NO_SURFACE) return 0;
    }
    if (!eglMakeCurrent(g_display, g_egl_surface, g_egl_surface, g_context)) return 0;
    if (!g_rl_ready) {
        rlglInit(g_width, g_height);
        glDisable(GL_CULL_FACE);
        g_rl_ready = 1;
    } else {
        rlSetFramebufferWidth(g_width);
        rlSetFramebufferHeight(g_height);
    }
    glViewport(0, 0, g_width, g_height);
    return 1;
}

static void release_window(ANativeWindow** window) {
    if (*window != NULL) {
        ANativeWindow_release(*window);
        *window = NULL;
    }
}

/* Called from the UI thread when a SurfaceView gains/loses its surface.
 * Creating/destroying EGL objects must happen on the script thread that owns
 * the context, so when a script is rendering we only mark it stopped and let
 * isk_android_gfx_shutdown() release everything on that thread. */
void isk_android_gfx_surface(void* window, int width, int height) {
    if (window != NULL && (ANativeWindow*)window == g_window) {
        if (width > 0) g_width = width;
        if (height > 0) g_height = height;
        return;
    }

    if (g_window != NULL) {
        g_stop = 1;
        g_active = 0;
        release_window(&g_retired_window);
        g_retired_window = g_window;
        g_window = NULL;
    }

    if (window != NULL) {
        g_window = (ANativeWindow*)window;
        ANativeWindow_acquire(g_window);
        g_window_epoch++;
        g_width = width > 0 ? width : g_requested_width;
        g_height = height > 0 ? height : g_requested_height;
    }
}

void isk_android_gfx_resize(int width, int height) {
    if (width > 0) g_width = width;
    if (height > 0) g_height = height;
    if (g_display != EGL_NO_DISPLAY && g_egl_surface != EGL_NO_SURFACE && g_active) {
        glViewport(0, 0, g_width, g_height);
    }
}

void isk_android_gfx_touch(int x, int y, int down) {
    g_mouse_x = x;
    g_mouse_y = y;
    if (down && !g_touch_down) g_touch_pressed = 1;
    g_touch_down = down;
}

void isk_android_gfx_stop(void) {
    g_stop = 1;
}

/* Tear down EGL and the window reference.  Must run on the script thread
 * after the Iskra program finished. */
void isk_android_gfx_shutdown(void) {
    int owns_window = (g_run_epoch == g_window_epoch);
    g_active = 0;
    g_in_3d = 0;
    if (g_display != EGL_NO_DISPLAY) {
        eglMakeCurrent(g_display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
        if (g_egl_surface != EGL_NO_SURFACE) eglDestroySurface(g_display, g_egl_surface);
        if (g_context != EGL_NO_CONTEXT) eglDestroyContext(g_display, g_context);
        eglTerminate(g_display);
    }
    g_egl_surface = EGL_NO_SURFACE;
    g_context = EGL_NO_CONTEXT;
    g_display = EGL_NO_DISPLAY;
    g_config = NULL;
    g_rl_ready = 0;
    g_stop = 0;
    if (owns_window) release_window(&g_window);
    release_window(&g_retired_window);
}


/* ---------------- 2D primitives ---------------- */

static void set_2d(void) {
    rlMatrixMode(RL_PROJECTION);
    rlLoadIdentity();
    rlOrtho(0, g_width, g_height, 0, -1, 1);
    rlMatrixMode(RL_MODELVIEW);
    rlLoadIdentity();
    rlDisableDepthTest();
}

static void quad(float x, float y, float w, float h) {
    rlVertex3f(x, y, 0);
    rlVertex3f(x + w, y, 0);
    rlVertex3f(x + w, y + h, 0);
    rlVertex3f(x, y + h, 0);
}

static void draw_rect(float x, float y, float w, float h, Rgba c) {
    rlBegin(RL_QUADS);
    rlColor4ub(c.r, c.g, c.b, c.a);
    quad(x, y, w, h);
    rlEnd();
}

static void draw_line(float x1, float y1, float x2, float y2, Rgba c) {
    rlBegin(RL_LINES);
    rlColor4ub(c.r, c.g, c.b, c.a);
    rlVertex3f(x1, y1, 0);
    rlVertex3f(x2, y2, 0);
    rlEnd();
}

/* Compact 3x5 bitmap font.  Lowercase is folded to uppercase; Cyrillic text
 * is printed as '?'.  This keeps gfx.text useful on Android without pulling
 * a full font rasterizer into the APK. */
static const unsigned char* glyph(char ch) {
    static const unsigned char A[] = {2,5,7,5,5}, B[] = {6,5,6,5,6}, C[] = {3,4,4,4,3};
    static const unsigned char D[] = {6,5,5,5,6}, E[] = {7,4,6,4,7}, F[] = {7,4,6,4,4};
    static const unsigned char G[] = {3,4,5,5,3}, H[] = {5,5,7,5,5}, I[] = {7,2,2,2,7};
    static const unsigned char J[] = {1,1,1,5,2}, K[] = {5,5,6,5,5}, L[] = {4,4,4,4,7};
    static const unsigned char M[] = {5,7,7,5,5}, N[] = {5,7,7,7,5}, O[] = {2,5,5,5,2};
    static const unsigned char P[] = {6,5,6,4,4}, Q[] = {2,5,5,7,3}, R[] = {6,5,6,5,5};
    static const unsigned char S[] = {3,4,2,1,6}, T[] = {7,2,2,2,2}, U[] = {5,5,5,5,7};
    static const unsigned char V[] = {5,5,5,5,2}, W[] = {5,5,7,7,5}, X[] = {5,5,2,5,5};
    static const unsigned char Y[] = {5,5,2,2,2}, Z[] = {7,1,2,4,7};
    static const unsigned char n0[] = {7,5,5,5,7}, n1[] = {2,6,2,2,7}, n2[] = {7,1,7,4,7};
    static const unsigned char n3[] = {7,1,7,1,7}, n4[] = {5,5,7,1,1}, n5[] = {7,4,7,1,7};
    static const unsigned char n6[] = {7,4,7,5,7}, n7[] = {7,1,1,1,1}, n8[] = {7,5,7,5,7};
    static const unsigned char n9[] = {7,5,7,1,7};
    static const unsigned char dot[] = {0,0,0,0,2}, colon[] = {0,2,0,2,0};
    static const unsigned char dash[] = {0,0,7,0,0}, under[] = {0,0,0,0,7};
    static const unsigned char bang[] = {2,2,2,0,2}, qmark[] = {7,1,3,0,2};
    static const unsigned char slash[] = {1,1,2,4,4}, eq[] = {0,7,0,7,0};
    static const unsigned char plus[] = {0,2,7,2,0}, comma[] = {0,0,0,2,4};
    static const unsigned char space[] = {0,0,0,0,0};
    if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 'a' + 'A');
    switch (ch) {
        case 'A': return A; case 'B': return B; case 'C': return C; case 'D': return D;
        case 'E': return E; case 'F': return F; case 'G': return G; case 'H': return H;
        case 'I': return I; case 'J': return J; case 'K': return K; case 'L': return L;
        case 'M': return M; case 'N': return N; case 'O': return O; case 'P': return P;
        case 'Q': return Q; case 'R': return R; case 'S': return S; case 'T': return T;
        case 'U': return U; case 'V': return V; case 'W': return W; case 'X': return X;
        case 'Y': return Y; case 'Z': return Z;
        case '0': return n0; case '1': return n1; case '2': return n2; case '3': return n3;
        case '4': return n4; case '5': return n5; case '6': return n6; case '7': return n7;
        case '8': return n8; case '9': return n9;
        case '.': return dot; case ':': return colon; case '-': return dash;
        case '_': return under; case '!': return bang; case '?': return qmark;
        case '/': return slash; case '=': return eq; case '+': return plus;
        case ',': return comma; case ' ': return space;
        default: return space;
    }
}

static int text_width(const char* text, int size) {
    int scale = size / 7;
    if (scale < 1) scale = 1;
    return (int)strlen(text) * 4 * scale;
}

static void draw_text(const char* text, float x, float y, int size, Rgba c) {
    int scale = size / 7;
    if (scale < 1) scale = 1;
    float cell = (float)scale;
    float cursor = x;
    rlBegin(RL_QUADS);
    rlColor4ub(c.r, c.g, c.b, c.a);
    for (const unsigned char* p = (const unsigned char*)text; *p; ++p) {
        const unsigned char* rows = glyph((char)*p);
        for (int row = 0; row < 5; row++) {
            for (int col = 0; col < 3; col++) {
                if (rows[row] & (1u << (2 - col))) {
                    quad(cursor + col * cell, y + row * cell, cell, cell);
                }
            }
        }
        cursor += 4 * cell;
    }
    rlEnd();
}

/* ---------------- 3D primitives ---------------- */

static void look_at(Vec3 eye, Vec3 target, Vec3 up) {
    Vec3 f = { target.x - eye.x, target.y - eye.y, target.z - eye.z };
    float fl = sqrtf(f.x * f.x + f.y * f.y + f.z * f.z);
    if (fl < 1e-6f) { f = (Vec3){0, 0, -1}; fl = 1; }
    f.x /= fl; f.y /= fl; f.z /= fl;
    Vec3 s = { f.y * up.z - f.z * up.y, f.z * up.x - f.x * up.z, f.x * up.y - f.y * up.x };
    float sl = sqrtf(s.x * s.x + s.y * s.y + s.z * s.z);
    if (sl < 1e-6f) sl = 1;
    s.x /= sl; s.y /= sl; s.z /= sl;
    Vec3 u = { s.y * f.z - s.z * f.y, s.z * f.x - s.x * f.z, s.x * f.y - s.y * f.x };
    float m[16] = {
        s.x, u.x, -f.x, 0,
        s.y, u.y, -f.y, 0,
        s.z, u.z, -f.z, 0,
        -(s.x * eye.x + s.y * eye.y + s.z * eye.z),
        -(u.x * eye.x + u.y * eye.y + u.z * eye.z),
        (f.x * eye.x + f.y * eye.y + f.z * eye.z), 1
    };
    rlMultMatrixf(m);
}

static void begin_3d(Vec3 eye, Vec3 target, float fovy) {
    float aspect = g_height > 0 ? (float)g_width / (float)g_height : 1.0f;
    float near_plane = 0.05f;
    double top = near_plane * tan((double)fovy * 3.141592653589793 / 360.0);
    double right = top * aspect;
    rlMatrixMode(RL_PROJECTION);
    rlLoadIdentity();
    rlFrustum(-right, right, -top, top, near_plane, 1000.0);
    rlMatrixMode(RL_MODELVIEW);
    rlLoadIdentity();
    look_at(eye, target, (Vec3){0, 1, 0});
    rlEnableDepthTest();
    g_in_3d = 1;
}

static void end_3d(void) {
    rlDrawRenderBatchActive();
    rlDisableDepthTest();
    g_in_3d = 0;
}

static void cube(float x, float y, float z, float w, float h, float l, Rgba c, int wire) {
    float hw = w / 2, hh = h / 2, hl = l / 2;
    rlPushMatrix();
    rlTranslatef(x, y, z);
    if (wire) {
        rlBegin(RL_LINES);
        rlColor4ub(c.r, c.g, c.b, c.a);
        const float v[8][3] = {
            {-hw,-hh,-hl},{ hw,-hh,-hl},{ hw, hh,-hl},{-hw, hh,-hl},
            {-hw,-hh, hl},{ hw,-hh, hl},{ hw, hh, hl},{-hw, hh, hl}
        };
        const int e[12][2] = {{0,1},{1,2},{2,3},{3,0},{4,5},{5,6},{6,7},{7,4},{0,4},{1,5},{2,6},{3,7}};
        for (int i = 0; i < 12; i++) {
            rlVertex3f(v[e[i][0]][0], v[e[i][0]][1], v[e[i][0]][2]);
            rlVertex3f(v[e[i][1]][0], v[e[i][1]][1], v[e[i][1]][2]);
        }
        rlEnd();
    } else {
        rlBegin(RL_QUADS);
        rlColor4ub(c.r, c.g, c.b, c.a);
        /* front / back */
        rlVertex3f(-hw,-hh, hl); rlVertex3f( hw,-hh, hl); rlVertex3f( hw, hh, hl); rlVertex3f(-hw, hh, hl);
        rlVertex3f( hw,-hh,-hl); rlVertex3f(-hw,-hh,-hl); rlVertex3f(-hw, hh,-hl); rlVertex3f( hw, hh,-hl);
        /* left / right */
        rlVertex3f(-hw,-hh,-hl); rlVertex3f(-hw,-hh, hl); rlVertex3f(-hw, hh, hl); rlVertex3f(-hw, hh,-hl);
        rlVertex3f( hw,-hh, hl); rlVertex3f( hw,-hh,-hl); rlVertex3f( hw, hh,-hl); rlVertex3f( hw, hh, hl);
        /* top / bottom */
        rlVertex3f(-hw, hh, hl); rlVertex3f( hw, hh, hl); rlVertex3f( hw, hh,-hl); rlVertex3f(-hw, hh,-hl);
        rlVertex3f(-hw,-hh,-hl); rlVertex3f( hw,-hh,-hl); rlVertex3f( hw,-hh, hl); rlVertex3f(-hw,-hh, hl);
        rlEnd();
    }
    rlPopMatrix();
}

static void sphere(float x, float y, float z, float radius, Rgba c, int wire) {
    const int rings = 10, slices = 16;
    rlPushMatrix();
    rlTranslatef(x, y, z);
    if (wire) {
        rlBegin(RL_LINES);
        rlColor4ub(c.r, c.g, c.b, c.a);
        for (int r = 0; r <= rings; r++) {
            float phi = 3.14159265f * (float)r / rings;
            for (int s = 0; s < slices; s++) {
                float t0 = 2 * 3.14159265f * (float)s / slices;
                float t1 = 2 * 3.14159265f * (float)(s + 1) / slices;
                rlVertex3f(radius * sinf(phi) * cosf(t0), radius * cosf(phi), radius * sinf(phi) * sinf(t0));
                rlVertex3f(radius * sinf(phi) * cosf(t1), radius * cosf(phi), radius * sinf(phi) * sinf(t1));
            }
        }
        rlEnd();
    } else {
        rlBegin(RL_QUADS);
        rlColor4ub(c.r, c.g, c.b, c.a);
        for (int r = 0; r < rings; r++) {
            float p0 = 3.14159265f * (float)r / rings;
            float p1 = 3.14159265f * (float)(r + 1) / rings;
            for (int s = 0; s < slices; s++) {
                float t0 = 2 * 3.14159265f * (float)s / slices;
                float t1 = 2 * 3.14159265f * (float)(s + 1) / slices;
                rlVertex3f(radius * sinf(p0) * cosf(t0), radius * cosf(p0), radius * sinf(p0) * sinf(t0));
                rlVertex3f(radius * sinf(p1) * cosf(t0), radius * cosf(p1), radius * sinf(p1) * sinf(t0));
                rlVertex3f(radius * sinf(p1) * cosf(t1), radius * cosf(p1), radius * sinf(p1) * sinf(t1));
                rlVertex3f(radius * sinf(p0) * cosf(t1), radius * cosf(p0), radius * sinf(p0) * sinf(t1));
            }
        }
        rlEnd();
    }
    rlPopMatrix();
}

static void cylinder(float x, float y, float z, float rt, float rb, float h, int slices, Rgba c) {
    if (slices < 3) slices = 3;
    float hh = h / 2;
    rlPushMatrix();
    rlTranslatef(x, y, z);
    rlBegin(RL_QUADS);
    rlColor4ub(c.r, c.g, c.b, c.a);
    for (int i = 0; i < slices; i++) {
        float a0 = 2 * 3.14159265f * (float)i / slices;
        float a1 = 2 * 3.14159265f * (float)(i + 1) / slices;
        rlVertex3f(rt * cosf(a0), hh, rt * sinf(a0));
        rlVertex3f(rb * cosf(a0), -hh, rb * sinf(a0));
        rlVertex3f(rb * cosf(a1), -hh, rb * sinf(a1));
        rlVertex3f(rt * cosf(a1), hh, rt * sinf(a1));
    }
    rlEnd();
    rlBegin(RL_TRIANGLES);
    rlColor4ub(c.r, c.g, c.b, c.a);
    for (int i = 0; i < slices; i++) {
        float a0 = 2 * 3.14159265f * (float)i / slices;
        float a1 = 2 * 3.14159265f * (float)(i + 1) / slices;
        rlVertex3f(0, hh, 0);
        rlVertex3f(rt * cosf(a0), hh, rt * sinf(a0));
        rlVertex3f(rt * cosf(a1), hh, rt * sinf(a1));
        rlVertex3f(0, -hh, 0);
        rlVertex3f(rb * cosf(a1), -hh, rb * sinf(a1));
        rlVertex3f(rb * cosf(a0), -hh, rb * sinf(a0));
    }
    rlEnd();
    rlPopMatrix();
}

static void plane3d(float x, float y, float z, float w, float l, Rgba c) {
    float hw = w / 2, hl = l / 2;
    rlPushMatrix();
    rlTranslatef(x, y, z);
    rlBegin(RL_QUADS);
    rlColor4ub(c.r, c.g, c.b, c.a);
    rlVertex3f(-hw, 0, hl);
    rlVertex3f( hw, 0, hl);
    rlVertex3f( hw, 0, -hl);
    rlVertex3f(-hw, 0, -hl);
    rlEnd();
    rlPopMatrix();
}

/* ---------------- Iskra natives ---------------- */

static bool g_init(VM* vm, int argc, Value* args, Value* out) {
    g_requested_width = argc >= 1 ? inum(args[0]) : 800;
    g_requested_height = argc >= 2 ? inum(args[1]) : 600;
    g_run_epoch = g_window_epoch;
    g_start_time = now_seconds();
    g_last_time = g_start_time;
    g_fps_time = g_start_time;
    g_frames = 0;
    g_fps = 0;
    g_active = 1;
    vm->gfx_active = true;
    int ready = egl_ready();
    *out = ISK_BOOL(ready);
    return true;
}

static bool g_close(VM* vm, int argc, Value* args, Value* out) {
    (void)argc; (void)args;
    g_active = 0;
    g_in_3d = 0;
    vm->gfx_active = false;
    *out = ISK_NIL;
    return true;
}

static bool g_begin(VM* vm, int argc, Value* args, Value* out) {
    (void)vm; (void)argc; (void)args;
    if (g_active && egl_ready()) set_2d();
    *out = ISK_NIL;
    return true;
}

static bool g_end(VM* vm, int argc, Value* args, Value* out) {
    (void)vm; (void)argc; (void)args;
    if (g_active && g_rl_ready && g_display != EGL_NO_DISPLAY) {
        rlDrawRenderBatchActive();
        eglSwapBuffers(g_display, g_egl_surface);
        double now = now_seconds();
        g_dt = now - g_last_time;
        g_last_time = now;
        g_frames++;
        if (now - g_fps_time >= 0.5) {
            g_fps = (int)(g_frames / (now - g_fps_time));
            g_frames = 0;
            g_fps_time = now;
        }
    }
    *out = ISK_NIL;
    return true;
}

static bool g_should_close(VM* vm, int argc, Value* args, Value* out) {
    (void)vm; (void)argc; (void)args;
    *out = ISK_BOOL(g_stop || g_window == NULL);
    return true;
}

static bool g_clear(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    if (g_active && argc >= 3 && egl_ready()) {
        rlClearColor((unsigned char)inum(args[0]), (unsigned char)inum(args[1]),
                     (unsigned char)inum(args[2]), 255);
        rlClearScreenBuffers();
    }
    *out = ISK_NIL;
    return true;
}

static bool g_circle(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    if (g_active && argc >= 4 && g_rl_ready) {
        float cx = (float)num(args[0]), cy = (float)num(args[1]), r = (float)num(args[2]);
        Rgba c = color_from(args[3]);
        rlBegin(RL_TRIANGLES);
        rlColor4ub(c.r, c.g, c.b, c.a);
        for (int i = 0; i < 32; i++) {
            float a0 = 2 * 3.14159265f * (float)i / 32;
            float a1 = 2 * 3.14159265f * (float)(i + 1) / 32;
            rlVertex3f(cx, cy, 0);
            rlVertex3f(cx + r * cosf(a0), cy + r * sinf(a0), 0);
            rlVertex3f(cx + r * cosf(a1), cy + r * sinf(a1), 0);
        }
        rlEnd();
    }
    *out = ISK_NIL;
    return true;
}

static bool g_circle_lines(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    if (g_active && argc >= 4 && g_rl_ready) {
        float cx = (float)num(args[0]), cy = (float)num(args[1]), r = (float)num(args[2]);
        Rgba c = color_from(args[3]);
        rlBegin(RL_LINES);
        rlColor4ub(c.r, c.g, c.b, c.a);
        for (int i = 0; i < 32; i++) {
            float a0 = 2 * 3.14159265f * (float)i / 32;
            float a1 = 2 * 3.14159265f * (float)(i + 1) / 32;
            rlVertex3f(cx + r * cosf(a0), cy + r * sinf(a0), 0);
            rlVertex3f(cx + r * cosf(a1), cy + r * sinf(a1), 0);
        }
        rlEnd();
    }
    *out = ISK_NIL;
    return true;
}

static bool g_rect(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    if (g_active && argc >= 5 && g_rl_ready)
        draw_rect((float)num(args[0]), (float)num(args[1]), (float)num(args[2]), (float)num(args[3]), color_from(args[4]));
    *out = ISK_NIL;
    return true;
}

static bool g_rect_lines(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    if (g_active && argc >= 5 && g_rl_ready) {
        float x = (float)num(args[0]), y = (float)num(args[1]);
        float w = (float)num(args[2]), h = (float)num(args[3]);
        Rgba c = color_from(args[4]);
        draw_line(x, y, x + w, y, c);
        draw_line(x + w, y, x + w, y + h, c);
        draw_line(x + w, y + h, x, y + h, c);
        draw_line(x, y + h, x, y, c);
    }
    *out = ISK_NIL;
    return true;
}

static bool g_line(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    if (g_active && argc >= 5 && g_rl_ready)
        draw_line((float)num(args[0]), (float)num(args[1]), (float)num(args[2]), (float)num(args[3]), color_from(args[4]));
    *out = ISK_NIL;
    return true;
}

static bool g_triangle(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    if (g_active && argc >= 7 && g_rl_ready) {
        Rgba c = color_from(args[6]);
        rlBegin(RL_TRIANGLES);
        rlColor4ub(c.r, c.g, c.b, c.a);
        rlVertex3f((float)num(args[0]), (float)num(args[1]), 0);
        rlVertex3f((float)num(args[2]), (float)num(args[3]), 0);
        rlVertex3f((float)num(args[4]), (float)num(args[5]), 0);
        rlEnd();
    }
    *out = ISK_NIL;
    return true;
}

static bool g_poly(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    if (g_active && argc >= 6 && g_rl_ready) {
        float cx = (float)num(args[0]), cy = (float)num(args[1]);
        int sides = inum(args[2]);
        float radius = (float)num(args[3]), rotation = (float)num(args[4]);
        Rgba c = color_from(args[5]);
        if (sides < 3) sides = 3;
        rlBegin(RL_TRIANGLES);
        rlColor4ub(c.r, c.g, c.b, c.a);
        for (int i = 0; i < sides; i++) {
            float a0 = rotation + 2 * 3.14159265f * (float)i / sides;
            float a1 = rotation + 2 * 3.14159265f * (float)(i + 1) / sides;
            rlVertex3f(cx, cy, 0);
            rlVertex3f(cx + radius * cosf(a0), cy + radius * sinf(a0), 0);
            rlVertex3f(cx + radius * cosf(a1), cy + radius * sinf(a1), 0);
        }
        rlEnd();
    }
    *out = ISK_NIL;
    return true;
}

static bool g_text(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    if (g_active && argc >= 5 && g_rl_ready)
        draw_text(text_arg(args[2]), (float)num(args[0]), (float)num(args[1]), inum(args[3]), color_from(args[4]));
    *out = ISK_NIL;
    return true;
}

static bool g_text_width(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    *out = ISK_INT(argc >= 2 ? text_width(text_arg(args[0]), inum(args[1])) : 0);
    return true;
}

static bool g_draw_fps(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    if (g_active && argc >= 2 && g_rl_ready) {
        char text[32];
        snprintf(text, sizeof(text), "%d FPS", g_fps);
        draw_text(text, (float)num(args[0]), (float)num(args[1]), 20, (Rgba){0, 228, 48, 255});
    }
    *out = ISK_NIL;
    return true;
}

static bool g_mouse_button(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    *out = ISK_BOOL(argc >= 1 && inum(args[0]) == 0 && g_touch_down);
    return true;
}

static bool g_mouse_pressed(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    bool result = argc >= 1 && inum(args[0]) == 0 && g_touch_pressed;
    if (result) g_touch_pressed = 0;
    *out = ISK_BOOL(result);
    return true;
}

static bool g_get_mouse_x(VM* vm, int argc, Value* args, Value* out) {
    (void)vm; (void)argc; (void)args;
    *out = ISK_INT(g_mouse_x);
    return true;
}

static bool g_get_mouse_y(VM* vm, int argc, Value* args, Value* out) {
    (void)vm; (void)argc; (void)args;
    *out = ISK_INT(g_mouse_y);
    return true;
}

static bool g_zero(VM* vm, int argc, Value* args, Value* out) {
    (void)vm; (void)argc; (void)args;
    *out = ISK_INT(0);
    return true;
}

static bool g_false(VM* vm, int argc, Value* args, Value* out) {
    (void)vm; (void)argc; (void)args;
    *out = ISK_BOOL(false);
    return true;
}

static bool g_time(VM* vm, int argc, Value* args, Value* out) {
    (void)vm; (void)argc; (void)args;
    *out = ISK_FLOAT(now_seconds() - g_start_time);
    return true;
}

static bool g_get_dt(VM* vm, int argc, Value* args, Value* out) {
    (void)vm; (void)argc; (void)args;
    *out = ISK_FLOAT(g_dt);
    return true;
}

static bool g_get_fps(VM* vm, int argc, Value* args, Value* out) {
    (void)vm; (void)argc; (void)args;
    *out = ISK_INT(g_fps);
    return true;
}

static bool g_get_width(VM* vm, int argc, Value* args, Value* out) {
    (void)vm; (void)argc; (void)args;
    *out = ISK_INT(g_width);
    return true;
}

static bool g_get_height(VM* vm, int argc, Value* args, Value* out) {
    (void)vm; (void)argc; (void)args;
    *out = ISK_INT(g_height);
    return true;
}

static bool g_rgba(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    int r = argc >= 1 ? inum(args[0]) : 0;
    int g = argc >= 2 ? inum(args[1]) : 0;
    int b = argc >= 3 ? inum(args[2]) : 0;
    int a = argc >= 4 ? inum(args[3]) : 255;
    *out = ISK_INT((int64_t)((1ULL << 32) | ((uint64_t)(a & 255) << 24) |
                             ((uint64_t)(r & 255) << 16) | ((uint64_t)(g & 255) << 8) | (uint64_t)(b & 255)));
    return true;
}

static bool g_color(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    int r = argc >= 1 ? inum(args[0]) : 0;
    int g = argc >= 2 ? inum(args[1]) : 0;
    int b = argc >= 3 ? inum(args[2]) : 0;
    *out = ISK_INT(((int64_t)(r & 255) << 16) | ((int64_t)(g & 255) << 8) | (int64_t)(b & 255));
    return true;
}

static bool g_random_color(VM* vm, int argc, Value* args, Value* out) {
    (void)vm; (void)argc; (void)args;
    static unsigned int seed = 1;
    seed = seed * 1664525u + 1013904223u;
    *out = ISK_INT((int64_t)(0xFF000000u | ((seed >> 16) & 0xFF) << 16 |
                             ((seed >> 8) & 0xFF) << 8 | (seed & 0xFF)));
    return true;
}

static bool g_noop(VM* vm, int argc, Value* args, Value* out) {
    (void)vm; (void)argc; (void)args;
    *out = ISK_NIL;
    return true;
}

static bool g_begin3d(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    if (g_active && g_rl_ready) {
        Vec3 eye = {10, 10, 10}, target = {0, 0, 0};
        if (argc >= 6) {
            eye = (Vec3){(float)num(args[0]), (float)num(args[1]), (float)num(args[2])};
            target = (Vec3){(float)num(args[3]), (float)num(args[4]), (float)num(args[5])};
        }
        float fovy = argc >= 7 ? (float)num(args[6]) : 45.0f;
        begin_3d(eye, target, fovy);
    }
    *out = ISK_NIL;
    return true;
}

static bool g_end3d(VM* vm, int argc, Value* args, Value* out) {
    (void)vm; (void)argc; (void)args;
    if (g_in_3d) end_3d();
    *out = ISK_NIL;
    return true;
}

static bool g_cube(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    if (argc >= 7) cube((float)num(args[0]), (float)num(args[1]), (float)num(args[2]),
                        (float)num(args[3]), (float)num(args[4]), (float)num(args[5]), color_from(args[6]), 0);
    *out = ISK_NIL;
    return true;
}

static bool g_cube_wires(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    if (argc >= 7) cube((float)num(args[0]), (float)num(args[1]), (float)num(args[2]),
                        (float)num(args[3]), (float)num(args[4]), (float)num(args[5]), color_from(args[6]), 1);
    *out = ISK_NIL;
    return true;
}

static bool g_sphere(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    if (argc >= 5) sphere((float)num(args[0]), (float)num(args[1]), (float)num(args[2]),
                          (float)num(args[3]), color_from(args[4]), 0);
    *out = ISK_NIL;
    return true;
}

static bool g_sphere_wires(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    if (argc >= 5) sphere((float)num(args[0]), (float)num(args[1]), (float)num(args[2]),
                          (float)num(args[3]), color_from(args[4]), 1);
    *out = ISK_NIL;
    return true;
}

static bool g_cylinder(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    if (argc >= 8) cylinder((float)num(args[0]), (float)num(args[1]), (float)num(args[2]),
                            (float)num(args[3]), (float)num(args[4]), (float)num(args[5]),
                            inum(args[6]), color_from(args[7]));
    *out = ISK_NIL;
    return true;
}

static bool g_plane(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    if (argc >= 6) plane3d((float)num(args[0]), (float)num(args[1]), (float)num(args[2]),
                           (float)num(args[3]), (float)num(args[4]), color_from(args[5]));
    *out = ISK_NIL;
    return true;
}

static bool g_line3d(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    if (argc >= 7) {
        Rgba c = color_from(args[6]);
        rlBegin(RL_LINES);
        rlColor4ub(c.r, c.g, c.b, c.a);
        rlVertex3f((float)num(args[0]), (float)num(args[1]), (float)num(args[2]));
        rlVertex3f((float)num(args[3]), (float)num(args[4]), (float)num(args[5]));
        rlEnd();
    }
    *out = ISK_NIL;
    return true;
}

static bool g_grid(VM* vm, int argc, Value* args, Value* out) {
    (void)vm;
    if (argc >= 2) {
        int slices = inum(args[0]);
        float spacing = (float)num(args[1]);
        if (slices < 1) slices = 1;
        float half = slices * spacing / 2;
        rlBegin(RL_LINES);
        rlColor4ub(120, 120, 120, 255);
        for (int i = 0; i <= slices; i++) {
            float p = -half + i * spacing;
            rlVertex3f(-half, 0, p); rlVertex3f(half, 0, p);
            rlVertex3f(p, 0, -half); rlVertex3f(p, 0, half);
        }
        rlEnd();
    }
    *out = ISK_NIL;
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
    add_gfx(vm, map, "init", g_init, -1);
    add_gfx(vm, map, "close", g_close, 0);
    add_gfx(vm, map, "begin", g_begin, 0);
    add_gfx(vm, map, "end", g_end, 0);
    add_gfx(vm, map, "frame", g_end, 0);
    add_gfx(vm, map, "should_close", g_should_close, 0);
    add_gfx(vm, map, "clear", g_clear, -1);
    add_gfx(vm, map, "circle", g_circle, -1);
    add_gfx(vm, map, "circle_lines", g_circle_lines, -1);
    add_gfx(vm, map, "rect", g_rect, -1);
    add_gfx(vm, map, "rect_lines", g_rect_lines, -1);
    add_gfx(vm, map, "line", g_line, -1);
    add_gfx(vm, map, "triangle", g_triangle, -1);
    add_gfx(vm, map, "poly", g_poly, -1);
    add_gfx(vm, map, "text", g_text, -1);
    add_gfx(vm, map, "text_width", g_text_width, -1);
    add_gfx(vm, map, "draw_fps", g_draw_fps, -1);
    add_gfx(vm, map, "key", g_false, -1);
    add_gfx(vm, map, "key_pressed", g_false, -1);
    add_gfx(vm, map, "key_released", g_false, -1);
    add_gfx(vm, map, "mouse_button", g_mouse_button, -1);
    add_gfx(vm, map, "mouse_pressed", g_mouse_pressed, -1);
    add_gfx(vm, map, "mouse_x", g_get_mouse_x, 0);
    add_gfx(vm, map, "mouse_y", g_get_mouse_y, 0);
    add_gfx(vm, map, "wheel", g_zero, 0);
    add_gfx(vm, map, "time", g_time, 0);
    add_gfx(vm, map, "dt", g_get_dt, 0);
    add_gfx(vm, map, "fps", g_get_fps, 0);
    add_gfx(vm, map, "set_fps", g_noop, -1);
    add_gfx(vm, map, "width", g_get_width, 0);
    add_gfx(vm, map, "height", g_get_height, 0);
    add_gfx(vm, map, "rgba", g_rgba, -1);
    add_gfx(vm, map, "color", g_color, -1);
    add_gfx(vm, map, "random_color", g_random_color, 0);
    add_gfx(vm, map, "screenshot", g_noop, -1);
    add_gfx(vm, map, "begin3d", g_begin3d, -1);
    add_gfx(vm, map, "end3d", g_end3d, 0);
    add_gfx(vm, map, "cube", g_cube, -1);
    add_gfx(vm, map, "cube_wires", g_cube_wires, -1);
    add_gfx(vm, map, "sphere", g_sphere, -1);
    add_gfx(vm, map, "sphere_wires", g_sphere_wires, -1);
    add_gfx(vm, map, "cylinder", g_cylinder, -1);
    add_gfx(vm, map, "plane", g_plane, -1);
    add_gfx(vm, map, "line3d", g_line3d, -1);
    add_gfx(vm, map, "grid", g_grid, -1);
    isk_define_global(vm, "gfx", ISK_OBJ(map));
    isk_vm_pop(vm);
}
