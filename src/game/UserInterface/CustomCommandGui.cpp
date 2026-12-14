#include "CustomCommandGui.h"
#include "AEIIHudLayout.h"
#include "CustomOptions.h"
#include "AEIILimitRules.h"
#include "AEIIShipLimits.h"
#include "CustomShipSelect.h"
#include <algorithm>

CustomCommandGui CustomCommandGui::instance = CustomCommandGui();

static int lastCrewPage = -1;
static int lastCrewCount = -1;

void CustomCommandGui::OnScrollWheel(float direction)
{
    int crewCount = G_->GetCrewFactory()->GetCrewCount(0);

    if (currentCrewPage > 0 && direction == -1.f)
    {
        currentCrewPage--;
    }
    if (currentCrewPage < maxPage && direction == 1.f)
    {
        currentCrewPage++;
    }
}

void CustomCommandGui::OnInit()
{
    crewDownButton = new Button();
    crewDownButton->OnInit("statusUI/button_crew_down", Point(39, 140));

    crewUpButton = new Button();
    crewUpButton->OnInit("statusUI/button_crew_up", Point(55, 140));
}

void CustomCommandGui::MouseMove(int mX, int mY)
{
    int crewCount = G_->GetCrewFactory()->GetCrewCount(0);

    if (maxPage > currentCrewPage)
    {
        crewDownButton->MouseMove(mX, mY, false);

        if (crewDownButton->bHover)
        {
            G_->GetMouseControl()->bForceTooltip = true;
            G_->GetMouseControl()->SetTooltip(G_->GetTextLibrary()->GetText("tooltip_crew_page_down"));
        }
    }

    if (currentCrewPage > 0)
    {
        crewUpButton->MouseMove(mX, mY, false);
        if (crewUpButton->bHover)
        {
            G_->GetMouseControl()->bForceTooltip = true;
            G_->GetMouseControl()->SetTooltip(G_->GetTextLibrary()->GetText("tooltip_crew_page_up"));
        }
    }
}

void CustomCommandGui::LButtonDown(int mX, int mY, bool shiftHeld)
{
    if (currentCrewPage > 0 && crewUpButton->bActive && crewUpButton->bHover)
    {
        currentCrewPage--;
    }
    if (currentCrewPage < maxPage && crewDownButton->bActive && crewDownButton->bHover)
    {
        currentCrewPage++;
    }
}

HOOK_METHOD(CrewControl, RButton, (int mX, int mY, bool shiftHeld) -> void)
{
    LOG_HOOK("HOOK_METHOD -> CrewControl::RButton -> Begin (CustomCommandGui.cpp)\n")
    const auto offset = AEIIHud::GetOffset("crew");
    mX -= offset.x;
    mY -= offset.y;
    super(mX, mY, shiftHeld);
    for (auto box : crewBoxes)
    {
        if (mX > box->box.x && mY > box->box.y && mX < box->box.x + box->box.w && mY < box->box.y + box->box.h)
        {
            CustomCommandGui::GetInstance()->draggingCrewMember = box->pCrew;
        }
    }
}

HOOK_METHOD(CrewControl, MouseMove, (int mX, int mY, int wX, int wY) -> void)
{
    LOG_HOOK("HOOK_METHOD -> CrewControl::MouseMove -> Begin (CustomCommandGui.cpp)\n")
    const auto offset = AEIIHud::GetOffset("crew");
    mX -= offset.x;
    mY -= offset.y;
    super(mX, mY, wX, wY);

    CrewMember *draggingCrewMember = CustomCommandGui::GetInstance()->draggingCrewMember;

    if (draggingCrewMember != nullptr && !crewBoxes.empty())
    {
        int index = (mY - AEIILimitRules::firstCrewY) / AEIILimitRules::crewSpacing;
        if (index < 0) index = 0;
        if (index >= crewBoxes.size()) index = crewBoxes.size()-1;
        if (crewBoxes[index]->pCrew == draggingCrewMember) return;
        G_->GetCrewFactory()->MoveCrewMemberToSpot(draggingCrewMember,crewBoxes[index]->pCrew);

        ClearCrewBoxes();
        UpdateCrewBoxes();
    }
}

