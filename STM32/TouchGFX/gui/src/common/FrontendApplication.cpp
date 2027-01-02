#include <gui/common/FrontendApplication.hpp>
#include <touchgfx/events/DragEvent.hpp>

FrontendApplication::FrontendApplication(Model& m, FrontendHeap& heap)
    : FrontendApplicationBase(m, heap)
{
}

#ifndef SIMULATOR
extern "C" uint32_t HAL_GetTick(void);

void FrontendApplication::publishGame()
{
    const auto phase = model.phase();
    const auto& run = model.game();
    const auto& score = run.score;
    InsoGame game = {};
    game.epoch = model.epoch();
    game.mode = phase == Model::Phase::Playing ? INSO_PLAY :
                phase == Model::Phase::Paused ? INSO_PAUSE :
                phase == Model::Phase::Results ? INSO_RESULT :
                model.previewing() ? INSO_PREVIEW : INSO_READY;
    game.track = model.selection();
    game.total = score.total();
    game.combo = score.combo;
    const uint32_t now = HAL_GetTick();
    if (sent && game.epoch == published.epoch && game.mode == published.mode &&
        game.track == published.track && game.total == published.total &&
        game.combo == published.combo &&
        now - publishedAt < (game.mode == INSO_PLAY ? 50u : 250u)) return;

    game.elapsed = game.mode == INSO_PREVIEW ? model.selectedMap().preview_ms : run.time;
    game.points = score.points;
    game.accuracy = score.accuracy();
    game.grades = run.grades;
    if (InsoUart_SendGame(&game)) {
        published = game;
        publishedAt = now;
        sent = true;
    }
}

void FrontendApplication::handleClickEvent(const ClickEvent& event)
{
    // Physical contact owns the single touch stream until it ends.
    touching = event.getType() == ClickEvent::PRESSED;
    if (touching) {
        const CursorState previous = mouse.cursor;
        dispatch(mouse.cancel(), previous);
    }
    FrontendApplicationBase::handleClickEvent(event);
}

void FrontendApplication::pollController()
{
    // Bound work per GUI tick. The interrupt only decodes and queues samples.
    for (int i = 0; i < INSO_QUEUE_SIZE; ++i) {
        InsoSample sample;
        const InsoReadResult result = InsoUart_Pop(&sample);
        if (result == INSO_EMPTY) break;
        const CursorState previous = mouse.cursor;
        dispatch(result == INSO_GAP ? mouse.disconnect() : mouse.update(sample, touching),
                 previous);
    }
}

void FrontendApplication::dispatch(AirMouse::Action action, const CursorState& previous)
{
    // Call the base handlers directly so synthetic events never claim physical touch.
    const CursorState& p = mouse.cursor;
    switch (action) {
    case AirMouse::Action::Press:
        FrontendApplicationBase::handleClickEvent(ClickEvent(ClickEvent::PRESSED, p.x, p.y));
        break;
    case AirMouse::Action::Drag:
        FrontendApplicationBase::handleDragEvent(DragEvent(DragEvent::DRAGGED, previous.x, previous.y, p.x, p.y));
        break;
    case AirMouse::Action::Release:
        FrontendApplicationBase::handleClickEvent(ClickEvent(ClickEvent::RELEASED, p.x, p.y));
        break;
    case AirMouse::Action::Cancel:
        FrontendApplicationBase::handleClickEvent(ClickEvent(ClickEvent::CANCEL, previous.x, previous.y));
        break;
    case AirMouse::Action::None:
        break;
    }
}
#endif
