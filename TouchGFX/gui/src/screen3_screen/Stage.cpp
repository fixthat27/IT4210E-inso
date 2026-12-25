#include <gui/screen3_screen/Stage.hpp>
#include <texts/TextKeysAndLanguages.hpp>
#include <touchgfx/Color.hpp>
#include <touchgfx/TypedText.hpp>
#include <math.h>
#include <string.h>

using namespace touchgfx;

namespace {
constexpr unsigned white = 0xF6F8FF, muted = 0xB1B8D4, pink = 0xFF598C, mint = 0x57EBD4;
constexpr unsigned navy = 0x191D36, ink = 0x11162B, blue = 0x3563AF, orange = 0xFF9754;
constexpr unsigned background = 0x0C0E1E; // stageBackground in Designer
constexpr unsigned colours[] = {0xFF5A99, 0x31C8DF, 0x9C7AFF, 0xFFA34F};

typedef Stage::Piece Piece;

colortype rgb(unsigned c) { return Color::getColorFromRGB(c >> 16, c >> 8, c); }

unsigned mix(unsigned over, unsigned under, unsigned alpha)
{
    unsigned blended = 0;
    for (int shift=0; shift<=16; shift+=8) {
        const unsigned component = ((over >> shift) & 255)*alpha + ((under >> shift) & 255)*(255-alpha);
        blended |= (component / 255) << shift;
    }
    return blended;
}

int textHeight(int font) { return font == T_RANKING ? 52 : font == T_HEADING ? 26 : 20; }

// Small fixed-size decimal labels. No printf, heap or float formatting in the HUD.
struct Label {
    char data[32] = {};
    unsigned length = 0;
    Label& add(char c) {
        if (length < sizeof(data)-1) data[length++] = c;
        return *this;
    }
    Label& number(unsigned n, unsigned digits = 1) {
        if (n >= 10 || digits > 1) number(n / 10, digits > 1 ? digits-1 : 1);
        return add(char('0' + n%10));
    }
    Label& decimal(unsigned n) { return number(n / 100).add('.').number(n % 100, 2); }
};

// Draws one dirty rectangle. Shapes and text go through the rasteriser, large and translucent fills through TouchGFX.
class Frame {
public:
    Frame(const Model& model, const SliderCache& cache, const Stage::Pieces& pieces, const Rect& clip)
        : m(model), g(model.game()), sliders(cache), visible(pieces), area(clip), raster(clip) {}
    void render();

private:
    const Model& m;
    const RhythmGame& g;
    const SliderCache& sliders;
    const Stage::Pieces& visible;
    Rect area;
    Raster raster;
    void fill(int x, int y, int w, int h, unsigned colour, int alpha = 255)
    {
        const Rect r = area & Rect(x, y, w, h);
        if (r.isEmpty() || !alpha) return;
        if (alpha == 255 && r.area() <= 1024) { // cheaper than a DMA2D transfer and its interrupt
            raster.fill(x, y, w, h, colour);
            return;
        }
        raster.release();
        HAL::lcd().fillRect(r, rgb(colour), alpha);
    }
    void text(int x, int y, int w, const char* s, unsigned colour = white, int font = T_BODY,
              Alignment align = LEFT, int alpha = 255)
    {
        const Rect bounds(x, y, w, textHeight(font));
        if (area.intersect(bounds)) raster.text(bounds, s, *TypedText(font).getFont(), align, colour, alpha);
    }
    void star(int x, int y, unsigned colour)
    {
        if (!area.intersect(Rect(x-9, y-10, 18, 18))) return;
        static const int8_t path[][2] = {{0,-7},{4,5},{-6,-2},{6,-2},{-4,5},{0,-7}};
        for (unsigned i=1; i<6; ++i)
            raster.stroke(x+path[i-1][0], y+path[i-1][1], x+path[i][0], y+path[i][1], 2, colour);
    }
    void library();
    void panel();
    void play();
    void piece(const Piece&);
    void body(const Piece&);
    void pause();
    void results();
};

void Frame::library()
{
    const OsuBeatmap& map = m.selectedMap();
    fill(0, 0, 320, 27, navy);
    fill(0, 0, 4, 27, pink);
    text(11, 3, 155, "SONG SELECT", white, T_STRONG);
    text(136, 6, 174, "Double tap a song to play", muted, T_BODY, RIGHT);
    fill(6, 32, 132, 158, navy);
    fill(6, 32, 132, 3, mint);
    text(13, 40, 116, map.status, mint);
    text(13, 56, 119, map.creator, white, T_STRONG);
    const unsigned seconds = (map.end_ms + 500)/1000;
    text(13, 79, 54, Label().number(seconds/60).add(':').number(seconds%60,2).data, white, T_STRONG);
    text(65, 81, 33, Label().number(map.bpm).data, white);
    text(98, 81, 34, "BPM", muted);
    fill(13, 100, 118, 1, 0x393F5D);
    const char* names[] = {"CS", "AR", "OD", "HP"};
    const unsigned values[] = {map.cs10, map.ar10, map.od10, map.hp10};
    for (int i=0; i<4; ++i) {
        const int y = 105 + i*15;
        text(13, y, 24, names[i], muted);
        fill(38, y+6, 60, 4, 0x363C59);
        fill(38, y+6, values[i]*60/100, 4, i < 2 ? mint : pink);
        text(99, y, 32, Label().number(values[i]/10).add('.').number(values[i]%10).data, white, T_BODY, RIGHT);
    }
    text(13, 170, 74, "Max combo", muted);
    text(84, 168, 47, Label().number(map.maxCombo).add('x').data, white, T_STRONG, RIGHT);

    for (unsigned i=0; i<2; ++i) {
        const bool active = i == m.selection();
        const OsuBeatmap& row = osuMaps[i];
        const int x = Model::RowX + (active ? 0 : 4), y = Model::RowY + Model::RowStride*i;
        fill(x, y, 320-x, 40, orange);
        text(x+6, y+2, 314-x, row.title, ink, T_STRONG);
        text(x+6, y+21, 314-x, row.artist, ink, T_CREDIT);
        fill(x, y+40, 320-x, Model::RowHeight-40, active ? white : blue);
        if (active) fill(x, y+40, 4, 36, pink);
        star(x+18, y+58, active ? pink : 0xFFD17B);
        text(x+32, y+48, 84, row.version, active ? ink : white, T_STRONG);
        text(x+112, y+48, 309-x-112, Label().decimal(row.stars100).data, active ? ink : white, T_STRONG, RIGHT);
    }
    const char* nav[] = {"Back", "Mode", "Mods", "Random", "Options"};
    for (int i=0; i<5; ++i) {
        fill(64*i, Model::BarY, 63, 40, i == 0 ? 0xBE3866 : navy);
        text(64*i, Model::BarY+12, 63, nav[i], white, T_BODY, CENTER);
    }
}

void Frame::panel()
{
    const Model::Panel p = m.panel();
    const bool edit = p == Model::Panel::Edit;
    const bool options = p == Model::Panel::Options;
    const bool mods = p == Model::Panel::Mods;
    const char* styles[] = {"Rose", "Lagoon", "Iris", "Apricot"};
    fill(0, 0, 320, 240, 0, 185);
    fill(34, 42, 252, 156, navy);
    fill(34, 42, 252, 4, edit ? colours[m.palette()] : mint);
    text(34, 54, 252, edit ? "Edit colours" : options ? "Options" : mods ? "Mods" : "Mode", white, T_HEADING, CENTER);
    text(34, 86, 252, edit ? m.selectedMap().title : options ? "Show the next target" :
         mods ? "Score multiplier 1.00x" : "Single-touch play", muted, T_BODY, CENTER);
    fill(64, 112, 192, 43, options || edit ? blue : ink);
    text(64, 123, 192, edit ? styles[m.palette()] : options ? (m.guides() ? "Guides   ON" : "Guides   OFF") :
         mods ? "NoMod" : "Standard", white, T_STRONG, CENTER);
    text(34, 169, 252, "Close", mint, T_STRONG, CENTER);
}

// The body is opaque: fading against the background avoids blending where parts overlap.
void Frame::body(const Piece& p)
{
    const uint8_t* const shape = sliders.find(p.value);
    if (!shape) return;
    raster.slider(shape, mix(0xA7B9D2, background, p.alpha), mix(0x262E4A, background, p.alpha));
    const OsuHitObject& o = g.chart->objects[p.value];
    const OsuSlider& s = g.chart->sliders[o.aux];
    for (unsigned tick=1; tick<=s.ticksPerSpan; ++tick) {
        const OsuPoint at = g.ball(o, g.partTime(s, o.slides, tick));
        raster.disk(g.x(at.x), g.y(at.y), 3, white, p.alpha);
    }
}

void Frame::piece(const Piece& p)
{
    const int x = p.x, y = p.y, size = p.size, alpha = p.alpha;
    switch (p.kind) {
    case Piece::Guide: {
        // From chart coordinates, leading the eye between successive notes
        const int dx = int16_t(p.value >> 16) - x, dy = int16_t(p.value) - y;
        for (int k=1; k<9; ++k) raster.disk(g.x(x + dx*k/9), g.y(y + dy*k/9), 2, muted, alpha);
        break;
    }
    case Piece::Body: body(p); break;
    case Piece::Arrow: {
        const int u = int16_t(p.value >> 16), v = int16_t(p.value);
        raster.stroke(x-u+v, y-v-u, x+u, y+v, 3, white, alpha);
        raster.stroke(x+u, y+v, x-u-v, y-v+u, 3, white, alpha);
        break;
    }
    case Piece::Ball:
        raster.ring(x, y, size*2, 2, p.colour, alpha);
        raster.disk(x, y, size-4, p.colour);
        raster.ring(x, y, size-5, 2, white);
        raster.disk(x, y, 4, white);
        break;
    case Piece::Head:
        raster.disk(x, y, size, p.colour, alpha);
        raster.ring(x, y, size-1, 2, white, alpha);
        if (alpha == 255) raster.disk(x, y, size-4, mix(ink, p.colour, 85));
        else raster.disk(x, y, size-4, ink, alpha/3);
        text(x-19, y-10, 38, Label().number(p.value).data, white, T_STRONG, CENTER, alpha);
        break;
    case Piece::Ring: raster.ring(x, y, size, 2, p.colour, alpha); break;
    case Piece::Burst:
        raster.ring(x, y, size, 2, p.colour, alpha/2);
        text(x-25, y-10-int(p.value >> 16), 50, p.value & 0xFFFF ? Label().number(p.value & 0xFFFF).data : "Miss",
             p.colour, T_STRONG, CENTER, alpha);
        break;
    case Piece::Disk: raster.disk(x, y, size, p.colour, alpha); break;
    case Piece::Arc: raster.ring(x, y, size, p.value >> 16, p.colour, alpha, p.value & 0xFFFF); break;
    case Piece::Turns:
        text(x-46, y-22, 92, "SPIN", white, T_HEADING, CENTER, alpha);
        text(x-46, y+4, 92, Label().number(p.value >> 16).add('/').number(p.value & 0xFFFF).data,
             mint, T_STRONG, CENTER, alpha);
        break;
    case Piece::Health:
        fill(7, 8, 102, 8, navy);
        fill(8, 9, size, 6, p.colour);
        break;
    case Piece::Points: text(x, y, 94, Label().number(p.value, 8).data, white, T_STRONG, RIGHT); break;
    case Piece::Accuracy: text(x, y, 73, Label().decimal(p.value).add('%').data, mint, T_STRONG, RIGHT); break;
    case Piece::PauseButton:
        fill(Model::PauseX, 0, 32, Model::PauseHeight, navy);
        fill(298, 9, 4, 14, white);
        fill(306, 9, 4, 14, white);
        break;
    case Piece::Combo: text(x, y, 110, Label().number(p.value).add('x').data, white, T_HEADING); break;
    case Piece::Progress:
        fill(0, 238, 320, 2, navy);
        fill(0, 238, size, 2, pink);
        break;
    case Piece::Title: text(0, y, 320, g.chart->title, white, T_HEADING, CENTER, alpha); break;
    case Piece::Ready: text(0, y, 320, "GET READY", mint, T_STRONG, CENTER, alpha); break;
    case Piece::Countdown:
        fill(105, 153, 110, 3, navy, alpha);
        fill(105, 153, size, 3, mint, alpha);
        break;
    }
}

void Frame::play()
{
    for (unsigned i=0; i<visible.count; ++i)
        if (area.intersect(visible.list[i].bounds)) piece(visible.list[i]);
}

void Frame::pause()
{
    fill(0, 0, 320, 240, 0, 175);
    text(0, 19, 320, "PAUSED", white, T_HEADING, CENTER);
    const char* names[] = {"Resume", "Retry", "Quit"};
    const unsigned bg[] = {0x188479, blue, 0xBE3866};
    for (int i=0; i<3; ++i) {
        const int y = Model::ButtonY + Model::ButtonStride*i;
        fill(Model::ButtonX, y, Model::ButtonWidth, Model::ButtonHeight, bg[i]);
        text(Model::ButtonX, y+10, Model::ButtonWidth, names[i], white, T_HEADING, CENTER);
    }
}

void Frame::results()
{
    const Score& s = g.score;
    text(12, 10, 296, g.chart->title, white, T_HEADING);
    fill(12, 42, 296, 2, pink);
    raster.disk(66, 109, 47, navy);
    raster.ring(66, 109, 47, 3, mint);
    text(13, 82, 106, s.grade(), white, T_RANKING, CENTER);
    text(128, 52, 178, Label().number(s.points,8).data, white, T_HEADING);
    text(128, 81, 90, Label().decimal(s.accuracy()).add('%').data, mint, T_STRONG);
    text(222, 81, 80, Label().number(s.best).add('x').data, orange, T_STRONG, RIGHT);
    const char* keys[] = {"300", "100", "50", "Miss"};
    const unsigned counts[] = {s.n300, s.n100, s.n50, s.misses};
    for (int i=0; i<4; ++i) {
        const int x = 128 + (i%2)*93, y = 112 + (i/2)*27;
        fill(x, y, 85, 24, navy);
        text(x+5, y+5, 40, keys[i], i==3 ? pink : muted);
        text(x+41, y+3, 39, Label().number(counts[i]).data, white, T_STRONG, RIGHT);
    }
    fill(12, 184, 144, 46, navy);
    fill(164, 184, 144, 46, 0xBE3866);
    text(12, 195, 144, "Back", white, T_HEADING, CENTER);
    text(164, 195, 144, "Retry", white, T_HEADING, CENTER);
}

void Frame::render()
{
    switch (m.phase()) {
    case Model::Phase::Select:
        library();
        if (m.panel() != Model::Panel::None) panel();
        break;
    case Model::Phase::Entering: {
        const int t = 255*m.introTime()/Model::IntroMs;
        if (t < 128) {
            library();
            fill(0, 0, 320, 240, 0, t*2);
            raster.ring(160, 120, 18 + t/2, 4, pink, 254-2*t);
        } else {
            play();
            fill(0, 0, 320, 240, 0, 2*(255-t));
        }
        break;
    }
    case Model::Phase::Playing: play(); break;
    case Model::Phase::Paused: play(); pause(); break;
    case Model::Phase::Results: results(); break;
    default: break;
    }
}

// Lists the visible parts of a running game from back to front.
class Composer {
public:
    Composer(const Model& model, const SliderCache& cache, Stage::Pieces& out)
        : m(model), g(model.game()), sliders(cache), pieces(out) { pieces.count = 0; }
    void compose();

private:
    const Model& m;
    const RhythmGame& g;
    const SliderCache& sliders;
    Stage::Pieces& pieces;
    uint32_t order = 0;

