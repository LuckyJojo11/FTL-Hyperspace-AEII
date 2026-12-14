#include "AEIIHudLayout.h"
#include "CommandConsole.h"
#include <algorithm>
#include <set>

namespace
{
    using namespace AEIIHud;

    struct Element { const char *id; const char *label; };
    const Element elements[] = {
#if !defined(__linux__) || defined(__amd64__)
        {"ship.status", "Hülle, Schilde, Ausweichen, O₂"},
        {"resources", "Scrap, Treibstoff, Raketen, Drohnenteile"},
#endif
        {"warnings.intruder", "Enterwarnung"},
        {"warnings.oxygen", "Sauerstoffwarnung"},
        {"warnings.hull", "Hüllenwarnung"},
        {"warnings.incoming", "Warnung vor Beschuss"},
        {"crew", "Crew, Seiten und Stationsbuttons"},
#if !defined(__linux__) || defined(__amd64__)
        {"systems", "Systeme, Reaktor und Leitungen"},
#endif
        {"buttons.jump", "Sprung"},
        {"buttons.ship", "Schiff"},
        {"buttons.store", "Shop"},
        {"buttons.settings", "Einstellungen"},
        {"buttons.bottomRight", "Button-Gruppe unten rechts"},
        {"buttons.hyperspace", "Hyperspace"},
        {"buttons.autofire", "Autofire"},
        {"enemy.status", "Gegnerstatus"}
    };
    constexpr int elementCount = sizeof(elements) / sizeof(*elements);
    constexpr int layoutPageSize = 9;

    enum class Page { Edit, Menu, Layouts, SaveAs, Confirm };
    enum class Field { None, X, Y, Filename };
    struct Editor
    {
        CommandGui *gui = nullptr;
        bool paused = false;
        bool autoPaused = false;
        bool dragging = false;
        bool swallowRelease = false;
        bool controls = true;
        Page page = Page::Edit;
        Field field = Field::None;
        State dragStart;
        EditHistory history;
        std::set<std::string> selected;
        std::string primary, input, notice;
        Point pointer{0, 0}, dragOrigin{0, 0};
        std::map<std::string, Bounds> incoming, visible;
        Positions displayedPositions;
        std::vector<Bounds> currentSubsystems, subsystems;
        int layoutPage = 0;
    } editor;

    constexpr Bounds sidebar{16, 105, 296, 55 + elementCount * 22};
    constexpr Bounds panel{408, 120, 464, 420};

    const char *const menu[] = {
        "Bearbeitung fortsetzen", "Layout speichern", "Layout speichern unter …",
        "Layout wechseln", "Rückgängig", "Wiederholen", "Originallayout wiederherstellen",
        "Änderungen verwerfen", "Editor verlassen"
    };

    Bounds MenuRow(int row)
    {
        return {panel.x + 14, panel.y + 48 + 32 * row, panel.w - 28, 29};
    }

    Bounds ElementRow(int row)
    {
        return {sidebar.x + 8, sidebar.y + 49 + 22 * row, sidebar.w - 16, 21};
    }

    Bounds Inspector()
    {
        const auto it = editor.visible.find(editor.primary);
        const auto anchor = it != editor.visible.end() ? it->second : Bounds{960, 8, 40, 30};
        const int right = anchor.x + anchor.w + 10;
        const int left = anchor.x - 299;
        const int below = anchor.y + anchor.h + 9;
        if (right >= 315 && right + 289 <= 1270)
            return {right, std::max(64, std::min(anchor.y, 533)), 289, 133};
        if (left >= 315)
            return {left, std::max(64, std::min(anchor.y, 533)), 289, 133};
        return {std::max(320, std::min(anchor.x, 981)),
            anchor.y >= 206 ? anchor.y - 143 : std::max(64, std::min(below, 533)), 289, 133};
    }

    const char *LabelOf(const std::string &id)
    {
        for (const auto &element : elements)
            if (element.id == id) return element.label;
        return "";
    }

    void Commit(State old)
    {
        editor.history.Commit(std::move(old), Current());
    }

    void EndDrag()
    {
        if (!editor.dragging) return;
        editor.dragging = false;
        Commit(std::move(editor.dragStart));
    }

