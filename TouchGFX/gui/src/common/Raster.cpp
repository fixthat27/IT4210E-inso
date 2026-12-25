#include <gui/common/Raster.hpp>
#include <math.h>
#include <string.h>

using namespace touchgfx;

namespace {
enum { Columns = 240, Rows = 320, Full = 32 };

uint16_t rgb565(unsigned c)
{
    return uint16_t(((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c >> 3) & 0x001F));
}

// Move green to the upper halfword. Every channel then has five spare bits above it.
inline uint32_t spread(uint32_t c) { return (c | (c << 16)) & 0x07E0F81Fu; }

inline uint16_t blend(uint32_t spreadSource, uint32_t under, unsigned opacity)
{
    const uint32_t mixed = ((spreadSource*opacity + spread(under)*(Full-opacity) + 0x02008010u) >> 5) & 0x07E0F81Fu;
    return uint16_t(mixed | (mixed >> 16));
}

inline void put(uint16_t& pixel, uint16_t colour, uint32_t spreadColour, unsigned opacity)
{
    if (opacity == Full) pixel = colour;
    else if (opacity) pixel = blend(spreadColour, pixel, opacity);
}

unsigned scale(int alpha) { return alpha >= 255 ? unsigned(Full) : unsigned(alpha*Full + 127) / 255; }

/**
 * Coverage of one quadrant of a disk centred on a pixel corner. For each row away from the
 * centre: number of solid pixels, number of edge pixels, then the edge coverages.
 * Radii are in half pixels because odd ring widths end between pixels.
 */
class Quadrants {
public:
    enum { MaxRadius2 = 168, Bytes = 14336 }; // the song entry ring reaches 166
    const uint8_t* get(unsigned radius2)
    {
        if (!start[radius2]) make(radius2);
        return data + start[radius2] - 1;
    }
private:
    void make(unsigned radius2)
    {
        enum { Lines = 8 };
        const float rr = radius2*radius2*0.25f;
        const int rows = (radius2+1) / 2;
        // Room for the largest quadrant. The game uses far fewer radii than fill the store.
        if (used + 5u*rows > Bytes) {
            used = 0;
            memset(start, 0, sizeof(start));
        }
        start[radius2] = used + 1;
        for (int y=0; y<rows; ++y) {
            float edge[Lines];
            for (int i=0; i<Lines; ++i) {
                const float dy = y + (i+0.5f)/Lines;
                const float square = rr - dy*dy;
                edge[i] = square > 0 ? sqrtf(square) : 0;
            }
            const int solid = int(edge[Lines-1]), end = int(ceilf(edge[0]));
            data[used++] = solid;
            data[used++] = end - solid;
            for (int x=solid; x<end; ++x) {
                float sum = 0;
                for (int i=0; i<Lines; ++i) {
                    const float part = edge[i] - x;
                    sum += part >= 1 ? 1 : part > 0 ? part : 0;
                }
                data[used++] = uint8_t(sum*(float(Full)/Lines) + 0.5f);
            }
        }
    }
    uint16_t start[MaxRadius2+1]; // one-based, zero if the radius has not been used yet
    uint16_t used;
    uint8_t data[Bytes];
} quadrants;
} // namespace

Raster::Raster(const Rect& r) : u0(r.y), u1(r.bottom()), v0(Rows - r.right()), v1(Rows - r.x)
{
    if (u0 < 0) u0 = 0;
    if (u1 > Columns) u1 = Columns;
    if (v0 < 0) v0 = 0;
    if (v1 > Rows) v1 = Rows;
}

void Raster::release()
{
    if (pixels) HAL::getInstance()->unlockFrameBuffer();
    pixels = nullptr;
}

inline uint16_t* Raster::row(int v)
{
    if (!pixels) pixels = HAL::getInstance()->lockFrameBuffer(); // waits for queued DMA2D work
    return pixels + v*Columns;
}

