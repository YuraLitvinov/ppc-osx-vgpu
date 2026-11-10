/* Float textures (GL_RGBA32F, GL_RGBA16F, LUMINANCE32F, ...) sampled 1:1, and glDrawPixels with GL_FLOAT / GL_BYTE data.
 * One printed line per case: diff the host and guest output. */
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
    printf("%-40s = %3d %3d %3d %3d\n", what, p[0], p[1], p[2], p[3]);
}
int main(void)
{
    Display *d = XOpenDisplay(NULL);
    int attr[] = {GLX_RGBA, GLX_DOUBLEBUFFER, None};
    XVisualInfo *vi = glXChooseVisual(d, 0, attr);
    XSetWindowAttributes swa; swa.border_pixel = 0; swa.colormap = XCreateColormap(d, RootWindow(d, 0), vi->visual, AllocNone);
    Window w = XCreateWindow(d, RootWindow(d, 0), 0, 0, 200, 100, 0, vi->depth, InputOutput, vi->visual, CWBorderPixel | CWColormap, &swa);
    XMapWindow(d, w);
    GLXContext c = glXCreateContext(d, vi, 0, True); glXMakeCurrent(d, w, c);
    glViewport(0, 0, 200, 100);
    glMatrixMode(GL_PROJECTION); glLoadIdentity(); glOrtho(0, 200, 0, 100, -1, 1);
    glMatrixMode(GL_MODELVIEW); glLoadIdentity();
    glDisable(GL_BLEND); glDisable(GL_DEPTH_TEST);
    glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT);
    static const struct { const char *n; GLint f; } fm[] = {
        {"RGBA32F", GL_RGBA32F_ARB}, {"RGBA16F", GL_RGBA16F_ARB}, {"RGB32F", GL_RGB32F_ARB}, {"RGB16F", GL_RGB16F_ARB},
        {"LUMINANCE32F", GL_LUMINANCE32F_ARB}, {"LUMINANCE16F", GL_LUMINANCE16F_ARB}, {"INTENSITY32F", GL_INTENSITY32F_ARB},
        {"LUMINANCE_ALPHA16F", GL_LUMINANCE_ALPHA16F_ARB}, {"ALPHA32F", GL_ALPHA32F_ARB},
    };
    float data[4 * 4 * 4];
    for (int i = 0; i < 16; i++) { data[4*i] = 0.5f; data[4*i+1] = 0.2f; data[4*i+2] = 0.8f; data[4*i+3] = 0.4f; }
    glEnable(GL_TEXTURE_2D); glTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE);
    int first = getenv("FP_ONLY") ? atoi(getenv("FP_ONLY")) : 0, last = getenv("FP_ONLY") ? first + 1 : 9;
    for (int i = first; i < last; i++) {
        char what[64];
        GLuint t; glGenTextures(1, &t); glBindTexture(GL_TEXTURE_2D, t);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexImage2D(GL_TEXTURE_2D, 0, fm[i].f, 4, 4, 0, GL_RGBA, GL_FLOAT, data);
        sprintf(what, "float texture %s: error 0x%x", fm[i].n, glGetError());
        { float gb[4 * 4 * 4] = {9}; glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_FLOAT, gb);
          printf("float texture %-22s getteximage texel0 = %.3f %.3f %.3f %.3f\n", fm[i].n, gb[0], gb[1], gb[2], gb[3]); }
        glColor4f(1, 1, 1, 1);
        glBegin(GL_QUADS); glTexCoord2f(0, 0); glVertex2f(10 * i, 10); glTexCoord2f(1, 0); glVertex2f(10 * i + 8, 10);
        glTexCoord2f(1, 1); glVertex2f(10 * i + 8, 18); glTexCoord2f(0, 1); glVertex2f(10 * i, 18); glEnd();
        printf("%s\n", what); sprintf(what, "float texture %s drawn", fm[i].n); px(what, 10 * i + 4, 14);
        glDeleteTextures(1, &t);
    }
    glDisable(GL_TEXTURE_2D);
    /* glDrawPixels of float and byte data */
    static const struct { const char *n; GLenum fmt; GLenum type; } dp[] = {
        {"RGBA GL_FLOAT", GL_RGBA, GL_FLOAT}, {"RED GL_FLOAT", GL_RED, GL_FLOAT}, {"RGBA GL_UNSIGNED_BYTE", GL_RGBA, GL_UNSIGNED_BYTE},
        {"RED GL_BYTE", GL_RED, GL_BYTE}, {"GREEN GL_BYTE", GL_GREEN, GL_BYTE}, {"ALPHA GL_BYTE", GL_ALPHA, GL_BYTE},
        {"RGBA GL_BYTE", GL_RGBA, GL_BYTE}, {"LUMINANCE GL_FLOAT", GL_LUMINANCE, GL_FLOAT},
    };
    float fdata[4 * 4 * 4]; signed char bdata[4 * 4 * 4]; unsigned char ubdata[4 * 4 * 4];
    for (int i = 0; i < 64; i++) { fdata[i] = 0.4f; bdata[i] = 50; ubdata[i] = 100; }
    for (int i = 0; i < (getenv("FP_ONLY") ? 0 : 8); i++) {
        char what[64];
        glRasterPos2i(10 * i, 40);
        glDrawPixels(4, 4, dp[i].fmt, dp[i].type, dp[i].type == GL_FLOAT ? (void *)fdata : dp[i].type == GL_BYTE ? (void *)bdata : (void *)ubdata);
        sprintf(what, "glDrawPixels %s", dp[i].n); px(what, 10 * i + 1, 41);
    }
    return 0;
}
