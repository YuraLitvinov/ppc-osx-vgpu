/* 2D acceleration test for the Mandriva guest: draws a fixed set of X operations
 * (copies, XOR, tiles, stipples, images, text, arcs, polygons, dashes) on :0.
 * Compare the screen with and without XAA (xorg.conf NoAccel).
 *   gcc -std=gnu99 -O1 -o x2dtest mandriva-x2dtest.c -lX11 */
#include <X11/Xlib.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int main(void)
{
    Display *d = XOpenDisplay(":0");
    if (!d) { fprintf(stderr, "no display\n"); return 1; }
    int s = DefaultScreen(d);
    Window w = DefaultRootWindow(d);
    GC gc = XCreateGC(d, w, 0, 0);
    unsigned long cols[6];
    const char *names[6] = {"red", "green", "blue", "yellow", "magenta", "cyan"};
    XColor c, e;
    for (int i = 0; i < 6; i++) {
        XAllocNamedColor(d, DefaultColormap(d, s), names[i], &c, &e);
        cols[i] = c.pixel;
    }
    XSetForeground(d, gc, WhitePixel(d, s));
    XFillRectangle(d, w, gc, 0, 0, 1024, 768);

    /* 1: source pattern, then copies right, left, down, up (overlapping) */
    for (int i = 0; i < 6; i++) {
        XSetForeground(d, gc, cols[i]);
        XFillRectangle(d, w, gc, 10 + i * 10, 10, 10, 40);
    }
    XCopyArea(d, w, w, gc, 10, 10, 60, 40, 100, 10);      /* right, no overlap */
    XCopyArea(d, w, w, gc, 100, 10, 60, 40, 130, 10);     /* overlap, dest right */
    XCopyArea(d, w, w, gc, 130, 10, 90, 40, 120, 10);     /* overlap, dest left */
    XCopyArea(d, w, w, gc, 10, 10, 60, 40, 10, 60);       /* down */
    XCopyArea(d, w, w, gc, 10, 60, 60, 40, 10, 70);       /* overlap down */
    XCopyArea(d, w, w, gc, 10, 70, 60, 40, 10, 60);       /* overlap up */

    /* 2: raster ops */
    XSetForeground(d, gc, cols[2]);
    XFillRectangle(d, w, gc, 300, 10, 80, 60);
    XSetFunction(d, gc, GXxor);
    XSetForeground(d, gc, cols[0]);
    XFillRectangle(d, w, gc, 330, 30, 80, 60);
    XSetFunction(d, gc, GXcopy);

    /* 3: tiles and stipples */
    Pixmap tile = XCreatePixmap(d, w, 8, 8, DefaultDepth(d, s));
    XSetForeground(d, gc, cols[1]);
    XFillRectangle(d, tile, gc, 0, 0, 8, 8);
    XSetForeground(d, gc, cols[4]);
    XFillRectangle(d, tile, gc, 0, 0, 4, 4);
    XSetTile(d, gc, tile);
    XSetFillStyle(d, gc, FillTiled);
    XFillRectangle(d, w, gc, 450, 10, 100, 60);
    static char bits[] = {0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55};
    Pixmap st = XCreateBitmapFromData(d, w, bits, 8, 8);
    XSetStipple(d, gc, st);
    XSetForeground(d, gc, cols[0]);
    XSetBackground(d, gc, cols[3]);
    XSetFillStyle(d, gc, FillStippled);
    XFillRectangle(d, w, gc, 570, 10, 100, 60);
    XSetFillStyle(d, gc, FillOpaqueStippled);
    XFillRectangle(d, w, gc, 690, 10, 100, 60);
    XSetFillStyle(d, gc, FillSolid);

    /* 4: image upload (CPU to screen colour) */
    XImage *im = XCreateImage(d, DefaultVisual(d, s), DefaultDepth(d, s), ZPixmap, 0, NULL, 120, 60, 32, 0);
    im->data = malloc(im->bytes_per_line * 60);
    for (int y = 0; y < 60; y++)
        for (int x = 0; x < 120; x++)
            XPutPixel(im, x, y, ((x * 2) << 16) | ((y * 4) << 8) | ((x + y) & 255));
    XPutImage(d, w, gc, im, 0, 0, 10, 150, 120, 60);
    XSetForeground(d, gc, BlackPixel(d, s));
    XSetBackground(d, gc, cols[5]);

    /* 5: text with background (image text), copy plane */
    XDrawImageString(d, w, gc, 160, 170, "ImageString on cyan", 19);
    Pixmap mono = XCreatePixmap(d, w, 40, 40, 1);
    GC g1 = XCreateGC(d, mono, 0, 0);
    XSetForeground(d, g1, 0);
    XFillRectangle(d, mono, g1, 0, 0, 40, 40);
    XSetForeground(d, g1, 1);
    XFillArc(d, mono, g1, 2, 2, 36, 36, 0, 360 * 64);
    XSetForeground(d, gc, cols[0]);
    XSetBackground(d, gc, cols[3]);
    XCopyPlane(d, mono, w, gc, 0, 0, 40, 40, 160, 190, 1);

    /* 6: arcs, polygons, dashed lines, polyline */
    XSetForeground(d, gc, cols[2]);
    XFillArc(d, w, gc, 300, 150, 90, 90, 0, 270 * 64);
    XPoint pts[4] = {{450, 240}, {500, 150}, {560, 240}, {500, 200}};
    XSetForeground(d, gc, cols[1]);
    XFillPolygon(d, w, gc, pts, 4, Complex, CoordModeOrigin);
    XSetForeground(d, gc, BlackPixel(d, s));
    char dash[2] = {6, 4};
    XSetDashes(d, gc, 0, dash, 2);
    XSetLineAttributes(d, gc, 1, LineOnOffDash, CapButt, JoinMiter);
    XDrawLine(d, w, gc, 600, 150, 780, 240);
    XDrawLine(d, w, gc, 600, 240, 780, 150);
    XSetLineAttributes(d, gc, 3, LineSolid, CapButt, JoinMiter);
    XPoint ln[5] = {{600, 260}, {700, 260}, {700, 300}, {650, 330}, {600, 300}};
    XDrawLines(d, w, gc, ln, 5, CoordModeOrigin);
    XSetLineAttributes(d, gc, 0, LineSolid, CapButt, JoinMiter);
    for (int i = 0; i < 12; i++)                          /* all octants */
        XDrawLine(d, w, gc, 850, 300, 850 + (int)(80 * ((i % 4) ? 1 : -1)) * (i < 6 ? 1 : 0) + i * 5, 300 + (i - 6) * 20);

    /* 7: scroll-like copy of a big region, window-sized */
    XCopyArea(d, w, w, gc, 0, 0, 1000, 340, 12, 380);

    XFlush(d);
    XSync(d, False);
    fprintf(stderr, "x2dtest drawn\n");
    pause();
    return 0;
}
