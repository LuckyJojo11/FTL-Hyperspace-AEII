#pragma once

#include <algorithm>
#include <cmath>
#include <limits>
#include <locale>
#include <map>
#include <sstream>
#include <string>
#include <tuple>

namespace rapidxml { template<class Ch> class xml_node; }
struct ShipSystem;

namespace AEIISystemEffects
{
enum class Effect
{
    Evasion, ChargeTime, OxygenPerSecond, HealingPerSecond, CloneTime, JumpHeal,
    Cooldown, Duration, EvasionBonus, AdditionalHP, DamageMultiplier,
    ChargeMultiplier, Autopilot, AdditionalPower
};

struct Field
{
    Effect effect;
    const char *name;
    double minimum;
    double maximum;
    bool integral;

    constexpr Field(Effect effect, const char *name, double minimum, double maximum, bool integral = false)
        : effect(effect), name(name), minimum(minimum), maximum(maximum), integral(integral) {}
};

inline bool ParseValue(const std::string &text, const Field &field, float &value)
{
    std::istringstream input(text);
    input.imbue(std::locale::classic());
    double parsed;
    if (!(input >> parsed) || !(input >> std::ws).eof()
        || !std::isfinite(parsed) || parsed < field.minimum || parsed > field.maximum
        || (field.integral && std::floor(parsed) != parsed))
        return false;
    value = static_cast<float>(parsed);
    return true;
}

inline bool ParseLevel(const std::string &text, int &level)
{
    std::istringstream input(text);
    input.imbue(std::locale::classic());
    int parsed;
    if (!(input >> parsed) || !(input >> std::ws).eof() || parsed <= 0) return false;
    level = parsed;
    return true;
}

class Effects
{
public:
    bool Read(int system, int level, Effect effect, float &value) const
    {
        auto it = values.find(std::make_tuple(system, level, effect));
        if (it == values.end()) return false;
        value = it->second;
        return true;
    }

    bool Set(int system, int level, const Field &field, const std::string &text)
    {
        float value;
        if (level <= 0 || !ParseValue(text, field, value)) return false;
        values[std::make_tuple(system, level, field.effect)] = value;
        return true;
    }

private:
    std::map<std::tuple<int, int, Effect>, float> values;
};

struct TeleportLock
{
    int count;
    float elapsed;
};

inline TeleportLock CooldownLock(float seconds)
{
    const int count = static_cast<int>(std::ceil(seconds / 5.f));
    return {count, count * 5.f - seconds};
}

template<typename T, std::size_t N>
T SafeLevel(const T (&values)[N], int level)
{
    return values[std::min<std::size_t>(level > 0 ? level - 1 : 0, N - 1)];
}

void Configure(rapidxml::xml_node<char> *root);
bool Read(int system, int power, Effect effect, float &value);
float Value(int system, int power, Effect effect, float fallback);
bool Description(int system, int level, std::string &description);
int NativeDescriptionLevel(int system, int level);
class NativePowerCap
{
public:
    NativePowerCap(const ShipSystem *system, int maximum);
    ~NativePowerCap();
    NativePowerCap(const NativePowerCap &) = delete;
    NativePowerCap &operator=(const NativePowerCap &) = delete;

private:
    friend int BoundedPower(const ShipSystem *, int);
    static thread_local const NativePowerCap *active;
    const ShipSystem *system;
    int maximum;
    const NativePowerCap *previous;
};

int BoundedPower(const ShipSystem *system, int power);
float HackingDuration(int power);
float TeleportCooldown(int power);
int NativeEngineEvasion(int power);
float NativeAutopilot(int power);
float ArtilleryChargeMultiplier(int power);
}

