#include "AEIIHudLayout.h"
#include <algorithm>

namespace
{
    using namespace AEIIHud;

    CommandGui *FlightGui()
    {
        auto app = G_->GetCApp();
        return app && !app->menu.bOpen && app->world && app->world->bStartedGame ? app->gui : nullptr;
    }

    bool BottomRight(const GenericButton &button)
    {
        return button.position.x >= 1000 && button.position.y >= 580;
    }

    Bounds ButtonBounds(const GenericButton &button)
    {
        const auto r = button.hitbox;
        return {r.x, r.y, r.w, r.h};
    }

    // Some native mouse handlers read the hitboxes directly. Shift only for the
    // duration of input so layout and primitive caches keep their native origins.
    class ButtonInput
    {
    public:
        ButtonInput(GenericButton &button, Offset offset) : button(button), offset(offset),
            position(button.position), hitOrigin(button.hitbox.x, button.hitbox.y)
        {
            button.hitbox.x += offset.x;
            button.hitbox.y += offset.y;
            button.position.x += offset.x;
            button.position.y += offset.y;
        }
        ~ButtonInput()
        {
            if (button.hitbox.x == hitOrigin.x + offset.x && button.hitbox.y == hitOrigin.y + offset.y)
            {
                button.hitbox.x = hitOrigin.x;
                button.hitbox.y = hitOrigin.y;
            }
            if (button.position.x == position.x + offset.x && button.position.y == position.y + offset.y)
                button.position = position;
        }
    private:
        GenericButton &button;
        Offset offset;
        Point position, hitOrigin;
    };

    Offset SettingsOffset(const Button &button)
    {
        return GetOffset("buttons.settings");
    }

#if !defined(__linux__) || defined(__amd64__)
    Offset ArmamentOffset(const ArmamentControl *control, bool handleWeapons)
    {
        const auto gui = FlightGui();
        if (!gui) return {};
        if (control == &gui->combatControl.droneControl
            || (handleWeapons && control == &gui->combatControl.weapControl))
            return GetOffset("systems");
        return {};
    }
#endif
}

HOOK_METHOD_PRIORITY(Button, OnRender, 99999, () -> void)
{
    const auto gui = FlightGui();
    if (!gui) return super();
    if (this == &gui->upgradeButton)
    {
        const AEIIHud::RenderScope scope("buttons.ship", ButtonBounds(*this));
        return super();
    }
    if (this == &gui->optionsButton)
    {
        const AEIIHud::RenderScope item("buttons.settings", ButtonBounds(*this));
        return super();
    }
    super();
}

HOOK_METHOD_PRIORITY(TextButton, OnRender, 99999, () -> void)
{
    const auto gui = FlightGui();
    if (!gui || this != &gui->storeButton) return super();
    const AEIIHud::RenderScope scope("buttons.store", ButtonBounds(*this));
    super();
}

HOOK_METHOD_PRIORITY(CommandGui, MouseMove, 99999, (int x, int y) -> void)
{
    const ButtonInput jump(ftlButton, AEIIHud::GetOffset("buttons.jump"));
    const ButtonInput ship(upgradeButton, AEIIHud::GetOffset("buttons.ship"));
    const ButtonInput settings(optionsButton, SettingsOffset(optionsButton));
    const ButtonInput store(storeButton, AEIIHud::GetOffset("buttons.store"));
    super(x, y);
}

HOOK_METHOD_PRIORITY(CommandGui, LButtonDown, 99999, (int x, int y, bool shift) -> void)
{
    const ButtonInput jump(ftlButton, AEIIHud::GetOffset("buttons.jump"));
    const ButtonInput ship(upgradeButton, AEIIHud::GetOffset("buttons.ship"));
    const ButtonInput settings(optionsButton, SettingsOffset(optionsButton));
    const ButtonInput store(storeButton, AEIIHud::GetOffset("buttons.store"));
    super(x, y, shift);
}

HOOK_METHOD_PRIORITY(CommandGui, LButtonUp, 99999, (int x, int y, bool shift) -> void)
{
    const ButtonInput jump(ftlButton, AEIIHud::GetOffset("buttons.jump"));
    const ButtonInput ship(upgradeButton, AEIIHud::GetOffset("buttons.ship"));
    const ButtonInput settings(optionsButton, SettingsOffset(optionsButton));
    const ButtonInput store(storeButton, AEIIHud::GetOffset("buttons.store"));
    super(x, y, shift);
}

HOOK_METHOD(CrewControl, LButton, (int x, int y, int worldX, int worldY, bool shift) -> void)
{
    const auto offset = AEIIHud::GetOffset("crew");
    super(x - offset.x, y - offset.y, worldX, worldY, shift);
}