    Piece& add(Piece::Kind kind, int x, int y, int size, unsigned colour, int alpha, uint32_t value, const Rect& bounds)
    {
        Piece& p = pieces.list[pieces.count++];
        memset(static_cast<void*>(&p), 0, sizeof(p)); // pieces are compared as bytes
        p.order = order++;
        p.kind = kind;
        p.x = x;
        p.y = y;
        p.size = size;
        p.colour = colour;
        p.alpha = alpha;
        p.value = value;
        p.bounds = bounds;
        return p;
    }
    // Something round that reaches this far from its centre
    void round(Piece::Kind kind, int x, int y, int size, int reach, unsigned colour, int alpha, uint32_t value = 0)
    {
        add(kind, x, y, size, colour, alpha, value, Rect(x-reach, y-reach, 2*reach, 2*reach));
    }
    void guide();
    void note(const RhythmGame::Active&);
    void slider(const OsuHitObject&, unsigned index, int r, unsigned colour, int alpha);
    void hud();
};

void Composer::guide()
{
    const OsuHitObject* previous = nullptr;
    for (unsigned i=0; i<g.used; ++i) {
        if (g.pool[i].resolvedAt) continue;
        const OsuHitObject& o = g.chart->objects[g.pool[i].index];
        if (o.type_flags & OsuHitObject::Spinner) return;
        if (previous) {
            if (o.type_flags & OsuHitObject::NewCombo) return;
            OsuPoint start = {previous->x, previous->y};
            if (previous->type_flags & OsuHitObject::Slider)
                start = g.ball(*previous, g.chart->sliders[previous->aux].duration_ms);
            const int x = g.x(start.x), y = g.y(start.y), x2 = g.x(o.x), y2 = g.y(o.y);
            const int left = x < x2 ? x : x2, top = y < y2 ? y : y2;
            const int w = x < x2 ? x2-x : x-x2, h = y < y2 ? y2-y : y-y2;
            add(Piece::Guide, start.x, start.y, 0, muted, 115, uint32_t(uint16_t(o.x)) << 16 | uint16_t(o.y),
                Rect(left-3, top-3, w+6, h+6));
            return;
        }
        previous = &o;
    }
}

void Composer::slider(const OsuHitObject& o, unsigned index, int r, unsigned colour, int alpha)
{
    const OsuSlider& s = g.chart->sliders[o.aux];
    const OsuPoint* points = g.chart->points + s.first;
    if (const uint8_t* shape = sliders.find(index))
        add(Piece::Body, 0, 0, 0, 0, alpha, index, SliderShape::bounds(shape));
    const uint32_t elapsed = g.time < o.time_ms ? 0 : g.time-o.time_ms;
    const unsigned span = elapsed * o.slides / s.duration_ms;
    if (span + 1 < o.slides) {
        const OsuPoint p = points[(span & 1) ? 0 : s.count-1];
        const OsuPoint next = points[(span & 1) ? 1 : s.count-2];
        const int dx = next.x-p.x, dy = next.y-p.y;
        const int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
        const int scale = ax + ay ? ax + ay : 1;
        round(Piece::Arrow, g.x(p.x), g.y(p.y), 0, 12, white, alpha,
              uint32_t(uint16_t(6*dx/scale)) << 16 | uint16_t(6*dy/scale));
    }
    if (g.time >= o.time_ms) {
        const OsuPoint p = g.ball(o, elapsed);
        round(Piece::Ball, g.x(p.x), g.y(p.y), r, 2*r+1, colour, 190);
    }
}

void Composer::note(const RhythmGame::Active& a)
{
    const OsuHitObject& o = g.chart->objects[a.index];
    const int r = SliderCache::radius(*g.chart);
    const int x = g.x(o.x), y = g.y(o.y);
    const unsigned colour = colours[(a.colour + m.palette()) % 4];
    if (a.resolvedAt) {
        const int age = g.time - a.resolvedAt;
        int bx=x, by=y;
        if (o.type_flags & OsuHitObject::Slider) {
            const OsuPoint p = g.ball(o, g.chart->sliders[o.aux].duration_ms);
            bx = g.x(p.x);
            by = g.y(p.y);
        }
        const unsigned tint = a.result == 300 ? mint : a.result == 100 ? 0x90BFFF :
                              a.result ? 0xFFE085 : pink;
        // The ring covers the rising text vertically but can be narrower.
        const int size = r + age/17, reach = size+1, half = reach > 25 ? reach : 25;
        add(Piece::Burst, bx, by, size, tint, 255 - age*255/g.FadeMs, uint32_t(age/38) << 16 | a.result,
            Rect(bx-half, by-reach-2, 2*half, 2*reach+2));
        return;
    }
    const int preempt = g.chart->preempt_ms;
    const int left = g.time < o.time_ms ? int(o.time_ms-g.time) : 0;
    const int alpha = preempt-left < 170 ? (preempt-left)*255/170 : 255;
    if (o.type_flags & OsuHitObject::Spinner) {
        const uint32_t end = g.chart->spinners[o.aux].end_ms;
        const int remaining = g.time < o.time_ms ? 360 : 360*(end-g.time)/(end-o.time_ms);
        const unsigned required = g.requiredTurns(o);
        const int rotation = int(g.spin.radians * 57.29578f) / int(required);
        round(Piece::Disk, x, y, 69, 69, navy, alpha);
        round(Piece::Arc, x, y, 69, 72, colour, alpha, 5u << 16 | remaining);
        round(Piece::Arc, x, y, 52, 55, mint, alpha, 6u << 16 | (rotation > 360 ? 360 : rotation));
        add(Piece::Turns, x, y, 0, mint, alpha, uint32_t(g.spin.radians/6.2831853f) << 16 | required,
            Rect(x-46, y-22, 92, 46));
        return;
    }
    if (o.type_flags & OsuHitObject::Slider) {
        slider(o, a.index, r, colour, alpha);
        if (a.headChecked || g.time >= o.time_ms) return;
    }
    round(Piece::Head, x, y, r, r > 19 ? r : 19, colour, alpha, a.number);
    if (left) {
        const int size = r + 3*r*left/preempt;
        round(Piece::Ring, x, y, size, size+1, colour, alpha);
    }
}

void Composer::hud()
{
    const Score& score = g.score;
    add(Piece::Health, 0, 0, score.hp/10, score.hp > 250 ? mint : pink, 255, 0, Rect(7, 8, 102, 8));
    add(Piece::Points, 112, 3, 0, white, 255, score.points, Rect(112, 3, 94, 20));
    add(Piece::Accuracy, 208, 3, 0, mint, 255, score.accuracy(), Rect(208, 3, 73, 20));
    add(Piece::PauseButton, 0, 0, 0, navy, 255, 0, Rect(Model::PauseX, 0, 32, Model::PauseHeight));
    add(Piece::Combo, 8, 212, 0, white, 255, score.combo, Rect(8, 212, 110, textHeight(T_HEADING)));
    add(Piece::Progress, 0, 0, 320*(g.time < g.chart->end_ms ? g.time : g.chart->end_ms)/g.chart->end_ms,
        pink, 255, 0, Rect(0, 238, 320, 2));
    const int lead = int(g.chart->objects[0].time_ms) - int(g.chart->preempt_ms), until = lead - int(g.time);
    if (until > 0) {
        const int alpha = until < 250 ? until*255/250 : 255;
        add(Piece::Title, 0, 86, 0, white, alpha, 0, Rect(0, 86, 320, textHeight(T_HEADING)));
        add(Piece::Ready, 0, 122, 0, mint, alpha, 0, Rect(0, 122, 320, textHeight(T_STRONG)));
        add(Piece::Countdown, 0, 0, 110*until/lead, mint, alpha, 0, Rect(105, 153, 110, 3));
    }
}

void Composer::compose()
{
    if (m.guides()) guide();
    for (int i=int(g.used)-1; i>=0; --i) {
        order = (0x10000u - g.pool[i].index) * 8; // earlier objects lie on top
        note(g.pool[i]);
    }
    order = 0x10000u*8 + 8;
    hud();
}

// A few rectangles. More would redraw fewer pixels but walk the pieces more often.
class DirtyList {
public:
    void add(Rect r)
    {
        r &= Rect(0, 0, 320, 240);
        if (r.isEmpty()) return;
        for (unsigned i=0; i<count; ++i)
            if (rects[i].includes(r)) return;
        rects[count++] = r;
        if (count <= Max) return;
        // Merge the pair whose union repaints the least extra area.
        int least = 0x7FFFFFFF;
        unsigned first = 0, second = 1;
        for (unsigned i=0; i<count; ++i)
            for (unsigned j=i+1; j<count; ++j) {
                Rect both = rects[i];
                both.expandToFit(rects[j]);
                const int waste = both.area() - rects[i].area() - rects[j].area();
                if (waste < least) {
                    least = waste;
                    first = i;
                    second = j;
                }
            }
        rects[first].expandToFit(rects[second]);
        rects[second] = rects[--count];
    }
    enum { Max = 4 };
    Rect rects[Max+1];
    unsigned count = 0;
};

// Only the ends of an arc move. Returns false when the whole ring has to be redrawn.
bool addArcEnds(DirtyList& dirty, const Piece& a, const Piece& b)
{
    const int from = a.value & 0xFFFF, to = b.value & 0xFFFF, moved = from < to ? to-from : from-to;
    if (from >= 360 || to >= 360 || !from || !to || moved > 30 || a.alpha != b.alpha || a.colour != b.colour ||
        (a.value ^ b.value) >> 16) return false;
    const int margin = int(a.value >> 17) + 5; // half the width, blended edges and the bulge between the ends
    Rect r;
    for (int end=0; end<2; ++end) {
        const float angle = (end ? to : from)*0.01745329252f;
        r.expandToFit(Rect(a.x + int(a.size*sinf(angle)) - margin, a.y - int(a.size*cosf(angle)) - margin,
                           2*margin, 2*margin));
    }
    dirty.add(r);
    return true;
}
} // namespace

