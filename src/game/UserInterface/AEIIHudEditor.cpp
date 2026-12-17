#include "AEIIHudLayout.h"
#include "AEIIHudInputState.h"
#include "CommandConsole.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <exception>
#include <set>
#include <memory>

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
        {"systems", "Wire UI mit Waffen und Drohnen"},
        {"systems.subsystems", "Subsysteme"},
#endif
        {"buttons.jump", "Sprung"},
        {"buttons.ship", "Schiff"},
        {"buttons.store", "Shop"},
        {"buttons.settings", "Einstellungen"},
        {"buttons.events", "Event-Buttons unten rechts"},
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
        bool console = false;
        unsigned mouseMoves = 0;
        std::chrono::steady_clock::time_point lastMouseLog;
        bool firstDraw = true;
        std::chrono::steady_clock::time_point lastDraw;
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
        std::vector<std::string> incomingOrder, visibleOrder;
        std::vector<Bounds> currentSubsystems, subsystems;
        int layoutPage = 0;
        int elementScroll = 0;
    } editor;
    std::unique_ptr<TextInput> fieldInput;
    NumericInput numericInput;
    PointerCapture pointerCapture;
    MouseMoveDispatch mouseMoveDispatch;
    const char *forwardedMouseSource = nullptr;
    float diagnosticMouseX = 0.f, diagnosticMouseY = 0.f;
    EditorFrames frames;
    bool frameOpen = false;
    bool debugEditor = false;
    bool escapeHeld = false;
    std::set<SDLKey> capturedKeys;

    void Debug(const char *event)
    {
        if (debugEditor) hs_log_file("[AEII HUD input] %s\n", event);
    }

    bool ConsoleOpen()
    {
        return editor.gui && editor.console && editor.gui->inputBox.bOpen;
    }

    constexpr int visibleElementRows = 20;
    constexpr Bounds sidebar{16, 105, 296, 55 + visibleElementRows * 22};
    constexpr Bounds panel{408, 120, 464, 420};
    constexpr Bounds closeButton{1110, 68, 153, 27};

    const char *const menu[] = {
        "Bearbeitung fortsetzen", "Layout speichern", "Layout speichern unter …",
        "Layout wechseln", "Rückgängig", "Wiederholen", "Originallayout wiederherstellen",
        "Änderungen verwerfen", "Konsole öffnen", "Editor verlassen"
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
        if (id.find("buttons.event.") == 0) return "Event-Button";
        return "";
    }

    void Commit(State old)
    {
        editor.history.Commit(std::move(old), Current());
    }

    void EndDrag()
    {
        if (!pointerCapture.dragging) return;
        pointerCapture.EndDrag();
        Commit(std::move(editor.dragStart));
        Debug("Drag beendet");
    }

    void History(bool redo)
    {
        EndDrag();
        editor.history.Step(Current(), redo);
    }

    void Select(const std::string &id, bool multi)
    {
        if (fieldInput) fieldInput->Stop();
        const bool present = editor.selected.count(id) != 0;
        if (!multi && !present) editor.selected.clear();
        if (multi && present) editor.selected.erase(id);
        else if (!id.empty()) editor.selected.insert(id);
        editor.primary = editor.selected.count(id) ? id : editor.selected.empty() ? "" : *editor.selected.begin();
        editor.field = Field::None;
        if (debugEditor) hs_log_file("[AEII HUD input] Auswahl %s (%zu)\n", editor.primary.c_str(), editor.selected.size());
    }

    std::string Hit(Point point)
    {
        for (auto it = editor.visibleOrder.rbegin(); it != editor.visibleOrder.rend(); ++it)
        {
            const auto found = editor.visible.find(*it);
            if (found == editor.visible.end()) continue;
            auto bounds = found->second;
            const auto previous = editor.displayedPositions.find(*it);
            const auto before = previous == editor.displayedPositions.end() ? Offset{} : previous->second;
            const auto now = GetOffset(it->c_str());
            bounds.x += now.x - before.x;
            bounds.y += now.y - before.y;
            if (bounds.Contains(point.x, point.y)) return *it;
        }
        return "";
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
        if (id == "buttons.hyperspace" || id == "buttons.settings")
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
        Positions changes;
        for (const auto &id : editor.selected)
        {
            // Moving a parent already moves these children.
            if (id == "systems.subsystems" && editor.selected.count("systems")) continue;
            if (id.find("buttons.event.") == 0 && editor.selected.count("buttons.events")) continue;
            if ((id == "resources" || id == "warnings.intruder" || id == "warnings.oxygen" || id == "warnings.hull")
                && editor.selected.count("ship.status")) continue;
            const auto found = initial.positions.find(id);
            const auto start = found == initial.positions.end() ? Offset{} : found->second;
            const Offset value{start.x + dx, start.y + dy};
            if (value.x < -maxOffset || value.x > maxOffset || value.y < -maxOffset || value.y > maxOffset
                || !CanPlace(id, value)) return;
            changes.emplace(id, value);
        }
        for (const auto &change : changes)
        {
            if (change.second == Offset{}) Current().positions.erase(change.first);
            else Current().positions[change.first] = change.second;
        }
    }

    void Stop(const char *reason, bool remember = true)
    {
        if (!editor.gui) return;
        auto app = G_->GetCApp();
        auto owner = editor.gui;
        const bool sameGui = app && app->gui == owner;
        const bool closeConsole = sameGui && ConsoleOpen();
        // Release ownership before native calls or allocations that can fail.
        editor.gui = nullptr;
        if (fieldInput) fieldInput->Stop();
        pointerCapture.EndDrag();
        if (sameGui)
        {
            owner->bPaused = editor.paused;
            owner->bAutoPaused = editor.autoPaused;
        }
        if (debugEditor)
            hs_log_file("[AEII HUD input] Editor beendet (%s), Sperre aus, Pause %d/%d\n",
                reason, int(editor.paused), int(editor.autoPaused));
        if (sameGui && closeConsole) owner->inputBox.TextEvent(CEvent::TEXT_CANCEL);
        editor = Editor{};
        if (remember) Remember();
    }

    void BeginField(Field field, const std::string &value)
    {
        if (!fieldInput) fieldInput.reset(new TextInput(53, TextInput::ALLOW_ANY, ""));
        fieldInput->SetText(value);
        fieldInput->pos = static_cast<int>(fieldInput->text.size());
        fieldInput->Start();
        editor.field = field;
        editor.input = value;
        numericInput.Reset(value);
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
        if (fieldInput) fieldInput->Stop();
    }

    void ClickMenu(int x, int y)
    {
        for (int i = 0; i < 10; ++i)
        {
            if (!MenuRow(i).Contains(x, y)) continue;
            switch (i)
            {
            case 0: editor.page = Page::Edit; break;
            case 1: Export("hud.json"); break;
            case 2: editor.page = Page::SaveAs; BeginField(Field::Filename, ""); break;
            case 3: editor.page = Page::Layouts; ReloadList(); editor.layoutPage = 0; break;
            case 4: History(false); break;
            case 5: History(true); break;
            case 6: editor.page = Page::Confirm; break;
            case 7:
                editor.history.Discard(Current());
                editor.page = Page::Edit;
                editor.notice = "Änderungen dieser Sitzung verworfen.";
                break;
            case 8:
                EndDrag();
                editor.gui->inputBox.StartInput();
                editor.console = editor.gui->inputBox.bOpen;
                Debug(editor.console ? "Konsole geöffnet" : "Konsole konnte nicht geöffnet werden");
                break;
            case 9: Stop("Menü"); break;
            }
            return;
        }
    }

    void Click(Point p, bool shift)
    {
        const int x = p.x;
        const int y = p.y;
        if (closeButton.Contains(x, y)) return Stop("Schließen");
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
            for (int i = 0; i < visibleElementRows && i + editor.elementScroll < elementCount; ++i)
                if (ElementRow(i).Contains(x, y)) Select(elements[i + editor.elementScroll].id, shift);
            return;
        }

        const auto rect = Inspector();
        if (editor.controls && !editor.primary.empty() && rect.Contains(x, y))
        {
            if (Bounds{rect.x + 6, rect.y + 96, rect.w - 12, 29}.Contains(x, y))
            {
                auto previous = Current();
                for (const auto &id : editor.selected) Current().positions.erase(id);
                Commit(std::move(previous));
                editor.field = Field::None;
            }
            else if (Bounds{rect.x + 6, rect.y + 59, 135, 29}.Contains(x, y)
                || Bounds{rect.x + 147, rect.y + 59, 135, 29}.Contains(x, y))
            {
                const auto offset = GetOffset(editor.primary.c_str());
                const Field field = x < rect.x + rect.w / 2 ? Field::X : Field::Y;
                BeginField(field, std::to_string(field == Field::X ? offset.x : offset.y));
            }
            return;
        }

        Select(Hit(p), shift);
        if (!shift && !editor.primary.empty())
        {
            editor.dragStart = Current();
            editor.dragOrigin = p;
            pointerCapture.BeginDrag();
            Debug("Drag begonnen");
        }
    }

    bool IsConsoleKey(SDLKey key)
    {
        return LowerEditorLetter(static_cast<int>(key)) == LowerEditorLetter(static_cast<int>(Settings::GetHotkey("console")));
    }

    void HandleKey(SDLKey key, bool shift, bool ctrl, bool repeat)
    {
        if (editor.field == Field::None && IsConsoleKey(key))
        {
            if (repeat) return;
            EndDrag();
            editor.field = Field::None;
            editor.page = editor.page == Page::Edit ? Page::Menu : Page::Edit;
            Debug(editor.page == Page::Menu ? "Editormenü geöffnet" : "Editormenü geschlossen");
            return;
        }
        const int letter = LowerEditorLetter(static_cast<int>(key));
        if (editor.field != Field::None)
        {
            if ((key == SDLK_RETURN || key == SDLK_KP_ENTER) && !repeat) AcceptField();
            else if (key == SDLK_ESCAPE) { editor.field = Field::None; if (fieldInput) fieldInput->Stop(); }
            // Editing commands and characters arrive through FTL text events.
            // Keycodes are layout-dependent and must never produce text here.
            return;
        }

        if (ctrl && (letter == SDLK_z || letter == SDLK_y)) return History(letter == SDLK_y);
        if (key == SDLK_ESCAPE)
        {
            EndDrag();
            if (editor.page == Page::Edit) Select("", false);
            else editor.page = Page::Edit;
            return;
        }
        if (editor.page != Page::Edit) return;
        if (key == SDLK_TAB && !repeat) editor.controls = !editor.controls;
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
            auto r = item.second;
            const auto old = editor.displayedPositions.find(item.first);
            const auto before = old == editor.displayedPositions.end() ? Offset{} : old->second;
            const auto now = GetOffset(item.first.c_str());
            r.x += now.x - before.x;
            r.y += now.y - before.y;
            const bool selected = editor.selected.count(item.first) != 0;
            if (selected || hover == item.first)
                CSurface::GL_DrawRectOutline(r.x, r.y, r.w, r.h,
                    selected ? GL_Color(1.f, .85f, .43f, .95f) : GL_Color(.68f, .85f, .75f, .82f),
                    selected ? 2.f : 1.f);
        }
        if (!hover.empty() && (!editor.controls || !sidebar.Contains(editor.pointer.x, editor.pointer.y))
            && (editor.primary.empty() || !editor.controls || !Inspector().Contains(editor.pointer.x, editor.pointer.y)))
        {
            const Bounds tip{std::max(0, std::min(editor.pointer.x + 14, 1018)),
                std::max(0, std::min(editor.pointer.y + 20, 688)), 262, 25};
            Box(tip);
            Text(tip.x + 6, tip.y + 4, LabelOf(hover));
        }
        if (!editor.controls) return;
        Box(sidebar);
        Text(sidebar.x + 13, sidebar.y + 9, "HUD-Layout", 12);
        Text(sidebar.x + 13, sidebar.y + 29, "Konsolentaste: Menü   Strg+Esc: Beenden");
        for (int i = 0; i < visibleElementRows && i + editor.elementScroll < elementCount; ++i)
        {
            const auto &element = elements[i + editor.elementScroll];
            const bool visible = editor.visible.count(element.id) != 0;
            Row(ElementRow(i), std::string(visible ? "• " : "○ ") + element.label,
                editor.selected.count(element.id) != 0);
        }

        if (editor.primary.empty()) return;
        const auto r = Inspector();
        const auto offset = GetOffset(editor.primary.c_str());
        Box(r);
        Text(r.x + 9, r.y + 8, LabelOf(editor.primary));
        Text(r.x + 9, r.y + 29, editor.primary);
        const auto bounds = editor.visible.find(editor.primary);
        if (bounds != editor.visible.end())
        {
            const auto shown = editor.displayedPositions.find(editor.primary);
            const auto old = shown == editor.displayedPositions.end() ? Offset{} : shown->second;
            Text(r.x + 9, r.y + 44, "Pos " + std::to_string(bounds->second.x + offset.x - old.x) + ", "
                + std::to_string(bounds->second.y + offset.y - old.y) + "  "
                + std::to_string(bounds->second.w) + "×" + std::to_string(bounds->second.h));
        }
        else Text(r.x + 9, r.y + 44, "Momentan unsichtbar");
        Row({r.x + 6, r.y + 59, 135, 29}, "ΔX " + (editor.field == Field::X ? "" : std::to_string(offset.x)), editor.field == Field::X);
        Row({r.x + 147, r.y + 59, 135, 29}, "ΔY " + (editor.field == Field::Y ? "" : std::to_string(offset.y)), editor.field == Field::Y);
        if (editor.field != Field::None && fieldInput)
        {
            fieldInput->OnLoop();
            fieldInput->OnRender(10, Point(r.x + (editor.field == Field::X ? 27 : 168), r.y + 66));
        }
        Row({r.x + 6, r.y + 96, r.w - 12, 29}, "Zurück an Originalposition");
    }

    void DrawMenu()
    {
        Box(panel);
        Text(panel.x + 15, panel.y + 15, "HUD-Layout  /  " + Current().name, 12);
        if (editor.page == Page::Menu)
        {
            for (int i = 0; i < 10; ++i) Row(MenuRow(i), menu[i]);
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
    if (Editing()) return Message("HUD editor is already open.");
    auto app = G_->GetCApp();
    auto mouse = G_->GetMouseControl();
    if (!app || app->menu.bOpen || !app->world || !app->world->bStartedGame || !mouse
        || !gui || app->gui != gui || !gui->shipComplete || !gui->shipComplete->shipManager || gui->gameOverScreen.bOpen
        || gui->menuBox.bOpen || gui->optionsBox.bOpen
        || gui->choiceBox.bOpen || gui->bHideUI || gui->shipComplete->shipManager->bJumping)
    {
        Message("Open the editor from the flight HUD.");
        return;
    }
    try
    {
        editor = Editor{};
        editor.history.Begin(Current());
        editor.pointer = mouse->position;
        mouse->SetTooltip("");
        mouse->bForceTooltip = false;
    }
    catch (const std::exception &error)
    {
        hs_log_file("[AEII HUD] Initialisierung fehlgeschlagen: %s\n", error.what());
        return;
    }
    frames = {};
    editor.lastDraw = std::chrono::steady_clock::now();
    editor.gui = gui;
    editor.paused = gui->bPaused;
    editor.autoPaused = gui->bAutoPaused;
    gui->bPaused = true;
    if (debugEditor)
        hs_log_file("[AEII HUD input] Editor aktiv, Sperre an, Pause vorher %d/%d\n",
            int(editor.paused), int(editor.autoPaused));
}

void AEIIHud::CloseEditor()
{
    if (Editing()) Stop("Kommando");
    Message("HUD editor closed.");
}

void AEIIHud::EditorStatus()
{
    const char *page = "closed";
    if (Editing())
    {
        switch (editor.page)
        {
        case Page::Edit: page = "edit"; break;
        case Page::Menu: page = "menu"; break;
        case Page::Layouts: page = "layouts"; break;
        case Page::SaveAs: page = "export"; break;
        case Page::Confirm: page = "confirm reset"; break;
        }
    }
    Message(std::string("HUD editor ") + (Editing() ? "active" : "closed")
        + ", layout " + Current().name + ", console " + (ConsoleOpen() ? "open" : "closed")
        + ", view " + page
        + ", captured input " + (Editing() ? "on" : "off")
        + ", elements " + std::to_string(editor.visible.size())
        + ", selection " + (editor.primary.empty() ? "-" : editor.primary)
        + ", dragging " + (pointerCapture.dragging ? "yes" : "no")
        + ", debug " + (debugEditor ? "on" : "off"));
}

void AEIIHud::SetEditorDebug(bool enabled)
{
    debugEditor = enabled;
    Message(enabled ? "HUD editor debug on." : "HUD editor debug off.");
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
    editor.incomingOrder.erase(std::remove(editor.incomingOrder.begin(), editor.incomingOrder.end(), id),
        editor.incomingOrder.end());
    editor.incomingOrder.emplace_back(id);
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
    if (!Editing()) return;
    if (editor.page == Page::Edit && sidebar.Contains(editor.pointer.x, editor.pointer.y))
    {
        editor.elementScroll = std::max(0, std::min(std::max(0, elementCount - visibleElementRows),
            editor.elementScroll + (amount > 0 ? -1 : 1)));
        return;
    }
    if (editor.page != Page::Layouts) return;
    const int last = (static_cast<int>(Names().size()) - 1) / layoutPageSize;
    editor.layoutPage = std::max(0, std::min(last, editor.layoutPage + (amount > 0 ? -1 : 1)));
}

void AEIIHud::RecordSubsystem(Bounds bounds)
{
    if (Editing()) editor.currentSubsystems.push_back(bounds);
}

namespace
{
    void DrawEditorLayer(bool cursor)
    {
        if (!AEIIHud::Editing() || !frameOpen || !frames.Claim(cursor)) return;
        editor.lastDraw = std::chrono::steady_clock::now();
        if (editor.firstDraw)
        {
            Debug(cursor ? "Overlay im Cursorpfad" : "Overlay nach RenderStatic");
            editor.firstDraw = false;
        }
        const auto color = CSurface::GL_GetColor();
        try
        {
            if (!ConsoleOpen())
            {
                if (editor.page == Page::Edit) DrawSelection();
                else DrawMenu();
            }
            Box(closeButton);
            Row(closeButton, "Schließen  (Strg+Esc)");
            if (!editor.notice.empty())
            {
                Box({16, 665, 1248, 42});
                CSurface::GL_SetColor(COLOR_WHITE);
                freetype::easy_printAutoNewlines(10, 25.f, 671.f, 1216, editor.notice);
            }
            // The overlay can cover the normal software cursor on opaque panels.
            const auto p = editor.pointer;
            CSurface::GL_DrawRect(p.x - 4, p.y, 9, 1, COLOR_WHITE);
            CSurface::GL_DrawRect(p.x, p.y - 4, 1, 9, COLOR_WHITE);
        }
        catch (const std::exception &error)
        {
            CSurface::GL_SetColor(color);
            hs_log_file("[AEII HUD] Overlay fehlgeschlagen: %s\n", error.what());
            Stop("Renderfehler", false);
            return;
        }
        CSurface::GL_SetColor(color);
    }

    bool IsFlight(const CApp &app)
    {
        return app.gui && app.gui == editor.gui && app.world && app.world->bStartedGame
            && !app.menu.bOpen && !app.langChooser.bOpen && !app.gui->bHideUI
            && !app.gui->choiceBox.bOpen && !app.gui->gameOverScreen.bOpen
            && !app.gui->menuBox.bOpen && !app.gui->optionsBox.bOpen;
    }

    // Same conversion as the existing crew and system input hooks.
    Point ToHud(const CApp &app, int x, int y)
    {
        return Point(HudCoordinate(x, app.x_bar, app.mouseModifier_x, app.modifier_x),
            HudCoordinate(y, app.y_bar, app.mouseModifier_y, app.modifier_y));
    }

    enum class MouseAction { Move, Press, Release };
    void RoutePointer(CApp &app, MouseAction action, Point hud, const char *source, const Point *screen = nullptr)
    {
        if (action == MouseAction::Move && !mouseMoveDispatch.Claim()) return;

        editor.pointer = hud;
        auto mouse = G_->GetMouseControl();
        const Point previous = mouse ? mouse->position : hud;
        if (mouse) mouse->position = hud;
        if (action == MouseAction::Move)
        {
            ++editor.mouseMoves;
            const auto now = std::chrono::steady_clock::now();
            if (debugEditor && (editor.mouseMoves <= 10 || now - editor.lastMouseLog >= std::chrono::milliseconds(750)))
            {
                const Point original = screen ? *screen : hud;
                const auto hit = ConsoleOpen() ? std::string{} : Hit(hud);
                hs_log_file("[AEII HUD input] %s MOUSE_MOVE #%u verarbeitet, %s=(%d,%d), HUD=(%d,%d), MouseControl=(%d,%d)->(%d,%d), Hover=%s\n",
                    source, editor.mouseMoves, screen ? "Fenster" : "bereits logisch", original.x, original.y,
                    hud.x, hud.y, previous.x, previous.y, hud.x, hud.y, hit.empty() ? "-" : hit.c_str());
                if (forwardedMouseSource)
                    hs_log_file("[AEII HUD input] %s MOUSE_MOVE an FTL weitergeleitet, unbenutztes Payload als float=(%.9g,%.9g)\n",
                        forwardedMouseSource, diagnosticMouseX, diagnosticMouseY);
                editor.lastMouseLog = now;
            }
            if (pointerCapture.dragging && pointerCapture.down)
                Move(editor.dragStart, hud.x - editor.dragOrigin.x, hud.y - editor.dragOrigin.y);
            return;
        }

        if (debugEditor)
        {
            const Point original = screen ? *screen : hud;
            const auto hit = Hit(hud);
            hs_log_file("[AEII HUD input] %s %s abgefangen, %s=(%d,%d), HUD=(%d,%d), MouseControl=(%d,%d)->(%d,%d), Element=%s\n",
                source, action == MouseAction::Press ? "MOUSE_LMB_DOWN" : "MOUSE_LMB_UP",
                screen ? "Fenster" : "letzter logischer Cursor", original.x, original.y, hud.x, hud.y,
                previous.x, previous.y, hud.x, hud.y, hit.empty() ? "-" : hit.c_str());
        }
        if (action == MouseAction::Press)
        {
            EndDrag();
            pointerCapture.Press();
            if (!ConsoleOpen() || closeButton.Contains(hud.x, hud.y))
                Click(hud, app.lCtrl || app.shift_held);
        }
        else
        {
            if (pointerCapture.dragging)
                Move(editor.dragStart, hud.x - editor.dragOrigin.x, hud.y - editor.dragOrigin.y);
            EndDrag();
            pointerCapture.Release();
        }
    }

    void TypeCharacter(int ch)
    {
        if (ConsoleOpen()) editor.gui->inputBox.TextInput(ch);
        else if (editor.field != Field::None && fieldInput)
        {
            if (debugEditor) hs_log_file("[AEII HUD input] Text field character U+%04X\n", ch);
            if (editor.field == Field::Filename)
            {
                fieldInput->OnTextInput(ch);
                editor.input = fieldInput->GetText();
            }
            else if ((ch >= '0' && ch <= '9') || ch == '-')
            {
                numericInput.Insert(static_cast<char>(ch));
                editor.input = numericInput.text;
                fieldInput->SetText(editor.input);
                fieldInput->pos = static_cast<int>(numericInput.cursor);
            }
        }
    }

    void ConsoleTextEvent(CEvent::TextEvent event)
    {
        if (!ConsoleOpen())
        {
            if (editor.field == Field::None || !fieldInput) return;
            if (event == CEvent::TEXT_CONFIRM) { AcceptField(); return; }
            if (event == CEvent::TEXT_CANCEL) { editor.field = Field::None; fieldInput->Stop(); return; }
            if (editor.field != Field::Filename)
            {
                switch (event)
                {
                case CEvent::TEXT_CLEAR: numericInput.Clear(); break;
                case CEvent::TEXT_BACKSPACE: numericInput.Backspace(); break;
                case CEvent::TEXT_DELETE: numericInput.Delete(); break;
                case CEvent::TEXT_LEFT: numericInput.Left(); break;
                case CEvent::TEXT_RIGHT: numericInput.Right(); break;
                case CEvent::TEXT_HOME: numericInput.cursor = 0; break;
                case CEvent::TEXT_END: numericInput.cursor = numericInput.text.size(); break;
                default: return;
                }
                editor.input = numericInput.text;
                fieldInput->SetText(editor.input);
                fieldInput->pos = static_cast<int>(numericInput.cursor);
                return;
            }
            fieldInput->OnTextEvent(event);
            editor.input = fieldInput->GetText();
            return;
        }
        editor.gui->inputBox.TextEvent(event);
        if (event == CEvent::TEXT_CONFIRM || event == CEvent::TEXT_CANCEL)
        {
            Debug("Konsole geschlossen");
            if (AEIIHud::Editing()) editor.console = false;
        }
    }

    bool RouteKey(CApp &app, SDLKey key, bool pressed, bool repeat, const char *source)
    {
        const bool active = AEIIHud::Editing();
        const auto capturedKey = static_cast<SDLKey>(LowerEditorLetter(static_cast<int>(key)));
        if (key == SDLK_ESCAPE && escapeHeld)
        {
            if (!pressed) escapeHeld = false;
            return true;
        }
        // The emergency route does not need editor widgets, a render frame or
        // an allocation in the captured-key set.
        if (active && pressed && key == SDLK_ESCAPE && app.lCtrl)
        {
            escapeHeld = true;
            Stop("Strg+Esc", false);
            return true;
        }
        if (!active && !capturedKeys.count(capturedKey)) return false;
        if (!active && pressed && repeat) return true;
        if (!active && pressed)
        {
            capturedKeys.erase(capturedKey);
            return false;
        }
        repeat = repeat || (pressed && capturedKeys.count(capturedKey));
        if (pressed) capturedKeys.insert(capturedKey);
        else capturedKeys.erase(capturedKey);

        if (key == SDLK_LSHIFT || key == SDLK_RSHIFT)
            app.shift_held = pressed || capturedKeys.count(SDLK_LSHIFT) || capturedKeys.count(SDLK_RSHIFT);
        if (key == SDLK_LCTRL || key == SDLK_RCTRL)
            app.lCtrl = pressed || capturedKeys.count(SDLK_LCTRL) || capturedKeys.count(SDLK_RCTRL);

        if (!active || !pressed) return true;
        if (debugEditor && (!repeat || editor.field != Field::None)) hs_log_file("[AEII HUD input] %s Taste %d, Strg %d, Shift %d\n",
            source, static_cast<int>(key), int(app.lCtrl), int(app.shift_held));

        if (ConsoleOpen())
        {
            if (!repeat && (key == SDLK_ESCAPE || IsConsoleKey(key)))
                ConsoleTextEvent(CEvent::TEXT_CANCEL);
            else if (!repeat && (key == SDLK_RETURN || key == SDLK_KP_ENTER))
                ConsoleTextEvent(CEvent::TEXT_CONFIRM);
            else if (key == SDLK_UP)
            {
                auto text = CommandConsole::GetInstance()->textInput;
                if (text)
                {
                    text->SetText(editor.gui->inputBox.inputText);
                    text->pos = text->text.size();
                }
            }
            return true;
        }
        HandleKey(key, app.shift_held, app.lCtrl, repeat);
        return true;
    }

    template<class Payload> Payload InputPayload(const InputEvent &event)
    {
        Payload result{};
        static_assert(sizeof(Payload) <= sizeof(event.event), "FTL input payload exceeds its storage");
        std::memcpy(&result, &event.event, sizeof(result));
        return result;
    }
}

bool AEIIHud::RouteEditorEvent(CApp &app, const InputEvent &event, const char *source)
{
    if (Editing() && app.gui != editor.gui) Stop("Flugansicht gewechselt", false);
    if (event.type == INPUT_EVENT_KEYBOARD)
    {
        const auto data = InputPayload<KeyboardInputEvent>(event);
        const bool down = event.detail == INPUT_KEYBOARD_KEY_DOWN || event.detail == INPUT_KEYBOARD_SYSTEM_KEY_DOWN;
        return RouteKey(app, static_cast<SDLKey>(data.key), down, data.is_repeat != 0, source);
    }
    if (!Editing())
    {
        if (event.type == INPUT_EVENT_TEXT && escapeHeld && event.detail == INPUT_TEXT_CANCELLED) return true;
        if (event.type == INPUT_EVENT_MOUSE && event.detail == INPUT_MOUSE_LMB_DOWN) pointerCapture.Release();
        if (event.type == INPUT_EVENT_MOUSE && event.detail == INPUT_MOUSE_LMB_UP) return pointerCapture.Release();
        return false;
    }

    if (event.type == INPUT_EVENT_MOUSE)
    {
        switch (event.detail)
        {
        case INPUT_MOUSE_MOVE:
            // Let FTL translate the event into its native mouse callbacks.
            return false;
        case INPUT_MOUSE_LMB_DOWN:
            RoutePointer(app, MouseAction::Press, editor.pointer, source);
            break;
        case INPUT_MOUSE_LMB_UP:
            RoutePointer(app, MouseAction::Release, editor.pointer, source);
            break;
        case INPUT_MOUSE_SCROLL_V:
        {
            const float amount = InputPayload<MouseInputEvent>(event).scroll;
            if (!ConsoleOpen() && std::isfinite(amount) && amount != 0.f) Scroll(amount);
            break;
        }
        default: break; // Other mouse buttons stay blocked.
        }
        return true;
    }

    if (event.type == INPUT_EVENT_TEXT)
    {
        switch (event.detail)
        {
        case INPUT_TEXT_INPUT: TypeCharacter(InputPayload<TextInputEvent>(event).ch); break;
        case INPUT_TEXT_DONE:
            if (ConsoleOpen()) ConsoleTextEvent(CEvent::TEXT_CONFIRM);
            else if (editor.field != Field::None) AcceptField();
            break;
        case INPUT_TEXT_CANCELLED:
            if (ConsoleOpen()) ConsoleTextEvent(CEvent::TEXT_CANCEL);
            else if (editor.field == Field::Filename) ConsoleTextEvent(CEvent::TEXT_CANCEL);
            break;
        case INPUT_TEXT_CLEAR: ConsoleTextEvent(CEvent::TEXT_CLEAR); break;
        case INPUT_TEXT_BACKSPACE: ConsoleTextEvent(CEvent::TEXT_BACKSPACE); break;
        case INPUT_TEXT_DELETE: ConsoleTextEvent(CEvent::TEXT_DELETE); break;
        case INPUT_TEXT_CURSOR_LEFT: ConsoleTextEvent(CEvent::TEXT_LEFT); break;
        case INPUT_TEXT_CURSOR_RIGHT: ConsoleTextEvent(CEvent::TEXT_RIGHT); break;
        case INPUT_TEXT_CURSOR_HOME: ConsoleTextEvent(CEvent::TEXT_HOME); break;
        case INPUT_TEXT_CURSOR_END: ConsoleTextEvent(CEvent::TEXT_END); break;
        default: break;
        }
        return true;
    }

    return event.type == INPUT_EVENT_TOUCH || event.type == INPUT_EVENT_JOYSTICK;
}

bool AEIIHud::BeginEditorMouseMove(const InputEvent &event, const char *source)
{
    if (!Editing() || event.type != INPUT_EVENT_MOUSE || event.detail != INPUT_MOUSE_MOVE) return false;
    mouseMoveDispatch.Begin();
    if (mouseMoveDispatch.depth == 1)
    {
        forwardedMouseSource = source;
        if (debugEditor)
        {
            // Diagnose the original bytes using the binding's declared type.
            // These values never set the position of a cursor.
            const auto payload = InputPayload<MouseInputEvent>(event);
            diagnosticMouseX = payload.x;
            diagnosticMouseY = payload.y;
        }
    }
    return true;
}

void AEIIHud::FinishEditorMouseMove()
{
    const bool sampleNativeCursor = mouseMoveDispatch.End();
    if (sampleNativeCursor && Editing())
    {
        auto app = G_->GetCApp();
        auto mouse = G_->GetMouseControl();
        if (app && app->gui == editor.gui && mouse)
            RoutePointer(*app, MouseAction::Move, mouse->position, "MouseControl nach FTL-Dispatch");
    }
    if (!mouseMoveDispatch.depth) forwardedMouseSource = nullptr;
}

// Linux x86 exposes CEvent::OnEvent only. Its existing hook uses the same router.
#if !defined(__linux__) || defined(__amd64__)
HOOK_METHOD_PRIORITY(CApp, OnEvent, -100000, (const InputEvent *event) -> void)
{
    if (event && AEIIHud::RouteEditorEvent(*this, *event, "CApp::OnEvent")) return;
    if (event && AEIIHud::BeginEditorMouseMove(*event, "CApp::OnEvent"))
    {
        super(event);
        AEIIHud::FinishEditorMouseMove();
        return;
    }
    super(event);
}
#endif

// Direct virtual calls may bypass the raw event route. The routes consume their
// event before calling super, so an input is never processed by both.
HOOK_METHOD_PRIORITY(CApp, OnKeyDown, -100000, (SDLKey key) -> void)
{
    if (!RouteKey(*this, key, true, false, "CApp::OnKeyDown")) super(key);
}

HOOK_METHOD_PRIORITY(CApp, OnKeyUp, -100000, (SDLKey key) -> void)
{
    if (!RouteKey(*this, key, false, false, "CApp::OnKeyUp")) super(key);
}

HOOK_METHOD_PRIORITY(CommandGui, KeyDown, -100000, (SDLKey key, bool shift) -> void)
{
    auto app = G_->GetCApp();
    if (AEIIHud::Editing() && app && app->gui == this)
    {
        app->shift_held = shift;
        RouteKey(*app, key, true, false, "CommandGui::KeyDown");
        return;
    }
    super(key, shift);
}

HOOK_METHOD_PRIORITY(CApp, OnTextInput, -100000, (int ch) -> void)
{
    if (AEIIHud::Editing()) TypeCharacter(ch);
    else super(ch);
}

HOOK_METHOD_PRIORITY(CApp, OnTextEvent, -100000, (CEvent::TextEvent event) -> void)
{
    if (AEIIHud::Editing()) ConsoleTextEvent(event);
    else super(event);
}

HOOK_METHOD_PRIORITY(CApp, OnMouseMove, -100000, (int x, int y, int dx, int dy, bool left, bool right, bool middle) -> void)
{
    if (!AEIIHud::Editing()) return super(x, y, dx, dy, left, right, middle);
    const Point screen(x, y);
    RoutePointer(*this, MouseAction::Move, ToHud(*this, x, y), "CApp::OnMouseMove", &screen);
}

HOOK_METHOD_PRIORITY(CApp, OnLButtonDown, -100000, (int x, int y) -> void)
{
    if (!AEIIHud::Editing())
    {
        pointerCapture.Release();
        return super(x, y);
    }
    const Point screen(x, y);
    RoutePointer(*this, MouseAction::Press, ToHud(*this, x, y), "CApp::OnLButtonDown", &screen);
}

HOOK_METHOD_PRIORITY(CApp, OnLButtonUp, -100000, (int x, int y) -> void)
{
    if (!AEIIHud::Editing())
    {
        if (!pointerCapture.Release()) super(x, y);
        return;
    }
    const Point screen(x, y);
    RoutePointer(*this, MouseAction::Release, ToHud(*this, x, y), "CApp::OnLButtonUp", &screen);
}

// Some native paths inline the CApp callback. CommandGui receives coordinates
// after the native viewport conversion, so pass these through directly.
HOOK_METHOD_PRIORITY(CommandGui, MouseMove, -100000, (int x, int y) -> void)
{
    if (auto app = G_->GetCApp())
    {
        if (editor.gui == this && app->gui == this)
        {
            RoutePointer(*app, MouseAction::Move, Point(x, y), "CommandGui::MouseMove");
            return;
        }
    }
    super(x, y);
}

HOOK_METHOD_PRIORITY(CommandGui, LButtonDown, -100000, (int x, int y, bool shift) -> void)
{
    if (auto app = G_->GetCApp())
    {
        if (editor.gui == this && app->gui == this)
        {
            app->shift_held = shift;
            RoutePointer(*app, MouseAction::Press, Point(x, y), "CommandGui::LButtonDown");
            return;
        }
    }
    pointerCapture.Release();
    super(x, y, shift);
}

HOOK_METHOD_PRIORITY(CommandGui, LButtonUp, -100000, (int x, int y, bool shift) -> void)
{
    if (auto app = G_->GetCApp())
    {
        if (editor.gui == this && app->gui == this)
        {
            RoutePointer(*app, MouseAction::Release, Point(x, y), "CommandGui::LButtonUp");
            return;
        }
    }
    if (!pointerCapture.Release()) super(x, y, shift);
}

HOOK_METHOD_PRIORITY(CApp, OnRButtonDown, -100000, (int x, int y) -> void)
{
    if (!AEIIHud::Editing()) super(x, y);
}

HOOK_METHOD_PRIORITY(CApp, OnRButtonUp, -100000, (int x, int y) -> void)
{
    if (!AEIIHud::Editing()) super(x, y);
}

HOOK_METHOD_PRIORITY(CApp, OnMButtonDown, -100000, (int x, int y) -> void)
{
    if (!AEIIHud::Editing()) super(x, y);
}

HOOK_METHOD_PRIORITY(CApp, OnLoop, -100000, () -> void)
{
    if (AEIIHud::Editing())
    {
        if (!IsFlight(*this) || minimized) Stop("Flugansicht verlassen", false);
        else if (std::chrono::steady_clock::now() - editor.lastDraw > std::chrono::seconds(2))
        {
            Stop("kein Editor-Frame", false);
            AEIIHud::Message("HUD editor closed automatically because its overlay did not render.");
        }
        else if (!gui->bPaused)
        {
            gui->bPaused = true;
            Debug("Editorpause wieder gesetzt");
        }
    }
    super();
}

HOOK_METHOD_PRIORITY(WorldManager, LoadGame, -100000, (const std::string &file) -> void)
{
    if (AEIIHud::Editing())
    {
        editor.history.Discard(Current());
        Stop("Spielstand wird geladen", false);
    }
    super(file);
}

HOOK_METHOD_PRIORITY(CApp, OnRender, -100000, () -> void)
{
    if (!AEIIHud::Editing() || frameOpen) return super();
    frameOpen = true;
    frames.Begin();
    if (auto mouse = G_->GetMouseControl())
    {
        mouse->tooltip.clear();
        mouse->tooltipTitle.clear();
        mouse->bForceTooltip = false;
    }
    editor.incoming.clear();
    editor.incomingOrder.clear();
    editor.currentSubsystems.clear();
    super();
    frameOpen = false;
    if (!AEIIHud::Editing()) return;

    // Publish a complete frame even if the cursor is drawn midway through it.
    editor.visible.swap(editor.incoming);
    editor.visibleOrder.swap(editor.incomingOrder);
    editor.displayedPositions = Current().positions;
    editor.subsystems.swap(editor.currentSubsystems);
    if (!frames.Healthy())
    {
        Stop("Renderpfad nicht erreicht", false);
        AEIIHud::Message("HUD editor overlay unavailable. Gameplay input restored.");
    }
}

HOOK_METHOD_PRIORITY(CommandGui, RenderStatic, -100000, () -> void)
{
    super();
    if (editor.gui == this) DrawEditorLayer(false);
}

HOOK_METHOD_PRIORITY(MouseControl, OnRender, -100000, () -> void)
{
    if (AEIIHud::Editing())
    {
        tooltip.clear();
        tooltipTitle.clear();
        bForceTooltip = false;
    }
    super();
    DrawEditorLayer(true);
}

HOOK_METHOD_PRIORITY(MouseControl, RenderTooltip, -100000, (Point tooltipPoint, bool staticPos) -> void)
{
    if (!AEIIHud::Editing()) super(tooltipPoint, staticPos);
}
