#pragma once
#include <gui/model/Model.hpp>
#include <gui/screen3_screen/SliderCache.hpp>
#include <touchgfx/widgets/Widget.hpp>

class Stage : public touchgfx::Widget {
public:
    void setup(const Model& session);
    /** Call once per tick, after the model. Invalidates only what looks different from the last frame. */
    void update();
    void draw(const touchgfx::Rect& dirty) const override;
    touchgfx::Rect getSolidRect() const override { return touchgfx::Rect(); }

    /**
     * One visible part of a running game. The fields hold everything that decides its pixels, so two
     * equal pieces look the same and an unequal pair marks what to redraw.
     */
    struct Piece {
        enum Kind : uint8_t { Guide, Body, Arrow, Ball, Head, Ring, Burst, Disk, Arc, Turns,
                              Health, Points, Accuracy, PauseButton, Combo, Progress, Title, Ready, Countdown };
        uint32_t order; // draw order from back to front, and identity between frames
        uint32_t value;
        uint32_t colour;
        touchgfx::Rect bounds;
        int16_t x, y, size;
        Kind kind;
        uint8_t alpha;
    };
    /** Four pieces for each pooled object, one guide and nine HUD parts */
    enum { MaxPieces = RhythmGame::Capacity*4 + 10 };
    struct Pieces {
        Piece list[MaxPieces];
        unsigned count;
    };

private:
    void invalidateChanges(const Pieces& before, const Pieces& after);

    const Model* session = nullptr;
    SliderCache sliders;
    Pieces frames[2];
    uint8_t current = 0;
    uint32_t signature = 0;
};
