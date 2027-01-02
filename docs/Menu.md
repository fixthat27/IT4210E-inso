# Menu

## 1. Screen Overview

A double tap on [Standby](Standby.md) opens Menu. Tap the pulsing logo to show four buttons. Tap it again to collapse the group. Play, Edit and Options open [Screen3](Screen3.md). Exit returns to Standby.

## 2. Shared Behavior

### Logo and button group

#### Designer

[osuBootleg.touchgfx](../STM32/TouchGFX/osuBootleg.touchgfx) layers `menuBackground` (Box, RGB 12/14/30, 320 × 240 at 0,0), four hidden `ButtonWithLabel` widgets, `osuLogoButton` (Button, alpha 0, 176 × 176 at 72,32) and `osuHeartBeat` (TextureMapper, 216 × 216 at 52,12). Both logo widgets use the existing `Osu-Logo1.png`. The [runtime cursor](README.md#handheld-input) sits above the controls and below `fadeOverlay`. The nearest-neighbour mapper starts at scale 1.00 with its image at 20,20 and origin at 108,108.

Each button is 110 × 50 at X = 140 and uses `__generated/alternate_theme_images_widgets_button_regular_height_50_tiny_round_normal.png` for both states. [texts.xml](../STM32/TouchGFX/assets/texts/texts.xml) supplies centered white `Typography1` labels.

| Widget | Y | Text ID | Label |
|---|---:|---|---|
| `MenuPlayButton` | 11 | `__SingleUse_GE3E` | Play |
| `MenuEditButton` | 67 | `MenuEdit` | Edit |
| `MenuOptionsButton` | 123 | `MenuOptions` | Options |
| `MenuExitButton` | 179 | `MenuExit` | Exit |

#### Source Code

MenuViewBase.cpp (`TouchGFX/generated/gui_generated/src/menu_screen/MenuViewBase.cpp`) generates the widgets. [MenuView.hpp](../STM32/TouchGFX/gui/include/gui/menu_screen/MenuView.hpp) and [MenuView.cpp](../STM32/TouchGFX/gui/src/menu_screen/MenuView.cpp) bind `menuButtonCallback`. `handleButton()` toggles `Opening` or `Closing` on logo taps. `handleTickEvent()` feeds `cubicEaseOut` into `setMenuPosition()` for 15 ticks. The buttons move to X = 204 and alpha 255. The logo and its touch area move left 58 px. `setMenuButtonsTouchable()` enables the group once expanded. `handleTickEvent()` also updates the [17 × 17 outlined cursor](README.md#handheld-input). The logo and button hit regions stay unchanged. While the menu is active, `Model::previewing()` keeps the selected track playing on the S3. Returning to Standby ends the preview. SW1 uses the existing logo and button handlers. SW2 returns to the center without selecting a button.

## 3. Feature Details

### Heartbeat

#### Designer

`osuHeartBeat` uses the shared layout. Designer has no one-shot animation chain.

#### Source Code

`setupScreen()` sets the base scale to 0.94. `heartbeatPhase` and `heartbeatTicks` drive `updateScale()` independently of the slide. The 42-tick loop uses relative factors 1.20, 1.00, 1.10, 1.00 and 1.00 for 5, 7, 4, 8 and 18 ticks. The reduced base keeps the enlarged logo inside the expanded layout.

### Play, Edit and Options

#### Designer

The shared buttons use a custom action `openLibrary`. Interaction `Navigate` changes to `Screen3` using `ScreenTransitionNone`.

#### Source Code

[MenuPresenter::enter()](../STM32/TouchGFX/gui/include/gui/menu_screen/MenuPresenter.hpp) calls `Model::enter()` with `Panel::None`, `Edit` or `Options`. The View then calls generated `openLibrary()`. Edit cycles each song's starting colour. Options toggles guide dots. These settings persist in RAM for this session. There is no chart editor.

### Exit

#### Designer

`MenuExitButton` uses the shared group. The fade is handwritten.

#### Source Code

`handleButton()` switches to `FadingOut`, disables the group and raises the black 320 × 240 `fadeOverlay` (Box) from alpha 0 to 255 over 18 ticks. `gotoStandbyScreenNoTransition()` returns to the startup screen.
