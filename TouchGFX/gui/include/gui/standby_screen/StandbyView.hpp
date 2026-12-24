#ifndef STANDBYVIEW_HPP
#define STANDBYVIEW_HPP

#include <gui_generated/standby_screen/StandbyViewBase.hpp>
#include <gui/standby_screen/StandbyPresenter.hpp>

#include <touchgfx/events/ClickEvent.hpp>

class StandbyView : public StandbyViewBase
{
public:
    StandbyView();
    virtual ~StandbyView() {}
    virtual void setupScreen();
    virtual void tearDownScreen();
    
    void handleClickEvent(const touchgfx::ClickEvent& event) override;
    void handleDragEvent(const touchgfx::DragEvent& event) override;
};
#endif
