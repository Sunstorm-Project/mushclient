// Translate MUSHclient COLORREF values into pixels in the output window's colormap.
#pragma once
#include <X11/Xlib.h>
#include <algorithm>
#include <cstdint>
#include <map>
#include <vector>

class OutputColours {
public:
    OutputColours(Display *display, const XWindowAttributes &window)
        : display(display), map(window.colormap), visual(window.visual),
          black(BlackPixelOfScreen(window.screen)) {}
    OutputColours(const OutputColours &) = delete;
    OutputColours &operator=(const OutputColours &) = delete;
    ~OutputColours() {
        if (!references.empty())
            XFreeColors(display, map, references.data(), references.size(), 0);
    }

    unsigned long pixel(std::uint32_t colour) {
        if (visual->c_class == TrueColor) {
            return channel(colour & 255, visual->red_mask) |
                   channel((colour >> 8) & 255, visual->green_mask) |
                   channel((colour >> 16) & 255, visual->blue_mask);
        }
        auto cached = lookup.find(colour);
        if (cached != lookup.end()) return cached->second;
        XColor wanted{};
        wanted.red = (colour & 255) * 257;
        wanted.green = ((colour >> 8) & 255) * 257;
        wanted.blue = ((colour >> 16) & 255) * 257;
        XColor exact = wanted;
        if (!limited && references.size() < 512 && retain(exact)) {
            remember(colour, exact.pixel);
            return exact.pixel;
        }
        if (!limited) {
            limited = true;
            // CDE can change writable cells. Querying their RGB alone gives no
            // ownership. Only use a fallback while we hold a read-only reference.
            if (visual->c_class == PseudoColor || visual->c_class == GrayScale) {
                std::vector<XColor> cells(visual->map_entries);
                for (size_t i = 0; i < cells.size(); ++i) cells[i].pixel = i;
                XQueryColors(display, map, cells.data(), cells.size());
                for (auto &cell : cells)
                    if (!palette.count(cell.pixel)) retain(cell);
            }
        }
        unsigned long best = black;
        long long distance = -1;
        for (const auto &entry : palette) {
            const XColor &cell = entry.second;
            long long r = wanted.red - cell.red, g = wanted.green - cell.green,
                      b = wanted.blue - cell.blue;
            long long d = r*r + g*g + b*b;
            if (distance < 0 || d < distance) { best = cell.pixel; distance = d; }
        }
        remember(colour, best);
        return best;
    }
private:
    static unsigned long channel(unsigned long value, unsigned long mask) {
        if (!mask) return 0;
        // TrueColor channel masks are contiguous. Scale to the visual's
        // precision and then shift into the corresponding pixel field.
        const unsigned long lowestBit = mask & (0UL - mask);
        const auto scaled = (value * std::uint64_t(mask / lowestBit) + 127) / 255;
        return static_cast<unsigned long>(scaled) * lowestBit;
    }

    bool retain(XColor &cell) {
        if (!XAllocColor(display, map, &cell)) return false;
        if (palette.emplace(cell.pixel, cell).second)
            references.push_back(cell.pixel);
        else
            XFreeColors(display, map, &cell.pixel, 1, 0);
        return true;
    }
    void remember(std::uint32_t colour, unsigned long pixel) {
        if (lookup.size() >= 512) lookup.clear();
        lookup.emplace(colour, pixel);
    }
    Display *display;
    Colormap map;
    Visual *visual;
    unsigned long black;
    bool limited = false;
    std::map<std::uint32_t,unsigned long> lookup;
    std::vector<unsigned long> references;
    std::map<unsigned long,XColor> palette;
};
