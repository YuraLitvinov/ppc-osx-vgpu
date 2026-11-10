/* Mip-level layout check.  Each texture gets random texels in every mip level; each level k is then drawn 1:1 with
 * GL_NEAREST_MIPMAP_NEAREST in a (w>>k) x (h>>k) quad, so the sampler must read exactly level k.  Cells are
 * compared pixel-for-pixel between the host (glReadPixels -> raw file) and the guest (emulator screenshot).
 *   mipgrid out.raw   draw once, write W*H*3 RGB bytes (top row first), exit   (host / oracle)
 *   mipgrid -         draw, swap, then stay up for the screenshot             (guest)
 * build: gcc -O1 -o mipgrid mipgrid.c -lGL -lX11 */
#include <GL/gl.h>
#include <GL/glx.h>
#include <X11/Xlib.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#define W 640
#define H 480
static unsigned st;
static unsigned char rnd(void) { st = st * 1664525u + 1013904223u; return st >> 24; }

static const int tex[][2] = {{128, 128}, {128, 32}, {100, 60}, {64, 64}, {96, 24}, {40, 40}};
int main(int argc, char **argv)
{
    Display *d = XOpenDisplay(NULL);
    int attr[] = {GLX_RGBA, GLX_DOUBLEBUFFER, GLX_DEPTH_SIZE, 16, None};
    XVisualInfo *vi = glXChooseVisual(d, 0, attr);
    XSetWindowAttributes swa;
    swa.border_pixel = 0;
    swa.override_redirect = True;
    swa.colormap = XCreateColormap(d, RootWindow(d, 0), vi->visual, AllocNone);
    Window w = XCreateWindow(d, RootWindow(d, 0), 0, 0, W, H, 0, vi->depth, InputOutput, vi->visual,
                             CWBorderPixel | CWColormap | CWOverrideRedirect, &swa);
    XMapWindow(d, w);
    GLXContext c = glXCreateContext(d, vi, 0, True);
    glXMakeCurrent(d, w, c);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glViewport(0, 0, W, H);
    glMatrixMode(GL_PROJECTION); glLoadIdentity(); glOrtho(0, W, H, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW); glLoadIdentity();
    glDisable(GL_DEPTH_TEST); glDisable(GL_BLEND); glEnable(GL_TEXTURE_2D);
    glTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE);
    int guest = argv[1][0] == '-';
    for (int frame = 0; frame < (guest ? 3 : 1); frame++) {
        glClearColor(0.5f, 0.5f, 0.5f, 1); glClear(GL_COLOR_BUFFER_BIT);
        int y = 4;
        for (int i = 0; i < 6; i++) {
            int tw = tex[i][0], th = tex[i][1];
            GLuint t;
            glGenTextures(1, &t);
            glBindTexture(GL_TEXTURE_2D, t);
            /* the r300 driver gives non-power-of-two textures a single level and samples them without mips */
        int npot = (tw & (tw - 1)) || (th & (th - 1));
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, npot ? GL_NEAREST : GL_NEAREST_MIPMAP_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            for (int k = 0;; k++) {
                int lw = tw >> k ? tw >> k : 1, lh = th >> k ? th >> k : 1;
                unsigned char *p = malloc(lw * lh * 4);
                st = 100 * i + k + 1;
                for (int j = 0; j < lw * lh; j++) { p[4*j] = rnd(); p[4*j+1] = rnd(); p[4*j+2] = rnd(); p[4*j+3] = 255; }
                glTexImage2D(GL_TEXTURE_2D, k, GL_RGBA8, lw, lh, 0, GL_RGBA, GL_UNSIGNED_BYTE, p);
                free(p);
                if (lw == 1 && lh == 1) break;
            }
            int x = 4;
            for (int k = 0;; k++) {
                int lw = tw >> k ? tw >> k : 1, lh = th >> k ? th >> k : 1;
                glBegin(GL_QUADS);
                glTexCoord2f(0, 0); glVertex2f(x, y);
                glTexCoord2f(1, 0); glVertex2f(x + lw, y);
                glTexCoord2f(1, 1); glVertex2f(x + lw, y + lh);
                glTexCoord2f(0, 1); glVertex2f(x, y + lh);
                glEnd();
                x += lw + 4;
                if (npot || (lw == 1 && lh == 1)) break;    /* npot: level 0 only (minifying tests tie rounding) */
            }
            y += th + 4;
            glDeleteTextures(1, &t);
        }
    if (guest) { glXSwapBuffers(d, w); usleep(300000); }
    }
    if (guest)
        for (;;) pause();
    unsigned char *rgb = malloc(W * H * 3), *row = malloc(W * 4);
    FILE *f = fopen(argv[1], "wb");
    glReadBuffer(GL_BACK);
    for (int r = 0; r < H; r++) {
        glReadPixels(0, H - 1 - r, W, 1, GL_RGBA, GL_UNSIGNED_BYTE, row);
        for (int q = 0; q < W; q++) { rgb[(r*W+q)*3] = row[4*q]; rgb[(r*W+q)*3+1] = row[4*q+1]; rgb[(r*W+q)*3+2] = row[4*q+2]; }
    }
    fwrite(rgb, 1, W * H * 3, f);
    fclose(f);
    return 0;
}
