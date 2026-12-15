#include "AEIIShipLimits.h"
#include "AEIILimitRules.h"
#include "CommandConsole.h"
#include "CustomDrones.h"
#include "CustomShipSelect.h"
#include "CustomSystems.h"
#include "CustomUpgrades.h"
#include "ShipManager_Extend.h"
#include "StatBoost.h"
#include "TemporalSystem.h"
#include "rapidxml.hpp"
#include <boost/algorithm/string.hpp>
#include <algorithm>
#include <type_traits>
#include <unordered_set>

namespace
{
    const std::string systemPrefix = "system:";
    std::map<std::string, int> pendingLoad;

    ShipManager *Player()
    {
        if (!G_ || !G_->GetCApp() || G_->GetCApp()->menu.shipBuilder.bOpen) return nullptr;
        auto world = G_->GetWorld();
        return world && world->bStartedGame && world->playerShip ? world->playerShip->shipManager : nullptr;
    }

    int Effective(ShipManager *ship, const std::string &key, int fallback)
    {
        if (!ship || ship->iShipId != 0) return fallback;
        const auto &limits = SM_EX(ship)->aeiiLimits;
        const auto it = limits.find(key);
        return it == limits.end() ? fallback : it->second;
    }

    int ResolveAEIISystemId(const std::string &key)
    {
        if (key.compare(0, systemPrefix.size(), systemPrefix) != 0) return SYS_INVALID;
        const std::string name = key.substr(systemPrefix.size());
        if (name.empty()) return SYS_INVALID;
        int id = ShipSystem::NameToSystemId(name);
        if (id == SYS_INVALID) id = ShipSystem::NameToSystemId(boost::to_lower_copy(name));
        if (id == SYS_INVALID)
        {
            for (int custom = SYS_CUSTOM_FIRST; custom <= CustomUserSystems::GetLastSystemId(); ++custom)
                if (boost::iequals(name, CustomUserSystems::SystemIdToName(custom))) return custom;
        }
        if (id < 0 || (id > SYS_HACKING && id < SYS_TEMPORAL) || id > CustomUserSystems::GetLastSystemId())
            return SYS_INVALID;
        return id;
    }

    std::string SystemKey(int id)
    {
        return systemPrefix + ShipSystem::SystemIdToName(id);
    }

    int SystemDefault(ShipManager *ship, int id)
    {
        for (auto system : ship->vSystemList)
            if (system->iSystemType == id) return system->maxLevel;
        const auto info = ship->myBlueprint.systemInfo.find(id);
        if (info == ship->myBlueprint.systemInfo.end()) return -1;
        if (info->second.maxPower > 0) return info->second.maxPower;
        const auto bp = G_->GetBlueprints()->GetSystemBlueprint(ShipSystem::SystemIdToName(id));
        return bp ? bp->maxPower : -1;
    }

    std::string CheckLevel(int id, int value, int original)
    {
        const auto bp = G_->GetBlueprints()->GetSystemBlueprint(ShipSystem::SystemIdToName(id));
        if (!bp || value > bp->maxPower) return "Level exceeds the system blueprint maxPower.";
        if (value > 1 && static_cast<size_t>(value - 1) > bp->upgradeCosts.size())
            return "Missing system upgrade costs.";
        for (int i = 0; i < value - 1; ++i)
            if (bp->upgradeCosts[i] < 0) return "Invalid system upgrade cost.";

        // The native power renderer indexes one cached primitive per bar.
        if (value > static_cast<int>(std::extent<decltype(SystemControl::PowerBars::normal)>::value))
            return "Level exceeds native display capacity.";
        if (id == SYS_TEMPORAL && value > original && !TemporalSystemParser::SupportsLevel(value))
            return "Temporal speed and slow definitions are required for additional levels.";
        return {};
    }

