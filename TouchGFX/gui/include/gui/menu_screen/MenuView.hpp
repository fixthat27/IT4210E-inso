#ifndef MENUVIEW_HPP
#define MENUVIEW_HPP

#include <gui_generated/menu_screen/MenuViewBase.hpp>
#include <gui/menu_screen/MenuPresenter.hpp>
#include <gui/menu_screen/HeartbeatLogo.hpp>

class MenuView : public MenuViewBase
{
public:
    MenuView();
    virtual ~MenuView() {}
    virtual void setupScreen();
    virtual void tearDownScreen();
    void handleTickEvent() override;

private:
    enum class MenuState { Collapsed, Opening, Expanded, Closing, FadingOut };

    void handleButton(const touchgfx::AbstractButton& button);
    void setMenuPosition(int16_t progress);
    void setMenuButtonsTouchable(bool touchable);

    touchgfx::Callback<MenuView, const touchgfx::AbstractButton&> menuButtonCallback;
    HeartbeatLogo logo;
    touchgfx::Box fadeOverlay;
    MenuState menuState = MenuState::Collapsed;
    uint16_t animationTick = 0;
    unsigned int heartbeatPhase = 0;
    unsigned int heartbeatTicks = 0;
};

#endif // MENUVIEW_HPP
