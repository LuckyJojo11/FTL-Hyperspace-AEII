#pragma once

#include <algorithm>
#include <climits>
#include <cctype>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace AEIILimitRules
{
    constexpr int firstCrewY = 155;
    constexpr int crewSpacing = 30;
    // Keep the station controls above the lower HUD on FTL's 720px canvas.
    constexpr int maxPageSize = (580 - firstCrewY - 30) / crewSpacing;

    inline bool ParseNumber(const std::string &text, bool allowNegative, int &result)
    {
        const bool negative = allowNegative && !text.empty() && text.front() == '-';
        size_t pos = negative ? 1 : 0;
        if (pos == text.size()) return false;
        int value = 0;
        for (; pos < text.size(); ++pos)
        {
            const int digit = text[pos] - '0';
            if (digit < 0 || digit > 9 || value > (INT_MAX - digit) / 10) return false;
            value = value * 10 + digit;
        }
        result = negative ? -value : value;
        return true;
    }

    struct ReactorRequest
    {
        enum Mode { Status, Limit, Maximum, Absolute, Relative } mode = Status;
        int value = 0;

        bool Parse(std::istream &input)
        {
            std::string argument, extra;
            if (!(input >> argument)) return true;
            if (input >> extra) return false;
            for (char &c : argument) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
            if (argument == "MAX") { mode = Maximum; return true; }
            if (argument == "LIMIT") { mode = Limit; return true; }
            mode = argument.front() == '+' || argument.front() == '-' ? Relative : Absolute;
            return argument.front() == '+' ? ParseNumber(argument.substr(1), false, value) :
                ParseNumber(argument, true, value);
        }

        long long Target(int current, int limit) const
        {
            if (mode == Maximum) return limit;
            if (mode == Relative) return static_cast<long long>(current) + value;
            return value;
        }
    };

    struct Command
    {
        std::string name;
        std::string key;
        std::string error;
        int value = 0;
        ReactorRequest reactor;

        // A false return passes the command on to Hyperspace and FTL.
        bool Parse(const std::string &input)
        {
            static const std::map<std::string, std::string> commands = {
                {"CREWLIMIT", "crew"}, {"SYSTEMLIMIT", "systems"}, {"HULLLIMIT", "hull"},
                {"REACTORLIMIT", "reactor"}, {"CREWPERPAGE", "crewPerPage"},
                {"SYSTEMLEVELLIMIT", "system:"}, {"RANDCREW", "random"}
            };
            std::istringstream stream(input);
            std::string system, number, extra;
            if (!(stream >> name)) return false;
            for (char &c : name) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
            if (name == "REACTOR")
            {
                if (!reactor.Parse(stream)) error = "Usage: REACTOR [level | +amount | -amount | MAX | LIMIT]";
                return true;
            }
            const auto found = commands.find(name);
            if (found == commands.end()) return false;
            error.clear();
            const bool level = found->second == "system:";
            if (level) stream >> system;
            key = found->second + system;
            if (!(stream >> number) || (stream >> extra) || !ParseNumber(number, false, value))
                error = "Usage: " + name + (level ? " <system> <level>" : " <non-negative integer>");
            return true;
        }
    };

    inline bool FitsCrew(float used, float cost, int limit)
    {
        return used < limit && cost >= 0.f && cost <= limit - used;
    }

    struct CrewPage
    {
        int last;
        int page;
        int first;
        int visible;

        CrewPage(int count, int perPage, int requested)
        {
            last = count > 0 ? (count - 1) / perPage : 0;
            page = std::max(0, std::min(requested, last));
            first = page * perPage;
            visible = std::min(count - first, perPage);
        }
    };

    inline int ReactorCost(const std::vector<int> &prices, int increment, int column)
    {
        if (column < 1 || prices.empty()) return -1;
        if (static_cast<size_t>(column) < prices.size() && prices[column] >= 0) return prices[column];
        const long long cost = prices.front() + (column - 1LL) * increment;
        return cost < 0 || cost > INT_MAX ? -1 : static_cast<int>(cost);
    }

    inline int UpgradeAmount(int current, int limit, int amount)
    {
        if (amount <= 0) return amount;
        return current >= limit ? 0 : std::min(amount, limit - current);
    }
}