void CustomCommandGui::RButtonUp(int mX, int mY, bool shiftHeld)
{
    draggingCrewMember = nullptr;
}

HOOK_METHOD(CApp, OnRButtonUp, (int x, int y) -> void)
{
    LOG_HOOK("HOOK_METHOD -> CApp::OnRButtonUp -> Begin (CustomCommandGui.cpp)\n")
    if (!langChooser.bOpen && !menu.bOpen)
    {
        Point pos = Point((int)((x - x_bar)*mouseModifier_x) - modifier_x, (int)((y - y_bar)*mouseModifier_y) - modifier_y);
        CustomCommandGui::GetInstance()->RButtonUp(pos.x, pos.y, shift_held);
    }
    super(x, y);
}

HOOK_METHOD(CrewBox, OnRender, () -> void)
{
    LOG_HOOK("HOOK_METHOD -> CrewBox::OnRender -> Begin (CustomCommandGui.cpp)\n")
    if (CustomCommandGui::GetInstance()->draggingCrewMember == pCrew)
    {
        MouseControl *mouseControl = G_->GetMouseControl();
        CSurface::GL_PushMatrix();
        const auto offset = AEIIHud::Translation();
        CSurface::GL_Translate(mouseControl->position.x - box.x - box.w/2 - offset.x,
            mouseControl->position.y - box.y - box.h/2 - offset.y);
        mouseHover = false;
        super();
        CSurface::GL_PopMatrix();
    }
    else
    {
        super();
    }
}

HOOK_METHOD(CrewBox, RenderIcon, () -> void)
{
    LOG_HOOK("HOOK_METHOD -> CrewBox::RenderIcon -> Begin (CustomCommandGui.cpp)\n")
    if (CustomCommandGui::GetInstance()->draggingCrewMember == pCrew)
    {
        MouseControl *mouseControl = G_->GetMouseControl();
        CSurface::GL_PushMatrix();
        const auto offset = AEIIHud::Translation();
        CSurface::GL_Translate(mouseControl->position.x - box.x - box.w/2 - offset.x,
            mouseControl->position.y - box.y - box.h/2 - offset.y);
        mouseHover = false;
        super();
        CSurface::GL_PopMatrix();
    }
    else
    {
        super();
    }
}

HOOK_METHOD(CrewBox, RenderLabels, () -> void)
{
    LOG_HOOK("HOOK_METHOD -> CrewBox::RenderLabels -> Begin (CustomCommandGui.cpp)\n")
    if (CustomCommandGui::GetInstance()->draggingCrewMember == pCrew)
    {
        MouseControl *mouseControl = G_->GetMouseControl();
        CSurface::GL_PushMatrix();
        const auto offset = AEIIHud::Translation();
        CSurface::GL_Translate(mouseControl->position.x - box.x - box.w/2 - offset.x,
            mouseControl->position.y - box.y - box.h/2 - offset.y);
        mouseHover = false;
        super();
        CSurface::GL_PopMatrix();
    }
    else
    {
        super();
    }
}

HOOK_METHOD(CrewBox, RenderCloneDying, () -> void)
{
    LOG_HOOK("HOOK_METHOD -> CrewBox::RenderCloneDying -> Begin (CustomCommandGui.cpp)\n")
    if (CustomCommandGui::GetInstance()->draggingCrewMember == pCrew)
    {
        MouseControl *mouseControl = G_->GetMouseControl();
        CSurface::GL_PushMatrix();
        const auto offset = AEIIHud::Translation();
        CSurface::GL_Translate(mouseControl->position.x - box.x - box.w/2 - offset.x,
            mouseControl->position.y - box.y - box.h/2 - offset.y);
        mouseHover = false;
        super();
        CSurface::GL_PopMatrix();
    }
    else
    {
        super();
    }
}

