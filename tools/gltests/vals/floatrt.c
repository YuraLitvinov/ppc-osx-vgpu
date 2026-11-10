/* Render into float / small-format FBO attachments and read back as floats; diff host vs guest output. */
#define GL_GLEXT_PROTOTYPES 1
#include <GL/gl.h>
#include <GL/glx.h>
#include <GL/glext.h>
#include <X11/Xlib.h>
#include <stdio.h>
int main(void)
{
    Display *d = XOpenDisplay(NULL);
    int attr[] = {GLX_RGBA, GLX_DOUBLEBUFFER, None};
    XVisualInfo *vi = glXChooseVisual(d, 0, attr);
    XSetWindowAttributes swa; swa.border_pixel = 0; swa.colormap = XCreateColormap(d, RootWindow(d, 0), vi->visual, AllocNone);
    Window w = XCreateWindow(d, RootWindow(d, 0), 0, 0, 64, 64, 0, vi->depth, InputOutput, vi->visual, CWBorderPixel | CWColormap, &swa);
    XMapWindow(d, w);
    GLXContext c = glXCreateContext(d, vi, 0, True); glXMakeCurrent(d, w, c);
    static const struct { const char *n; GLint f; } fm[] = {
        {"RGBA8", GL_RGBA8}, {"RGBA32F", GL_RGBA32F_ARB}, {"RGBA16F", GL_RGBA16F_ARB}, {"RGB16F", GL_RGB16F_ARB},
        {"LUMINANCE16F", GL_LUMINANCE16F_ARB}, {"R8", GL_R8}, {"RG8", GL_RG8}, {"RGBA16", GL_RGBA16}, {"RGB10_A2", GL_RGB10_A2},
        {"RGBA4", GL_RGBA4}, {"RGB5_A1", GL_RGB5_A1}, {"RGB565", GL_RGB565},
    };
    for (int i = 0; i < 12; i++) {
        GLuint tex, fbo;
        glGenTextures(1, &tex); glBindTexture(GL_TEXTURE_2D, tex);
        glTexImage2D(GL_TEXTURE_2D, 0, fm[i].f, 16, 16, 0, GL_RGBA, GL_FLOAT, NULL);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glGenFramebuffers(1, &fbo); glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
        GLenum st = glCheckFramebufferStatus(GL_FRAMEBUFFER);
        if (st != GL_FRAMEBUFFER_COMPLETE) { printf("%-14s fbo status 0x%x (incomplete)\n", fm[i].n, st); glBindFramebuffer(GL_FRAMEBUFFER, 0); continue; }
        glViewport(0, 0, 16, 16);
        glMatrixMode(GL_PROJECTION); glLoadIdentity(); glOrtho(0, 16, 0, 16, -1, 1);
        glMatrixMode(GL_MODELVIEW); glLoadIdentity();
        glDisable(GL_BLEND); glDisable(GL_TEXTURE_2D); glDisable(GL_DEPTH_TEST);
        glClearColor(0.25f, 0.5f, 0.75f, 1.0f); glClear(GL_COLOR_BUFFER_BIT);
        float p[4] = {9, 9, 9, 9}, q[4] = {9, 9, 9, 9};
        glReadPixels(1, 1, 1, 1, GL_RGBA, GL_FLOAT, p);
        glColor4f(0.5f, 0.2f, 0.8f, 0.4f);
        glBegin(GL_QUADS); glVertex2f(4, 4); glVertex2f(12, 4); glVertex2f(12, 12); glVertex2f(4, 12); glEnd();
        glReadPixels(8, 8, 1, 1, GL_RGBA, GL_FLOAT, q);
        printf("%-14s clear %.3f %.3f %.3f %.3f | quad %.3f %.3f %.3f %.3f\n", fm[i].n, p[0], p[1], p[2], p[3], q[0], q[1], q[2], q[3]);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glDeleteFramebuffers(1, &fbo); glDeleteTextures(1, &tex);
    }
    return 0;
}