    void History(bool redo)
    {
        EndDrag();
        editor.history.Step(Current(), redo);
    }

    void Select(const std::string &id, bool multi)
    {
        const bool present = editor.selected.count(id) != 0;
        if (!multi && !present) editor.selected.clear();
        if (multi && present) editor.selected.erase(id);
        else if (!id.empty()) editor.selected.insert(id);
        editor.primary = editor.selected.count(id) ? id : editor.selected.empty() ? "" : *editor.selected.begin();
        editor.field = Field::None;
    }

    std::string Hit(Point point)
    {
        std::string id;
        int area = 0;
        for (const auto &entry : editor.visible)
        {
            const auto &r = entry.second;
            if (r.Contains(point.x, point.y) && (id.empty() || r.w * r.h < area
                || (r.w * r.h == area && entry.first == "buttons.hyperspace")))
            {
                id = entry.first;
                area = r.w * r.h;
            }
        }
        return id;
    }

    bool Intersects(Bounds a, Bounds b)
    {
        return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
    }

    bool CanPlace(const std::string &id, Offset value)
    {
        const auto it = editor.visible.find(id);
        if (it == editor.visible.end()) return true;
        auto bounds = it->second;
        const auto displayed = editor.displayedPositions.find(id);
        const auto before = displayed == editor.displayedPositions.end() ? Offset{} : displayed->second;
        bounds.x += value.x - before.x;
        bounds.y += value.y - before.y;
        if (bounds.x + bounds.w < 12 || bounds.x >= 1268 || bounds.y + bounds.h < 12 || bounds.y >= 708)
        {
            editor.notice = "Ein Teil des Elements muss auf dem Bildschirm bleiben.";
            return false;
        }
        if (id == "buttons.bottomRight" || id == "buttons.hyperspace" || id == "buttons.settings")
        {
            for (const auto &subsystem : editor.subsystems)
            {
                if (!Intersects(bounds, subsystem)) continue;
                editor.notice = "Hier befindet sich die Subsystemanzeige.";
                return false;
            }
        }
        else if (id == "systems")
        {
            const auto corner = editor.visible.find("buttons.bottomRight");
            if (corner != editor.visible.end())
            {
                for (auto subsystem : editor.subsystems)
                {
                    subsystem.x += value.x - before.x;
                    subsystem.y += value.y - before.y;
                    if (!Intersects(subsystem, corner->second)) continue;
                    editor.notice = "Hier befindet sich die Button-Gruppe unten rechts.";
                    return false;
                }
            }
        }
        return true;
    }

    void Move(const State &initial, int dx, int dy)
    {
        for (const auto &id : editor.selected)
        {
            // Moving a parent already moves these children.
            if ((id == "resources" || id == "warnings.intruder" || id == "warnings.oxygen" || id == "warnings.hull")
                && editor.selected.count("ship.status")) continue;
            if ((id == "buttons.hyperspace" || id == "buttons.settings") && editor.selected.count("buttons.bottomRight")) continue;
            const auto found = initial.positions.find(id);
            const auto start = found == initial.positions.end() ? Offset{} : found->second;
            Offset value{std::max(-maxOffset, std::min(start.x + dx, maxOffset)),
                         std::max(-maxOffset, std::min(start.y + dy, maxOffset))};
            if (!CanPlace(id, value)) continue;
            if (value == Offset{}) Current().positions.erase(id);
            else Current().positions[id] = value;
        }
    }

    void Stop()
    {
        EndDrag();
        auto app = G_->GetCApp();
        const bool sameGui = app && app->gui == editor.gui;
        if (sameGui)
        {
            editor.gui->bPaused = editor.paused;
            editor.gui->bAutoPaused = editor.autoPaused;
        }
        const bool swallowRelease = editor.swallowRelease;
        const auto mouse = editor.pointer;
        editor = Editor{};
        editor.swallowRelease = swallowRelease;
        if (sameGui && !app->menu.bOpen) app->gui->MouseMove(mouse.x, mouse.y);
        Remember();
    }

