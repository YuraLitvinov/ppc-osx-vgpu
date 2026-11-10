/* Value-only GL tests: every check prints "name = value" lines; run the same binary on the host (oracle) and in the
 * guest and diff the output.  No images are compared, only checksums / integers.
 *   gltv [test ...]      (no args: all tests)       build: gcc -O1 -o gltv gltv.c -lGL -lX11
 * Tests are limited to GL calls OpenArena's renderer_opengl1 makes. */
#define GL_GLEXT_PROTOTYPES 1
#include <GL/gl.h>
#include <GL/glext.h>
#include <GL/glx.h>
#include <X11/Xlib.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define WIN 256
static int alpha_bits; /* window framebuffer alpha bits: 0 means readback alpha is always 255 */

static void out(const char *name, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
static const char *cur;
static void out(const char *name, const char *fmt, ...)
{
    va_list ap;
    printf("%s.%s = ", cur, name);
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
    printf("\n");
}
static unsigned crc(const unsigned char *p, size_t n)
{
    unsigned h = 2166136261u;
    for (size_t i = 0; i < n; i++)
        h = (h ^ p[i]) * 16777619u;
    return h;
}
static unsigned lcg_state;
static unsigned char rnd(void)
{
    lcg_state = lcg_state * 1664525u + 1013904223u;
    return lcg_state >> 24;
}
static void fill(unsigned char *p, size_t n, unsigned seed)
{
    lcg_state = seed;
    for (size_t i = 0; i < n; i++)
        p[i] = rnd();
}
static void hexhead(const char *name, const unsigned char *p, size_t n)
{
    char b[200];
    size_t m = n > 24 ? 24 : n;
    for (size_t i = 0; i < m; i++)
        sprintf(b + 2 * i, "%02x", p[i]);
    out(name, "%s", b);
}
static const char *err(void)
{
    static char b[16];
    GLenum e = glGetError(), first = e;
    while (e != GL_NO_ERROR)
        e = glGetError();
    sprintf(b, "0x%x", first);
    return b;
}

struct fmt {
    const char *name;
    GLint internal;
    GLenum format;
    int comps;
};
static const struct fmt fmts[] = {
    {"rgba8", GL_RGBA8, GL_RGBA, 4},
    {"rgb8", GL_RGB8, GL_RGB, 3},
    {"lum8", GL_LUMINANCE8, GL_LUMINANCE, 1},
    {"alpha8", GL_ALPHA8, GL_ALPHA, 1},
    {"lumalpha8", GL_LUMINANCE8_ALPHA8, GL_LUMINANCE_ALPHA, 2},
};
static const int sizes[][2] = {{1, 1},  {2, 2},   {3, 2},  {4, 4},   {5, 3},   {8, 8},   {16, 16},
                               {17, 9}, {20, 10}, {32, 32}, {64, 64}, {100, 3}, {128, 128}};
#define NS (int)(sizeof sizes / sizeof sizes[0])
#define NF (int)(sizeof fmts / sizeof fmts[0])

static void nearest(void)
{
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
}

/* Draws the bound texture 1:1 at (0,0) and returns the WxH readback as RGBA. */
static void draw_readback(int w, int h, unsigned char *rgba)
{
    glViewport(0, 0, WIN, WIN);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0, WIN, 0, WIN, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_ALPHA_TEST);
    glEnable(GL_TEXTURE_2D);
    glTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE);
    glClearColor(0, 0, 0, 0);
    glClear(GL_COLOR_BUFFER_BIT);
    glColor4f(1, 1, 1, 1);
    glBegin(GL_QUADS);
    glTexCoord2f(0, 0); glVertex2f(0, 0);
    glTexCoord2f(1, 0); glVertex2f(w, 0);
    glTexCoord2f(1, 1); glVertex2f(w, h);
    glTexCoord2f(0, 1); glVertex2f(0, h);
    glEnd();
    glReadBuffer(GL_BACK);
    glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
}

