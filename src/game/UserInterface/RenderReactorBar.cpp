#include "RenderReactorBar.h"
#include "AEIIHudLayoutData.h"
#include "SystemBox_Extend.h"
#include <algorithm>

static GL_Primitive *droneN = nullptr;
static int droneN_n = -1;

static GL_Texture* customWire = nullptr;
static GL_Primitive* customWire_connector = nullptr;
static GL_Primitive* customWire_connector_cap = nullptr;


const Point CUSTOM_WIRE_UI_OFFSET(31, 31);;

namespace
{
    int visibleReactorBars = AEIIHud::defaultReactorBars;
}

int AEIIHud::VisibleReactorBars()
{
    return visibleReactorBars;
}

void AEIIHud::ConfigureReactorDisplay(rapidxml::xml_node<char> *root)
{
    visibleReactorBars = defaultReactorBars;
    for (auto node = root->first_node("reactorDisplay"); node; node = node->next_sibling("reactorDisplay"))
    {
        const auto bars = node->first_attribute("maxBars");
        int value;
        if (bars && ParseOffset(bars->value(), value) && value >= 1 && value <= maxReactorBars)
            visibleReactorBars = value;
        else hs_log_file("[AEII HUD] reactorDisplay maxBars must be between 1 and %d.\n", maxReactorBars);
    }
}

