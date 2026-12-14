#pragma once

#include <vector>
#include <string>

namespace AEIIHud
{
    struct CrewPageSpec
    {
        std::vector<int> rows;
        int spacingX = 10;
        int spacingY = 5;
        int paddingX = 0;
        int paddingY = 0;
        int Capacity() const;
        int VisibleSlots(int available, int occupied) const;
    };

    struct CrewCell { int x; int y; };
    struct CrewGrid
    {
        float scale = 1.f;
        std::vector<CrewCell> cells;
    };

    bool ParseCrewRows(const std::string &text, std::vector<int> &rows);
    CrewGrid FitCrewPage(const CrewPageSpec &spec, int count, int width, int height, int cardWidth, int cardHeight);
}