void Stage::setup(const Model& state)
{
    session = &state;
    setPosition(0, 0, 320, 240);
}

void Stage::invalidateChanges(const Pieces& before, const Pieces& after)
{
    DirtyList dirty;
    unsigned i = 0, j = 0;
    while (i < before.count || j < after.count) {
        const Piece* a = i < before.count ? &before.list[i] : nullptr;
        const Piece* b = j < after.count ? &after.list[j] : nullptr;
        if (a && b && a->order != b->order) (a->order < b->order ? b : a) = nullptr;
        if (a) ++i;
        if (b) ++j;
        if (a && b) {
            if (!memcmp(static_cast<const void*>(a), b, sizeof(Piece))) continue;
            if (a->kind == Piece::Arc && b->kind == Piece::Arc && addArcEnds(dirty, *a, *b)) continue;
            Rect both = a->bounds;
            both.expandToFit(b->bounds);
            if (both.area() <= a->bounds.area() + b->bounds.area()) {
                dirty.add(both);
                continue;
            }
        }
        if (a) dirty.add(a->bounds);
        if (b) dirty.add(b->bounds);
    }
    for (unsigned k=0; k<dirty.count; ++k) invalidateRect(dirty.rects[k]);
}

void Stage::update()
{
    const Model::Phase phase = session->phase();
    const bool running = phase == Model::Phase::Entering || phase == Model::Phase::Playing ||
                         phase == Model::Phase::Paused;
    const uint8_t next = current ^ 1;
    frames[next].count = 0;
    if (running) {
        sliders.update(session->game());
        Composer(*session, sliders, frames[next]).compose();
    }
    const uint32_t now = 1u << 31 | uint32_t(phase) << 24 | uint32_t(session->panel()) << 16 |
                         session->selection() << 8 | session->palette() << 4 | unsigned(session->guides());
    if (now != signature || phase == Model::Phase::Entering) invalidate();
    else if (phase == Model::Phase::Playing) invalidateChanges(frames[current], frames[next]);
    signature = now;
    current = next;
}

void Stage::draw(const Rect& dirty) const
{
    Frame(*session, sliders, frames[current], dirty).render();
}
