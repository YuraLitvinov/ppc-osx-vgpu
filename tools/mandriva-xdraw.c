/*
 * A small X client for the Mandriva guest (tools/mandriva-guest.sh demo): one window with
 * coloured rectangles, a line and text, redrawn on every Expose.  It shows on the emulated
 * Radeon's own screen whether X's drawing reaches the scanout, and in the right colours.
 * gcc -std=gnu99 -O1 -o xdraw mandriva-xdraw.c -lX11
 */
#include <X11/Xlib.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static void paint(Display *d, Window w, GC gc, int s)
{
    static const unsigned long cols[6] = { 0xff0000, 0x00ff00, 0x0000ff, 0xffff00, 0xff00ff, 0x00ffff };
    static const char *names[6] = { "red", "green", "blue", "yellow", "magenta", "cyan" };
    int i;
    for (i = 0; i < 6; i++) {
        XSetForeground(d, gc, cols[i]);
        XFillRectangle(d, w, gc, 20 + i * 90, 40, 80, 120);
    }
    XSetForeground(d, gc, BlackPixel(d, s));
    for (i = 0; i < 6; i++) {
        XDrawString(d, w, gc, 30 + i * 90, 180, names[i], (int)strlen(names[i]));
    }
    XDrawLine(d, w, gc, 0, 0, 600, 400);
    XDrawString(d, w, gc, 20, 240, "Hello from the emulated Radeon 9700 PRO", 39);
    XDrawString(d, w, gc, 20, 260, "X radeon DDX 6.6.3, Mesa DRI R300 (Mandriva 2008)", 49);
    XFlush(d);
}

int main(void)
{
    Display *d = XOpenDisplay(":0");
    if (!d) {
        fprintf(stderr, "cannot open display\n");
        return 1;
    }
    int s = DefaultScreen(d);
    Window w = XCreateSimpleWindow(d, RootWindow(d, s), 100, 100, 600, 400, 2, BlackPixel(d, s), WhitePixel(d, s));
    XSelectInput(d, w, ExposureMask);
    XMapWindow(d, w);
    GC gc = XCreateGC(d, w, 0, 0);
    for (;;) {
        XEvent e;
        XNextEvent(d, &e);
        if (e.type == Expose && e.xexpose.count == 0) {
            paint(d, w, gc, s);
        }
    }
    return 0;
}