/* expected RGBA of a texel after GL_REPLACE */
static void expect(const struct fmt *f, const unsigned char *src, size_t i, unsigned char *e)
{
    const unsigned char *s = src + i * f->comps;
    switch (f->comps) {
    case 4: memcpy(e, s, 4); break;
    case 3: e[0] = s[0]; e[1] = s[1]; e[2] = s[2]; e[3] = 255; break;
    default:
        if (f->format == GL_LUMINANCE) { e[0] = e[1] = e[2] = s[0]; e[3] = 255; }
        else if (f->format == GL_ALPHA) { e[0] = e[1] = e[2] = 255; e[3] = s[0]; }
        else { e[0] = e[1] = e[2] = s[0]; e[3] = s[1]; }
    }
    if (!alpha_bits)
        e[3] = 255;
}

/* glTexImage2D -> glGetTexImage round trip, and a 1:1 textured draw read back with glReadPixels. */
static void t_teximage(void)
{
    for (int fi = 0; fi < NF; fi++)
        for (int si = 0; si < NS; si++) {
            const struct fmt *f = &fmts[fi];
            int w = sizes[si][0], h = sizes[si][1];
            size_t n = (size_t)w * h * f->comps;
            unsigned char *src = malloc(n), *back = calloc(1, n), *px = calloc(1, (size_t)w * h * 4);
            unsigned char e[4];
            char key[64];
            fill(src, n, 1000 + fi * 100 + si);
            GLuint t;
            glGenTextures(1, &t);
            glBindTexture(GL_TEXTURE_2D, t);
            nearest();
            glTexImage2D(GL_TEXTURE_2D, 0, f->internal, w, h, 0, f->format, GL_UNSIGNED_BYTE, src);
            sprintf(key, "%s.%dx%d.up_err", f->name, w, h);
            out(key, "%s", err());
            glGetTexImage(GL_TEXTURE_2D, 0, f->format, GL_UNSIGNED_BYTE, back);
            sprintf(key, "%s.%dx%d.get", f->name, w, h);
            out(key, "crc %08x same %d err %s", crc(back, n), memcmp(src, back, n) == 0, err());
            draw_readback(w, h, px);
            int bad = 0;
            for (size_t i = 0; i < (size_t)w * h; i++) {
                expect(f, src, i, e);
                if (memcmp(e, px + i * 4, 4))
                    bad++;
            }
            sprintf(key, "%s.%dx%d.draw", f->name, w, h);
            out(key, "crc %08x badtexels %d err %s", crc(px, (size_t)w * h * 4), bad, err());
            glDeleteTextures(1, &t);
            free(src); free(back); free(px);
        }
}

/* glTexSubImage2D into a zeroed base image */
static void t_texsub(void)
{
    static const int cases[][6] = {{16, 16, 3, 5, 7, 4}, {32, 32, 0, 0, 32, 1}, {20, 10, 5, 2, 15, 8},
                                   {8, 8, 1, 1, 1, 1},   {64, 64, 13, 21, 30, 17}, {5, 3, 4, 2, 1, 1}};
    for (int c = 0; c < 6; c++) {
        int w = cases[c][0], h = cases[c][1], x = cases[c][2], y = cases[c][3], sw = cases[c][4], sh = cases[c][5];
        unsigned char *zero = calloc(1, (size_t)w * h * 4), *sub = malloc((size_t)sw * sh * 4);
        unsigned char *back = calloc(1, (size_t)w * h * 4), *px = calloc(1, (size_t)w * h * 4);
        char key[64];
        fill(sub, (size_t)sw * sh * 4, 77 + c);
        GLuint t;
        glGenTextures(1, &t);
        glBindTexture(GL_TEXTURE_2D, t);
        nearest();
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, zero);
        glTexSubImage2D(GL_TEXTURE_2D, 0, x, y, sw, sh, GL_RGBA, GL_UNSIGNED_BYTE, sub);
        sprintf(key, "%dx%d_%d_%d_%dx%d.err", w, h, x, y, sw, sh);
        out(key, "%s", err());
        glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, back);
        sprintf(key, "%dx%d_%d_%d_%dx%d.get", w, h, x, y, sw, sh);
        out(key, "crc %08x", crc(back, (size_t)w * h * 4));
        draw_readback(w, h, px);
        sprintf(key, "%dx%d_%d_%d_%dx%d.draw", w, h, x, y, sw, sh);
        int same = 1;
        for (size_t i = 0; i < (size_t)w * h * 4; i++)
            if (px[i] != back[i] && !(i % 4 == 3 && !alpha_bits))
                same = 0;
        out(key, "crc %08x same_as_get %d", crc(px, (size_t)w * h * 4), same);
        glDeleteTextures(1, &t);
        free(zero); free(sub); free(back); free(px);
    }
}