HOOK_METHOD(CrewBox, OnRenderSkillLevel, () -> void)
{
    LOG_HOOK("HOOK_METHOD -> CrewBox::OnRenderSkillLevel -> Begin (CustomCommandGui.cpp)\n")
    if (CustomCommandGui::GetInstance()->draggingCrewMember == pCrew)
    {
        MouseControl *mouseControl = G_->GetMouseControl();
        CSurface::GL_PushMatrix();
        const auto offset = AEIIHud::Translation();
        CSurface::GL_Translate(mouseControl->position.x - box.x - box.w/2 - offset.x,
            mouseControl->position.y - box.y - box.h/2 - offset.y);
        mouseHover = false;
        super();
        CSurface::GL_PopMatrix();
    }
    else
    {
        super();
    }
}

HOOK_METHOD(CrewControl, OnRender, () -> void)
{
    LOG_HOOK("HOOK_METHOD -> CrewControl::OnRender -> Begin (CustomCommandGui.cpp)\n")
    const AEIIHud::RenderScope layout("crew", {10, 140, 123, 32 + 30 * static_cast<int>(crewBoxes.size())});
    int crewCount = G_->GetCrewFactory()->GetCrewCount(0);

    if (crewCount == 0)
    {
        if (CustomOptionsManager::GetInstance()->droneSaveStations.currentValue && G_->GetShipManager(0)->HasSystem(SYS_DRONES))
        {
            saveStations.SetLocation(Point(24, 152));
            returnStations.SetLocation(Point(63, 152));
        }
        else
        {
            Point offscreen(INT_MIN, INT_MIN);
            saveStations.SetLocation(offscreen);
            returnStations.SetLocation(offscreen);
        }
    }

    super();

    auto gui = CustomCommandGui::GetInstance();

    int numPages = gui->maxPage;

    gui->crewDownButton->bActive = false;
    gui->crewUpButton->bActive = false;

    if (numPages > gui->currentCrewPage)
    {
        gui->crewDownButton->bActive = true;
        gui->crewDownButton->OnRender();

    }
    if (gui->currentCrewPage > 0)
    {
        gui->crewUpButton->bActive = true;
        gui->crewUpButton->OnRender();
    }
}

HOOK_METHOD(CrewControl, LinkShip, (ShipManager *ship) -> void)
{
    LOG_HOOK("HOOK_METHOD -> CrewControl::LinkShip -> Begin (CustomCommandGui.cpp)\n")
    CustomCommandGui::GetInstance()->currentCrewPage = 0;
    CustomCommandGui::GetInstance()->draggingCrewMember = nullptr;
    lastCrewPage = -1;
    super(ship);
}

