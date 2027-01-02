#pragma once
#include <gui/common/AirMouse.hpp>
#include <touchgfx/Color.hpp>
#include <touchgfx/containers/Container.hpp>
#include <touchgfx/widgets/Box.hpp>

// Outlined non-interactive crosshair. Invalidate just the old and new bounds.
class CursorOverlay : public touchgfx::Container {
public:
    enum { Size = 17, Half = Size / 2 };
    CursorOverlay()
    {
        setPosition(0, 0, Size, Size);
        setTouchable(false);
        setVisible(false);
        horizontal.setPosition(0, Half-2, Size, 5);
        vertical.setPosition(Half-2, 0, 5, Size);
        lightX.setPosition(1, Half-1, Size-2, 3);
        lightY.setPosition(Half-1, 1, 3, Size-2);
        center.setPosition(Half-3, Half-3, 7, 7);
        lightX.setColor(touchgfx::Color::getColorFromRGB(255, 255, 255));
        lightY.setColor(lightX.getColor());
        horizontal.setColor(touchgfx::Color::getColorFromRGB(16, 20, 38));
        vertical.setColor(horizontal.getColor());
        add(horizontal);
        add(vertical);
        add(lightX);
        add(lightY);
        add(center);
    }

    void sync(const CursorState& cursor)
    {
        if (!cursor.visible && !isVisible()) return;
        if (cursor.visible == isVisible() && cursor.x == getX()+Half &&
            cursor.y == getY()+Half && cursor.down == down) return;

        if (isVisible()) invalidate();
        down = cursor.down;
        center.setColor(down ? touchgfx::Color::getColorFromRGB(255, 89, 140)
                             : touchgfx::Color::getColorFromRGB(87, 235, 212));
        setXY(cursor.x-Half, cursor.y-Half);
        setVisible(cursor.visible);
        if (isVisible()) invalidate();
    }

private:
    touchgfx::Box horizontal, vertical, lightX, lightY, center;
    bool down = false;
};
