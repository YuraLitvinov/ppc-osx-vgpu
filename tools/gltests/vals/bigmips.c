/* Large mipmapped power-of-two textures (OpenArena's menu uses these).  Random texels in every level; each level
 * that fits in 256x256 is drawn 1:1 with NEAREST_MIPMAP_NEAREST.  Prints the cell list on stdout:
 *   cell <tex> <level> <x> <y> <w> <h>
 *   bigmips out.raw   host: dump W*H*3 RGB       bigmips   guest: stay up for a screenshot */
#include <GL/gl.h>
#include <GL/glx.h>
#include <X11/Xlib.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#define W 1024
#define H 768
static unsigned st;
static unsigned char rnd(void) { st = st * 1664525u + 1013904223u; return st >> 24; }
static const int tex[][2] = {{256, 256}, {512, 512}, {1024, 256}, {512, 32}, {1024, 16}, {256, 1024}, {1024, 1024}, {64, 512}};
#define NT (int)(sizeof tex / sizeof tex[0])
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
        glClearColor(0.5f, 0.5f, 0.5f, 1); glClear(GL_COLOR_BUFFER_BIT);
        int x = 4, y = 4, rowh = 0;
        for (int i = 0; i < NT; i++) {
            int tw = tex[i][0], th = tex[i][1];
            GLuint t;
            glGenTextures(1, &t);
            glBindTexture(GL_TEXTURE_2D, t);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST_MIPMAP_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            for (int l = 0;; l++) {
                int lw = tw >> l ? tw >> l : 1, lh = th >> l ? th >> l : 1;
                unsigned char *p = malloc((size_t)lw * lh * 4);
                st = 1000 * i + l + 1;
                for (int j = 0; j < lw * lh; j++) { p[4*j] = rnd(); p[4*j+1] = rnd(); p[4*j+2] = rnd(); p[4*j+3] = 255; }
                glTexImage2D(GL_TEXTURE_2D, l, GL_RGBA8, lw, lh, 0, GL_RGBA, GL_UNSIGNED_BYTE, p);
                free(p);
                if (lw == 1 && lh == 1) break;
            }
            for (int l = 0;; l++) {
                int lw = tw >> l ? tw >> l : 1, lh = th >> l ? th >> l : 1;
                if (lw <= 256 && lh <= 256) {
                    if (x + lw + 4 > W) { x = 4; y += rowh + 4; rowh = 0; }
                    glBegin(GL_QUADS);
                    glTexCoord2f(0, 0); glVertex2f(x, y); glTexCoord2f(1, 0); glVertex2f(x + lw, y);
                    glTexCoord2f(1, 1); glVertex2f(x + lw, y + lh); glTexCoord2f(0, 1); glVertex2f(x, y + lh);
                    glEnd();
                    if (frame == 0) printf("cell %d %d %d %d %d %d\n", i, l, x, y, lw, lh);
                    x += lw + 4;
                    if (lh > rowh) rowh = lh;
                }
                if (lw == 1 && lh == 1) break;
            }
            glDeleteTextures(1, &t);
        }
        if (guest) { glXSwapBuffers(d, w); usleep(300000); }
        fflush(stdout);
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
