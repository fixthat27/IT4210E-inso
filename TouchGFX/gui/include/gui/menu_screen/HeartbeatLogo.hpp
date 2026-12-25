#pragma once
#include <gui/common/Raster.hpp>
#include <touchgfx/widgets/Widget.hpp>

/** The pulsing menu logo. Replaces TextureMapper, whose general 3D path costs far more per pixel. */
class HeartbeatLogo : public touchgfx::Widget {
public:
    /** Takes the size of the pulse area. The bitmap must be ARGB8888 and 176 x 176. */
    void setup(const touchgfx::Bitmap& bitmap, const touchgfx::Rect& area);
    void updateScale(float next);
    void draw(const touchgfx::Rect& dirty) const override;
    touchgfx::Rect getSolidRect() const override { return touchgfx::Rect(); }
private:
    touchgfx::Rect covered(float size) const;
    LogoRuns image;
    float scale = 1;
};