    std::string Change(ShipManager *ship, const std::string &key, int value, bool restoring)
    {
        if (!ship || (!restoring && loadingGame)) return "No active player ship.";
        if (value < 0) return "Limit cannot be negative.";
        if (value > SHRT_MAX) return "Limit exceeds the supported range.";
        const int id = ResolveAEIISystemId(key);
        if (id != SYS_INVALID)
        {
            const auto &prior = SM_EX(ship)->aeiiOriginalLevels;
            const auto found = prior.find(id);
            const int original = found == prior.end() ? SystemDefault(ship, id) : found->second;
            if (original < 0) return "This ship has no room for that system.";
            auto error = CheckLevel(id, value, original);
            if (!error.empty()) return error;
        }
        else if (key == "crewPerPage")
        {
            if (value < 1 || value > AEIILimitRules::maxPageSize)
                return "Crew per page must be 1-" + std::to_string(AEIILimitRules::maxPageSize) + ".";
        }
        else if (key == "hull")
        {
            if (!value) return "Hull limit must be positive.";
        }
        else if (key != "crew" && key != "systems" && key != "reactor")
            return "Unknown limit or system name.";

        auto gui = G_->GetWorld()->commandGui;
        if (!restoring && gui && gui->upgradeScreen.bOpen)
            CustomUpgrades::GetInstance()->PrepareLimitChange(key, id, value);

        SM_EX(ship)->aeiiLimits[id == SYS_INVALID ? key : SystemKey(id)] = value;
        if (key == "hull")
        {
            auto &hull = ship->ship.hullIntegrity;
            if (!SM_EX(ship)->aeiiOriginalHull) SM_EX(ship)->aeiiOriginalHull = hull.second;
            hull.second = value;
            hull.first = std::min(hull.first, value);
            if (gui) gui->shipStatus.lastHealth = -1;
        }
        if (id != SYS_INVALID) AEIILimits::ApplySystem(ship, id);
        if (gui && !restoring)
        {
            if (key == "crewPerPage" || key == "crew") gui->crewControl.UpdateCrewBoxes();
            if (key == "systems" && gui->upgradeScreen.shipManager == ship)
                CustomUpgrades::GetInstance()->RefreshSystemSlots(ship);
        }
        return {};
    }

    bool Recruitable(const std::string &name, const CrewBlueprint &bp)
    {
        static const std::unordered_set<std::string> vanilla = {
            "human", "engi", "mantis", "slug", "rock", "crystal", "energy", "anaerobic"
        };
        static const std::unordered_set<std::string> drones = {
            "battle", "repair", "boarder", "boarder_ion", "ion", "energy_drone"
        };
        if (name.empty() || name != bp.name || drones.count(name)
            || CustomDroneManager::GetInstance()->GetDefinitionByRace(name)) return false;
        auto manager = CustomCrewManager::GetInstance();
        // GetDefinition inserts unknown names in the global custom race map.
        if (!manager->IsRace(name)) return vanilla.count(name) != 0;
        auto def = manager->GetDefinition(name);
        if (def->droneRace || !def->controllable || def->noSlot || def->maxHealth <= 0) return false;
        if (def->randomRecruit >= 0) return def->randomRecruit != 0;
        return vanilla.count(name) || bp.desc.rarity > 0;
    }

    int FreeRoom(ShipManager *ship)
    {
        for (auto room : ship->ship.vRoomList)
            if (room && room->GetEmptySlots(false) > 0
                && ship->ship.GetAvailableRoomSlot(room->iRoomId, false) >= 0) return room->iRoomId;
        return -1;
    }

    void Report(const std::string &message)
    {
        PrintHelper::GetInstance()->AddMessage(message);
        hs_log_file("[AEII] %s\n", message.c_str());
    }
}

bool AEIILimits::HasOverride(ShipManager *ship, const std::string &key)
{
    return ship && ship->iShipId == 0 && SM_EX(ship)->aeiiLimits.count(key);
}

int AEIILimits::Crew(ShipManager *ship)
{
    return Effective(ship, "crew", CustomShipSelect::GetInstance()->GetDefinition(ship->myBlueprint.blueprintName).crewLimit);
}