/* explicit mip chains: every level read back */
static void t_mips(void)
{
    static const int base[][2] = {{16, 16}, {32, 8}, {20, 10}, {64, 64}};
    for (int b = 0; b < 4; b++) {
        int w = base[b][0], h = base[b][1], l = 0;
        GLuint t;
        glGenTextures(1, &t);
        glBindTexture(GL_TEXTURE_2D, t);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST_MIPMAP_NEAREST);
        for (;; l++) {
            size_t n = (size_t)w * h * 4;
            unsigned char *s = malloc(n), *r = calloc(1, n);
            char key[64];
            fill(s, n, 500 + b * 10 + l);
            glTexImage2D(GL_TEXTURE_2D, l, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, s);
            glGetTexImage(GL_TEXTURE_2D, l, GL_RGBA, GL_UNSIGNED_BYTE, r);
            sprintf(key, "%dx%d.level%d", base[b][0], base[b][1], l);
            out(key, "%dx%d crc %08x same %d err %s", w, h, crc(r, n), memcmp(s, r, n) == 0, err());
            free(s); free(r);
            if (w == 1 && h == 1)
                break;
            w = w > 1 ? w / 2 : 1;
            h = h > 1 ? h / 2 : 1;
        }
        glDeleteTextures(1, &t);
    }
}

/* solid 1x1 textures drawn in a quad: channel order / replace / modulate */
static void t_solid(void)
{
    static const unsigned char col[][4] = {{255, 0, 0, 255}, {0, 255, 0, 255}, {0, 0, 255, 255},
                                           {255, 255, 0, 255}, {10, 20, 30, 40}, {200, 100, 50, 128}};
    for (int i = 0; i < 6; i++) {
        unsigned char px[4];
        char key[32];
        GLuint t;
        glGenTextures(1, &t);
        glBindTexture(GL_TEXTURE_2D, t);
        nearest();
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, col[i]);
        draw_readback(1, 1, px);
        sprintf(key, "replace%d", i);
        out(key, "%d %d %d %d", px[0], px[1], px[2], px[3]);
        glTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
        glColor4f(0.5f, 1.0f, 0.25f, 1.0f);
        glBegin(GL_QUADS);
        glTexCoord2f(0, 0); glVertex2f(0, 0);
        glTexCoord2f(1, 0); glVertex2f(1, 0);
        glTexCoord2f(1, 1); glVertex2f(1, 1);
        glTexCoord2f(0, 1); glVertex2f(0, 1);
        glEnd();
        glReadPixels(0, 0, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, px);
        sprintf(key, "modulate%d", i);
        out(key, "%d %d %d %d", px[0], px[1], px[2], px[3]);
        glDeleteTextures(1, &t);
    }
}

/* texture binding state across units */
static void t_units(void)
{
    GLuint t[3];
    GLint v, n = 0;
    glGenTextures(3, t);
    glGetIntegerv(GL_MAX_TEXTURE_UNITS, &n);
    out("max_units_ge2", "%d", n >= 2);
    for (int u = 0; u < 2; u++) {
        glActiveTexture(GL_TEXTURE0 + u);
        glBindTexture(GL_TEXTURE_2D, t[u]);
    }
    for (int u = 0; u < 2; u++) {
        char key[32];
        glActiveTexture(GL_TEXTURE0 + u);
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &v);
        sprintf(key, "bound%d", u);
        out(key, "%s", v == (GLint)t[u] ? "ok" : "wrong");
    }
    glClientActiveTextureARB(GL_TEXTURE1_ARB);
    glGetIntegerv(GL_CLIENT_ACTIVE_TEXTURE, &v);
    out("client_active", "0x%x", v);
    glClientActiveTextureARB(GL_TEXTURE0_ARB);
    glActiveTexture(GL_TEXTURE0);
    out("err", "%s", err());
    glDeleteTextures(3, t);
}

