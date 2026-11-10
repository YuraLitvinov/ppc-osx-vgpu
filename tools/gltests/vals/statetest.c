/* Draw-state grid, modelled on what ioquake3's GL1 renderer does (client arrays, GL_UNSIGNED_BYTE colours,
 * MODULATE, blending, alpha test, multitexture).  Mid-range texel/colour values so saturation shows.
 * One 32x32 cell per case (8x8 gradient texture magnified 4x, NEAREST), over a mid-grey background.
 *   statetest            draw and stay up (guest)        statetest out.raw   dump W*H*3 RGB (host) */
#include <GL/gl.h>
#include <GL/glx.h>
#include <X11/Xlib.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#define GL_GLEXT_PROTOTYPES 1
#include <GL/glext.h>
#define W 640
#define H 480
#define CELL 32
#define COLS 8

struct tc {
    const char *name;
    GLenum sf, df;       /* 0: blend off */
    int alpha_test;      /* GL_GREATER 0.5 */
    GLenum env;          /* unit 0 env mode */
    unsigned char col[4];
    int two_units;       /* second unit: lightmap-like modulate texture */
    GLenum env1;
    int use_array_col;   /* colour from a GL_UNSIGNED_BYTE array instead of glColor */
};
static const struct tc cases[] = {
    {"replace", 0, 0, 0, GL_REPLACE, {255, 255, 255, 255}, 0, 0, 0},
    {"modulate white", 0, 0, 0, GL_MODULATE, {255, 255, 255, 255}, 0, 0, 0},
    {"modulate 128,64,255,200", 0, 0, 0, GL_MODULATE, {128, 64, 255, 200}, 0, 0, 0},
    {"modulate arraycol", 0, 0, 0, GL_MODULATE, {128, 64, 255, 200}, 0, 0, 1},
    {"blend sa/1-sa", GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, 0, GL_MODULATE, {255, 255, 255, 255}, 0, 0, 0},
    {"blend sa/1-sa col a128", GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, 0, GL_MODULATE, {200, 100, 50, 128}, 0, 0, 1},
    {"blend one/one", GL_ONE, GL_ONE, 0, GL_MODULATE, {128, 128, 128, 255}, 0, 0, 0},
    {"blend dst/zero", GL_DST_COLOR, GL_ZERO, 0, GL_MODULATE, {255, 255, 255, 255}, 0, 0, 0},
    {"blend sa/one", GL_SRC_ALPHA, GL_ONE, 0, GL_MODULATE, {255, 255, 255, 255}, 0, 0, 0},
    {"blend 1/1-sa", GL_ONE, GL_ONE_MINUS_SRC_ALPHA, 0, GL_MODULATE, {255, 255, 255, 255}, 0, 0, 0},
    {"blend dst/src", GL_DST_COLOR, GL_SRC_COLOR, 0, GL_MODULATE, {200, 200, 200, 255}, 0, 0, 0},
    {"alpha test >0.5 replace", 0, 0, 1, GL_REPLACE, {255, 255, 255, 255}, 0, 0, 0},
    {"alpha test >0.5 modulate", 0, 0, 1, GL_MODULATE, {255, 255, 255, 128}, 0, 0, 0},
    {"2 units modulate+modulate", 0, 0, 0, GL_MODULATE, {255, 255, 255, 255}, 1, GL_MODULATE, 0},
    {"2 units replace+modulate", 0, 0, 0, GL_REPLACE, {255, 255, 255, 255}, 1, GL_MODULATE, 0},
    {"2 units modulate+add", 0, 0, 0, GL_MODULATE, {200, 200, 200, 255}, 1, GL_ADD, 0},
    {"2 units blend sa/1-sa", GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, 0, GL_MODULATE, {255, 255, 255, 255}, 1, GL_MODULATE, 0},
};
#define N (int)(sizeof cases / sizeof cases[0])

static GLuint mktex(int id)
{
    unsigned char p[8 * 8 * 4];
    for (int y = 0; y < 8; y++)
        for (int x = 0; x < 8; x++) {
            unsigned char *q = p + (y * 8 + x) * 4;
            if (id == 0) { q[0] = x * 32 + 16; q[1] = y * 32 + 16; q[2] = 128; q[3] = (x + y) * 16 + 8; }
            else { q[0] = 255 - x * 16; q[1] = 200 - y * 12; q[2] = 100 + x * 8; q[3] = 255; }   /* "lightmap" */
        }
    GLuint t;
    glGenTextures(1, &t);
    glBindTexture(GL_TEXTURE_2D, t);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 8, 8, 0, GL_RGBA, GL_UNSIGNED_BYTE, p);
    return t;
}

