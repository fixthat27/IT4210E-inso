#include <gui/standby_screen/StandbyView.hpp>
#include <gui/common/FrontendApplication.hpp>

StandbyView::StandbyView() {}

void StandbyView::setupScreen()
{
    StandbyViewBase::setupScreen();
    presenter->resetInput();
    add(cursorOverlay);
}

void StandbyView::handleTickEvent()
{
    StandbyViewBase::handleTickEvent();
    cursorOverlay.sync(application().pointerState());
}

void StandbyView::handleClickEvent(const touchgfx::ClickEvent& event)
{
    const Model::Touch t = event.getType() == touchgfx::ClickEvent::PRESSED ? Model::Touch::Down :
        event.getType() == touchgfx::ClickEvent::RELEASED ? Model::Touch::Up : Model::Touch::Cancel;
    if (presenter->wake(t, event.getX(), event.getY())) openMenu();
}

void StandbyView::handleDragEvent(const touchgfx::DragEvent& event)
{
    presenter->wake(Model::Touch::Move, event.getNewX(), event.getNewY());
}

void StandbyView::tearDownScreen()
{
    StandbyViewBase::tearDownScreen();
}
