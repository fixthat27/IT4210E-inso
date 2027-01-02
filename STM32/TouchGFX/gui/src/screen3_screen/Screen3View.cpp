#include <gui/screen3_screen/Screen3View.hpp>
#include <gui/common/FrontendApplication.hpp>

void Screen3View::setupScreen()
{
    Screen3ViewBase::setupScreen();
    stage.setup(presenter->session());
    add(stage);
    add(cursorOverlay);
}

void Screen3View::handleTickEvent()
{
    Screen3ViewBase::handleTickEvent();
    cursorOverlay.sync(application().pointerState());
    const Model::Phase phase = presenter->session().phase();
    if (phase != lastPhase || phase == Model::Phase::Entering || phase == Model::Phase::Playing)
        stage.invalidate();
    lastPhase = phase;
}

void Screen3View::handleClickEvent(const touchgfx::ClickEvent& e)
{
    const Model::Touch type = e.getType() == touchgfx::ClickEvent::PRESSED ? Model::Touch::Down :
        e.getType() == touchgfx::ClickEvent::RELEASED ? Model::Touch::Up : Model::Touch::Cancel;
    if (presenter->input(type, e.getX(), e.getY())) closeLibrary();
    else stage.invalidate();
}

void Screen3View::handleDragEvent(const touchgfx::DragEvent& e)
{
    presenter->input(Model::Touch::Move, e.getNewX(), e.getNewY());
}