    void AcceptField()
    {
        if (editor.field == Field::Filename)
        {
            if (Export(editor.input))
            {
                editor.page = Page::Menu;
                editor.field = Field::None;
            }
            return;
        }
        if (editor.field == Field::None || editor.primary.empty()) return;
        int number;
        if (!ParseOffset(editor.input, number))
        {
            Message("Erlaubt sind ganze Zahlen von -1279 bis 1279.");
            return;
        }
        auto previous = Current();
        const auto old = GetOffset(editor.primary.c_str());
        // Direct entry edits the selected property of the primary element.
        const Offset value = editor.field == Field::X ? Offset{number, old.y} : Offset{old.x, number};
        if (!CanPlace(editor.primary, value)) return;
        Current().positions[editor.primary] = value;
        if (Current().positions[editor.primary] == Offset{}) Current().positions.erase(editor.primary);
        Commit(std::move(previous));
        editor.field = Field::None;
    }

    void ClickMenu(int x, int y)
    {
        for (int i = 0; i < 9; ++i)
        {
            if (!MenuRow(i).Contains(x, y)) continue;
            switch (i)
            {
            case 0: editor.page = Page::Edit; break;
            case 1: Export("hud.json"); break;
            case 2: editor.page = Page::SaveAs; editor.field = Field::Filename; editor.input.clear(); break;
            case 3: editor.page = Page::Layouts; ReloadList(); editor.layoutPage = 0; break;
            case 4: History(false); break;
            case 5: History(true); break;
            case 6: editor.page = Page::Confirm; break;
            case 7:
                editor.history.Discard(Current());
                editor.page = Page::Edit;
                editor.notice = "Änderungen dieser Sitzung verworfen.";
                break;
            case 8: Stop(); break;
            }
            return;
        }
    }

    void Click(Point p, bool shift)
    {
        editor.swallowRelease = true;
        const int x = p.x;
        const int y = p.y;
        if (editor.page == Page::Menu) return ClickMenu(x, y);
        if (editor.page == Page::SaveAs)
        {
            if (MenuRow(2).Contains(x, y)) AcceptField();
            if (MenuRow(3).Contains(x, y)) { editor.page = Page::Menu; editor.field = Field::None; }
            return;
        }
        if (editor.page == Page::Confirm)
        {
            if (MenuRow(1).Contains(x, y))
            {
                auto old = Current();
                Current() = {};
                Commit(std::move(old));
                editor.page = Page::Edit;
            }
            if (MenuRow(2).Contains(x, y)) editor.page = Page::Menu;
            return;
        }
        if (editor.page == Page::Layouts)
        {
            const auto names = Names();
            for (int i = 0; i < layoutPageSize; ++i)
            {
                const size_t index = editor.layoutPage * layoutPageSize + i;
                if (index >= names.size() || !MenuRow(i).Contains(x, y)) continue;
                auto previous = Current();
                Activate(names[index]);
                Commit(std::move(previous));
                editor.page = Page::Edit;
                return;
            }
            if (MenuRow(9).Contains(x, y)) Scroll(x < 640 ? 1.f : -1.f);
            if (MenuRow(10).Contains(x, y)) editor.page = Page::Menu;
            return;
        }

        if (editor.controls && sidebar.Contains(x, y))
        {
            for (int i = 0; i < elementCount; ++i)
                if (ElementRow(i).Contains(x, y)) Select(elements[i].id, shift);
            return;
        }

        const auto rect = Inspector();
        if (editor.controls && !editor.primary.empty() && rect.Contains(x, y))
        {
            if (y >= rect.y + 94)
            {
                auto previous = Current();
                for (const auto &id : editor.selected) Current().positions.erase(id);
                Commit(std::move(previous));
                editor.field = Field::None;
            }
            else if (y >= rect.y + 59)
            {
                editor.field = x < rect.x + rect.w / 2 ? Field::X : Field::Y;
                editor.input.clear();
            }
            return;
        }

        Select(Hit(p), shift);
        if (!shift && !editor.primary.empty())
        {
            editor.dragStart = Current();
            editor.dragOrigin = p;
            editor.dragging = true;
        }
    }

