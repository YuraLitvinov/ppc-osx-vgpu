/* Internal-format grid, uploaded the way ioquake3 does (glTexImage2D with GL_RGBA source data and a generic or
 * sized internal format).  Per format: a 16x16 texture without mips, and a 64x64 texture with a full mip chain
 * drawn at level 0 (64x64) and level 1 (32x32).  Random texels, NEAREST, REPLACE.
 *   fmtgrid out.raw  host dump        fmtgrid  guest (stay up for a screenshot) */
#include <GL/gl.h>
#include <GL/glx.h>
#include <X11/Xlib.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#define W 640
#define H 800
static unsigned st;
static unsigned char rnd(void) { st = st * 1664525u + 1013904223u; return st >> 24; }
struct f { const char *name; GLint fmt; };
static const struct f fmts[] = {
    {"RGB", GL_RGB}, {"RGBA", GL_RGBA}, {"RGB8", GL_RGB8}, {"RGBA8", GL_RGBA8}, {"RGB5", GL_RGB5},
    {"RGBA4", GL_RGBA4}, {"RGB5_A1", GL_RGB5_A1}, {"LUMINANCE", GL_LUMINANCE}, {"LUMINANCE_ALPHA", GL_LUMINANCE_ALPHA},
    {"ALPHA", GL_ALPHA}, {"LUMINANCE8", GL_LUMINANCE8}, {"INTENSITY", GL_INTENSITY},
};
#define NF (int)(sizeof fmts / sizeof fmts[0])
static void quad(int x, int y, int w, int h)
{
    glBegin(GL_QUADS);
    glTexCoord2f(0, 0); glVertex2f(x, y); glTexCoord2f(1, 0); glVertex2f(x + w, y);
    glTexCoord2f(1, 1); glVertex2f(x + w, y + h); glTexCoord2f(0, 1); glVertex2f(x, y + h);
    glEnd();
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
        glDisable(GL_DEPTH_TEST); glDisable(GL_BLEND); glEnable(GL_TEXTURE_2D);
        glTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE);
        glColor4f(1, 1, 1, 1);
        glClearColor(0.5f, 0.5f, 0.5f, 1); glClear(GL_COLOR_BUFFER_BIT);
        for (int i = 0; i < NF; i++) {
            int y = 4 + i * 68;
            GLuint t[2];
            glGenTextures(2, t);
            glBindTexture(GL_TEXTURE_2D, t[0]);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            unsigned char p[64 * 64 * 4];
            st = 77 + i;
            for (int j = 0; j < 16 * 16 * 4; j++) p[j] = rnd();
            glTexImage2D(GL_TEXTURE_2D, 0, fmts[i].fmt, 16, 16, 0, GL_RGBA, GL_UNSIGNED_BYTE, p);
            quad(4, y, 16, 16);
            glBindTexture(GL_TEXTURE_2D, t[1]);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST_MIPMAP_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            for (int l = 0, s = 64; s >= 1; l++, s /= 2) {
                st = 900 + i * 10 + l;
                for (int j = 0; j < s * s * 4; j++) p[j] = rnd();
                glTexImage2D(GL_TEXTURE_2D, l, fmts[i].fmt, s, s, 0, GL_RGBA, GL_UNSIGNED_BYTE, p);
            }
            quad(30, y, 64, 64);
            quad(100, y, 32, 32);
            glDeleteTextures(2, t);
        }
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
