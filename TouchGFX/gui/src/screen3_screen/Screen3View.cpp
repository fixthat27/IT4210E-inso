#include <gui/screen3_screen/Screen3View.hpp>

void Screen3View::setupScreen()
{
    Screen3ViewBase::setupScreen();
    stage.setup(presenter->session());
    add(stage);
}

void Screen3View::handleTickEvent()
{
    Screen3ViewBase::handleTickEvent();
    stage.update();
}

void Screen3View::handleClickEvent(const touchgfx::ClickEvent& e)
{
    const Model::Touch type = e.getType() == touchgfx::ClickEvent::PRESSED ? Model::Touch::Down :
        e.getType() == touchgfx::ClickEvent::RELEASED ? Model::Touch::Up : Model::Touch::Cancel;
    if (presenter->input(type, e.getX(), e.getY())) closeLibrary();
}

void Screen3View::handleDragEvent(const touchgfx::DragEvent& e)
{
    presenter->input(Model::Touch::Move, e.getNewX(), e.getNewY());
}