/* multitexture: two units, modulate, drawn from client arrays with glDrawElements */
static void t_multitex(void)
{
    unsigned char a[4 * 4 * 4], b[4 * 4 * 4], px[8 * 8 * 4];
    GLuint t[2];
    fill(a, sizeof a, 9001);
    fill(b, sizeof b, 9002);
    glGenTextures(2, t);
    for (int u = 0; u < 2; u++) {
        glActiveTexture(GL_TEXTURE0 + u);
        glBindTexture(GL_TEXTURE_2D, t[u]);
        nearest();
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 4, 4, 0, GL_RGBA, GL_UNSIGNED_BYTE, u ? b : a);
        glEnable(GL_TEXTURE_2D);
        glTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, u ? GL_MODULATE : GL_REPLACE);
    }
    float vtx[] = {0, 0, 8, 0, 8, 8, 0, 8};
    float tc[] = {0, 0, 1, 0, 1, 1, 0, 1};
    unsigned short idx[] = {0, 1, 2, 0, 2, 3};
    glViewport(0, 0, WIN, WIN);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0, WIN, 0, WIN, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glClearColor(0, 0, 0, 0);
    glClear(GL_COLOR_BUFFER_BIT);
    glColor4f(1, 1, 1, 1);
    glEnableClientState(GL_VERTEX_ARRAY);
    glVertexPointer(2, GL_FLOAT, 0, vtx);
    for (int u = 0; u < 2; u++) {
        glClientActiveTextureARB(GL_TEXTURE0_ARB + u);
        glEnableClientState(GL_TEXTURE_COORD_ARRAY);
        glTexCoordPointer(2, GL_FLOAT, 0, tc);
    }
    glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_SHORT, idx);
    glReadBuffer(GL_BACK);
    glReadPixels(0, 0, 8, 8, GL_RGBA, GL_UNSIGNED_BYTE, px);
    out("draw", "crc %08x err %s", crc(px, sizeof px), err());
    hexhead("head", px, sizeof px);
    for (int u = 1; u >= 0; u--) {
        glClientActiveTextureARB(GL_TEXTURE0_ARB + u);
        glDisableClientState(GL_TEXTURE_COORD_ARRAY);
        glActiveTexture(GL_TEXTURE0 + u);
        glDisable(GL_TEXTURE_2D);
    }
    glDisableClientState(GL_VERTEX_ARRAY);
    glDeleteTextures(2, t);
}

/* per-fragment state, observed through GL_SAMPLES_PASSED counts and 1x1 readbacks */
static GLuint count(int x0, int y0, int x1, int y1, float z)
{
    GLuint q, r = 0;
    glGenQueries(1, &q);
    glBeginQuery(GL_SAMPLES_PASSED, q);
    glBegin(GL_QUADS);
    glVertex3f(x0, y0, z); glVertex3f(x1, y0, z); glVertex3f(x1, y1, z); glVertex3f(x0, y1, z);
    glEnd();
    glEndQuery(GL_SAMPLES_PASSED);
    glGetQueryObjectuiv(q, GL_QUERY_RESULT, &r);
    glDeleteQueries(1, &q);
    return r;
}
static void t_occlusion(void)
{
    glViewport(0, 0, WIN, WIN);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0, WIN, 0, WIN, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glDepthFunc(GL_LESS);
    glClearDepth(1.0);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    out("alpha_bits", "%d", alpha_bits);
    out("full16", "%u", count(0, 0, 16, 16, 0.0f));
    out("offscreen_clip", "%u", count(-8, 0, 8, 16, 0.0f));
    out("behind", "%u", count(0, 0, 16, 16, -0.5f));
    glDepthFunc(GL_ALWAYS);
    out("always", "%u", count(0, 0, 16, 16, 0.5f));
    glDepthFunc(GL_LESS);
    glClear(GL_DEPTH_BUFFER_BIT);
    glEnable(GL_SCISSOR_TEST);
    glScissor(4, 4, 5, 3);
    out("scissor5x3", "%u", count(0, 0, 64, 64, 0.5f));
    glDisable(GL_SCISSOR_TEST);
    glClear(GL_DEPTH_BUFFER_BIT);
    glDepthMask(GL_FALSE);
    out("depthmask_off_1", "%u", count(0, 0, 10, 10, 0.5f));
    out("depthmask_off_2", "%u", count(0, 0, 10, 10, 0.0f));
    glDepthMask(GL_TRUE);
    glClear(GL_DEPTH_BUFFER_BIT);
    glEnable(GL_ALPHA_TEST);
    glAlphaFunc(GL_GREATER, 0.5f);
    glColor4f(1, 1, 1, 0.25f);
    out("alpha_reject", "%u", count(0, 0, 10, 10, -0.9f));
    glColor4f(1, 1, 1, 0.75f);
    out("alpha_pass", "%u", count(20, 20, 30, 30, -0.9f));
    glDisable(GL_ALPHA_TEST);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    out("cull_ccw_front", "%u", count(40, 40, 50, 50, -0.9f));
    glCullFace(GL_FRONT);
    out("cull_ccw_cullfront", "%u", count(60, 60, 70, 70, -0.9f));
    glDisable(GL_CULL_FACE);
    glEnable(GL_STENCIL_TEST);
    glStencilFunc(GL_ALWAYS, 1, 0xff);
    glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);
    out("err", "%s", err());
    glDisable(GL_STENCIL_TEST);
    glDisable(GL_DEPTH_TEST);
}