inline void Raster::span(uint16_t* line, int from, int to, uint16_t colour, unsigned opacity)
{
    if (from < u0) from = u0;
    if (to > u1) to = u1;
    if (from >= to) return;
    uint16_t* p = line + from;
    uint16_t* const end = line + to;
    if (opacity == Full) {
        if (reinterpret_cast<uintptr_t>(p) & 2) *p++ = colour;
        const uint32_t two = colour | uint32_t(colour) << 16;
        for (; end - p >= 8; p += 8) {
            uint32_t* const w = reinterpret_cast<uint32_t*>(p);
            w[0] = two;
            w[1] = two;
            w[2] = two;
            w[3] = two;
        }
        while (p < end) *p++ = colour;
    } else {
        const uint32_t source = spread(colour);
        for (; p < end; ++p) *p = blend(source, *p, opacity);
    }
}

void Raster::fill(int x, int y, int w, int h, unsigned colour)
{
    int from = Rows-x-w, to = Rows-x;
    if (from < v0) from = v0;
    if (to > v1) to = v1;
    if (y >= u1 || y+h <= u0) return;
    const uint16_t c = rgb565(colour);
    for (int v=from; v<to; ++v) span(row(v), y, y+h, c, Full);
}

void Raster::disk(int x, int y, int radius, unsigned colour, int alpha)
{
    const int cu = y, cv = Rows - x;
    const unsigned opacity = scale(alpha);
    if (!opacity || 2*radius > Quadrants::MaxRadius2 ||
        cu+radius <= u0 || cu-radius >= u1 || cv+radius <= v0 || cv-radius >= v1) return;
    const uint16_t c = rgb565(colour);
    const uint32_t source = spread(c);
    const uint8_t* q = quadrants.get(2*radius);
    for (int i=0; i<radius; ++i) {
        const int solid = q[0], edge = q[1];
        const uint8_t* cover = q + 2;
        q = cover + edge;
        for (int side=0; side<2; ++side) {
            const int v = side ? cv-1-i : cv+i;
            if (v < v0 || v >= v1) continue;
            uint16_t* const line = row(v);
            span(line, cu-solid, cu+solid, c, opacity);
            for (int k=0; k<edge; ++k) {
                const unsigned a = (cover[k]*opacity + Full/2) / Full;
                const int right = cu+solid+k, left = cu-solid-1-k;
                if (right >= u0 && right < u1) put(line[right], c, source, a);
                if (left >= u0 && left < u1) put(line[left], c, source, a);
            }
        }
    }
}

void Raster::ring(int x, int y, int radius, int width, unsigned colour, int alpha, int arc)
{
    const int cu = y, cv = Rows - x;
    const int outer2 = 2*radius + width, inner2 = 2*radius - width, reach = (outer2+1) / 2;
    const unsigned opacity = scale(alpha);
    if (!opacity || arc <= 0 || inner2 < 0 || outer2 > Quadrants::MaxRadius2 ||
        cu+reach <= u0 || cu-reach >= u1 || cv+reach <= v0 || cv-reach >= v1) return;
    const uint16_t c = rgb565(colour);
    const uint32_t source = spread(c);
    // The top of the display is -u and clockwise from there is -v.
    float endU = -1, endV = 0;
    const bool partial = arc < 360;
    if (partial) {
        const float angle = arc*0.01745329252f;
        endU = -cosf(angle);
        endV = -sinf(angle);
    }
    const uint8_t* out = quadrants.get(outer2);
    const uint8_t* in = quadrants.get(inner2);
    // A quadrant made for the inner edge can restart the store.
    out = quadrants.get(outer2);
    const int innerRows = (inner2+1) / 2;
    uint8_t cover[Quadrants::MaxRadius2/2 + 1];
    for (int i=0; i<reach; ++i) {
        const int solid = out[0], edge = out[1], end = solid + edge;
        const uint8_t* const outerCover = out + 2;
        out = outerCover + edge;
        int hole = 0, innerEdge = 0;
        const uint8_t* innerCover = in;
        if (i < innerRows) {
            hole = in[0];
            innerEdge = in[1];
            innerCover = in + 2;
            in = innerCover + innerEdge;
        }
        const int above = cv+i, below = cv-1-i;
        const bool drawAbove = above >= v0 && above < v1, drawBelow = below >= v0 && below < v1;
        if (!drawAbove && !drawBelow) continue;
        for (int u=hole; u<end; ++u) {
            unsigned a = u < solid ? unsigned(Full) : outerCover[u-solid];
            if (u < hole+innerEdge) a -= innerCover[u-hole];
            cover[u-hole] = (a*opacity + Full/2) / Full;
        }
        for (int side=0; side<2; ++side) {
            if (!(side ? drawBelow : drawAbove)) continue;
            uint16_t* const line = row(side ? below : above);
            const float dv = side ? -i-0.5f : i+0.5f;
            for (int half=0; half<2; ++half) {
                int from = hole, to = end;
                uint16_t* p;
                int step;
                if (half) { // leftwards from the centre
                    if (cu-from > u1) from = cu-u1;
                    if (cu-to < u0) to = cu-u0;
                    p = line + cu - 1 - from;
                    step = -1;
                } else {
                    if (cu+from < u0) from = u0-cu;
                    if (cu+to > u1) to = u1-cu;
                    p = line + cu + from;
                    step = 1;
                }
                for (int u=from; u<to; ++u, p+=step) {
                    if (partial) {
                        const float du = half ? -u-0.5f : u+0.5f;
                        const bool afterStart = dv < 0;
                        const bool beforeEnd = endU*dv - endV*du < 0;
                        if (arc <= 180 ? !(afterStart && beforeEnd) : !(afterStart || beforeEnd)) continue;
                    }
                    put(*p, c, source, cover[u-hole]);
                }
            }
        }
    }
    if (partial) { // the ends overlap the arc, so partial arcs are meant to be opaque
        capsule(cu-radius, cv, cu-radius, cv, width*0.5f, colour, opacity);
        const float u = cu + endU*radius, v = cv + endV*radius;
        capsule(u, v, u, v, width*0.5f, colour, opacity);
    }
}

