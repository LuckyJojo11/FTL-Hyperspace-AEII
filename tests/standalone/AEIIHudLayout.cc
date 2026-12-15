#include "AEIICrewPage.h"
#include "AEIIHudLayoutData.h"
#include "AEIIHudInputState.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <stdexcept>

int main()
{
    using namespace AEIIHud;
    assert(HudCoordinate(660, 20, 0.5f, 0) == 320);
    assert(HudCoordinate(25, 30, 2.f, -4) == -6);

    PointerCapture pointer;
    pointer.BeginDrag();
    assert(!pointer.dragging && !pointer.Release());
    pointer.Press();
    pointer.BeginDrag();
    assert(pointer.down && pointer.dragging);
    pointer.EndDrag(); // Ctrl+Escape or the close button while LMB is down.
    assert(pointer.down && !pointer.dragging);
    assert(pointer.Release() && !pointer.Release());

    EditorFrames render;
    render.Begin();
    assert(render.Claim(false) && !render.Claim(true) && render.Healthy());
    render.Begin();
    assert(!render.Claim(false) && render.Claim(true) && !render.Claim(true) && render.Healthy());
    for (int i = 0; i < 3; ++i)
    {
        render.Begin();
        assert(render.Healthy() == (i < 2));
    }
    render.Begin();
    assert(render.Claim(false) && render.Healthy());
    constexpr int width = 510;
    constexpr int height = 399;
    constexpr int cardWidth = 160;
    constexpr int cardHeight = 128;

    for (auto pattern : {"3+3+2", "4+4+4", "4+4+3+3", "5+5+5"})
    {
        CrewPageSpec spec;
        assert(ParseCrewRows(pattern, spec.rows));
        for (int count = 0; count <= spec.Capacity(); ++count)
        {
            for (int spacing : {0, 20, 100})
            {
                spec.spacingX = spacing;
                spec.spacingY = spacing;
                spec.paddingX = spacing / 2;
                spec.paddingY = spacing / 2;
                const auto grid = FitCrewPage(spec, count, width, height, cardWidth, cardHeight);
                assert(grid.cells.size() == static_cast<size_t>(count));
                assert(grid.scale > 0.f && grid.scale <= 1.f);
                int start = 0;
                for (int maxColumns : spec.rows)
                {
                    const int columns = std::min(maxColumns, count - start);
                    if (columns == 0) break;
                    const auto &left = grid.cells[start];
                    const auto &right = grid.cells[start + columns - 1];
                    assert(std::fabs(left.x + right.x + cardWidth * grid.scale - width) < 3.f);
                    start += columns;
                }
                for (const auto &cell : grid.cells)
                {
                    assert(cell.x >= spec.paddingX - 1 && cell.y >= spec.paddingY - 1);
                    assert(cell.x + cardWidth * grid.scale <= width - spec.paddingX + 1);
                    assert(cell.y + cardHeight * grid.scale <= height - spec.paddingY + 1);
                }
            }
        }
    }

    std::vector<int> rows;
    for (auto bad : {"", "0+4", "1+", "4++4", "13", "4+x", "4-4", "1+1+1+1+1+1+1+1+1"})
        assert(!ParseCrewRows(bad, rows));
    assert(ParseCrewRows(" 4 + 4 + 4 ", rows) && rows.size() == 3);
    CrewPageSpec twelve;
    twelve.rows = rows;
    assert(twelve.VisibleSlots(36, 0) == 12 && twelve.VisibleSlots(36, 12) == 12);
    assert(twelve.VisibleSlots(36, 13) == 24 && twelve.VisibleSlots(36, 24) == 24);
    assert(twelve.VisibleSlots(36, 25) == 36 && twelve.VisibleSlots(25, 25) == 25);
    assert(twelve.VisibleSlots(0, 0) == 0 && twelve.VisibleSlots(10, 12) == 10);
    int number = 0;
    assert(ParseOffset("-1279", number) && number == -1279);
    for (auto bad : {"-1280", "99999999999", "2.0", "NaN", "1x"})
        assert(!ParseOffset(bad, number));
    assert(defaultReactorBars == 25);
    assert(ReactorOverflow(8, 10) == 0 && ReactorOverflow(10, 10) == 0);
    assert(ReactorOverflow(40, 10) == 30 && ReactorOverflow(40, 25) == 15);

    State layoutState;
    layoutState.name = "Compact";
    layoutState.positions["buttons.hyperspace"] = {-9, 8};
    const State snapshot = layoutState;
    EditHistory history;
    history.Begin(snapshot);
    layoutState.positions["crew"] = {18, 19};
    const State moved = layoutState;
    history.Commit(snapshot, layoutState);
    layoutState.positions.erase("buttons.hyperspace");
    history.Commit(moved, layoutState);
    assert(history.Step(layoutState, false) && layoutState == moved);
    assert(history.Step(layoutState, false) && layoutState == snapshot);
    assert(history.Step(layoutState, true) && layoutState == moved);
    layoutState = {};
    history.Commit(moved, layoutState);
    assert(!history.Step(layoutState, true));
    assert(history.Step(layoutState, false) && layoutState == moved);
    history.Discard(layoutState);
    assert(layoutState == snapshot && !history.Step(layoutState, false));

#ifdef AEII_TEST_JSON
    Positions layout{{"buttons.hyperspace", {12, -9}}, {"future.id", {-8, 3}}};
    assert(ReadLayout(WriteLayout(layout)) == layout);
    assert(ReadLayout(WriteLayout({})).empty());
    assert(ValidFile("hud.json") && ValidFile("My layout 2.json"));
    assert(!ValidFile("../hud.json") && !ValidFile("data/hud.json"));
    assert(!ValidFile("hud.exe") && !ValidFile("C:/hud.json"));
    for (auto bad : {"{", "{}", "{\"format\":\"hyperspace-hud-layout\",\"version\":2,\"elements\":{}}",
        "{\"format\":\"hyperspace-hud-layout\",\"version\":1,\"elements\":{\"x\":{\"x\":1280,\"y\":0}}}",
        "{\"format\":\"hyperspace-hud-layout\",\"version\":1,\"elements\":{\"x\":{\"x\":2,\"x\":3,\"y\":0}}}"})
    {
        bool rejected = false;
        try { ReadLayout(bad); }
        catch (const std::exception &) { rejected = true; }
        assert(rejected);
    }
#endif
}
