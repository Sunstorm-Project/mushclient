// Run on an 8-bit PseudoColor X server. Use a private test colormap so the
// exhaustion and recolouring steps never modify the desktop's installed map.
#include "../motif/output_colours.h"
#include <X11/Xutil.h>
#include <cstdio>
#include <cstdlib>

static void require(bool ok, const char *message) {
    if (!ok) { std::fprintf(stderr,"%s\n",message); std::exit(1); }
}
int main() {
    Display *display = XOpenDisplay(nullptr);
    require(display, "could not open X display");
    Window root = DefaultRootWindow(display);
    XWindowAttributes attr{};
    XGetWindowAttributes(display, root, &attr);
    require(attr.depth == 8 && attr.visual->c_class == PseudoColor &&
            attr.visual->map_entries == 256, "expected 8-bit PseudoColor");
    attr.colormap = XCreateColormap(display, root, attr.visual, AllocNone);
    XColor red{};
    red.red = 0xffff;
    require(XAllocColor(display, attr.colormap, &red), "allocate shareable red");
    std::vector<unsigned long> writable(255);
    require(XAllocColorCells(display, attr.colormap, False, nullptr, 0,
                             writable.data(), writable.size()), "fill private map");
    XColor cell{};
    cell.flags = DoRed | DoGreen | DoBlue;
    cell.pixel = writable.front();
    cell.green = 0xffff;
    XStoreColor(display, attr.colormap, &cell);
    {
        OutputColours colours(display, attr);
        require(colours.pixel(0xff) == red.pixel, "exact shared red");
        unsigned long selected = colours.pixel(0x00ff00);
        require(selected == red.pixel, "fallback selected a writable cell");
        cell.green = 0;
        cell.blue = 0xffff;
        XStoreColor(display, attr.colormap, &cell);
        Pixmap pixmap = XCreatePixmap(display,root,1,1,attr.depth);
        GC gc = XCreateGC(display,pixmap,0,nullptr);
        XSetForeground(display,gc,selected);
        XDrawPoint(display,pixmap,gc,0,0);
        XImage *image = XGetImage(display,pixmap,0,0,1,1,AllPlanes,ZPixmap);
        require(image, "read back drawing");
        XColor actual{};
        actual.pixel = XGetPixel(image,0,0);
        XQueryColor(display,attr.colormap,&actual);
        require(actual.red==0xffff && actual.green==0 && actual.blue==0,
                "rendered fallback changed when writable cell changed");
        XDestroyImage(image);
        XFreeGC(display,gc);
        XFreePixmap(display,pixmap);
    }
    XFreeColors(display,attr.colormap,&red.pixel,1,0);
    unsigned long released;
    require(XAllocColorCells(display,attr.colormap,False,nullptr,0,&released,1),
            "client left a colour reference behind");
    XFreeColormap(display,attr.colormap);
    XCloseDisplay(display);
    std::puts("PASS 8-bit PseudoColor full map, writable cell isolation, draw/readback and release");
}
