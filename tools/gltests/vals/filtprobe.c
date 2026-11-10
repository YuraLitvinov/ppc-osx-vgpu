/* One solid-colour texture per cell, varying size and filter; the colour of each cell's centre shows which
 * combinations come out with permuted channels.  Run in the guest, read the pixels from an emulator screenshot.
 *   filtprobe          draw and stay up        filtprobe out.raw   draw, dump W*H*3 RGB (host) */
#include <GL/gl.h>
#include <GL/glx.h>
#include <X11/Xlib.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#define W 640
#define H 480
struct c { int w, h; GLenum min, mag; int mips; const char *name; };
static struct c cases[] = {
    {5, 3, GL_NEAREST, GL_NEAREST, 0, "5x3 nearest"},   {5, 3, GL_LINEAR, GL_LINEAR, 0, "5x3 linear"},
    {8, 8, GL_NEAREST, GL_NEAREST, 0, "8x8 nearest"},   {8, 8, GL_LINEAR, GL_LINEAR, 0, "8x8 linear"},
    {8, 8, GL_NEAREST_MIPMAP_NEAREST, GL_NEAREST, 1, "8x8 nearest+mips"},
    {64, 64, GL_NEAREST, GL_NEAREST, 0, "64x64 nearest"}, {64, 64, GL_LINEAR, GL_LINEAR, 0, "64x64 linear"},
    {100, 60, GL_NEAREST, GL_NEAREST, 0, "100x60 nearest"}, {100, 60, GL_LINEAR, GL_LINEAR, 0, "100x60 linear"},
    {16, 16, GL_LINEAR_MIPMAP_LINEAR, GL_LINEAR, 1, "16x16 linear+mips"},
};
#define N (int)(sizeof cases / sizeof cases[0])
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
    if (getenv("MIPS_FIRST")) {
        struct c a = cases[4], b = cases[9];
        for (int i = 9; i > 1; i--) cases[i] = cases[i - 2];
        cases[0] = a; cases[1] = b;
    }
    for (int frame = 0; frame < (guest ? 3 : 1); frame++) {
        glViewport(0, 0, W, H);
        glMatrixMode(GL_PROJECTION); glLoadIdentity(); glOrtho(0, W, H, 0, -1, 1);
        glMatrixMode(GL_MODELVIEW); glLoadIdentity();
        glDisable(GL_DEPTH_TEST); glDisable(GL_BLEND); glEnable(GL_TEXTURE_2D);
        glTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE);
        glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT);
        for (int i = 0; i < N; i++) {
            GLuint t;
            glGenTextures(1, &t);
            glBindTexture(GL_TEXTURE_2D, t);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, cases[i].min);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, cases[i].mag);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            for (int l = 0;; l++) {
                int lw = cases[i].w >> l ? cases[i].w >> l : 1, lh = cases[i].h >> l ? cases[i].h >> l : 1;
                unsigned char *p = malloc(lw * lh * 4);
                for (int j = 0; j < lw * lh; j++) { p[4*j] = 200; p[4*j+1] = 100; p[4*j+2] = 50; p[4*j+3] = 255; }
                glTexImage2D(GL_TEXTURE_2D, l, GL_RGBA8, lw, lh, 0, GL_RGBA, GL_UNSIGNED_BYTE, p);
                free(p);
                if (!cases[i].mips || (lw == 1 && lh == 1)) break;
            }
            int x = 10 + (i % 5) * 60, y = 10 + (i / 5) * 60;
            glBegin(GL_QUADS);
            glTexCoord2f(0, 0); glVertex2f(x, y); glTexCoord2f(1, 0); glVertex2f(x + 48, y);
            glTexCoord2f(1, 1); glVertex2f(x + 48, y + 48); glTexCoord2f(0, 1); glVertex2f(x, y + 48);
            glEnd();
            glDeleteTextures(1, &t);
        }
        if (guest) { glXSwapBuffers(d, w); usleep(300000); }
    }
    if (guest) {
        for (int i = 0; i < N; i++) fprintf(stderr, "%d %s\n", i, cases[i].name);
        for (;;) pause();
    }
    unsigned char *rgb = malloc(W * H * 3), *row = malloc(W * 4);
    glReadBuffer(GL_BACK);
    for (int r = 0; r < H; r++) {
        glReadPixels(0, H - 1 - r, W, 1, GL_RGBA, GL_UNSIGNED_BYTE, row);
        for (int q = 0; q < W; q++) for (int k = 0; k < 3; k++) rgb[(r*W+q)*3+k] = row[4*q+k];
    }
    FILE *f = fopen(argv[1], "wb"); fwrite(rgb, 1, W * H * 3, f); fclose(f);
    return 0;
}
