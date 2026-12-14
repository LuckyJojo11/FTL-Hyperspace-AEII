#pragma once

#include <map>
#include <deque>
#include <string>
#include <utility>

namespace AEIIHud
{
    struct Offset
    {
        int x;
        int y;
        constexpr Offset(int x = 0, int y = 0) : x(x), y(y) {}
        bool operator==(const Offset &other) const { return x == other.x && y == other.y; }
    };

    using Positions = std::map<std::string, Offset>;

    struct State
    {
        std::string name = "Vanilla";
        Positions positions;
        bool operator==(const State &other) const { return name == other.name && positions == other.positions; }
    };

    class EditHistory
    {
    public:
        void Begin(const State &state)
        {
            original = state;
            undo.clear();
            redo.clear();
        }

        void Commit(State old, const State &current)
        {
            if (old == current) return;
            Push(undo, std::move(old));
            redo.clear();
        }

        bool Step(State &state, bool forward)
        {
            auto &source = forward ? redo : undo;
            auto &target = forward ? undo : redo;
            if (source.empty()) return false;
            Push(target, std::move(state));
            state = std::move(source.back());
            source.pop_back();
            return true;
        }

        void Discard(State &state)
        {
            state = original;
            undo.clear();
            redo.clear();
        }

    private:
        static void Push(std::deque<State> &history, State state)
        {
            if (history.size() >= 64) history.pop_front();
            history.push_back(std::move(state));
        }

        State original;
        std::deque<State> undo, redo;
    };

    constexpr int maxOffset = 1279;
    constexpr int maxFileSize = 1024 * 1024;

    bool ValidName(const std::string &name);
    bool ValidFile(const std::string &file);
    inline bool ParseOffset(const std::string &text, int &value)
    {
        const bool negative = !text.empty() && text.front() == '-';
        size_t i = negative ? 1 : 0;
        if (i == text.size()) return false;
        int number = 0;
        for (; i < text.size(); ++i)
        {
            if (text[i] < '0' || text[i] > '9') return false;
            number = number * 10 + (text[i] - '0');
            if (number > maxOffset) return false;
        }
        value = negative ? -number : number;
        return true;
    }

    constexpr int defaultReactorBars = 25;
    constexpr int maxReactorBars = 29;

    inline int ReactorOverflow(int actual, int limit)
    {
        return actual > limit ? actual - limit : 0;
    }
    Positions ReadLayout(const std::string &json);
    std::string WriteLayout(const Positions &positions);
}