HOOK_METHOD(SystemControl, RenderPowerBar, () -> void)
{
    LOG_HOOK("HOOK_METHOD -> SystemControl::RenderPowerBar -> Begin (RenderReactorBar.cpp)\n")
    PowerManager *playerPowerManager = PowerManager::GetPowerManager(0);
    int availablePower = playerPowerManager->GetAvailablePower();
    int reactorLevel = playerPowerManager->GetMaxPower();
    const int maxPower = std::max(0, playerPowerManager->currentPower.second + playerPowerManager->batteryPower.second);
    // Previous logic used 29 visible bars and dropped to 27 on overflow.
    const int displayLevel = AEIIHud::VisibleReactorBars();
    const int visibleBars = std::min(maxPower, displayLevel);
    const int usableBars = std::max(0, std::min(reactorLevel + playerPowerManager->batteryPower.second, maxPower));
    const int unusedPower = std::max(0, std::min(availablePower + playerPowerManager->batteryPower.second
        - playerPowerManager->batteryPower.first - (maxPower - usableBars), usableBars));

    float greyOpacity = 0.5;
    int batteryEffPower = playerPowerManager->batteryPower.second - playerPowerManager->batteryPower.first;

    SystemBox* currentSysBox;
    int startsAtTwo = 2;
    bool sysNeedsPower, bPowerWarningRunning = 0;
    ShipSystem* currentSys;
    int sysBoxLocX, sysBoxLocY;
    int sysID, numWeaponSlots = shipManager->myBlueprint.weaponSlots;
    GL_Primitive* droneSysWireImage;
    PowerBars* powerBars;
    bool colourBlindOn = G_->GetSettings()->colorblind;
    static GL_Color COLOR_GREEN(100.f/255, 255.f/255, 100.f/255, 1.f), COLOR_CB_WHITE(243.f/255, 255.f/255, 238.f/255, 1),
    borderColour(230.f/255, 110.f/255, 30.f/255, 1.f), blueColour(40.f/255, 210.f/255, 230.f/255, 1.f);
    GL_Color powerBarColourOn = colourBlindOn ? COLOR_CB_WHITE : COLOR_GREEN;

    //TODO: Move to constructor or initialization function later (SystemControl::OnInit seems most appropriate)
    if (!customWire)
    {
        customWire = G_->GetResources()->GetImageId("wireUI/wire_custom.png");
    }
    if (!customWire_connector)
    {
        customWire_connector = G_->GetResources()->CreateImagePrimitiveString("wireUI/wire_custom_connector.png", CUSTOM_WIRE_UI_OFFSET.x, CUSTOM_WIRE_UI_OFFSET.y, 0, COLOR_WHITE, 1.f, false);
    }
    if (!customWire_connector_cap)
    {
        customWire_connector_cap = G_->GetResources()->CreateImagePrimitiveString("wireUI/wire_custom_connector_cap.png", CUSTOM_WIRE_UI_OFFSET.x, CUSTOM_WIRE_UI_OFFSET.y, 0, COLOR_WHITE, 1.f, false);
    }

    if(G_->GetEventSystem()->PollEvent(11)){
        flashBatteryPower.Start(0);
        flashTracker.Start(0);
    }

    flashBatteryPower.Update();
    flashTracker.Update();
    if(flashBatteryPower.done) flashBatteryPower.Stop(false);

    //reactor wires rendering
    const int wiresMaskY = -9 * visibleBars + 1;
    CSurface::GL_SetStencilMode(STENCIL_SET, 1, 1);
    CSurface::GL_Translate(0, wiresMaskY, 0);
    CSurface::GL_RenderPrimitive(wiresMask);
    if (visibleBars < 4) // fix vanilla bug with mask not covering wires properly at low power
    {
        CSurface::GL_Translate(0, -36, 0);
        CSurface::GL_RenderPrimitive(wiresMask);
        CSurface::GL_Translate(0, 36, 0);
    }
    if (visibleBars < 1) // less ugly at 0 reactor
    {
        CSurface::GL_Translate(0, 36, 0);
        CSurface::GL_RenderPrimitive(wiresMask);
        CSurface::GL_Translate(0, -36, 0);
    }

    CSurface::GL_Translate(0, -wiresMaskY, 0);
    CSurface::GL_SetStencilMode(STENCIL_USE, 0, 1);
    CSurface::GL_RenderPrimitiveWithAlpha(wiresImage, greyOpacity);

    if(unusedPower){
        int unusedMaskY = (unusedPower > displayLevel) ? (-9 * displayLevel) : (-9 * unusedPower);
        CSurface::GL_SetStencilMode(STENCIL_SET, 1, 1);
        CSurface::GL_Translate(0, unusedMaskY, 0);
        CSurface::GL_RenderPrimitive(wiresMask);

        int unusedImageY = (unusedPower > displayLevel) ? (9 * displayLevel) : (9 * unusedPower);
        CSurface::GL_Translate(0, unusedImageY, 0);
        CSurface::GL_SetStencilMode(STENCIL_USE, 0, 1);
        CSurface::GL_RenderPrimitive(wiresImage);
    }

    CSurface::GL_SetStencilMode(STENCIL_IGNORE, 0, 0);


    //system wires rendering
    if(sysBoxes.size() > 7)
    {
        while(1)
        {
            currentSys = sysBoxes[startsAtTwo - 1]->pSystem;

            if(currentSys->GetNeedsPower()) {
                currentSysBox = sysBoxes[startsAtTwo - 2];
                sysBoxLocX = currentSysBox->location.x;
                sysBoxLocY = currentSysBox->location.y;
                CSurface::GL_Translate(sysBoxLocX, sysBoxLocY, 0);

                //generic wires for cases that do not occur with vanilla ordering:
                //Custom systems
                //Custom offsets
                //Drone system is not the last system
                if (currentSysBox->pSystem->iSystemType >= SYS_CUSTOM_FIRST || !SYS_EX(currentSysBox->pSystem)->usingDefaultOffset || currentSysBox->pSystem->GetId() == SYS_DRONES)
                {
                    currentSys = sysBoxes[startsAtTwo]->pSystem;
                    //Determine which connector primitive to use
                    GL_Primitive* connectorToUse = nullptr;
                    if(sysBoxes.size() <= startsAtTwo || currentSys->GetNeedsPower()) { 
                        //If not last system
                        connectorToUse = customWire_connector;
                    } else {
                        //Last system
                        connectorToUse = customWire_connector_cap;
                    }
                    //Calculate wire size for drones and weapons
                    int xOffset = SYS_EX(currentSysBox->pSystem)->xOffset;
                    if (currentSysBox->pSystem->GetId() == SYS_WEAPONS) xOffset += 97 * numWeaponSlots;
                    else if (currentSysBox->pSystem->GetId() == SYS_DRONES) xOffset += 97 * shipManager->myBlueprint.droneSlots;

                    //Render dynamically sized wire wire
                    float width = xOffset - connectorToUse->texture->width_;
                    width = std::max(0.f, width);
                    float alpha = unusedPower ? 1.f : greyOpacity;
                    GL_Color color(1.f, 1.f, 1.f, alpha);
                    CSurface::GL_BlitImage(customWire, CUSTOM_WIRE_UI_OFFSET.x, CUSTOM_WIRE_UI_OFFSET.y, width, customWire->height_, 0, color, false);
                    //Render connector
                    CSurface::GL_Translate(width, 0);
                    CSurface::GL_RenderPrimitiveWithAlpha(connectorToUse, alpha);
                    CSurface::GL_Translate(-width, 0);
                }

                else if(currentSysBox->HasButton()) {
                    currentSys = sysBoxes[startsAtTwo]->pSystem;
                    if(sysBoxes.size() <= startsAtTwo || currentSys->GetNeedsPower()) {
                        CSurface::GL_RenderPrimitiveWithAlpha(button, greyOpacity);
                        if(unusedPower) CSurface::GL_RenderPrimitive(button);
                    } else {
                        CSurface::GL_RenderPrimitiveWithAlpha(button_cap, greyOpacity);
                        if(unusedPower) CSurface::GL_RenderPrimitive(button_cap);
                    }
                } else {
                    currentSys = sysBoxes[startsAtTwo - 2]->pSystem;
                    sysID = currentSys->GetId();

                    //drone system wires
                    if(sysID == 3) {
                        if(numWeaponSlots == 2) droneSysWireImage = drone2;
                        else if(numWeaponSlots == 3) droneSysWireImage = drone3;
                        else if(numWeaponSlots == 4) droneSysWireImage = drone;
                        else
                        {
                            if (numWeaponSlots != droneN_n)
                            {
                                CSurface::GL_DestroyPrimitive(droneN);
                                droneN = G_->GetResources()->CreateImagePrimitiveString("wireUI/wire_456_" + std::to_string(shipManager->myBlueprint.weaponSlots) + "weapon_cap.png", 31, 31, 0, GL_Color(1.f, 1.f, 1.f, 1.f), 1.f, false);
                                droneN_n = numWeaponSlots;
                            }
                            droneSysWireImage = droneN;
                        }

                        CSurface::GL_RenderPrimitiveWithAlpha(droneSysWireImage, greyOpacity);
                        if(unusedPower) CSurface::GL_RenderPrimitive(droneSysWireImage);
                    } else {
                        currentSys = sysBoxes[startsAtTwo]->pSystem;
                        if(sysBoxes.size() <= startsAtTwo || currentSys->GetNeedsPower()) {
                            CSurface::GL_RenderPrimitiveWithAlpha(noButton, greyOpacity);
                            if(unusedPower) CSurface::GL_RenderPrimitive(noButton);
                        } else {
                            CSurface::GL_RenderPrimitiveWithAlpha(noButton_cap, greyOpacity);
                            if(unusedPower) CSurface::GL_RenderPrimitive(noButton_cap);
                        }
                    }
                }//hasButton else end
                CSurface::GL_Translate(-sysBoxLocX, -sysBoxLocY, 0);
            }//needsPower if end
            startsAtTwo++;
            if(sysBoxes.size() <= startsAtTwo) break;
        }//while(1) end
    }//sysBoxes.size > 7 end

    //reactor bars rendering
    if(!notEnoughPower->tracker.done) {
        bPowerWarningRunning = notEnoughPower->tracker.running;
        if(notEnoughPower->tracker.running && notEnoughPower->flash) bPowerWarningRunning = notEnoughPower->flashTracker.Progress(-1) < 0.5;
    }

    powerBars = SystemControl::GetPowerBars(28, 7, 2, false);
    CSurface::GL_PushMatrix();
    CSurface::GL_Translate(systemPowerPosition.x, systemPowerPosition.y, 0);

    for (int bar = 0; bar < visibleBars; ++bar)
    {
        if (bar < batteryEffPower)
        {
            const bool flash = flashBatteryPower.running && flashTracker.Progress(-1) > 0.5f && !colourBlindOn;
            CSurface::GL_RenderPrimitiveWithColor(powerBars->tiny[bar], flash ? COLOR_WHITE : powerBarColourOn);
            CSurface::GL_RenderPrimitiveWithColor(powerBars->empty[bar], borderColour);
        }
        else if (bar >= usableBars)
            CSurface::GL_RenderPrimitiveWithColor(powerBars->damaged[bar], blueColour);
        else if (bar >= unusedPower)
            CSurface::GL_RenderPrimitive(powerBars->empty[bar]);
        else if (bPowerWarningRunning)
            CSurface::GL_RenderPrimitive(powerBars->normal[bar]);
        else
            CSurface::GL_RenderPrimitiveWithColor(powerBars->normal[bar], powerBarColourOn);
    }

    const int overflow = AEIIHud::ReactorOverflow(maxPower, displayLevel);
    if (overflow > 0)
    {
        // Anchor the overflow to the actual bar stack, in the same HUD transform.
        CSurface::GL_SetColor(unusedPower > visibleBars ? powerBarColourOn : COLOR_WHITE);
        freetype::easy_printCenter(62, 14, -9 * visibleBars - 13, "+" + std::to_string(overflow));
    }
    CSurface::GL_PopMatrix();

    if(!notEnoughPower->tracker.done && notEnoughPower->tracker.running){
        CSurface::GL_PushMatrix();
        CSurface::GL_Translate(74, 66);
        notEnoughPower->OnRender();
        CSurface::GL_PopMatrix();
    }
}//hook end
