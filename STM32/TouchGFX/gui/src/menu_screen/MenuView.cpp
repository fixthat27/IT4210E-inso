#include <gui/menu_screen/MenuView.hpp>
#include <gui/common/FrontendApplication.hpp>
#include <touchgfx/EasingEquations.hpp>

namespace
{
constexpr uint16_t slideDuration = 15;
constexpr uint16_t fadeDuration = 18;
constexpr int16_t fullProgress = 256;
constexpr int16_t logoTravel = 58;
constexpr int16_t buttonTravel = 64;

struct HeartbeatPhase
{
    float targetScale;
    unsigned int durationTicks;
};

// Two pulses followed by a short rest. One cycle is 42 GUI ticks.
constexpr HeartbeatPhase heartbeat[] = {
    { 1.20f, 5 },
    { 1.00f, 7 },
    { 1.10f, 4 },
    { 1.00f, 8 },
    { 1.00f, 18 }
};
constexpr unsigned int heartbeatPhaseCount = sizeof(heartbeat) / sizeof(heartbeat[0]);
}

MenuView::MenuView() : menuButtonCallback(this, &MenuView::handleButton)
{

}

void MenuView::setupScreen()
{
    MenuViewBase::setupScreen();
    osuHeartBeat.updateScale(0.94f);
    heartbeatPhase = 0;
    heartbeatTicks = 0;
    osuLogoButton.setAction(menuButtonCallback);
    MenuPlayButton.setAction(menuButtonCallback);
    MenuEditButton.setAction(menuButtonCallback);
    MenuOptionsButton.setAction(menuButtonCallback);
    MenuExitButton.setAction(menuButtonCallback);
    setMenuButtonsTouchable(false);

    fadeOverlay.setPosition(0, 0, __background.getWidth(), __background.getHeight());
    fadeOverlay.setColor(__background.getColor());
    fadeOverlay.setAlpha(0);
    add(cursorOverlay);
    add(fadeOverlay);
}

void MenuView::handleButton(const touchgfx::AbstractButton& button)
{
    if (&button == &osuLogoButton && menuState == MenuState::Collapsed)
    {
        menuState = MenuState::Opening;
        animationTick = 0;
    }
    else if (&button == &osuLogoButton && menuState == MenuState::Expanded)
    {
        menuState = MenuState::Closing;
        animationTick = 0;
        setMenuButtonsTouchable(false);
    }
    else if (menuState == MenuState::Expanded && &button != &MenuExitButton)
    {
        setMenuButtonsTouchable(false);
        presenter->enter(&button == &MenuOptionsButton ? Model::Panel::Options :
                         &button == &MenuEditButton ? Model::Panel::Edit : Model::Panel::None);
        openLibrary();
    }
    else if (&button == &MenuExitButton && menuState == MenuState::Expanded)
    {
        menuState = MenuState::FadingOut;
        animationTick = 0;
        setMenuButtonsTouchable(false);
    }
}

void MenuView::setMenuButtonsTouchable(bool touchable)
{
    MenuPlayButton.setTouchable(touchable);
    MenuEditButton.setTouchable(touchable);
    MenuOptionsButton.setTouchable(touchable);
    MenuExitButton.setTouchable(touchable);
}

void MenuView::setMenuPosition(int16_t progress)
{
    const int16_t logoOffset = logoTravel * progress / fullProgress;
    const int16_t buttonX = 140 + buttonTravel * progress / fullProgress;
    const uint8_t buttonAlpha = 255 * progress / fullProgress;
    osuHeartBeat.moveTo(52 - logoOffset, osuHeartBeat.getY());
    osuLogoButton.moveTo(72 - logoOffset, osuLogoButton.getY());

    touchgfx::ButtonWithLabel* buttons[] = { &MenuPlayButton, &MenuEditButton, &MenuOptionsButton, &MenuExitButton };
    for (auto* button : buttons)
    {
        button->invalidate();
        button->setAlpha(buttonAlpha);
        button->setVisible(progress != 0);
        button->moveTo(buttonX, button->getY());
        button->invalidate();
    }
}

void MenuView::handleTickEvent()
{
    MenuViewBase::handleTickEvent();
    cursorOverlay.sync(application().pointerState());

    const HeartbeatPhase& phase = heartbeat[heartbeatPhase];
    const unsigned int previousPhase = (heartbeatPhase + heartbeatPhaseCount - 1) % heartbeatPhaseCount;
    const float startScale = heartbeat[previousPhase].targetScale;
    ++heartbeatTicks;

    if (startScale != phase.targetScale)
    {
        const float progress = static_cast<float>(heartbeatTicks) / phase.durationTicks;
        osuHeartBeat.updateScale((startScale + (phase.targetScale - startScale) * progress) * 0.94f);
    }

    if (heartbeatTicks == phase.durationTicks)
    {
        heartbeatPhase = (heartbeatPhase + 1) % heartbeatPhaseCount;
        heartbeatTicks = 0;
    }

    if (menuState == MenuState::Opening || menuState == MenuState::Closing)
    {
        const bool opening = menuState == MenuState::Opening;
        const int16_t progress = touchgfx::EasingEquations::cubicEaseOut(++animationTick, 0, fullProgress, slideDuration);
        setMenuPosition(opening ? progress : fullProgress - progress);

        if (animationTick == slideDuration)
        {
            menuState = opening ? MenuState::Expanded : MenuState::Collapsed;
            setMenuButtonsTouchable(opening);
        }
    }
    else if (menuState == MenuState::FadingOut)
    {
        if (animationTick == fadeDuration)
        {
            application().gotoStandbyScreenNoTransition();
            return;
        }

        fadeOverlay.setAlpha(255 * ++animationTick / fadeDuration);
        fadeOverlay.invalidate();
    }
}

void MenuView::tearDownScreen()
{
    MenuViewBase::tearDownScreen();
}
