#include "AEIISystemEffectConfig.h"
#include "CustomSystems.h"
#include "Global.h"
#include <iomanip>

namespace AEIISystemEffects
{
namespace
{
    Effects configured;

    std::string Number(float value)
    {
        std::ostringstream stream;
        stream.imbue(std::locale::classic());
        stream << std::fixed << std::setprecision(3) << value;
        std::string formatted = stream.str();
        formatted.erase(formatted.find_last_not_of('0') + 1);
        if (formatted.back() == '.') formatted.pop_back();
        return formatted;
    }

    const char *Unit(Effect effect)
    {
        switch (effect)
        {
        case Effect::Evasion: case Effect::Autopilot: return "%";
        case Effect::EvasionBonus: return " pp";
        case Effect::OxygenPerSecond: return "%/s";
        case Effect::HealingPerSecond: return " HP/s";
        case Effect::JumpHeal: case Effect::AdditionalHP: return " HP";
        case Effect::ChargeMultiplier: case Effect::DamageMultiplier: return "x";
        case Effect::AdditionalPower: return "";
        default: return " s";
        }
    }
}

void Configure(rapidxml::xml_node<char> *root)
{
    ParseConfiguration(root, configured, [](const std::string &warning)
    {
        hs_log_file("[AEII systemEffects] %s\n", warning.c_str());
    });
}

bool Read(int system, int power, Effect effect, float &value)
{
    return configured.Read(system, power, effect, value);
}

float Value(int system, int power, Effect effect, float fallback)
{
    Read(system, power, effect, fallback);
    return fallback;
}

float HackingDuration(int power)
{
    constexpr float seconds[] = {4.f, 7.f, 10.f};
    return Value(SYS_HACKING, power, Effect::Duration, SafeLevel(seconds, power));
}

float TeleportCooldown(int power)
{
    constexpr float seconds[] = {20.f, 15.f, 10.f};
    return Value(SYS_TELEPORTER, power, Effect::Cooldown, SafeLevel(seconds, power));
}

int NativeEngineEvasion(int power)
{
    constexpr int evasion[] = {5, 10, 15, 20, 25, 28, 31, 35};
    return power > 0 ? SafeLevel(evasion, power) : 0;
}

float NativeAutopilot(int power)
{
    constexpr float percent[] = {0.f, 50.f, 80.f};
    return power > 0 ? SafeLevel(percent, power) : 0.f;
}

float ArtilleryChargeMultiplier(int power)
{
    return Value(SYS_ARTILLERY, power, Effect::ChargeMultiplier, 1.5f - .25f * std::min(power, 4));
}

bool Description(int system, int level, std::string &description)
{
    if (level <= 0) return false;
    for (const auto &entry : SystemEffectSchema)
    {
        if (entry.id != system) continue;
        for (const auto &field : entry.fields)
        {
            float value;
            if (!Read(system, level, field.effect, value))
            {
                if (level <= entry.vanillaMaximum) continue;
                if (system == SYS_HACKING) value = HackingDuration(level);
                else if (system == SYS_TELEPORTER) value = TeleportCooldown(level);
                else if (system == SYS_ARTILLERY) value = ArtilleryChargeMultiplier(level);
                else if (system == SYS_ENGINES && field.effect == Effect::Evasion) value = NativeEngineEvasion(level);
                else if (system == SYS_PILOT) value = NativeAutopilot(level);
                else if (system == SYS_MIND)
                {
                    const auto mind = CustomMindSystem::GetLevel(level);
                    if (field.effect == Effect::Duration) value = mind.duration;
                    else if (field.effect == Effect::AdditionalHP) value = mind.healthBoost;
                    else value = mind.damageBoost;
                }
                else continue;
            }
            if (!description.empty()) description += "  ";
            const std::string key = std::string("aeii_effect_") + field.name;
            auto label = G_->GetTextLibrary()->GetText(key);
            if (label.empty() || label.find(key) != std::string::npos) label = field.name;
            description += label + " " + Number(value) + Unit(field.effect);
        }
        return !description.empty();
    }
    return false;
}

int NativeDescriptionLevel(int system, int level)
{
    for (const auto &entry : SystemEffectSchema)
        if (entry.id == system)
            return std::min(level, entry.vanillaMaximum);
    return level;
}
}

