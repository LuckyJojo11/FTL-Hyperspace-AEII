#include "../utils/TestUtils.h"
#include "Global.h"
#include "AEIIShipLimits.h"
#include "CustomCrew.h"

static void AEIIShipLimitsTest(TestFramework::Test &test, TestFramework::TestStages &stages)
{
    stages.addStage("Player limit commands", [&test]() {
        auto ship = GameAccess::State::getPlayerShip();
        auto gui = GameAccess::State::getCommandGui();
        test.requireNotNull(ship, "Player ship exists");
        test.requireNotNull(gui, "Command GUI exists");
        auto run = [gui](std::string command) { gui->RunCommand(command); };
        const int crew = G_->GetCrewFactory()->GetCrewCount(0);
        const int hp = ship->ship.hullIntegrity.first;
        const int power = PowerManager::GetPowerManager(0)->currentPower.second;
        const auto installed = ship->vSystemList.size();

        run("CREWLIMIT 12");
        run("SYSTEMLIMIT 10");
        run("HULLLIMIT 40");
        run("REACTORLIMIT 40");
        run("CREWPERPAGE 12");
        test.assertTrue(AEIIShipLimits::Get("crew") == 12 && AEIIShipLimits::Get("systems") == 10, "New capacities");
        test.assertTrue(AEIIShipLimits::Get("crewPerPage") == 12, "HUD page size");
        test.assertTrue(ship->ship.hullIntegrity.first == hp && ship->ship.hullIntegrity.second == 40, "No free repairs");
        test.assertTrue(AEIIShipLimits::Get("reactor") == 40 && PowerManager::GetPowerManager(0)->currentPower.second == power, "No free power");
        for (auto bad : {"CREWLIMIT", "CREWLIMIT -1", "CREWLIMIT 2x", "CREWLIMIT 2 3",
                         "CREWLIMIT 2147483648", "CREWPERPAGE 0", "SYSTEMLEVELLIMIT unknown 1"})
            run(bad);
        test.assertTrue(AEIIShipLimits::Get("crew") == 12 && AEIIShipLimits::Get("crewPerPage") == 12, "Invalid commands rejected");

        auto engines = ship->GetSystem(SYS_ENGINES);
        test.requireNotNull(engines, "Test ship has engines");
        const int bars = engines->powerState.second;
        run("SYSTEMLEVELLIMIT engines 1");
        test.assertTrue(AEIIShipLimits::Get("system:engines") == 1 && engines->powerState.second == bars, "Keep installed upgrades");
        run("SYSTEMLIMIT 0");
        run("CREWLIMIT 0");
        run("RANDCREW 10");
        run("REACTORLIMIT 0");
        test.assertTrue(ship->vSystemList.size() == installed && G_->GetCrewFactory()->GetCrewCount(0) == crew, "Keep installed systems and crew");
        test.assertTrue(ship->CanUpgrade(SYS_REACTOR, 1) == 0, "Block further reactor upgrades");
        test.assertTrue(AEIIShipLimits::Add("crew", crew + 1).empty(), "Relative change");
        run("RANDCREW 10");
        test.assertTrue(CustomCrewManager::GetInstance()->RefreshCapacity() <= crew + 1, "Random recruitment fits");
        run("HULLLIMIT 1");
        test.assertTrue(ship->ship.hullIntegrity.first == 1, "Clamp current hull");
        const auto saved = AEIILimits::SaveValues(ship);
        AEIILimits::Reset(ship);
        AEIILimits::BeginLoad();
        test.assertTrue(!AEIILimits::ReadVariable("ordinaryVariable", 123), "Leave other variables alone");
        AEIILimits::FinishLoad(ship);
        test.assertTrue(AEIILimits::SaveValues(ship).empty(), "Old save has no overrides");
        AEIILimits::BeginLoad();
        for (const auto &entry : saved)
            AEIILimits::ReadVariable(AEIILimits::savePrefix + entry.first, entry.second);
        AEIILimits::FinishLoad(ship);
        test.assertTrue(AEIILimits::SaveValues(ship) == saved, "Restore all saved limits, including zero");
        test.assertTrue(AEIIShipLimits::Get("system:engines") == 1, "Restore per-system limit");
    }, 0);
}

static TestFramework::TestRegistrar _("AEIIShipLimits", AEIIShipLimitsTest, "NewGameSeeded");