void Raster::stroke(int x, int y, int x2, int y2, int width, unsigned colour, int alpha)
{
    capsule(y, Rows-x, y2, Rows-x2, width*0.5f, colour, scale(alpha));
}

// Coverage from the distance to the segment. Only used for marks a few pixels wide.
void Raster::capsule(float u, float v, float u2, float v2, float radius, unsigned colour, unsigned opacity)
{
    if (!opacity) return;
    const float reach = radius + 0.5f;
    int left = int((u < u2 ? u : u2) - reach) - 1, right = int((u > u2 ? u : u2) + reach) + 1;
    int top = int((v < v2 ? v : v2) - reach) - 1, bottom = int((v > v2 ? v : v2) + reach) + 1;
    if (left < u0) left = u0;
    if (right > u1) right = u1;
    if (top < v0) top = v0;
    if (bottom > v1) bottom = v1;
    if (left >= right) return;
    const uint16_t c = rgb565(colour);
    const uint32_t source = spread(c);
    const float du = u2-u, dv = v2-v, square = du*du + dv*dv, inverse = square > 0 ? 1/square : 0;
    for (int j=top; j<bottom; ++j) {
        uint16_t* const line = row(j);
        const float pv = j + 0.5f - v;
        for (int i=left; i<right; ++i) {
            const float pu = i + 0.5f - u;
            float t = (pu*du + pv*dv)*inverse;
            t = t < 0 ? 0 : t > 1 ? 1 : t;
            const float eu = pu - t*du, ev = pv - t*dv, d2 = eu*eu + ev*ev;
            if (d2 >= reach*reach) continue;
            const float cover = reach - sqrtf(d2);
            put(line[i], c, source, cover >= 1 ? opacity : unsigned(cover*opacity + 0.5f));
        }
    }
}

/*
 * Slider shape layout: first row, row count, first and last column, one offset per row, then runs.
 * Each run starts with a byte holding a kind (upper two bits) and a length of 1..63 pixels.
 * A border run is followed by one code per pixel: 1..32 is the border over the background,
 * 33..63 is the inside over the border.
 */
