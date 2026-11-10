/* glCopyTexImage2D / glCopyTexSubImage2D from an FBO, then draw the texture and read pixels.
 *   copytexprobe   prints one line per step (compare the host and guest output with diff) */
#define GL_GLEXT_PROTOTYPES 1
#include <GL/gl.h>
#include <GL/glx.h>
#include <GL/glext.h>
#include <X11/Xlib.h>
#include <stdio.h>
#include <stdlib.h>
static void px(const char *what, int x, int y)
{
    unsigned char p[4] = {9, 9, 9, 9};
    glReadPixels(x, y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, p);
    printf("%-44s (%3d,%3d) = %3d %3d %3d %3d\n", what, x, y, p[0], p[1], p[2], p[3]);
}
static void quad(float x0, float y0, float x1, float y1)
{
    glBegin(GL_QUADS);
    glTexCoord2f(0, 0); glVertex2f(x0, y0); glTexCoord2f(1, 0); glVertex2f(x1, y0);
    glTexCoord2f(1, 1); glVertex2f(x1, y1); glTexCoord2f(0, 1); glVertex2f(x0, y1);
    glEnd();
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
    GLuint fbtex, fbo, tex;
    glGenTextures(1, &fbtex); glBindTexture(GL_TEXTURE_2D, fbtex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 160, 160, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glGenFramebuffers(1, &fbo); glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, fbtex, 0);
    glViewport(0, 0, 160, 160);
    glMatrixMode(GL_PROJECTION); glLoadIdentity(); glOrtho(0, 160, 0, 160, -1, 1);
    glMatrixMode(GL_MODELVIEW); glLoadIdentity();
    glDisable(GL_BLEND); glDisable(GL_DEPTH_TEST);
    glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT);
    glDisable(GL_TEXTURE_2D);
    glColor4ub(127, 51, 204, 255);
    glBegin(GL_QUADS); glVertex2f(0, 0); glVertex2f(16, 0); glVertex2f(16, 16); glVertex2f(0, 16); glEnd();
    px("source in FBO", 4, 4);
    static const GLint fmts[] = {GL_RGBA8, GL_RGB8, GL_LUMINANCE8, GL_ALPHA8, GL_RED, GL_RG, GL_RGBA4};
    static const char *names[] = {"RGBA8", "RGB8", "LUMINANCE8", "ALPHA8", "RED", "RG", "RGBA4"};
    for (int i = 0; i < 7; i++) {
        char what[64];
        if (!getenv("CT_REUSE")) glGenTextures(1, &tex); else tex = 0;      /* CT_REUSE: one texture object for every format, like piglit */
        glBindTexture(GL_TEXTURE_2D, tex);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glCopyTexImage2D(GL_TEXTURE_2D, 0, fmts[i], 0, 0, 16, 16, 0);
        sprintf(what, "copyteximage %s: glGetError", names[i]); printf("%-44s 0x%x\n", what, glGetError());
        glEnable(GL_TEXTURE_2D); glTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE); glColor4f(1, 1, 1, 1);
        quad(40 + 20 * i, 40, 56 + 20 * i, 56);
        sprintf(what, "copyteximage %s drawn", names[i]); px(what, 44 + 20 * i, 44);
        /* copytexsubimage into a zeroed texture */
        unsigned char zero[16 * 16 * 4] = {0};
        glTexImage2D(GL_TEXTURE_2D, 0, fmts[i], 16, 16, 0, GL_RGBA, GL_UNSIGNED_BYTE, zero);
        glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 4, 4, 0, 0, 8, 8);
        quad(40 + 20 * i, 80, 56 + 20 * i, 96);
        sprintf(what, "copytexsubimage %s inside (6,6)", names[i]); px(what, 48 + 20 * i, 88);
        sprintf(what, "copytexsubimage %s outside (1,1)", names[i]); px(what, 41 + 20 * i, 81);
        if (!getenv("CT_REUSE")) glDeleteTextures(1, &tex);
    }
    /* wide short FBO (384x16) like piglit copyteximage */
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    /* like piglit -fbo: RGBA8 renderbuffer plus a DEPTH24_STENCIL8 renderbuffer */
    GLuint wrb[2], wfbo;
    glGenRenderbuffers(2, wrb);
    glBindRenderbuffer(GL_RENDERBUFFER, wrb[0]); glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, 384, 16);
    glBindRenderbuffer(GL_RENDERBUFFER, wrb[1]); glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, 384, 16);
    glGenFramebuffers(1, &wfbo); glBindFramebuffer(GL_FRAMEBUFFER, wfbo);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, wrb[0]);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, wrb[1]);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_STENCIL_ATTACHMENT, GL_RENDERBUFFER, wrb[1]);
    printf("renderbuffer fbo status 0x%x\n", glCheckFramebufferStatus(GL_FRAMEBUFFER));
    glViewport(0, 0, 384, 16);
    glMatrixMode(GL_PROJECTION); glLoadIdentity(); glOrtho(0, 384, 0, 16, -1, 1);
    glDisable(GL_TEXTURE_2D);
    glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
    px("wide FBO after clear", 100, 8);
    for (int i = 0; i < 7; i++) {
        glColor4f(0.5f, 0.2f, 0.8f, 0.4f);
        glBegin(GL_QUADS); glVertex2f(16 * i, 0); glVertex2f(16 * i + 16, 0); glVertex2f(16 * i + 16, 16); glVertex2f(16 * i, 16); glEnd();
    }
    px("wide FBO source colour (8,8)", 8, 8);
    px("wide FBO source colour (24,8)", 24, 8);
    for (int i = 0; i < 4; i++) {
        char what[64];
        GLuint t2;
        glGenTextures(1, &t2); glBindTexture(GL_TEXTURE_2D, t2);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glCopyTexImage2D(GL_TEXTURE_2D, 0, fmts[i], 16 * i, 0, 16, 16, 0);
        glEnable(GL_TEXTURE_2D); glTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE); glColor4f(1, 1, 1, 1);
        quad(200 + 16 * i, 0, 216 + 16 * i, 16);
        sprintf(what, "wide: copyteximage %s from x=%d drawn", names[i], 16 * i); px(what, 204 + 16 * i, 8);
        glDisable(GL_TEXTURE_2D);
        glDeleteTextures(1, &t2);
    }
    return 0;
}