HOOK_METHOD(CrewControl, UpdateCrewBoxes, () -> void)
{
    LOG_HOOK("HOOK_METHOD -> CrewControl::UpdateCrewBoxes -> Begin (CustomCommandGui.cpp)\n")
    static std::vector<CrewMember*> crewList = std::vector<CrewMember*>();

    crewList.clear();

    CrewMemberFactory *factory = G_->GetCrewFactory();

    bool hasMindOrder = shipManager && G_->GetShipManager(0) == shipManager && shipManager->HasAugmentation("MIND_ORDER");
    bool hasMindCrew = false;

    for (auto crew : factory->crewMembers)
    {
        if (crew->CountForVictory())
        {
            if (crew->iShipId == 0)
            {
                crewList.push_back(crew);
            }
            else if (crew->bMindControlled && hasMindOrder)
            {
                crewList.push_back(crew);
                hasMindCrew = true;
            }
        }
    }

    auto gui = CustomCommandGui::GetInstance();
    int perPage = AEIILimits::CrewPerPage(shipManager);
    // Preserve the single extra MIND_ORDER row only for the legacy layout.
    if (hasMindCrew && shipManager && !AEIILimits::HasOverride(shipManager, "crewPerPage")
        && !CustomShipSelect::GetInstance()->GetDefinition(shipManager->myBlueprint.blueprintName).hasCrewPerPage
        && crewList.size() <= static_cast<size_t>(perPage + 1)) ++perPage;

    const AEIILimitRules::CrewPage page(crewList.size(), perPage, gui->currentCrewPage);
    gui->maxPage = page.last;
    gui->currentCrewPage = page.page;
    if (gui->draggingCrewMember && std::find(crewList.begin(), crewList.end(), gui->draggingCrewMember) == crewList.end())
        gui->draggingCrewMember = nullptr;

    // Counts alone miss a death followed by recruitment or a reordered roster.
    bool unchanged = lastCrewPage == page.page && lastCrewCount == crewList.size()
        && crewBoxes.size() == static_cast<size_t>(page.visible);
    for (int i = 0; unchanged && i < page.visible; ++i)
        unchanged = crewBoxes[i]->pCrew == crewList[page.first + i];
    if (unchanged) return;

    selectedCrewBox = -1;
    ClearCrewBoxes();
    for (int i = 0; i < page.visible; ++i)
    {
        const int y = AEIILimitRules::firstCrewY + i * AEIILimitRules::crewSpacing;
        crewBoxes.push_back(new CrewBox(Point(10, y), crewList[page.first + i], i));
    }
    if (page.visible)
    {
        const int bottom = AEIILimitRules::firstCrewY + page.visible * AEIILimitRules::crewSpacing;
        saveStations.SetLocation(Point(24, bottom - 3));
        returnStations.SetLocation(Point(63, bottom - 3));
    }
    if (gui->crewUpButton && gui->crewDownButton)
    {
        gui->crewUpButton->bHover = gui->crewDownButton->bHover = false;
        gui->crewUpButton->bActive = page.page > 0;
        gui->crewDownButton->bActive = page.page < page.last;
    }
    lastCrewPage = page.page;
    lastCrewCount = crewList.size();
}

HOOK_METHOD(CrewMemberFactory, CreateCrewmember, (CrewBlueprint *bp, int shipId, bool intruder) -> CrewMember*)
{
    LOG_HOOK("HOOK_METHOD -> CrewMemberFactory::CreateCrewmember -> Begin (CustomCommandGui.cpp)\n")
    auto ret = super(bp, shipId, intruder);
    if (shipId == 0)
    {
        G_->GetCApp()->gui->crewControl.ClearCrewBoxes();
    }
    return ret;
}

HOOK_METHOD(CommandGui, MouseMove, (int mX, int mY) -> void)
{
    LOG_HOOK("HOOK_METHOD -> CommandGui::MouseMove -> Begin (CustomCommandGui.cpp)\n")
    super(mX, mY);

    const auto offset = AEIIHud::GetOffset("crew");
    CustomCommandGui::GetInstance()->MouseMove(mX - offset.x, mY - offset.y);

}
HOOK_METHOD(CommandGui, LButtonDown, (int mX, int mY, bool shiftHeld) -> void)
{
    LOG_HOOK("HOOK_METHOD -> CommandGui::LButtonDown -> Begin (CustomCommandGui.cpp)\n")
    super(mX, mY, shiftHeld);

    const auto offset = AEIIHud::GetOffset("crew");
    CustomCommandGui::GetInstance()->LButtonDown(mX - offset.x, mY - offset.y, shiftHeld);
}

HOOK_METHOD(CommandGui, constructor, () -> void)
{
    LOG_HOOK("HOOK_METHOD -> CommandGui::constructor -> Begin (CustomCommandGui.cpp)\n")
    super();
    CustomCommandGui::GetInstance()->gui = this;
}

HOOK_METHOD(CommandGui, OnInit, () -> void)
{
    LOG_HOOK("HOOK_METHOD -> CommandGui::OnInit -> Begin (CustomCommandGui.cpp)\n")
    super();
    CustomCommandGui::GetInstance()->OnInit();
}

HOOK_METHOD_PRIORITY(WorldManager, ModifyResources, -500, (LocationEvent *event) -> LocationEvent*)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> WorldManager::ModifyResources -> Begin (CustomCommandGui.cpp)\n")
    LocationEvent *ret = super(event);

    commandGui->crewControl.UpdateCrewBoxes();

    return ret;
}
