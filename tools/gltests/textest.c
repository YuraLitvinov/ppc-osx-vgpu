/* Draws four quads, each with a 1x1 RGBA texture of a known colour, plus a 2x2 texture, to check channel order. */
#include <GL/gl.h>
#include <GL/glx.h>
#include <X11/Xlib.h>
#include <stdio.h>
#include <unistd.h>

static void quad(float x0, float y0, float x1, float y1, GLuint t)
{
    glBindTexture(GL_TEXTURE_2D, t);
    glBegin(GL_QUADS);
    glTexCoord2f(0, 0); glVertex2f(x0, y0);
    glTexCoord2f(1, 0); glVertex2f(x1, y0);
    glTexCoord2f(1, 1); glVertex2f(x1, y1);
    glTexCoord2f(0, 1); glVertex2f(x0, y1);
    glEnd();
}

int main(void)
{
    Display *d = XOpenDisplay(":0");
    int attr[] = {GLX_RGBA, GLX_DOUBLEBUFFER, GLX_DEPTH_SIZE, 16, None};
    XVisualInfo *vi = glXChooseVisual(d, 0, attr);
    XSetWindowAttributes swa;
    swa.border_pixel = 0;
    swa.colormap = XCreateColormap(d, RootWindow(d, 0), vi->visual, AllocNone);
    Window w = XCreateWindow(d, RootWindow(d, 0), 0, 0, 400, 400, 0, vi->depth, InputOutput, vi->visual,
                             CWBorderPixel | CWColormap, &swa);
    XMapWindow(d, w);
    GLXContext c = glXCreateContext(d, vi, 0, True);
    glXMakeCurrent(d, w, c);
    unsigned char col[5][4] = {{255, 0, 0, 255}, {0, 255, 0, 255}, {0, 0, 255, 255}, {255, 255, 0, 255}, {255, 255, 255, 128}};
    unsigned char two[16] = {255, 0, 0, 255,  0, 255, 0, 255,   0, 0, 255, 255,  255, 255, 255, 255};
    GLuint t[6];
    glGenTextures(6, t);
    for (int i = 0; i < 5; i++) {
        glBindTexture(GL_TEXTURE_2D, t[i]);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, col[i]);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    }
    glBindTexture(GL_TEXTURE_2D, t[5]);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 2, 2, 0, GL_RGBA, GL_UNSIGNED_BYTE, two);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glEnable(GL_TEXTURE_2D);
    for (int f = 0; f < 3; f++) {
        glViewport(0, 0, 400, 400);
        glMatrixMode(GL_PROJECTION); glLoadIdentity(); glOrtho(0, 4, 0, 4, -1, 1);
        glMatrixMode(GL_MODELVIEW); glLoadIdentity();
        glClearColor(0.2f, 0.2f, 0.2f, 1); glClear(GL_COLOR_BUFFER_BIT);
        glColor4f(1, 1, 1, 1);
        quad(0, 2, 1, 4, t[0]); quad(1, 2, 2, 4, t[1]); quad(2, 2, 3, 4, t[2]); quad(3, 2, 4, 4, t[3]);
        quad(0, 0, 2, 2, t[5]);
        glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        quad(2, 0, 4, 2, t[4]);
        glDisable(GL_BLEND);
        glXSwapBuffers(d, w);
        usleep(200000);
    }
    puts("drawn");
    sleep(300);
    return 0;
}
