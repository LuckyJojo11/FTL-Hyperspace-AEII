// Standalone C++11 test. No FTL process or hook loader required.
#include "AEIILimitRules.h"
#include <cassert>

int main()
{
    using namespace AEIILimitRules;
    Command cmd;
    assert(!cmd.Parse("GOD") && !cmd.Parse("CREWLIMITX 1"));
    for (auto name : {"CREWLIMIT", "SYSTEMLIMIT", "HULLLIMIT", "REACTORLIMIT", "CREWPERPAGE", "RANDCREW"})
    {
        assert(cmd.Parse(std::string(name) + " 12") && cmd.error.empty() && cmd.value == 12);
        for (auto invalid : {"", " -1", " 2 3", " 2147483648", " abc", " 1.5"})
            assert(cmd.Parse(std::string(name) + invalid) && !cmd.error.empty());
    }
    assert(cmd.Parse("systemlevellimit temporal 5") && cmd.key == "system:temporal" && cmd.value == 5 && cmd.error.empty());
    assert(cmd.Parse("SYSTEMLEVELLIMIT 3") && !cmd.error.empty());
    assert(cmd.Parse("SYSTEMLEVELLIMIT engines -1") && !cmd.error.empty());
    assert(FitsCrew(0, 1, 8) && FitsCrew(8, 1, 12) && !FitsCrew(12, 1, 12));
    assert(FitsCrew(11.5f, .5f, 12) && !FitsCrew(11.5f, 1.f, 12));
    assert(!FitsCrew(11, 2, 12) && !FitsCrew(13, 0, 12) && !FitsCrew(1, -1, 12));
    int n = 0;
    for (auto bad : {"", "-", "1.5", "1a", " 3", "+5", "-1", "2147483648"})
        assert(!ParseNumber(bad, false, n));
    assert(ParseNumber("0", false, n) && n == 0);
    assert(ParseNumber("-4", true, n) && n == -4);
    assert(ParseNumber("2147483647", false, n) && n == INT_MAX);
    for (int size = 1; size <= maxPageSize; ++size)
    {
        for (int count : {0, 1, 8, 9, 12, 13, 24, 25, 36, 100})
        {
            int visited = 0;
            const int last = CrewPage(count, size, 999).page;
            for (int page = 0; page <= last; ++page)
            {
                CrewPage p(count, size, page);
                assert(p.first == visited && p.visible <= size);
                assert(!count || p.visible > 0);
                visited += p.visible;
            }
            assert(visited == count);
        }
    }
    assert(CrewPage(25, 12, 3).first == 24);
    assert(CrewPage(24, 12, 2).page == 1);
    assert(CrewPage(12, 12, 1).page == 0);
    assert(CrewPage(13, 12, 1).visible == 1);
    assert(CrewPage(8, 8, -1).visible == 8);
    assert(UpgradeAmount(30, 25, 1) == 0);
    assert(UpgradeAmount(25, 40, 20) == 15);
    assert(UpgradeAmount(30, 25, -2) == -2);
    assert(ReactorCost({15, 20, -1}, 5, 1) == 20);
    assert(ReactorCost({15, 20, -1}, 5, 2) == 20);
    assert(ReactorCost({15}, 5, 8) == 50);
    assert(ReactorCost({}, 5, 1) == -1);
    assert(ReactorCost({INT_MAX}, 1, 2) == -1);
}
