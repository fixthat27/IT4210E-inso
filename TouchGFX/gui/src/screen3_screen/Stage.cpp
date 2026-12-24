#include <gui/screen3_screen/Stage.hpp>
#include <texts/TextKeysAndLanguages.hpp>
#include <touchgfx/Color.hpp>
#include <touchgfx/TypedText.hpp>
#include <touchgfx/canvas_widget_renderer/CanvasWidgetRenderer.hpp>
#include <touchgfx/widgets/Box.hpp>
#include <touchgfx/widgets/canvas/Circle.hpp>
#include <touchgfx/widgets/canvas/Line.hpp>
#include <touchgfx/widgets/canvas/PainterRGB565.hpp>

using namespace touchgfx;

namespace {
alignas(4) uint8_t canvasBuffer[320 * 3 * 5];
constexpr unsigned white = 0xF6F8FF, muted = 0xB1B8D4, pink = 0xFF598C, mint = 0x57EBD4;
constexpr unsigned navy = 0x191D36, ink = 0x11162B, blue = 0x3563AF, orange = 0xFF9754;
constexpr unsigned colours[] = {0xFF5A99, 0x31C8DF, 0x9C7AFF, 0xFFA34F};

colortype rgb(unsigned c) { return Color::getColorFromRGB(c >> 16, c >> 8, c); }

// Fade against stageBackground once so overlapping round caps do not build up opacity.
unsigned trackColour(unsigned colour, unsigned alpha)
{
    const unsigned bg = 0x0C0E1E;
    unsigned blended = 0;
    for (int shift=0; shift<=16; shift+=8) {
        const unsigned component = ((colour >> shift) & 255)*alpha + ((bg >> shift) & 255)*(255-alpha);
        blended |= (component / 255) << shift;
    }
    return blended;
}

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

// One set of reusable drawing primitives for the entire visible pool.
class Frame {
public:
    Frame(const Model& model, const Rect& clip) : m(model), g(model.game()), area(clip)
    {
        circle.setPosition(0, 0, 320, 240);
        circle.setPainter(painter);
        line.setPosition(0, 0, 320, 240);
        line.setPainter(painter);
        line.setLineEndingStyle(Line::ROUND_CAP_ENDING);
    }
    void render();

private:
    const Model& m;
    const RhythmGame& g;
    Rect area;
    Box box;
    Circle circle;
    Line line;
    PainterRGB565 painter;
    void fill(int x, int y, int w, int h, unsigned colour, int alpha = 255)
    {
        Rect r = area & Rect(x, y, w, h);
        if (r.isEmpty() || !alpha) return;
        box.setPosition(r.x, r.y, r.width, r.height);
        box.setColor(rgb(colour));
        box.setAlpha(alpha);
        box.draw(Rect(0, 0, r.width, r.height));
    }
    void text(int x, int y, int w, const char* s, unsigned colour = white, int font = T_BODY,
              Alignment align = LEFT, int alpha = 255)
    {
        Rect bounds(x, y, w, font == T_RANKING ? 52 : font == T_HEADING ? 26 : 20);
        Rect dirty = area & bounds;
        if (dirty.isEmpty() || !alpha) return;
        dirty.x -= x;
        dirty.y -= y;
        Unicode::UnicodeChar buf[48];
        Unicode::fromUTF8(reinterpret_cast<const uint8_t*>(s), buf, 48);
        LCD::StringVisuals style(TypedText(font).getFont(), rgb(colour), alpha, align, 0,
                                 TEXT_ROTATE_0, TEXT_DIRECTION_LTR, 0);
        HAL::lcd().drawString(bounds, dirty, style, buf);
    }
    void disk(int x, int y, int r, unsigned colour, int width = 0, int alpha = 255, int arc = 360)
    {
        int extent = r + width/2 + 2;
        Rect clip = area & Rect(x-extent, y-extent, extent*2, extent*2);
        if (clip.isEmpty() || !alpha || arc <= 0) return;
        painter.setColor(rgb(colour));
        circle.setCircle(x, y, r);
        circle.setLineWidth(width);
        circle.setAlpha(alpha);
        // Bound the outline of each arc to fit the 4800-byte canvas buffer.
        if (width && r > 18) {
            const int step = r <= 34 ? 180 : r <= 54 ? 90 : 60;
            circle.setCapPrecision(0);
            for (int start = 0; start < arc; start += step) {
                circle.setArc(start, start+step > arc ? arc : start+step);
                circle.draw(clip);
            }
        } else if (!width && r > 34) {
            circle.setArc(0, arc);
            for (int u=-1; u<=0; ++u)
                for (int v=-1; v<=0; ++v) {
                    const Rect part = clip & Rect(x+u*extent, y+v*extent, extent, extent);
                    if (!part.isEmpty()) circle.draw(part);
                }
        } else {
            circle.setArc(0, arc);
            circle.draw(clip);
        }
    }
    void stroke(int x, int y, int x2, int y2, int width, unsigned colour, int alpha = 255)
    {
        if (x == x2 && y == y2) return;
        painter.setColor(rgb(colour));
        line.setLine(x, y, x2, y2);
        line.setLineWidth(width);
        line.setAlpha(alpha);
        line.draw(area);
    }
    void star(int x, int y, unsigned colour)
    {
        static const int8_t path[][2] = {{0,-7},{4,5},{-6,-2},{6,-2},{-4,5},{0,-7}};
        for (unsigned i=1; i<6; ++i)
            stroke(x+path[i-1][0], y+path[i-1][1], x+path[i][0], y+path[i][1], 2, colour);
    }
    void library();
    void panel();
    void play();
    void note(const RhythmGame::Active&);
    void track(const OsuHitObject&, int radius, unsigned colour, int alpha);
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

void Frame::track(const OsuHitObject& o, int radius, unsigned colour, int alpha)
{
    const OsuSlider& s = g.chart->sliders[o.aux];
    const OsuPoint* points = g.chart->points + s.first;
    const uint32_t elapsed = g.time < o.time_ms ? 0 : g.time-o.time_ms;
    // Short, round-capped segments keep canvas scratch use independent of path length.
    for (int pass=0; pass<2; ++pass) {
        const unsigned tint = trackColour(pass ? 0x262E4A : 0xA7B9D2, alpha);
        for (unsigned i=0; i+1<s.count; ) {
            // Merge straight runs only if every skipped sample stays within one LCD pixel.
            unsigned j = i+1;
            while (j+1 < s.count && j-i < 4) {
                const int dx = points[j+1].x-points[i].x, dy = points[j+1].y-points[i].y;
                if (dx*dx+dy*dy > 32*32) break;
                const int n = int(j+1-i);
                bool straight = true;
                for (int k=1; k<n; ++k) {
                    const int ex = (points[i+k].x-points[i].x)*n - dx*k;
                    const int ey = (points[i+k].y-points[i].y)*n - dy*k;
                    if (ex*ex + ey*ey > 4*n*n) straight = false;
                }
                if (!straight) break;
                ++j;
            }
            stroke(g.x(points[i].x), g.y(points[i].y), g.x(points[j].x), g.y(points[j].y),
                   2*radius - 4*pass, tint);
            i = j;
        }
    }
    for (unsigned tick=1; tick<=s.ticksPerSpan; ++tick) {
        const OsuPoint p = g.ball(o, g.partTime(s, o.slides, tick));
        disk(g.x(p.x), g.y(p.y), 3, white, 0, alpha);
    }
    const unsigned span = elapsed * o.slides / s.duration_ms;
    if (span + 1 < o.slides) {
        const OsuPoint p = points[(span & 1) ? 0 : s.count-1];
        const int x = g.x(p.x), y = g.y(p.y);
        const OsuPoint next = points[(span & 1) ? 1 : s.count-2];
        const int dx = next.x-p.x, dy = next.y-p.y;
        const int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
        const int scale = ax + ay ? ax + ay : 1;
        const int u = 6*dx / scale, v = 6*dy / scale;
        stroke(x-u+v, y-v-u, x+u, y+v, 3, white, alpha);
        stroke(x+u, y+v, x-u-v, y-v+u, 3, white, alpha);
    }
    if (g.time >= o.time_ms) {
        const OsuPoint p = g.ball(o, elapsed);
        disk(g.x(p.x), g.y(p.y), radius*2, colour, 2, 190);
        disk(g.x(p.x), g.y(p.y), radius-4, colour);
        disk(g.x(p.x), g.y(p.y), radius-5, white, 2);
        disk(g.x(p.x), g.y(p.y), 4, white);
    }
}

void Frame::note(const RhythmGame::Active& a)
{
    const OsuHitObject& o = g.chart->objects[a.index];
    const int r = (g.chart->radius100 + 100) / 200;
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
        const int alpha = 255 - age*255 / g.FadeMs;
        const unsigned tint = a.result == 300 ? mint : a.result == 100 ? 0x90BFFF :
                              a.result ? 0xFFE085 : pink;
        disk(bx, by, r+age/17, tint, 2, alpha/2);
        text(bx-25, by-10-age/38, 50, a.result ? Label().number(a.result).data : "Miss",
             tint, T_STRONG, CENTER, alpha);
        return;
    }
    const int preempt = g.chart->preempt_ms;
    const int left = g.time < o.time_ms ? int(o.time_ms-g.time) : 0;
    const int alpha = preempt-left < 170 ? (preempt-left)*255/170 : 255;
    if (o.type_flags & OsuHitObject::Spinner) {
        const uint32_t end = g.chart->spinners[o.aux].end_ms;
        const int remaining = g.time < o.time_ms ? 360 : 360*(end-g.time)/(end-o.time_ms);
        disk(x, y, 69, navy, 0, alpha);
        disk(x, y, 69, colour, 5, alpha, remaining);
        const int rotation = int(g.spin.radians * 57.29578f) / g.requiredTurns(o);
        disk(x, y, 52, mint, 6, alpha, rotation > 360 ? 360 : rotation);
        text(x-46, y-22, 92, "SPIN", white, T_HEADING, CENTER, alpha);
        text(x-46, y+4, 92, Label().number(unsigned(g.spin.radians/6.2831853f)).add('/').number(g.requiredTurns(o)).data,
             mint, T_STRONG, CENTER, alpha);
        return;
    }
    if (o.type_flags & OsuHitObject::Slider) {
        track(o, r, colour, alpha);
        if (a.headChecked || g.time >= o.time_ms) return;
    }
    disk(x, y, r, colour, 0, alpha);
    disk(x, y, r-1, white, 2, alpha);
    disk(x, y, r-4, ink, 0, alpha/3);
    text(x-19, y-10, 38, Label().number(a.number).data, white, T_STRONG, CENTER, alpha);
    if (left) disk(x, y, r + 3*r*left/preempt, colour, 2, alpha);
}

void Frame::play()
{
    if (m.guides()) {
        // Lead the eye between successive notes, behind the hit circles.
        const OsuHitObject* previous = nullptr;
        for (unsigned i=0; i<g.used; ++i) {
            if (g.pool[i].resolvedAt) continue;
            const OsuHitObject& o = g.chart->objects[g.pool[i].index];
            if (o.type_flags & OsuHitObject::Spinner) break;
            if (previous) {
                if (!(o.type_flags & OsuHitObject::NewCombo)) {
                    OsuPoint start = {previous->x, previous->y};
                    if (previous->type_flags & OsuHitObject::Slider)
                        start = g.ball(*previous, g.chart->sliders[previous->aux].duration_ms);
                    for (int k=1; k<9; ++k)
                        disk(g.x(start.x + (o.x-start.x)*k/9), g.y(start.y + (o.y-start.y)*k/9), 2, muted, 0, 115);
                }
                break;
            }
            previous = &o;
        }
    }
    for (int i=int(g.used)-1; i>=0; --i) note(g.pool[i]);
    const Score& score = g.score;
    fill(7, 8, 102, 8, navy);
    fill(8, 9, score.hp/10, 6, score.hp > 250 ? mint : pink);
    text(112, 3, 94, Label().number(score.points, 8).data, white, T_STRONG, RIGHT);
    text(208, 3, 73, Label().decimal(score.accuracy()).add('%').data, mint, T_STRONG, RIGHT);
    fill(Model::PauseX, 0, 32, Model::PauseHeight, navy);
    fill(298, 9, 4, 14, white);
    fill(306, 9, 4, 14, white);
    text(8, 212, 110, Label().number(score.combo).add('x').data, white, T_HEADING);
    fill(0, 238, 320, 2, navy);
    fill(0, 238, 320*(g.time < g.chart->end_ms ? g.time : g.chart->end_ms)/g.chart->end_ms, 2, pink);
    const int until = int(g.chart->objects[0].time_ms) - int(g.chart->preempt_ms) - int(g.time);
    if (until > 0) {
        const int alpha = until < 250 ? until*255/250 : 255;
        text(0, 86, 320, g.chart->title, white, T_HEADING, CENTER, alpha);
        text(0, 122, 320, "GET READY", mint, T_STRONG, CENTER, alpha);
        fill(105, 153, 110, 3, navy, alpha);
        fill(105, 153, 110 * until / (g.chart->objects[0].time_ms - g.chart->preempt_ms), 3, mint, alpha);
    }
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
    disk(66, 109, 47, navy);
    disk(66, 109, 47, mint, 3);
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
            disk(160, 120, 18 + t/2, pink, 4, 254-2*t);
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
} // namespace

void Stage::setup(const Model& state)
{
    session = &state;
    setPosition(0, 0, 320, 240);
    CanvasWidgetRenderer::setupBuffer(canvasBuffer, sizeof(canvasBuffer));
#ifdef SIMULATOR
    CanvasWidgetRenderer::setWriteMemoryUsageReport(true);
#endif
}

void Stage::draw(const Rect& dirty) const
{
    Frame frame(*session, dirty);
    frame.render();
}