/* clears and colour/depth readback */
static void t_clear(void)
{
    unsigned char px[4];
    float d = -1;
    glDisable(GL_SCISSOR_TEST);
    glClearColor(0.2f, 0.4f, 0.6f, 0.8f);
    glClear(GL_COLOR_BUFFER_BIT);
    glReadBuffer(GL_BACK);
    glReadPixels(5, 5, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, px);
    out("color", "%d %d %d %d", px[0], px[1], px[2], px[3]);
    glColorMask(GL_TRUE, GL_FALSE, GL_TRUE, GL_FALSE);
    glClearColor(1, 1, 1, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glReadPixels(5, 5, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, px);
    out("colormask", "%d %d %d %d", px[0], px[1], px[2], px[3]);
    glClearDepth(0.25);
    glClear(GL_DEPTH_BUFFER_BIT);
    glReadPixels(5, 5, 1, 1, GL_DEPTH_COMPONENT, GL_FLOAT, &d);
    out("depth_ge_0.24_le_0.26", "%d", d > 0.24f && d < 0.26f);
    out("err", "%s", err());
}

/* driver-reported values: informational, expected to differ between GPUs */
static void t_info(void)
{
    GLint v;
    out("renderer", "%s", glGetString(GL_RENDERER));
    out("version", "%s", glGetString(GL_VERSION));
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &v);
    out("max_tex", "%d", v);
    glGetIntegerv(GL_MAX_TEXTURE_UNITS, &v);
    out("max_units", "%d", v);
    out("err", "%s", err());
}

static const struct { const char *name; void (*fn)(void); int info; } tests[] = {
    {"teximage", t_teximage, 0}, {"texsub", t_texsub, 0},     {"mips", t_mips, 0},
    {"solid", t_solid, 0},       {"units", t_units, 0},       {"multitex", t_multitex, 0},
    {"occlusion", t_occlusion, 0}, {"clear", t_clear, 0},     {"info", t_info, 1},
};

int main(int argc, char **argv)
{
    Display *d = XOpenDisplay(NULL);
    if (!d) { fprintf(stderr, "no display\n"); return 2; }
    int attr[] = {GLX_RGBA, GLX_DOUBLEBUFFER, GLX_DEPTH_SIZE, 16, GLX_STENCIL_SIZE, 8, None};
    XVisualInfo *vi = glXChooseVisual(d, 0, attr);
    if (!vi) { fprintf(stderr, "no visual\n"); return 2; }
    XSetWindowAttributes swa;
    swa.border_pixel = 0;
    swa.colormap = XCreateColormap(d, RootWindow(d, 0), vi->visual, AllocNone);
    Window w = XCreateWindow(d, RootWindow(d, 0), 0, 0, WIN, WIN, 0, vi->depth, InputOutput, vi->visual,
                             CWBorderPixel | CWColormap, &swa);
    XMapWindow(d, w);
    GLXContext c = glXCreateContext(d, vi, 0, True);
    if (!c || !glXMakeCurrent(d, w, c)) { fprintf(stderr, "no context\n"); return 2; }
    glGetIntegerv(GL_ALPHA_BITS, &alpha_bits);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    for (size_t i = 0; i < sizeof tests / sizeof tests[0]; i++) {
        int run = argc < 2;
        for (int a = 1; a < argc; a++)
            if (!strcmp(argv[a], tests[i].name))
                run = 1;
        if (!run)
            continue;
        cur = tests[i].name;
        fflush(stdout);
        err();
        tests[i].fn();
        fflush(stdout);
    }
    return 0;
}
