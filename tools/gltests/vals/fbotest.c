/* Minimal FBO check: clear an FBO to 0,0,0,0, draw a green-ish quad in the middle, read pixels back.
 *   fbotest   (prints one line per probe; expected values are in the text) */
#define GL_GLEXT_PROTOTYPES 1
#include <GL/gl.h>
#include <GL/glx.h>
#include <GL/glext.h>
#include <X11/Xlib.h>
#include <stdio.h>
static void probe(const char *what, int x, int y, int er, int eg, int eb, int ea)
{
    unsigned char p[4] = {9, 9, 9, 9};
    glReadPixels(x, y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, p);
    printf("%-34s (%3d,%3d) got %3d %3d %3d %3d  expected %3d %3d %3d %3d  %s\n", what, x, y, p[0], p[1], p[2], p[3], er, eg, eb, ea,
           (p[0] == er && p[1] == eg && p[2] == eb && p[3] == ea) ? "ok" : "BAD");
}
static void region(const char *what, int er, int eg, int eb, int ea)
{
    static unsigned char img[160 * 160 * 4];
    int bad = 0, x0 = 999, y0 = 999, x1 = -1, y1 = -1;
    glReadPixels(0, 0, 160, 160, GL_RGBA, GL_UNSIGNED_BYTE, img);
    for (int y = 0; y < 160; y++)
        for (int x = 0; x < 160; x++) {
            unsigned char *p = img + (y * 160 + x) * 4;
            if (p[0] != er || p[1] != eg || p[2] != eb || p[3] != ea) {
                bad++;
                if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y;
            }
        }
    if (bad) printf("%-34s FULL READ: %d of 25600 pixels differ from %d %d %d %d, bbox x %d..%d y %d..%d\n", what, bad, er, eg, eb, ea, x0, x1, y0, y1);
    else printf("%-34s FULL READ: all 25600 pixels equal %d %d %d %d\n", what, er, eg, eb, ea);
}
int main(void)
{
    Display *d = XOpenDisplay(NULL);
    int attr[] = {GLX_RGBA, GLX_DOUBLEBUFFER, None};
    XVisualInfo *vi = glXChooseVisual(d, 0, attr);
    XSetWindowAttributes swa; swa.border_pixel = 0; swa.colormap = XCreateColormap(d, RootWindow(d, 0), vi->visual, AllocNone);
    Window w = XCreateWindow(d, RootWindow(d, 0), 0, 0, 160, 160, 0, vi->depth, InputOutput, vi->visual, CWBorderPixel | CWColormap, &swa);
    XMapWindow(d, w);
    GLXContext c = glXCreateContext(d, vi, 0, True); glXMakeCurrent(d, w, c);
    GLuint tex, fbo;
    glGenTextures(1, &tex); glBindTexture(GL_TEXTURE_2D, tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 160, 160, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glGenFramebuffers(1, &fbo); glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
    printf("fbo status 0x%x (complete = 0x8cd5)\n", glCheckFramebufferStatus(GL_FRAMEBUFFER));
    glViewport(0, 0, 160, 160);
    glMatrixMode(GL_PROJECTION); glLoadIdentity(); glOrtho(0, 160, 0, 160, -1, 1);
    glMatrixMode(GL_MODELVIEW); glLoadIdentity();
    glDisable(GL_TEXTURE_2D); glDisable(GL_BLEND); glDisable(GL_DEPTH_TEST);
    glClearColor(0, 0, 0, 0); glClear(GL_COLOR_BUFFER_BIT);
    region("after clear 0,0,0,0", 0, 0, 0, 0);
    probe("after clear 0,0,0,0", 0, 80, 0, 0, 0, 0);
    probe("after clear 0,0,0,0", 80, 80, 0, 0, 0, 0);
    glColor4ub(0, 255, 128, 255);
    glBegin(GL_QUADS); glVertex2f(40, 40); glVertex2f(120, 40); glVertex2f(120, 120); glVertex2f(40, 120); glEnd();
    probe("outside quad", 0, 80, 0, 0, 0, 0);
    probe("outside quad", 150, 80, 0, 0, 0, 0);
    probe("inside quad", 80, 80, 0, 255, 128, 255);
    glClearColor(1, 0.5f, 0.25f, 0.75f); glClear(GL_COLOR_BUFFER_BIT);
    region("after clear 1,.5,.25,.75", 255, 128, 64, 191);
    probe("clear 1,.5,.25,.75", 0, 80, 255, 128, 64, 191);
    return 0;
}