int AEIILimits::Systems(ShipManager *ship)
{
    return Effective(ship, "systems", CustomShipSelect::GetInstance()->GetDefinition(ship->myBlueprint.blueprintName).systemLimit);
}

int AEIILimits::Reactor(ShipManager *ship)
{
    return Effective(ship, "reactor", CustomShipSelect::GetInstance()->GetDefinition(ship->myBlueprint.blueprintName).maxReactorLevel);
}

int AEIILimits::CrewPerPage(ShipManager *ship)
{
    if (!ship) return CustomShipDefinition().crewPerPage;
    const auto &def = CustomShipSelect::GetInstance()->GetDefinition(ship->myBlueprint.blueprintName);
    const int size = Effective(ship, "crewPerPage", def.crewPerPage);
    return size > 0 && size <= AEIILimitRules::maxPageSize ? size : CustomShipDefinition().crewPerPage;
}

void AEIILimits::ApplySystem(ShipManager *ship, int id)
{
    if (ship->iShipId != 0 || SM_EX(ship)->aeiiLimits.empty()) return;
    const int limit = Effective(ship, SystemKey(id), -1);
    if (limit < 0) return;
    for (auto system : ship->vSystemList)
    {
        // Keep the installed bars usable, even if the purchase ceiling is lower.
        if (system->iSystemType != id) continue;
        SM_EX(ship)->aeiiOriginalLevels.emplace(id, system->maxLevel);
        system->maxLevel = std::max(limit, system->powerState.second);
    }
}

void AEIILimits::Reset(ShipManager *ship)
{
    auto ext = SM_EX(ship);
    if (ext->aeiiOriginalHull) ship->ship.hullIntegrity.second = ext->aeiiOriginalHull;
    if (!ext->aeiiOriginalLevels.empty())
    {
        for (auto system : ship->vSystemList)
        {
            const auto prior = ext->aeiiOriginalLevels.find(system->iSystemType);
            if (prior != ext->aeiiOriginalLevels.end()) system->maxLevel = prior->second;
        }
    }
    ext->aeiiOriginalHull = 0;
    ext->aeiiOriginalLevels.clear();
    ext->aeiiLimits.clear();
}

// Some rewards take the direct upgrade path without using the store buttons.
HOOK_METHOD(ShipManager, UpgradeSystem, (int systemId, int amount) -> void)
{
    if (!loadingGame && iShipId == 0 && amount > 0 && !SM_EX(this)->aeiiLimits.empty())
    {
        if (systemId == SYS_REACTOR && AEIILimits::HasOverride(this, "reactor"))
            amount = AEIILimitRules::UpgradeAmount(PowerManager::GetPowerManager(0)->currentPower.second,
                AEIILimits::Reactor(this), amount);
        else if ((systemId >= 0 && systemId <= SYS_HACKING)
            || (systemId >= SYS_TEMPORAL && systemId <= CustomUserSystems::GetLastSystemId()))
        {
            const int limit = Effective(this, SystemKey(systemId), -1);
            if (limit >= 0 && HasSystem(systemId))
                amount = AEIILimitRules::UpgradeAmount(GetSystemPowerMax(systemId), limit, amount);
        }
        if (!amount) return;
    }
    super(systemId, amount);
}

// Native system-specific rewards may bypass ShipManager::UpgradeSystem.
HOOK_METHOD(ShipSystem, UpgradeSystem, (int amount) -> bool)
{
    if (amount > 0 && !loadingGame && _shipObj.iShipId == 0)
    {
        auto ship = Player();
        if (ship && !SM_EX(ship)->aeiiLimits.empty()
            && std::find(ship->vSystemList.begin(), ship->vSystemList.end(), this) != ship->vSystemList.end())
        {
            const int limit = Effective(ship, SystemKey(iSystemType), -1);
            if (limit >= 0)
            {
                amount = AEIILimitRules::UpgradeAmount(powerState.second, limit, amount);
                if (!amount) return false;
            }
        }
    }
    return super(amount);
}