// FTL inlines these input paths in the Linux x86 executable.
#if !defined(__linux__) || defined(__amd64__)
HOOK_METHOD(CrewControl, LButtonUp, (int x, int y, bool shift) -> void)
{
    const auto offset = AEIIHud::GetOffset("crew");
    super(x - offset.x, y - offset.y, shift);
}

HOOK_METHOD(SystemControl, MouseMove, (int x, int y) -> void)
{
    const auto offset = AEIIHud::GetOffset("systems");
    super(x - offset.x, y - offset.y);
}

HOOK_METHOD(SystemControl, LButton, (int x, int y) -> void)
{
    const auto offset = AEIIHud::GetOffset("systems");
    super(x - offset.x, y - offset.y);
}

HOOK_METHOD(SystemControl, RButton, (int x, int y, bool shift) -> void)
{
    const auto offset = AEIIHud::GetOffset("systems");
    super(x - offset.x, y - offset.y, shift);
}

HOOK_METHOD_PRIORITY(SystemBox, MouseMove, 1000, (int x, int y) -> void)
{
    const auto gui = FlightGui();
    if (gui && pSystem && !pSystem->bNeedsPower &&
        std::find(gui->sysControl.sysBoxes.begin(), gui->sysControl.sysBoxes.end(), this) != gui->sysControl.sysBoxes.end())
    {
        const auto offset = AEIIHud::GetOffset("systems.subsystems");
        x -= offset.x;
        y -= offset.y;
    }
    super(x, y);
}

HOOK_METHOD(DroneControl, OnRender, (bool front) -> void)
{
    const AEIIHud::RenderScope scope("systems",
        {location.x, location.y, static_cast<int>(boxes.size()) * 97, 90});
    // The former separate "systems.drones" scope is intentionally disabled:
    // weapons, drones and wires now use the same systems offset.
    // const AEIIHud::RenderScope drones("systems.drones",
    //     {location.x, location.y, static_cast<int>(boxes.size()) * 97, 90});
    super(front);
}

HOOK_METHOD(ArmamentControl, MouseMove, (int x, int y) -> void)
{
    // WeaponControl routes its own coordinates before calling this method.
    const auto offset = ArmamentOffset(this, false);
    super(x - offset.x, y - offset.y);
}

HOOK_METHOD(ArmamentControl, LButton, (int x, int y, bool shift) -> bool)
{
    const auto offset = ArmamentOffset(this, false);
    return super(x - offset.x, y - offset.y, shift);
}

HOOK_METHOD(ArmamentControl, RButton, (int x, int y, bool shift) -> void)
{
    const auto offset = ArmamentOffset(this, false);
    super(x - offset.x, y - offset.y, shift);
}

HOOK_METHOD(ArmamentControl, LButtonUp, (int x, int y, bool shift) -> bool)
{
    const auto offset = ArmamentOffset(this, true);
    return super(x - offset.x, y - offset.y, shift);
}

HOOK_METHOD(WeaponControl, RButton, (int x, int y, bool shift) -> void)
{
    const auto offset = ArmamentOffset(this, true);
    super(x - offset.x, y - offset.y, shift);
}

HOOK_METHOD(ShipStatus, OnMouseMove, (int x, int y) -> void)
{
    const auto status = AEIIHud::GetOffset("ship.status");
    const auto resources = AEIIHud::GetOffset("resources");
    const auto strip = AEIIHud::ResourceBounds(*this);
    if (!(resources == AEIIHud::Offset{}))
    {
        if (AEIIHud::Bounds{strip.x + status.x + resources.x, strip.y + status.y + resources.y, strip.w, strip.h}.Contains(x, y))
            return super(x - status.x - resources.x, y - status.y - resources.y);
        if (strip.Contains(x - status.x, y - status.y))
        {
            currentHover = -1;
            return;
        }
    }
    super(x - status.x, y - status.y);
}

HOOK_METHOD_PRIORITY(CommandGui, OnTouch, 99999, (TouchAction action, int id, int x, int y, int firstX, int firstY) -> void)
{
    if (!AEIIHud::Editing()) super(action, id, x, y, firstX, firstY);
}
#endif

HOOK_METHOD_PRIORITY(CombatControl, RenderShipStatus, 99999, (Pointf position, GL_Color color) -> void)
{
    if (!currentTarget) return;
    const AEIIHud::RenderScope scope("enemy.status",
        {static_cast<int>(position.x), static_cast<int>(position.y), 320, 86});
    super(position, color);
}
