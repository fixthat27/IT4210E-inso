#pragma once
#include <gui_generated/screen3_screen/Screen3ViewBase.hpp>
#include <gui/common/CursorOverlay.hpp>
#include <gui/screen3_screen/Stage.hpp>

class Screen3View : public Screen3ViewBase {
public:
    void setupScreen() override;
    void handleTickEvent() override;
    void handleClickEvent(const touchgfx::ClickEvent&) override;
    void handleDragEvent(const touchgfx::DragEvent&) override;
private:
    CursorOverlay cursorOverlay;
    Stage stage;
    Model::Phase lastPhase = Model::Phase::Idle;
};
