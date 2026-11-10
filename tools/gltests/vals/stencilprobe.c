/* Stencil clear / mask / read-back and stencil-tested drawing, on the window and on a DEPTH24_STENCIL8 FBO.
 * Prints one line per step; diff the host and guest output. */
#define GL_GLEXT_PROTOTYPES 1
#include <GL/gl.h>
#include <GL/glx.h>
#include <GL/glext.h>
#include <X11/Xlib.h>
#include <stdio.h>
static unsigned rd(int x, int y)
{
    unsigned char s = 0xEE;
    glReadPixels(x, y, 1, 1, GL_STENCIL_INDEX, GL_UNSIGNED_BYTE, &s);
    return s;
}
static void steps(const char *tag)
{
    glDisable(GL_SCISSOR_TEST);
    glStencilMask(0xff); glClearStencil(0x33); glClear(GL_STENCIL_BUFFER_BIT);
    printf("%s clear 0x33                         -> 0x%02x\n", tag, rd(4, 4));
    glClearStencil(0x00); glClear(GL_STENCIL_BUFFER_BIT);
    printf("%s clear 0x00                         -> 0x%02x\n", tag, rd(4, 4));
    glClearStencil(0xff); glClear(GL_STENCIL_BUFFER_BIT);
    printf("%s clear 0xff                         -> 0x%02x\n", tag, rd(4, 4));
    glClearStencil(0x00); glClear(GL_STENCIL_BUFFER_BIT);
    glStencilMask(0x10); glClearStencil(0xff); glClear(GL_STENCIL_BUFFER_BIT);
    printf("%s clear 0xff masked 0x10 over 0x00    -> 0x%02x (expect 0x10)\n", tag, rd(4, 4));
    glStencilMask(0xff); glClearStencil(0x80); glClear(GL_STENCIL_BUFFER_BIT);
    glStencilMask(0x40); glClearStencil(0xff); glClear(GL_STENCIL_BUFFER_BIT);
    printf("%s clear 0xff masked 0x40 over 0x80    -> 0x%02x (expect 0xc0)\n", tag, rd(4, 4));
    /* draw with the stencil op replace, then test */
    glStencilMask(0xff); glClearStencil(0); glClear(GL_STENCIL_BUFFER_BIT);
    glEnable(GL_STENCIL_TEST); glStencilFunc(GL_ALWAYS, 0x5a, 0xff); glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);
    glColorMask(0, 0, 0, 0);
    glBegin(GL_QUADS); glVertex2f(2, 2); glVertex2f(10, 2); glVertex2f(10, 10); glVertex2f(2, 10); glEnd();
    glColorMask(1, 1, 1, 1); glDisable(GL_STENCIL_TEST);
    printf("%s stencil replace inside quad (4,4)  -> 0x%02x (expect 0x5a)\n", tag, rd(4, 4));
    printf("%s stencil replace outside (14,14)    -> 0x%02x (expect 0x00)\n", tag, rd(14, 14));
    glEnable(GL_STENCIL_TEST); glStencilFunc(GL_EQUAL, 0x5a, 0xff); glStencilOp(GL_KEEP, GL_KEEP, GL_KEEP);
    glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT);
    glColor4f(1, 0, 0, 1);
    glBegin(GL_QUADS); glVertex2f(0, 0); glVertex2f(16, 0); glVertex2f(16, 16); glVertex2f(0, 16); glEnd();
    glDisable(GL_STENCIL_TEST);
    unsigned char in[4], out[4];
    glReadPixels(4, 4, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, in); glReadPixels(14, 14, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, out);
    printf("%s stencil test EQUAL colour in/out    -> %d,%d,%d / %d,%d,%d (expect 255,0,0 / 0,0,0)\n", tag, in[0], in[1], in[2], out[0], out[1], out[2]);
}
int main(void)
{
    Display *d = XOpenDisplay(NULL);
    int attr[] = {GLX_RGBA, GLX_DOUBLEBUFFER, GLX_DEPTH_SIZE, 24, GLX_STENCIL_SIZE, 8, None};
    XVisualInfo *vi = glXChooseVisual(d, 0, attr);
    XSetWindowAttributes swa; swa.border_pixel = 0; swa.colormap = XCreateColormap(d, RootWindow(d, 0), vi->visual, AllocNone);
    Window w = XCreateWindow(d, RootWindow(d, 0), 0, 0, 32, 32, 0, vi->depth, InputOutput, vi->visual, CWBorderPixel | CWColormap, &swa);
    XMapWindow(d, w);
    GLXContext c = glXCreateContext(d, vi, 0, True); glXMakeCurrent(d, w, c);
    GLint sb = 0; glGetIntegerv(GL_STENCIL_BITS, &sb); printf("window stencil bits %d\n", sb);
    glViewport(0, 0, 32, 32);
    glMatrixMode(GL_PROJECTION); glLoadIdentity(); glOrtho(0, 32, 0, 32, -1, 1);
    glMatrixMode(GL_MODELVIEW); glLoadIdentity();
    glDisable(GL_DEPTH_TEST);
    steps("window");
    GLuint rb[2], fbo;
    glGenRenderbuffers(2, rb);
    glBindRenderbuffer(GL_RENDERBUFFER, rb[0]); glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, 32, 32);
    glBindRenderbuffer(GL_RENDERBUFFER, rb[1]); glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, 32, 32);
    glGenFramebuffers(1, &fbo); glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, rb[0]);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, rb[1]);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_STENCIL_ATTACHMENT, GL_RENDERBUFFER, rb[1]);
    printf("fbo status 0x%x\n", glCheckFramebufferStatus(GL_FRAMEBUFFER));
    steps("fbo d24s8");
    return 0;
}
