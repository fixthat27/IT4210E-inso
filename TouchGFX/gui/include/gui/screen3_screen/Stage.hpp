#pragma once
#include <gui/model/Model.hpp>
#include <touchgfx/widgets/Widget.hpp>

class Stage : public touchgfx::Widget {
public:
    void setup(const Model& session);
    void draw(const touchgfx::Rect& dirty) const override;
    touchgfx::Rect getSolidRect() const override { return touchgfx::Rect(); }
private:
    const Model* session = nullptr;
};