namespace {
struct ShapeHeader {
    int16_t first, rows, left, right; // followed by one uint16_t offset per row
};
enum { End = 0, Skip = 0x40, Solid = 0x80, Border = 0xC0, Kind = 0xC0, Length = 0x3F, Lines = 4 };

struct Interval { int from, to; }; // 1/256 pixel

struct Segment {
    float u, v, u2, v2, slope;
    float nu, nv; // unit normal
};

// A capsule is convex, so its cut is the hull of the two disk cuts and the two side lines.
bool cut(const Segment& s, float radius, float v, Interval& out)
{
    float from = 1e6f, to = -1e6f;
    const float rr = radius*radius;
    const float a = v-s.v, b = v-s.v2;
    if (a*a < rr) {
        const float half = sqrtf(rr - a*a);
        from = s.u-half;
        to = s.u+half;
    }
    if (b*b < rr) {
        const float half = sqrtf(rr - b*b);
        if (s.u2-half < from) from = s.u2-half;
        if (s.u2+half > to) to = s.u2+half;
    }
    for (int side=-1; side<=1; side+=2) {
        const float shift = side*radius*s.nv;
        if ((a-shift)*(b-shift) >= 0) continue;
        const float u = s.u + side*radius*s.nu + (a-shift)*s.slope;
        if (u < from) from = u;
        if (u > to) to = u;
    }
    if (from < 0) from = 0;
    if (to > Columns) to = Columns;
    out.from = int(from*256);
    out.to = int(to*256);
    return out.from < out.to;
}

// Add the union of the cuts to a difference array of pixel coverage.
void accumulate(const Segment* segments, const uint8_t* live, unsigned count, float radius, float v,
                int16_t* change, int& left, int& right)
{
    Interval cuts[SliderShape::MaxPoints];
    unsigned n = 0;
    for (unsigned i=0; i<count; ++i) {
        Interval c;
        if (!cut(segments[live[i]], radius, v, c)) continue;
        unsigned at = n++;
        for (; at && cuts[at-1].from > c.from; --at) cuts[at] = cuts[at-1];
        cuts[at] = c;
    }
    for (unsigned i=0; i<n; ) {
        const int from = cuts[i].from;
        int to = cuts[i].to;
        for (++i; i<n && cuts[i].from <= to; ++i)
            if (cuts[i].to > to) to = cuts[i].to;
        const int a = from >> 8, b = to >> 8, fa = from & 255, fb = to & 255;
        change[a] += 256-fa;
        change[a+1] += fa;
        change[b] += fb-256;
        change[b+1] -= fb;
        if (a < left) left = a;
        if (b >= right) right = b+1;
    }
}
}

unsigned SliderShape::build(const Point* points, unsigned count, int radius, uint8_t* out, unsigned capacity)
{
    if (!count || count > MaxPoints) return 0;
    Segment segments[MaxPoints];
    const unsigned total = count > 1 ? count-1 : 1;
    int low = Rows, high = 0;
    for (unsigned i=0; i<count; ++i) {
        const int v = Rows - points[i].x;
        if (v < low) low = v;
        if (v > high) high = v;
    }
    for (unsigned i=0; i<total; ++i) {
        Segment& s = segments[i];
        const Point& p = points[i];
        const Point& q = points[count > 1 ? i+1 : i];
        s.u = p.y;
        s.v = Rows - p.x;
        s.u2 = q.y;
        s.v2 = Rows - q.x;
        const float du = s.u2-s.u, dv = s.v2-s.v, square = du*du + dv*dv;
        const float inverse = square > 0 ? 1/sqrtf(square) : 0;
        s.nu = dv*inverse;
        s.nv = -du*inverse;
        s.slope = dv != 0 ? du/dv : 0;
    }
    low -= radius;
    high += radius;
    if (low < 0) low = 0;
    if (high > Rows) high = Rows;
    if (low >= high) return 0;

    ShapeHeader& h = *reinterpret_cast<ShapeHeader*>(out);
    uint16_t* const offset = reinterpret_cast<uint16_t*>(out + sizeof(ShapeHeader));
    unsigned used = sizeof(ShapeHeader) + sizeof(uint16_t)*(high-low);
    if (used > capacity) return 0;
    h.first = low;
    h.rows = high-low;
    h.left = Columns;
    h.right = 0;

    int16_t outer[Columns+2], inner[Columns+2];
    memset(outer, 0, sizeof(outer));
    memset(inner, 0, sizeof(inner));
    for (int v=low; v<high; ++v) {
        uint8_t live[MaxPoints];
        unsigned n = 0;
        for (unsigned i=0; i<total; ++i) {
            const Segment& s = segments[i];
            const float top = s.v < s.v2 ? s.v : s.v2, bottom = s.v < s.v2 ? s.v2 : s.v;
            if (v+1 > top-radius && v < bottom+radius) live[n++] = i;
        }
        int left = Columns, right = 0; // columns this row touches
        for (int line=0; line<Lines; ++line) {
            const float at = v + (line+0.5f)/Lines;
            accumulate(segments, live, n, radius, at, outer, left, right);
            accumulate(segments, live, n, radius-2, at, inner, left, right);
        }
        if (right > Columns) right = Columns;
        offset[v-low] = used;
        int sumOuter = 0, sumInner = 0, last = 0;
        unsigned run = 0; // position of the open run
        uint8_t kind = End;
        for (int u=left; u<right; ++u) {
            sumOuter += outer[u];
            sumInner += inner[u];
            const int a = (sumOuter*Full + 128*Lines) / (256*Lines);
            const int b = (sumInner*Full + 128*Lines) / (256*Lines);
            if (!a) continue;
            if (used + 6u > capacity) return 0;
            for (int gap=u-last; gap>0; gap-=Length) {
                out[used++] = Skip | (gap > Length ? int(Length) : gap);
                if (used + 6u > capacity) return 0;
                kind = End;
            }
            last = u+1;
            if (u < h.left) h.left = u;
            if (u >= h.right) h.right = u+1;
            const uint8_t wanted = b == Full ? Solid : Border;
            if (kind != wanted || (out[run] & Length) == Length) {
                kind = wanted;
                run = used++;
                out[run] = kind;
            }
            ++out[run];
            if (kind == Border) out[used++] = a == Full ? Full+b : a;
        }
        if (used >= capacity) return 0;
        out[used++] = End;
        if (left < right) {
            memset(outer+left, 0, sizeof(outer[0])*(right-left+2));
            memset(inner+left, 0, sizeof(inner[0])*(right-left+2));
        }
    }
    return used;
}

