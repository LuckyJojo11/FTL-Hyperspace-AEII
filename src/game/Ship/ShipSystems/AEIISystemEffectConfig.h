#pragma once

#include "AEIISystemEffects.h"
#include "Systems.h"
#include "rapidxml.hpp"
#include <initializer_list>
#include <iterator>

namespace AEIISystemEffects
{
// Restrict timers and rates to finite, representable values. TimerHelper uses milliseconds.
constexpr float maxSeconds = 86400.f;
struct SystemFields
{
    int id;
    const char *name;
    int vanillaMaximum;
    std::initializer_list<Field> fields;
};

const SystemFields SystemEffectSchema[] = {
    {SYS_ENGINES, "engines", 8, {{Effect::Evasion, "evasion", 0, 100, true},
                    {Effect::ChargeTime, "chargeTime", .001, maxSeconds}}},
    {SYS_OXYGEN, "oxygen", 3, {{Effect::OxygenPerSecond, "oxygenPerSecond", 0, 10000}}},
    {SYS_MEDBAY, "medbay", 3, {{Effect::HealingPerSecond, "healingPerSecond", 0, 10000}}},
    {SYS_CLONEBAY, "clonebay", 3, {{Effect::CloneTime, "cloneTime", 1, maxSeconds, true},
                      {Effect::JumpHeal, "jumpHeal", 0, 10000, true}}},
    {SYS_TELEPORTER, "teleporter", 3, {{Effect::Cooldown, "cooldown", 0, maxSeconds}}},
    {SYS_CLOAKING, "cloaking", 3, {{Effect::Duration, "duration", .001, maxSeconds},
                     {Effect::EvasionBonus, "evasionBonus", 0, 100, true}}},
    {SYS_HACKING, "hacking", 3, {{Effect::Duration, "duration", .001, maxSeconds}}},
    {SYS_MIND, "mind", 3, {{Effect::Duration, "duration", .001, maxSeconds},
                  {Effect::AdditionalHP, "additionalHP", 0, 10000, true},
                  {Effect::DamageMultiplier, "damageMultiplier", 0, 100}}},
    {SYS_ARTILLERY, "artillery", 4, {{Effect::ChargeMultiplier, "chargeMultiplier", .001, 100}}},
    {SYS_PILOT, "pilot", 3, {{Effect::Autopilot, "autopilot", 0, 100}}},
    {SYS_BATTERY, "battery", 2, {{Effect::AdditionalPower, "additionalPower", 0, 32767, true},
                     {Effect::Duration, "duration", .001, maxSeconds}}},
};

template<typename Warn>
void ParseConfiguration(rapidxml::xml_node<char> *root, Effects &effects, Warn warn)
{
    effects = {};
    if (!root) return;
    for (auto section = root->first_node("systemEffects"); section; section = section->next_sibling("systemEffects"))
        for (auto system = section->first_node(); system; system = system->next_sibling())
        {
            if (system->type() != rapidxml::node_element) continue;
            const auto schemaEntry = std::find_if(std::begin(SystemEffectSchema), std::end(SystemEffectSchema),
                [system](const SystemFields &entry) { return std::string(entry.name) == system->name(); });
            if (schemaEntry == std::end(SystemEffectSchema))
            {
                warn("Unknown system '" + std::string(system->name()) + "'.");
                continue;
            }
            for (auto node = system->first_node("level"); node; node = node->next_sibling("level"))
            {
                const auto attribute = node->first_attribute("id");
                int level;
                if (!attribute || !ParseLevel(attribute->value(), level))
                {
                    warn("Invalid level id for " + std::string(schemaEntry->name) + ".");
                    continue;
                }
                for (auto attr = node->first_attribute(); attr; attr = attr->next_attribute())
                {
                    const std::string name(attr->name());
                    if (name == "id") continue;
                    const auto field = std::find_if(schemaEntry->fields.begin(), schemaEntry->fields.end(),
                        [&name](const Field &candidate) { return name == candidate.name; });
                    if (field == schemaEntry->fields.end() || !effects.Set(schemaEntry->id, level, *field, attr->value()))
                        warn("Invalid " + std::string(schemaEntry->name) + " level " + std::to_string(level) +
                            " attribute '" + name + "' (" + attr->value() + ").");
                }
            }
        }
}

}