int AEIIShipLimits::Get(const std::string &key)
{
    auto ship = Player();
    if (!ship) return -1;
    if (key == "crew") return AEIILimits::Crew(ship);
    if (key == "systems") return AEIILimits::Systems(ship);
    if (key == "reactor") return AEIILimits::Reactor(ship);
    if (key == "crewPerPage") return AEIILimits::CrewPerPage(ship);
    if (key == "hull") return ship->ship.hullIntegrity.second;
    const int id = ResolveAEIISystemId(key);
    return id == SYS_INVALID ? -1 : Effective(ship, SystemKey(id), SystemDefault(ship, id));
}

std::string AEIIShipLimits::Set(const std::string &key, int value)
{
    return Change(Player(), key, value, false);
}

std::string AEIIShipLimits::Add(const std::string &key, int delta)
{
    const int current = Get(key);
    if (current < 0) return "Unknown limit, unavailable system or missing player ship.";
    const long long next = static_cast<long long>(current) + delta;
    if (next < 0 || next > INT_MAX) return "Resulting limit is out of range.";
    return Set(key, static_cast<int>(next));
}

int AEIIShipLimits::RandomCrew(int count)
{
    auto ship = Player();
    if (!ship || loadingGame || count < 0) return -1;
    int slots = 0;
    for (auto room : ship->ship.vRoomList)
        if (room) slots += std::max(0, room->GetEmptySlots(false));
    count = std::min(count, slots);
    if (!count) return 0;
    auto blueprints = G_->GetBlueprints();
    auto manager = CustomCrewManager::GetInstance();
    std::vector<std::string> candidates;
    for (const auto &entry : blueprints->crewBlueprints)
    {
        if (Recruitable(entry.first, entry.second) && blueprints->GetBlueprintList(entry.first).empty())
            candidates.push_back(entry.first);
    }

    int added = 0;
    while (added < count && !candidates.empty())
    {
        const int room = FreeRoom(ship);
        if (room < 0) break;
        const int limit = AEIILimits::Crew(ship);
        const float used = manager->RefreshCapacity();
        if (used >= limit) break;
        const size_t index = random32() % candidates.size();
        const std::string race = candidates[index];
        const float cost = manager->IsRace(race) ? StatBoostManager::GetInstance()->CalculateStatDummy(
            CrewStat::CREW_SLOTS, manager->GetDefinition(race), 0, 0, room) : 1.f;
        if (AEIILimitRules::FitsCrew(used, cost, limit))
        {
            bool male = false;
            const auto name = blueprints->GetCrewName(&male);
            auto crew = ship->AddCrewMemberFromString(name, race, false, room, false, male);
            if (crew)
            {
                if (manager->RefreshCapacity() > AEIILimits::Crew(ship))
                {
                    // A real crew member can have additional personal stat boosts.
                    crew->Kill(true);
                    manager->RefreshCapacity();
                    break;
                }
                ++added;
                continue;
            }
        }
        // Every unsuccessful attempt removes a candidate. No random retry loop.
        candidates[index] = candidates.back();
        candidates.pop_back();
    }
    if (added && G_->GetWorld()->commandGui) G_->GetWorld()->commandGui->crewControl.UpdateCrewBoxes();
    return added;
}

namespace
{
    void ChangeReactor(const AEIILimitRules::ReactorRequest &request)
    {
        using Request = AEIILimitRules::ReactorRequest;
        auto ship = Player();
        if (!ship || loadingGame)
        {
            Report("No active player ship.");
            return;
        }
        auto manager = PowerManager::GetPowerManager(ship->iShipId);
        auto &power = manager->currentPower;
        const int limit = AEIILimits::Reactor(ship);
        if (request.mode == Request::Status || request.mode == Request::Limit)
        {
            Report((request.mode == Request::Status ? "Reactor level " + std::to_string(power.second) + ", limit " :
                "Reactor limit ") + std::to_string(limit) + ".");
            return;
        }
        const long long target = request.Target(power.second, limit);
        if (target < 0 || target > limit)
        {
            Report("Reactor level must be between 0 and " + std::to_string(limit) + ".");
            return;
        }

        // Release allocations through the native system path so weapons,
        // drones and queued system power stay in sync with their HUD.
        for (auto it = ship->vSystemList.rbegin(); it != ship->vSystemList.rend() && power.first > target; ++it)
        {
            auto system = *it;
            if (!system || !system->GetNeedsPower()) continue;
            int allocated = std::max(0, system->powerState.first) + std::max(0, system->iBatteryPower);
            while (allocated-- > 0 && power.first > target && system->powerState.first > 0)
                if (!system->DecreasePower(true)) break;
        }
        if (power.first > target)
        {
            Report("Reactor level unchanged. Some allocated power could not be released.");
            return;
        }
        power.second = static_cast<int>(target);
        Report("Reactor level " + std::to_string(power.second) + ", limit " + std::to_string(limit) + ".");
    }
}

