# Standby

## 1. Screen Overview

The display starts black. Double tap within a small area to open [Menu](Menu.md). Exit on Menu returns here.

## 2. Shared Behavior

### Touch recognition

#### Designer

[osuBootleg.touchgfx](../TouchGFX/osuBootleg.touchgfx) keeps `StartupScreenName = Standby` and an empty `Components` list. The whole 320 × 240 View handles touch. The same gesture filter handles the song rows drawn by `stage` on [Screen3](Screen3.md).

#### Source Code

[Model.hpp](../TouchGFX/gui/include/gui/model/Model.hpp) and [Model.cpp](../TouchGFX/gui/src/model/Model.cpp) own `Tap start`, `Tap prior`, `tap()`, `paired()` and `clearTaps()`. A press must release within 260 ms and stay within 12 px of its start. Cancellation or excessive drag clears the sequence. A second valid release 65–340 ms after the first must land within 18 px. A bounce below 65 ms cannot open a screen. A successful pair clears both records. The unsigned timestamps use the [shared clock](README.md#platform-and-runtime-flow).

## 3. Feature Details

### Open Menu

#### Designer

`Interaction1` listens for the custom action `openMenu` and changes to `Menu` with `ScreenTransitionNone`. The screen has no image buttons. The legacy `wtm.png` asset is unused by the UI.

#### Source Code

[StandbyView.hpp](../TouchGFX/gui/include/gui/standby_screen/StandbyView.hpp) and [StandbyView.cpp](../TouchGFX/gui/src/standby_screen/StandbyView.cpp) forward `handleClickEvent()` and `handleDragEvent()` through [StandbyPresenter::wake()](../TouchGFX/gui/include/gui/standby_screen/StandbyPresenter.hpp) to `Model::wake()`. The View calls [generated openMenu()](../TouchGFX/generated/gui_generated/src/standby_screen/StandbyViewBase.cpp) once the gesture passes. This replaces the 18-tick release counter.

### Return from Exit

#### Designer

Menu owns the fade. Standby remains black on entry through `ScreenTransitionNone`.

#### Source Code

`MenuView` calls `gotoStandbyScreenNoTransition()`. `StandbyView::setupScreen()` calls `presenter->resetInput()` so the previous release cannot carry into a new sequence.
