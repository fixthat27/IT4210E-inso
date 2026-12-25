#include <gui/menu_screen/HeartbeatLogo.hpp>

using namespace touchgfx;

void HeartbeatLogo::setup(const Bitmap& bitmap, const Rect& area)
{
    image.setup(reinterpret_cast<const uint32_t*>(bitmap.getData()));
    setPosition(area.x, area.y, area.width, area.height);
}

Rect HeartbeatLogo::covered(float size) const
{
    const int reach = int(LogoRuns::Size/2*size) + 2;
    return Rect(getWidth()/2 - reach, getHeight()/2 - reach, 2*reach, 2*reach) &
           Rect(0, 0, getWidth(), getHeight());
}

void HeartbeatLogo::updateScale(float next)
{
    if (next == scale) return;
    Rect dirty = covered(next > scale ? next : scale);
    scale = next;
    invalidateRect(dirty);
}

void HeartbeatLogo::draw(const Rect& dirty) const
{
    Rect origin(0, 0, getWidth(), getHeight());
    translateRectToAbsolute(origin);
    Rect clip = dirty;
    translateRectToAbsolute(clip);
    Raster(clip).logo(image, origin.x + getWidth()/2, origin.y + getHeight()/2, scale);
}
