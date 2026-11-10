/* glTexSubImage2D into a zeroed texture, then glGetTexImage: print every texel that is not zero.
 *   subprobe W H x y sw sh */
#include <GL/gl.h>
#include <GL/glx.h>
#include <X11/Xlib.h>
#include <stdio.h>
#include <stdlib.h>
int main(int argc, char **argv)
{
    int w = atoi(argv[1]), h = atoi(argv[2]), x = atoi(argv[3]), y = atoi(argv[4]), sw = atoi(argv[5]), sh = atoi(argv[6]);
    Display *d = XOpenDisplay(NULL);
    int attr[] = {GLX_RGBA, GLX_DOUBLEBUFFER, None};
    XVisualInfo *vi = glXChooseVisual(d, 0, attr);
    XSetWindowAttributes swa; swa.border_pixel = 0;
    swa.colormap = XCreateColormap(d, RootWindow(d, 0), vi->visual, AllocNone);
    Window win = XCreateWindow(d, RootWindow(d, 0), 0, 0, 64, 64, 0, vi->depth, InputOutput, vi->visual, CWBorderPixel | CWColormap, &swa);
    XMapWindow(d, win);
    GLXContext c = glXCreateContext(d, vi, 0, True);
    glXMakeCurrent(d, win, c);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1); glPixelStorei(GL_PACK_ALIGNMENT, 1);
    unsigned char *zero = calloc(1, w * h * 4), *sub = malloc(sw * sh * 4), *back = calloc(1, w * h * 4);
    for (int i = 0; i < sw * sh; i++) { sub[4*i] = 10 + i; sub[4*i+1] = 100 + i; sub[4*i+2] = 200 + i; sub[4*i+3] = 255; }
    GLuint t; glGenTextures(1, &t); glBindTexture(GL_TEXTURE_2D, t);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, zero);
    glTexSubImage2D(GL_TEXTURE_2D, 0, x, y, sw, sh, GL_RGBA, GL_UNSIGNED_BYTE, sub);
    glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, back);
    int n = 0;
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) {
        unsigned char *p = back + (j * w + i) * 4;
        if (p[0] | p[1] | p[2] | p[3]) { printf("(%d,%d)=%d,%d,%d,%d ", i, j, p[0], p[1], p[2], p[3]); n++; }
    }
    printf("\nnonzero texels: %d (expected %d)\n", n, sw * sh);
    return 0;
}