Rect SliderShape::bounds(const uint8_t* shape)
{
    const ShapeHeader& h = *reinterpret_cast<const ShapeHeader*>(shape);
    return Rect(Rows-h.first-h.rows, h.left, h.rows, h.right-h.left);
}

void Raster::slider(const uint8_t* shape, unsigned border, unsigned inside)
{
    const ShapeHeader& h = *reinterpret_cast<const ShapeHeader*>(shape);
    const uint16_t* const offset = reinterpret_cast<const uint16_t*>(shape + sizeof(ShapeHeader));
    if (h.left >= u1 || h.right <= u0) return;
    const int from = h.first > v0 ? h.first : v0;
    const int to = h.first+h.rows < v1 ? h.first+h.rows : v1;
    const uint16_t in = rgb565(inside), edge = rgb565(border);
    const uint32_t inSpread = spread(in), edgeSpread = spread(edge);
    for (int v=from; v<to; ++v) {
        uint16_t* const line = row(v);
        const uint8_t* p = shape + offset[v-h.first];
        int u = 0;
        for (uint8_t run = *p++; run && u < u1; run = *p++) {
            const int length = run & Length;
            switch (run & Kind) {
            case Solid:
                span(line, u, u+length, in, Full);
                break;
            case Border: {
                const int a = u0 > u ? u0-u : 0, b = u1-u < length ? u1-u : length;
                for (int i=a; i<b; ++i) {
                    const unsigned code = p[i];
                    line[u+i] = code > Full ? blend(inSpread, edge, code-Full) :
                                code == Full ? edge : blend(edgeSpread, line[u+i], code);
                }
                p += length;
                break;
            }
            default: break;
            }
            u += length;
        }
    }
}