    void HandleKey(SDLKey key, bool shift, bool ctrl)
    {
        if (key == Settings::GetHotkey("console"))
        {
            EndDrag();
            editor.field = Field::None;
            editor.page = editor.page == Page::Edit ? Page::Menu : Page::Edit;
            return;
        }
        if (editor.field != Field::None)
        {
            if (key == SDLK_RETURN) AcceptField();
            else if (key == SDLK_BACKSPACE && !editor.input.empty()) editor.input.pop_back();
            else if (key == SDLK_ESCAPE) editor.field = Field::None;
            return;
        }

        if (ctrl && (key == SDLK_z || key == SDLK_y)) return History(key == SDLK_y);
        if (key == SDLK_ESCAPE)
        {
            EndDrag();
            if (editor.page == Page::Edit) Select("", false);
            else editor.page = Page::Edit;
            return;
        }
        if (editor.page != Page::Edit) return;
        if (key == SDLK_TAB) editor.controls = !editor.controls;
        if (editor.selected.empty()) return;
        const int step = shift ? 10 : 1;
        const int dx = key == SDLK_LEFT ? -step : key == SDLK_RIGHT ? step : 0;
        const int dy = key == SDLK_UP ? -step : key == SDLK_DOWN ? step : 0;
        if (!dx && !dy) return;
        EndDrag();
        auto previous = Current();
        Move(previous, dx, dy);
        Commit(std::move(previous));
    }

    void Box(Bounds r)
    {
        CSurface::GL_DrawRect(r.x, r.y, r.w, r.h, GL_Color(0.08f, 0.11f, 0.13f, 0.97f));
        CSurface::GL_DrawRectOutline(r.x, r.y, r.w, r.h, GL_Color(0.65f, 0.76f, 0.72f, 1.f), 1.f);
    }

    void Text(int x, int y, const std::string &text, int font = 10)
    {
        CSurface::GL_SetColor(COLOR_WHITE);
        freetype::easy_print(font, x, y, text);
    }

    void Row(Bounds r, const std::string &text, bool selected = false)
    {
        if (selected || r.Contains(editor.pointer.x, editor.pointer.y))
            CSurface::GL_DrawRect(r.x, r.y, r.w, r.h, GL_Color(0.26f, 0.34f, 0.35f, 0.94f));
        Text(r.x + 7, r.y + 4, text);
    }

    void DrawSelection()
    {
        const auto hover = Hit(editor.pointer);
        for (const auto &item : editor.visible)
        {
            const auto r = item.second;
            const bool selected = editor.selected.count(item.first) != 0;
            if (selected || hover == item.first)
                CSurface::GL_DrawRectOutline(r.x, r.y, r.w, r.h,
                    selected ? GL_Color(1.f, .85f, .43f, .95f) : GL_Color(.68f, .85f, .75f, .82f),
                    selected ? 2.f : 1.f);
        }
        if (!editor.controls) return;
        Box(sidebar);
        Text(sidebar.x + 13, sidebar.y + 9, "HUD-Layout", 12);
        Text(sidebar.x + 13, sidebar.y + 29, "Konsolentaste: Menü   Tab: Liste ausblenden");
        for (int i = 0; i < elementCount; ++i)
            Row(ElementRow(i), elements[i].label, editor.selected.count(elements[i].id) != 0);

        if (editor.primary.empty()) return;
        const auto r = Inspector();
        const auto offset = GetOffset(editor.primary.c_str());
        Box(r);
        Text(r.x + 9, r.y + 8, LabelOf(editor.primary));
        Text(r.x + 9, r.y + 29, editor.primary);
        Row({r.x + 6, r.y + 59, 135, 29}, "X  " + (editor.field == Field::X ? editor.input + "_" : std::to_string(offset.x)), editor.field == Field::X);
        Row({r.x + 147, r.y + 59, 135, 29}, "Y  " + (editor.field == Field::Y ? editor.input + "_" : std::to_string(offset.y)), editor.field == Field::Y);
        Row({r.x + 6, r.y + 96, r.w - 12, 29}, "Zurück an Originalposition");
    }

