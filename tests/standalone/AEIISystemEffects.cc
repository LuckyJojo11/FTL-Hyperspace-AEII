#include "../../src/game/Ship/ShipSystems/AEIISystemEffectConfig.h"
#include "../../src/game/Ship/AEIILimitRules.h"
#include "../../src/game/UserInterface/AEIIHudLayoutData.h"
#include <cassert>
#include <limits>

using namespace AEIISystemEffects;

int main()
{
    Effects effects;
    const Field duration{Effect::Duration, "duration", .001, 86400};
    const Field additionalPower{Effect::AdditionalPower, "additionalPower", 0, 32767, true};
    float value = 10.f;
    assert(!effects.Read(15, 5, Effect::Duration, value) && value == 10.f);
    assert(effects.Set(15, 4, duration, "14"));
    assert(effects.Set(15, 5, duration, "18"));
    assert(effects.Set(15, 1, duration, " 3.25 "));
    assert(effects.Set(15, 1000000, duration, "0.001"));
    assert(!effects.Set(15, 0, duration, "1"));
    for (const char *invalid : {"", "0", "-1", "nan", "inf", "1e1000", "12 sec", "4,5", "0.0001"})
        assert(!effects.Set(15, 5, duration, invalid));
    assert(effects.Read(15, 5, Effect::Duration, value) && value == 18.f);
    assert(effects.Set(15, 5, duration, "17.5"));
    assert(effects.Read(15, 5, Effect::Duration, value) && value == 17.5f);
    assert(!effects.Read(15, 5, Effect::AdditionalPower, value));
    assert(effects.Set(12, 4, additionalPower, "8"));
    assert(!effects.Set(12, 4, additionalPower, "3.25"));
    assert(!effects.Set(12, 4, additionalPower, "32768"));

    int level;
    assert(ParseLevel("2147483647", level) && level == std::numeric_limits<int>::max());
    for (const char *invalid : {"", "0", "-1", "3.5", "4junk", "2147483648"})
        assert(!ParseLevel(invalid, level));

    constexpr int vanilla[] = {4, 7, 10};
    assert(SafeLevel(vanilla, 1) == 4);
    assert(SafeLevel(vanilla, 4) == 10);
    assert(SafeLevel(vanilla, std::numeric_limits<int>::max()) == 10);
    assert(SafeLevel(vanilla, std::numeric_limits<int>::min()) == 4);
    const Field cooldown{Effect::Cooldown, "cooldown", 0, 86400};
    assert(effects.Set(9, 5, cooldown, "0"));
    assert(effects.Read(9, 5, Effect::Cooldown, value) && value == 0.f);
    assert(CooldownLock(value).count == 0 && CooldownLock(value).elapsed == 0.f);
    assert(CooldownLock(5.f).count == 1 && CooldownLock(5.f).elapsed == 0.f);
    assert(CooldownLock(6.5f).count == 2 && CooldownLock(6.5f).elapsed == 3.5f);

    char xml[] = R"(<FTL>
        <systemEffects>
            <hacking><level id="1" duration="2"/><level id="5" duration="18"/></hacking>
            <mind><level id="5" duration="40" additionalHP="75"/></mind>
        </systemEffects>
        <systemEffects>
            <mind><level id="5" duration="41" additionalHP="oops"/></mind>
            <teleporter><level id="5" cooldown="0"/><level id="-1" cooldown="10"/></teleporter>
            <other><level id="5" duration="10"/></other>
        </systemEffects>
    </FTL>)";
    rapidxml::xml_document<char> document;
    document.parse<0>(xml);
    int warnings = 0;
    const auto warn = [&warnings](const std::string &) { ++warnings; };
    ParseConfiguration(document.first_node("FTL"), effects, warn);
    assert(warnings == 3);
    assert(effects.Read(SYS_HACKING, 1, Effect::Duration, value) && value == 2.f);
    assert(effects.Read(SYS_HACKING, 5, Effect::Duration, value) && value == 18.f);
    assert(effects.Read(SYS_MIND, 5, Effect::Duration, value) && value == 41.f);
    assert(effects.Read(SYS_MIND, 5, Effect::AdditionalHP, value) && value == 75.f);
    assert(effects.Read(SYS_TELEPORTER, 5, Effect::Cooldown, value) && value == 0.f);
    assert(!effects.Read(SYS_HACKING, 4, Effect::Duration, value));
    char empty[] = "<FTL/>";
    document.parse<0>(empty);
    ParseConfiguration(document.first_node("FTL"), effects, warn);
    assert(!effects.Read(SYS_HACKING, 5, Effect::Duration, value));

    using Request = AEIILimitRules::ReactorRequest;
    auto parse = [](const char *line)
    {
        AEIILimitRules::Command command;
        assert(command.Parse(line) && command.name == "REACTOR");
        return command;
    };
    assert(parse("REACTOR").reactor.mode == Request::Status);
    assert(parse("reactor limit").reactor.mode == Request::Limit);
    assert(parse("REACTOR MAX").reactor.Target(25, 40) == 40);
    assert(parse("REACTOR 40").reactor.Target(25, 40) == 40);
    assert(parse("REACTOR +5").reactor.Target(25, 40) == 30);
    assert(parse("REACTOR -5").reactor.Target(25, 40) == 20);
    assert(parse("REACTOR +2147483647").reactor.Target(40, 40) == 2147483687LL);
    for (const char *invalid : {"REACTOR 3 2", "REACTOR 2.5", "REACTOR +-5", "REACTOR +2147483648", "REACTOR +"})
        assert(!parse(invalid).error.empty());
    assert(AEIIHud::ReactorOverflow(40, 10) == 30);
    assert(AEIIHud::ReactorOverflow(9, 10) == 0);
    assert(AEIIHud::ReactorOverflow(43, 10) == 33);
}