void Raster::text(const Rect& box, const char* s, const Font& font, Alignment align, unsigned colour, int alpha)
{
    const unsigned opacity = scale(alpha);
    const int above = box.y > u0 ? box.y : u0, below = box.bottom() < u1 ? box.bottom() : u1;
    const int right = Rows-box.right() > v0 ? Rows-box.right() : v0, end = Rows-box.x < v1 ? Rows-box.x : v1;
    if (!opacity || above >= below || right >= end) return;
    int x = box.x;
    if (align != LEFT) {
        int width = 0;
        Unicode::UnicodeChar before = 0;
        for (const char* p=s; *p; ++p) {
            const GlyphNode* const glyph = font.getGlyph(uint8_t(*p));
            if (!glyph) continue;
            width += glyph->advance() + font.getKerning(before, glyph);
            before = glyph->unicode;
        }
        x += align == CENTER ? (box.width-width) / 2 : box.width-width;
    }
    const uint16_t c = rgb565(colour);
    const uint32_t source = spread(c);
    uint8_t cover[16];
    for (int i=0; i<16; ++i) cover[i] = (i*opacity*2 + 15) / 30;
    const int baseline = box.y + font.getBaseline();
    Unicode::UnicodeChar before = 0;
    for (; *s; ++s) {
        const uint8_t* data = nullptr;
        uint8_t bits = 0;
        const GlyphNode* const glyph = font.getGlyph(uint8_t(*s), data, bits);
        if (!glyph) continue;
        x += font.getKerning(before, glyph);
        before = glyph->unicode;
        const int width = glyph->width(), top = baseline - glyph->top(), left = Rows-1 - (x + glyph->left);
        x += glyph->advance();
        const int from = top > above ? top : above, to = top+glyph->height() < below ? top+glyph->height() : below;
        if (from >= to || left < right || left-width >= end) continue;
        const int stride = (width+1) / 2;
        for (int i=0; i<width; ++i) { // display columns are framebuffer rows
            const int v = left-i;
            if (v < right || v >= end) continue;
            uint16_t* p = row(v) + from;
            const uint8_t* bytes = data + (from-top)*stride + i/2;
            const int shift = (i & 1)*4;
            for (int u=from; u<to; ++u, ++p, bytes+=stride)
                if (const unsigned a = cover[(*bytes >> shift) & 15]) put(*p, c, source, a);
        }
    }
}

void LogoRuns::setup(const uint32_t* argb)
{
    pixels = argb;
    for (int y=0; y<Size; ++y) {
        const uint32_t* const line = argb + y*Size;
        int from = Size/2, to = Size/2;
        while (from > 0 && line[from-1] >> 24 == 255) --from;
        while (to < Size && line[to] >> 24 == 255) ++to;
        if (from > to) from = to;
        int left = 0, right = Size;
        while (left < from && line[left] >> 24 == 0) ++left;
        while (right > to && line[right-1] >> 24 == 0) --right;
        runs[y] = {uint8_t(left), uint8_t(from), uint8_t(to), uint8_t(right)};
    }
}

void Raster::logo(const LogoRuns& image, int x, int y, float scale)
{
    enum { Size = LogoRuns::Size };
    const int cu = y, cv = Rows - x;
    const int32_t step = int32_t(65536/scale);
    // Source position of framebuffer row and column zero, sampled at pixel centres
    const int32_t origin = Size/2*65536 + step/2;
    const int32_t start = origin - cu*step;
    // First framebuffer column that samples a source column at or after this one
    const auto column = [=](int source) {
        const int32_t distance = source*65536 - start;
        return distance <= 0 ? 0 : int((distance + step-1) / step);
    };
    for (int v=v0; v<v1; ++v) {
        const int32_t sourceRow = origin + (v-cv)*step;
        if (sourceRow < 0) continue;
        if (sourceRow >= Size*65536) break;
        const LogoRuns::Run& run = image.runs[sourceRow >> 16];
        const uint32_t* const source = image.pixels + (sourceRow >> 16)*Size;
        int edges[4] = {column(run.visible), column(run.solid), column(run.solidEnd), column(run.visibleEnd)};
        for (int& e : edges) e = e < u0 ? u0 : e > u1 ? u1 : e;
        if (edges[0] >= edges[3]) continue;
        uint16_t* const line = row(v);
        for (int side=0; side<3; side+=2)
            for (int u=edges[side]; u<edges[side+1]; ++u) {
                const uint32_t c = source[(start + u*step) >> 16];
                const uint16_t c16 = rgb565(c);
                put(line[u], c16, spread(c16), ((c >> 24)*Full + 127) / 255);
            }
        int32_t at = start + edges[1]*step;
        uint16_t* p = line + edges[1];
        uint16_t* const end = line + edges[2];
        if (p < end && reinterpret_cast<uintptr_t>(p) & 2) {
            *p++ = rgb565(source[at >> 16]);
            at += step;
        }
        for (; end - p >= 2; p += 2) { // one 32-bit store for two pixels
            const uint32_t first = rgb565(source[at >> 16]);
            const uint32_t second = rgb565(source[(at+step) >> 16]);
            *reinterpret_cast<uint32_t*>(p) = first | second << 16;
            at += 2*step;
        }
        if (p < end) *p = rgb565(source[at >> 16]);
    }
}