    void DrawMenu()
    {
        Box(panel);
        Text(panel.x + 15, panel.y + 15, "HUD-Layout  /  " + Current().name, 12);
        if (editor.page == Page::Menu)
        {
            for (int i = 0; i < 9; ++i) Row(MenuRow(i), menu[i]);
        }
        else if (editor.page == Page::SaveAs)
        {
            Row(MenuRow(0), "Dateiname (eine vorhandene Datei wird ersetzt)");
            Row(MenuRow(1), editor.input + "_", true);
            Row(MenuRow(2), "JSON exportieren");
            Row(MenuRow(3), "Abbrechen");
        }
        else if (editor.page == Page::Confirm)
        {
            Row(MenuRow(0), "Alle Positionen auf die aktuellen Standardwerte zurücksetzen?");
            Row(MenuRow(1), "Originallayout wiederherstellen");
            Row(MenuRow(2), "Abbrechen");
        }
        else
        {
            const auto names = Names();
            for (int i = 0; i < layoutPageSize; ++i)
            {
                const size_t index = editor.layoutPage * layoutPageSize + i;
                if (index < names.size()) Row(MenuRow(i), names[index], Current().name == names[index]);
            }
            Row(MenuRow(9), "< Vorherige Seite                           Nächste Seite >");
            Row(MenuRow(10), "Zurück");
        }
    }
}

bool AEIIHud::Bounds::Contains(int px, int py) const
{
    return px >= x && py >= y && px < x + w && py < y + h;
}

bool AEIIHud::Editing() { return editor.gui != nullptr; }

void AEIIHud::StartEditor(CommandGui *gui)
{
    if (Editing()) return;
    if (!gui || !gui->shipComplete || !gui->shipComplete->shipManager || gui->gameOverScreen.bOpen
        || gui->choiceBox.bOpen || gui->bHideUI || gui->shipComplete->shipManager->bJumping)
    {
        Message("Open the editor from the flight HUD.");
        return;
    }
    editor = Editor{};
    editor.gui = gui;
    editor.paused = gui->bPaused;
    editor.autoPaused = gui->bAutoPaused;
    editor.history.Begin(Current());
    editor.pointer = G_->GetMouseControl()->position;
    G_->GetMouseControl()->SetTooltip("");
    gui->bPaused = true;
}

void AEIIHud::Message(const std::string &message)
{
    if (Editing()) editor.notice = message;
    else PrintHelper::GetInstance()->AddMessage(message);
    hs_log_file("[AEII HUD] %s\n", message.c_str());
}

void AEIIHud::Record(const char *id, Bounds bounds)
{
    if (!Editing() || bounds.w <= 0 || bounds.h <= 0) return;
    const auto offset = GetOffset(id);
    const auto parent = Translation();
    bounds.x += offset.x + parent.x;
    bounds.y += offset.y + parent.y;
    auto inserted = editor.incoming.emplace(id, bounds);
    if (!inserted.second)
    {
        auto &old = inserted.first->second;
        const int right = std::max(old.x + old.w, bounds.x + bounds.w);
        const int bottom = std::max(old.y + old.h, bounds.y + bounds.h);
        old.x = std::min(old.x, bounds.x);
        old.y = std::min(old.y, bounds.y);
        old.w = right - old.x;
        old.h = bottom - old.y;
    }
}

void AEIIHud::Scroll(float amount)
{
    if (!Editing() || editor.page != Page::Layouts) return;
    const int last = (static_cast<int>(Names().size()) - 1) / layoutPageSize;
    editor.layoutPage = std::max(0, std::min(last, editor.layoutPage + (amount > 0 ? -1 : 1)));
}

void AEIIHud::RecordSubsystem(Bounds bounds)
{
    if (Editing()) editor.currentSubsystems.push_back(bounds);
}

void AEIIHud::DrawEditor()
{
    if (!Editing()) return;
    editor.visible.swap(editor.incoming);
    editor.incoming.clear();
    editor.displayedPositions = Current().positions;
    editor.subsystems.swap(editor.currentSubsystems);
    editor.currentSubsystems.clear();
    const auto color = CSurface::GL_GetColor();
    if (editor.page == Page::Edit) DrawSelection();
    else DrawMenu();

    if (!editor.notice.empty())
    {
        Box({16, 665, 1248, 42});
        CSurface::GL_SetColor(COLOR_WHITE);
        freetype::easy_printAutoNewlines(10, 25.f, 671.f, 1216, editor.notice);
    }
    CSurface::GL_SetColor(color);
}

