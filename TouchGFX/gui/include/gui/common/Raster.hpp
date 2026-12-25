#pragma once
#include <touchgfx/hal/HAL.hpp>
#include <stdint.h>

/**
 * CPU rasteriser for the shapes redrawn every frame: disks, rings, arcs, strokes, slider bodies
 * and the scaled menu logo. It writes RGB565 rows straight into the rotated 240-pixel-wide framebuffer.
 *
 * u runs along framebuffer memory (display y) and v counts framebuffer rows (319 - display x).
 * Coverage and opacity use 0..32, so one multiplication blends all three RGB565 channels.
 */
class Raster {
public:
    explicit Raster(const touchgfx::Rect& displayClip);
    ~Raster() { release(); }
    Raster(const Raster&) = delete;
    Raster& operator=(const Raster&) = delete;

    /** Hand the framebuffer back before calling a TouchGFX drawing function. */
    void release();

    void fill(int x, int y, int w, int h, unsigned colour);
    void disk(int x, int y, int radius, unsigned colour, int alpha = 255);
    /** Ring centred on the radius. Arcs start at the top, run clockwise and have round ends. */
    void ring(int x, int y, int radius, int width, unsigned colour, int alpha = 255, int arc = 360);
    void stroke(int x, int y, int x2, int y2, int width, unsigned colour, int alpha = 255);
    /** Draw a body made by SliderShape::build() */
    void slider(const uint8_t* shape, unsigned border, unsigned inside);
    /** One line of ASCII text from an uncompressed A4 font, placed as LCD::drawString() places it */
    void text(const touchgfx::Rect& box, const char* s, const touchgfx::Font& font,
              touchgfx::Alignment align, unsigned colour, int alpha = 255);
    /** Draw a logo at any scale around a display point, nearest neighbour */
    void logo(const class LogoRuns& image, int x, int y, float scale);

private:
    uint16_t* row(int v);
    void span(uint16_t* line, int from, int to, uint16_t colour, unsigned opacity);
    void capsule(float u, float v, float u2, float v2, float radius, unsigned colour, unsigned opacity);

    int u0, u1, v0, v1; // half-open clip
    uint16_t* pixels = nullptr;
};

/** Slider bodies as run-length coded rows, built once so later frames only copy and blend. */
struct SliderShape {
    enum { MaxPoints = 32 };
    struct Point { int16_t x, y; };
    /**
     * Rasterise the union of round-capped segments. Returns the bytes used, or 0 if it does not fit.
     * The output must be aligned for uint32_t.
     * The body has the given radius in pixels and a two-pixel border.
     */
    static unsigned build(const Point* points, unsigned count, int radius, uint8_t* out, unsigned capacity);
    static touchgfx::Rect bounds(const uint8_t* shape);
};

/** Finds the opaque middle of each row of a square ARGB8888 bitmap, so scaling can skip alpha tests. */
class LogoRuns {
public:
    enum { Size = 176 };
    void setup(const uint32_t* argb);
private:
    friend class Raster;
    struct Run { uint8_t visible, solid, solidEnd, visibleEnd; };
    const uint32_t* pixels = nullptr;
    Run runs[Size];
};
