#include "AEIISystemEffects.h"
#include "Global.h"

using namespace AEIISystemEffects;

// Some original routines use short, fixed-size tables. Scope the cap to
// the native calculation that consumes the table, never to ship state.
thread_local const NativePowerCap *NativePowerCap::active = nullptr;

NativePowerCap::NativePowerCap(const ShipSystem *system, int maximum)
    : system(system), maximum(maximum), previous(active) { active = this; }

NativePowerCap::~NativePowerCap() { active = previous; }

namespace
{
    bool Pulsing(const HackingSystem &system)
    {
        return system.bHacking && system.iLockCount == -1;
    }

    void SetCloakDuration(CloakingSystem &system, int power)
    {
        float duration;
        if (system.timer.running && Read(SYS_CLOAKING, power, Effect::Duration, duration))
            system.timer.currGoal = duration;
    }

}

int AEIISystemEffects::BoundedPower(const ShipSystem *system, int power)
{
    for (auto cap = NativePowerCap::active; cap; cap = cap->previous)
        if (system == cap->system) power = std::min(power, cap->maximum);
    return power;
}

#if !defined(__linux__) || !defined(__i386__)
HOOK_METHOD_PRIORITY(HackingSystem, InitiatePulse, 1000, () -> void)
{
    const int power = GetEffectivePower();
    const bool wasPulsing = Pulsing(*this);
    const NativePowerCap cap(this, 3);
    super();
    float duration;
    if (!wasPulsing && Pulsing(*this) && power > 0 &&
        (power > 3 || Read(SYS_HACKING, power, Effect::Duration, duration)))
        effectTimer.second = HackingDuration(power);
}

// Some builds also use this table in the standalone system tooltip.
HOOK_STATIC(HackingSystem, GetPulseTimer, (int level) -> int)
{
    return super(std::max(0, std::min(level, 3)));
}

HOOK_METHOD(HackingSystem, GetPulseTooltip, () -> std::string)
{
    std::string description;
    if (AEIISystemEffects::Description(SYS_HACKING, GetEffectivePower(), description)) return description;
    return super();
}
#endif

HOOK_METHOD_PRIORITY(HackingSystem, OnLoop, 1000, () -> void)
{
    const int power = GetEffectivePower();
    const bool wasPulsing = Pulsing(*this);
    // Repair out-of-range durations loaded from saves made before this hook.
    if (wasPulsing && power > 3 &&
        (!std::isfinite(effectTimer.second) || effectTimer.second <= 0.f || effectTimer.second > 86400.f))
        effectTimer.second = HackingDuration(power);

    const NativePowerCap cap(this, 3);
    super();
    if (!wasPulsing && Pulsing(*this) && power > 0)
    {
        float duration;
        if (power > 3 || Read(SYS_HACKING, power, Effect::Duration, duration))
            effectTimer.second = HackingDuration(power);
    }
}

HOOK_METHOD(TeleportSystem, InitiateTeleport, () -> void)
{
    const int power = GetEffectivePower();
    {
        const NativePowerCap cap(this, 3);
        super();
    }
    float cooldown;
    if (power <= 0 || (!Read(SYS_TELEPORTER, power, Effect::Cooldown, cooldown) && power <= 3))
        return;

    cooldown = TeleportCooldown(power);
    const auto lock = CooldownLock(cooldown);
    LockSystem(lock.count);
    if (lock.count > 0) lockTimer.currTime = lock.elapsed;
}

#if !defined(__linux__) || !defined(__i386__)
HOOK_METHOD(CloakingSystem, SetTurnedOn, (bool enabled) -> void)
{
    const int power = GetEffectivePower();
    const bool wasOn = bTurnedOn;
    super(enabled);
    if (!wasOn && bTurnedOn) SetCloakDuration(*this, power);
}
#endif

HOOK_METHOD(CloakingSystem, OnLoop, () -> void)
{
    const bool wasOn = bTurnedOn;
    super();
    if (!wasOn && bTurnedOn) SetCloakDuration(*this, GetEffectivePower());
}

HOOK_METHOD_PRIORITY(ShipManager, GetDodgeFactor, 1000, () -> int)
{
    ShipSystem *engine = HasSystem(SYS_ENGINES) ? GetSystem(SYS_ENGINES) : nullptr;
    ShipSystem *pilot = HasSystem(SYS_PILOT) ? GetSystem(SYS_PILOT) : nullptr;
    const int enginePower = engine ? engine->GetEffectivePower() : 0;
    const int pilotPower = pilot ? pilot->GetEffectivePower() : 0;
    int dodge;
    {
        const NativePowerCap engineCap(engine, 8);
        const NativePowerCap pilotCap(pilot, 3);
        dodge = super();
    }

    if (enginePower > 0 && engine->Functioning() && (!pilot || pilot->Functioning()))
    {
        const int base = NativeEngineEvasion(enginePower);
        const float configuredBase = Value(SYS_ENGINES, enginePower, Effect::Evasion, base);
        const bool autopilot = pilot && pilot->iActiveManned <= 0;
        const float nativeFraction = autopilot ? NativeAutopilot(pilotPower) * .01f : 1.f;
        const float configuredFraction = autopilot
            ? Value(SYS_PILOT, pilotPower, Effect::Autopilot, NativeAutopilot(pilotPower)) * .01f : 1.f;
        dodge += static_cast<int>(configuredBase * configuredFraction) - static_cast<int>(base * nativeFraction);
    }

    if (IsCloaked() && HasSystem(SYS_CLOAKING))
    {
        const int power = GetSystem(SYS_CLOAKING)->GetEffectivePower();
        dodge += static_cast<int>(Value(SYS_CLOAKING, power, Effect::EvasionBonus, 60.f)) - 60;
    }
    return dodge;
}

HOOK_METHOD_PRIORITY(ShipManager, OnLoop, 1000, () -> void)
{
    ShipSystem *engine = HasSystem(SYS_ENGINES) ? GetSystem(SYS_ENGINES) : nullptr;
    const int enginePower = engine ? engine->GetEffectivePower() : 0;
    float chargeTime;
    const bool customCharge = Read(SYS_ENGINES, enginePower, Effect::ChargeTime, chargeTime);
    const auto previousJump = jump_timer;

    auto battery = HasSystem(SYS_BATTERY) ? static_cast<BatterySystem *>(GetSystem(SYS_BATTERY)) : nullptr;
    const bool batteryWasOn = battery && battery->bTurnedOn;

    super();

    // Require native charging permission (piloting, damage, ion locks,
    // battle state). Never advance a reset or already ready FTL drive.
    if (customCharge && previousJump.second == jump_timer.second && previousJump.second > 0.f &&
        previousJump.first < previousJump.second && jump_timer.first > previousJump.first)
    {
        const float seconds = G_->GetCFPS()->GetSpeedFactor() / 16.f;
        jump_timer.first = std::min(jump_timer.second, previousJump.first + jump_timer.second * seconds / chargeTime);
    }

    if (battery && battery->bTurnedOn)
    {
        const int power = battery->GetEffectivePower();
        float duration;
        if (!batteryWasOn && battery->timer.running && Read(SYS_BATTERY, power, Effect::Duration, duration))
            battery->timer.currGoal = duration;
        float capacity;
        if (Read(SYS_BATTERY, power, Effect::AdditionalPower, capacity))
        {
            auto &batteryPower = PowerManager::GetPowerManager(iShipId)->batteryPower;
            // Do not discard power that has already been allocated. Native
            // shutdown still releases the battery and its allocations.
            batteryPower.second = std::max(batteryPower.first, static_cast<int>(capacity));
        }
    }
}