int main(int argc, char **argv)
{
    Display *d = XOpenDisplay(NULL);
    int attr[] = {GLX_RGBA, GLX_DOUBLEBUFFER, GLX_DEPTH_SIZE, 16, None};
    XVisualInfo *vi = glXChooseVisual(d, 0, attr);
    XSetWindowAttributes swa; swa.border_pixel = 0; swa.override_redirect = True;
    swa.colormap = XCreateColormap(d, RootWindow(d, 0), vi->visual, AllocNone);
    Window w = XCreateWindow(d, RootWindow(d, 0), 0, 0, W, H, 0, vi->depth, InputOutput, vi->visual,
                             CWBorderPixel | CWColormap | CWOverrideRedirect, &swa);
    XMapWindow(d, w);
    GLXContext c = glXCreateContext(d, vi, 0, True);
    glXMakeCurrent(d, w, c);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    int guest = argc < 2;
    for (int frame = 0; frame < (guest ? 3 : 1); frame++) {
        glViewport(0, 0, W, H);
        glMatrixMode(GL_PROJECTION); glLoadIdentity(); glOrtho(0, W, H, 0, -1, 1);
        glMatrixMode(GL_MODELVIEW); glLoadIdentity();
        glDisable(GL_DEPTH_TEST);
        glClearColor(0.3f, 0.5f, 0.7f, 1); glClear(GL_COLOR_BUFFER_BIT);
        GLuint t0 = mktex(0), t1 = mktex(1);
        for (int i = 0; i < N; i++) {
            const struct tc *c = &cases[i];
            float x = 4 + (i % COLS) * (CELL + 8), y = 4 + (i / COLS) * (CELL + 8);
            float vtx[] = {x, y, x + CELL, y, x + CELL, y + CELL, x, y + CELL};
            float tcs[] = {0, 0, 1, 0, 1, 1, 0, 1};
            unsigned char cols[16];
            for (int k = 0; k < 4; k++) memcpy(cols + 4 * k, c->col, 4);
            unsigned short idx[] = {0, 1, 2, 0, 2, 3};
            /* ioquake3 clears state per draw */
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, t0);
            glEnable(GL_TEXTURE_2D);
            glTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, c->env);
            if (c->two_units) {
                glActiveTexture(GL_TEXTURE1);
                glBindTexture(GL_TEXTURE_2D, t1);
                glEnable(GL_TEXTURE_2D);
                glTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, c->env1);
            }
            if (c->sf) { glEnable(GL_BLEND); glBlendFunc(c->sf, c->df); } else glDisable(GL_BLEND);
            if (c->alpha_test) { glEnable(GL_ALPHA_TEST); glAlphaFunc(GL_GREATER, 0.5f); } else glDisable(GL_ALPHA_TEST);
            glEnableClientState(GL_VERTEX_ARRAY);
            glVertexPointer(2, GL_FLOAT, 0, vtx);
            for (int u = 0; u < 1 + c->two_units; u++) {
                glClientActiveTexture(GL_TEXTURE0 + u);
                glEnableClientState(GL_TEXTURE_COORD_ARRAY);
                glTexCoordPointer(2, GL_FLOAT, 0, tcs);
            }
            if (c->use_array_col) {
                glEnableClientState(GL_COLOR_ARRAY);
                glColorPointer(4, GL_UNSIGNED_BYTE, 0, cols);
            } else {
                glDisableClientState(GL_COLOR_ARRAY);
                glColor4ub(c->col[0], c->col[1], c->col[2], c->col[3]);
            }
            glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_SHORT, idx);
            glDisableClientState(GL_COLOR_ARRAY);
            for (int u = c->two_units; u >= 0; u--) {
                glClientActiveTexture(GL_TEXTURE0 + u);
                glDisableClientState(GL_TEXTURE_COORD_ARRAY);
                glActiveTexture(GL_TEXTURE0 + u);
                glDisable(GL_TEXTURE_2D);
            }
            glDisableClientState(GL_VERTEX_ARRAY);
            glDisable(GL_BLEND); glDisable(GL_ALPHA_TEST);
        }
        glDeleteTextures(1, &t0); glDeleteTextures(1, &t1);
        if (guest) { glXSwapBuffers(d, w); usleep(300000); }
    }
    if (guest) for (;;) pause();
    unsigned char *rgb = malloc(W * H * 3), *row = malloc(W * 4);
    glReadBuffer(GL_BACK);
    for (int r = 0; r < H; r++) {
        glReadPixels(0, H - 1 - r, W, 1, GL_RGBA, GL_UNSIGNED_BYTE, row);
        for (int q = 0; q < W; q++) for (int k = 0; k < 3; k++) rgb[(r*W+q)*3+k] = row[4*q+k];
    }
    FILE *f = fopen(argv[1], "wb"); fwrite(rgb, 1, W * H * 3, f); fclose(f);
    return 0;
}
