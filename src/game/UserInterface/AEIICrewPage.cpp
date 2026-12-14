#include "AEIICrewPage.h"
#include "AEIIHudLayoutData.h"
#include <algorithm>
#include <numeric>

int AEIIHud::CrewPageSpec::Capacity() const
{
    return std::accumulate(rows.begin(), rows.end(), 0);
}

int AEIIHud::CrewPageSpec::VisibleSlots(int available, int occupied) const
{
    const int pageSize = Capacity();
    if (available <= 0 || !pageSize) return std::max(0, available);
    const int roster = std::min(available, std::max(0, occupied));
    const int lastPage = roster ? (roster - 1) / pageSize : 0;
    return std::min(available, (lastPage + 1) * pageSize);
}

bool AEIIHud::ParseCrewRows(const std::string &text, std::vector<int> &rows)
{
    std::vector<int> result;
    size_t start = 0;
    for (;;)
    {
        const auto end = text.find('+', start);
        auto part = text.substr(start, end == std::string::npos ? end : end - start);
        const auto first = part.find_first_not_of(" \t\r\n");
        if (first == std::string::npos) return false;
        part = part.substr(first, part.find_last_not_of(" \t\r\n") - first + 1);
        int columns;
        if (!ParseOffset(part, columns) || columns < 1 || columns > 12 || result.size() >= 8) return false;
        result.push_back(columns);
        if (end == std::string::npos) break;
        start = end + 1;
    }
    rows = std::move(result);
    return true;
}

AEIIHud::CrewGrid AEIIHud::FitCrewPage(const CrewPageSpec &spec, int count, int width, int height, int cardWidth, int cardHeight)
{
    CrewGrid grid;
    if (spec.rows.empty() || count <= 0 || width <= 0 || height <= 0 || cardWidth <= 0 || cardHeight <= 0) return grid;
    const int columns = *std::max_element(spec.rows.begin(), spec.rows.end());
    const int rows = static_cast<int>(spec.rows.size());
    const int padX = std::min(spec.paddingX, (width - 1) / 2);
    const int padY = std::min(spec.paddingY, (height - 1) / 2);
    const int availableWidth = width - 2 * padX;
    const int availableHeight = height - 2 * padY;

    const int spacingX = columns > 1 ? std::max(0, std::min(spec.spacingX, (availableWidth - columns * cardWidth) / (columns - 1))) : 0;
    const int spacingY = rows > 1 ? std::max(0, std::min(spec.spacingY, (availableHeight - rows * cardHeight) / (rows - 1))) : 0;
    const float horizontal = static_cast<float>(availableWidth - (columns - 1) * spacingX) / (columns * cardWidth);
    const float vertical = static_cast<float>(availableHeight - (rows - 1) * spacingY) / (rows * cardHeight);
    grid.scale = std::min(1.f, std::min(horizontal, vertical));

    float y = static_cast<float>(padY);
    for (int capacity : spec.rows)
    {
        const int inRow = std::min(count, capacity);
        if (inRow <= 0) break;
        const float rowWidth = inRow * cardWidth * grid.scale + (inRow - 1) * spacingX;
        float x = padX + (availableWidth - rowWidth) / 2.f;
        for (int column = 0; column < inRow; ++column)
        {
            grid.cells.push_back({static_cast<int>(x), static_cast<int>(y)});
            x += cardWidth * grid.scale + spacingX;
        }
        y += cardHeight * grid.scale + spacingY;
        count -= inRow;
    }
    return grid;
}
