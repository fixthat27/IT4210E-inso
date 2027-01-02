#ifndef FRONTENDAPPLICATION_HPP
#define FRONTENDAPPLICATION_HPP

#include <gui_generated/common/FrontendApplicationBase.hpp>
#include <gui/common/AirMouse.hpp>
#include <touchgfx/events/ClickEvent.hpp>

class FrontendHeap;

using namespace touchgfx;

class FrontendApplication : public FrontendApplicationBase
{
public:
    FrontendApplication(Model& m, FrontendHeap& heap);
    virtual ~FrontendApplication() { }

#if defined(SIMULATOR) && defined(RHYTHM_SMOKE)
    CursorState& testCursor() { return hidden; }
#endif
    const CursorState& pointerState() const
    {
#ifdef SIMULATOR
        return hidden;
#else
        return mouse.cursor;
#endif
    }

#ifndef SIMULATOR
    void handleClickEvent(const touchgfx::ClickEvent& event) override;
#endif

    virtual void handleTickEvent()
    {
#if defined(SIMULATOR) && defined(RHYTHM_SMOKE)
        extern void smokeTick(FrontendApplication&, Model&);
        smokeTick(*this, model);
#endif
#ifndef SIMULATOR
        uint16_t epoch;
        uint32_t position, arrival;
        if (InsoUart_ReadClock(&epoch, &position, &arrival))
            model.playbackClock(epoch, position, arrival);
        pollController();
#endif
        model.tick();
#ifndef SIMULATOR
        publishGame();
#endif
        FrontendApplicationBase::handleTickEvent();
    }
private:
#ifdef SIMULATOR
    CursorState hidden;
#else
    InsoGame published = {};
    uint32_t publishedAt = 0;
    bool sent = false;
    void publishGame();
    AirMouse mouse;
    bool touching = false;
    void pollController();
    void dispatch(AirMouse::Action action, const CursorState& previous);
#endif
};

#endif // FRONTENDAPPLICATION_HPP