HOOK_METHOD_PRIORITY(CApp, OnKeyDown, 99999, (SDLKey key) -> void)
{
    if (!AEIIHud::Editing()) return super(key);
    if (key == SDLK_LSHIFT || key == SDLK_RSHIFT) shift_held = true;
    if (key == SDLK_LCTRL || key == SDLK_RCTRL) lCtrl = true;
    HandleKey(key, shift_held, lCtrl);
}

HOOK_METHOD_PRIORITY(CApp, OnKeyUp, 99999, (SDLKey key) -> void)
{
    if (!AEIIHud::Editing()) return super(key);
    if (key == SDLK_LSHIFT || key == SDLK_RSHIFT) shift_held = false;
    if (key == SDLK_LCTRL || key == SDLK_RCTRL) lCtrl = false;
}

HOOK_METHOD_PRIORITY(CApp, OnTextInput, 99999, (int ch) -> void)
{
    if (!AEIIHud::Editing()) return super(ch);
    if (editor.field == Field::None || editor.input.size() >= 53) return;
    const bool number = ch == '-' || (ch >= '0' && ch <= '9');
    const bool name = ch == ' ' || ch == '_' || ch == '.'
        || (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z');
    if (number || (editor.field == Field::Filename && name)) editor.input.push_back(static_cast<char>(ch));
}

HOOK_METHOD_PRIORITY(CApp, OnTextEvent, 99999, (CEvent::TextEvent event) -> void)
{
    if (!AEIIHud::Editing()) super(event);
}

HOOK_METHOD_PRIORITY(CApp, OnMouseMove, 99999, (int x, int y, int dx, int dy, bool left, bool right, bool middle) -> void)
{
    if (!AEIIHud::Editing()) return super(x, y, dx, dy, left, right, middle);
    editor.pointer = TranslateMouse(x, y);
    G_->GetMouseControl()->position = editor.pointer;
    if (editor.dragging && left)
        Move(editor.dragStart, editor.pointer.x - editor.dragOrigin.x, editor.pointer.y - editor.dragOrigin.y);
    else EndDrag();
}

HOOK_METHOD_PRIORITY(CApp, OnLButtonDown, 99999, (int x, int y) -> void)
{
    if (!AEIIHud::Editing()) return super(x, y);
    editor.pointer = TranslateMouse(x, y);
    Click(editor.pointer, shift_held);
}

HOOK_METHOD_PRIORITY(CApp, OnLButtonUp, 99999, (int x, int y) -> void)
{
    if (!AEIIHud::Editing() && !editor.swallowRelease) return super(x, y);
    editor.swallowRelease = false;
    EndDrag();
}

HOOK_METHOD_PRIORITY(CApp, OnRButtonDown, 99999, (int x, int y) -> void)
{
    if (!AEIIHud::Editing()) super(x, y);
}

HOOK_METHOD_PRIORITY(CApp, OnRButtonUp, 99999, (int x, int y) -> void)
{
    if (!AEIIHud::Editing()) super(x, y);
}

HOOK_METHOD_PRIORITY(CApp, OnMButtonDown, 99999, (int x, int y) -> void)
{
    if (!AEIIHud::Editing()) super(x, y);
}

HOOK_METHOD_PRIORITY(CApp, OnLoop, 99999, () -> void)
{
    if (AEIIHud::Editing())
    {
        if (gui != editor.gui || menu.bOpen || !world || !world->bStartedGame || gui->gameOverScreen.bOpen) Stop();
        else gui->bPaused = true;
    }
    super();
}

HOOK_METHOD_PRIORITY(WorldManager, LoadGame, 99999, (const std::string &file) -> void)
{
    if (AEIIHud::Editing())
    {
        editor.history.Discard(Current());
        Stop();
    }
    super(file);
}

HOOK_METHOD_PRIORITY(MouseControl, OnRender, 99999, () -> void)
{
    AEIIHud::DrawEditor();
    super();
}
