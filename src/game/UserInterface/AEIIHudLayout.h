#pragma once

#include "AEIIHudLayoutData.h"
#include "Global.h"
#include "rapidxml.hpp"
#include <vector>

namespace AEIIHud
{
    struct Bounds
    {
        int x, y, w, h;
        bool Contains(int px, int py) const;
    };

    State &Current();
    void Configure(ResourceControl *resources, rapidxml::xml_node<char> *root);
    bool Activate(const std::string &name);
    bool Export(std::string name);
    void ReloadList();
    void Remember();
    std::vector<std::string> Names();
    void StartEditor(CommandGui *gui);
    void CloseEditor();
    void EditorStatus();
    void SetEditorDebug(bool enabled);
    bool RouteEditorEvent(CApp &app, const InputEvent &event, const char *source);
    bool BeginEditorMouseMove(const InputEvent &event, const char *source);
    void FinishEditorMouseMove();
    void Message(const std::string &message);
    bool Command(CommandGui *gui, const std::string &command);
    bool Editing();
    Offset GetOffset(const char *id);
    Offset Translation();
    Bounds ResourceBounds(const ShipStatus &status);
    void Record(const char *id, Bounds bounds);
    void RecordSubsystem(Bounds bounds);
    void Scroll(float amount);

    // All geometry recorded inside a scope includes its parent's translation.
    class RenderScope
    {
    public:
        explicit RenderScope(const char *id);
        RenderScope(const char *id, Bounds bounds);
        ~RenderScope();
        RenderScope(const RenderScope &) = delete;
        RenderScope &operator=(const RenderScope &) = delete;
    private:
        Offset offset;
    };
}