bool AEIILimits::Command(const std::string &input)
{
    AEIILimitRules::Command command;
    if (!command.Parse(input)) return false;
    if (!command.error.empty())
    {
        Report(command.error);
        return true;
    }
    const auto &name = command.name;
    if (name == "REACTOR")
    {
        ChangeReactor(command.reactor);
        return true;
    }
    const int value = command.value;
    if (name == "RANDCREW")
    {
        const int added = AEIIShipLimits::RandomCrew(value);
        Report(added < 0 ? "No active player ship." : "Added " + std::to_string(added) + " crew.");
        return true;
    }
    const auto &key = command.key;
    const auto error = AEIIShipLimits::Set(key, value);
    Report(error.empty() ? key + " = " + std::to_string(value) : name + ": " + error);
    return true;
}

bool AEIILimitChange::Parse(rapidxml::xml_node<char> *node)
{
    auto name = node->first_attribute("name");
    auto op = node->first_attribute("op");
    auto system = node->first_attribute("system");
    if (!name) return false;
    key = name->value();
    if (key == "systemLevel" && system) key = systemPrefix + system->value();
    else if (system || (key != "crew" && key != "systems" && key != "hull"
        && key != "crewPerPage" && key != "reactor")) return false;
    const std::string operation = op ? op->value() : "set";
    relative = operation == "add";
    return (relative || operation == "set")
        && AEIILimitRules::ParseNumber(boost::trim_copy(std::string(node->value())), relative, value);
}

void AEIILimitChange::Apply() const
{
    const auto error = relative ? AEIIShipLimits::Add(key, value) : AEIIShipLimits::Set(key, value);
    if (!error.empty()) Report("shipLimit " + key + ": " + error);
}

// Use reserved entries in the existing counted save block. No extra reads at EOF.
const std::string AEIILimits::savePrefix = "__AEII_ship_limit_v1/";

const std::map<std::string, int> &AEIILimits::SaveValues(ShipManager *ship)
{
    static const std::map<std::string, int> empty;
    return ship && ship->iShipId == 0 ? SM_EX(ship)->aeiiLimits : empty;
}

void AEIILimits::BeginLoad()
{
    pendingLoad.clear();
}

bool AEIILimits::ReadVariable(const std::string &name, int value)
{
    if (!boost::starts_with(name, savePrefix)) return false;
    pendingLoad[name.substr(savePrefix.size())] = value;
    return true;
}

void AEIILimits::FinishLoad(ShipManager *ship)
{
    if (ship)
    {
        SM_EX(ship)->aeiiLimits.clear();
        for (const auto &entry : pendingLoad)
        {
            const auto error = Change(ship, entry.first, entry.second, true);
            if (!error.empty()) hs_log_file("[AEII] Skipping saved %s: %s\n", entry.first.c_str(), error.c_str());
        }
        auto gui = G_->GetWorld()->commandGui;
        if (gui && !pendingLoad.empty())
        {
            gui->crewControl.UpdateCrewBoxes();
            if (gui->upgradeScreen.shipManager == ship) CustomUpgrades::GetInstance()->RefreshSystemSlots(ship);
        }
    }
    pendingLoad.clear();
}
