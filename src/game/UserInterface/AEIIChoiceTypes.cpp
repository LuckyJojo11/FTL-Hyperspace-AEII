#include "AEIIChoiceTypes.h"
#include "CustomColors.h"
#include "rapidxml.hpp"

#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace
{
    const char choicePrefix[] = "[[AEII-CHOICE:";
    const char renderPrefix[] = "[[AEII-ROW:";

    struct ChoiceTypeDefinition
    {
        GL_Color color;
        bool valid;
    };

    std::unordered_map<std::string, ChoiceTypeDefinition> definitions;
    std::unordered_set<std::string> warnedUnknownTypes;
    const std::string nativeIds[] = {"0", "1", "2"};

    const GL_Color &NativeColor(int type)
    {
        if (type == 1) return COLOR_CHOICE_GRAY;
        if (type == 2) return COLOR_CHOICE_CYAN;
        return COLOR_WHITE;
    }

    bool EqualColor(const GL_Color &a, const GL_Color &b)
    {
        return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
    }

    std::string Trim(const std::string &value)
    {
        const auto start = value.find_first_not_of(" \t\r\n");
        if (start == std::string::npos) return {};
        return value.substr(start, value.find_last_not_of(" \t\r\n") - start + 1);
    }

    // Keep decimal IDs canonical without imposing a machine integer limit.
    std::string TypeId(const std::string &value)
    {
        const auto id = Trim(value);
        if (id.empty() || id.find_first_not_of("0123456789") != std::string::npos) return {};
        const auto first = id.find_first_not_of('0');
        return first == std::string::npos ? "0" : id.substr(first);
    }

    bool ParseColor(const std::string &value, GL_Color &color)
    {
        if (value.size() != 7 || value.front() != '#') return false;
        unsigned rgb = 0;
        for (auto c : value.substr(1))
        {
            if (c >= '0' && c <= '9') rgb = rgb * 16 + (c - '0');
            else if (c >= 'a' && c <= 'f') rgb = rgb * 16 + (c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') rgb = rgb * 16 + (c - 'A' + 10);
            else return false;
        }
        color = GL_Color((rgb >> 16) / 255.f, ((rgb >> 8) & 255) / 255.f, (rgb & 255) / 255.f, 1.f);
        return true;
    }

    int NativeType(const std::string &id)
    {
        if (id.size() == 1 && id[0] >= '0' && id[0] <= '2') return id[0] - '0';
        return -1;
    }

    const ChoiceTypeDefinition *FindDefinition(const std::string &id)
    {
        const auto it = definitions.find(id);
        return it == definitions.end() ? nullptr : &it->second;
    }

    bool ReadMarker(const std::string &text, const char *prefix, std::string &cleanText,
                    std::string &value, std::string *marker = nullptr)
    {
        const auto start = text.find(prefix);
        if (start == std::string::npos) return false;
        const auto digits = start + std::char_traits<char>::length(prefix);
        const auto end = text.find("]]", digits);
        if (end == std::string::npos) return false;
        value = text.substr(digits, end - digits);
        if (value.empty() || value.find_first_not_of("0123456789") != std::string::npos) return false;
        if (marker) *marker = text.substr(start, end + 2 - start);
        cleanText = text;
        cleanText.erase(start, end + 2 - start);
        return true;
    }

    struct DialogTypes
    {
        ChoiceBox *box = nullptr;
        const ChoiceText *choices = nullptr;
        std::vector<std::string> ids;

        bool Matches(const ChoiceBox &candidate) const
        {
            return box == &candidate && choices == candidate.choices.data() && ids.size() == candidate.choices.size();
        }
    };

    DialogTypes dialog;
    ChoiceBox *eventBox = nullptr;
    ChoiceBox *renderingBox = nullptr;
    bool buildingDialog = false;
    bool hasTypedChoices = false;

    template<typename T>
    class ScopedValue
    {
        T &slot;
        T old;

    public:
        ScopedValue(T &slot, T value) : slot(slot), old(slot) { slot = value; }
        ~ScopedValue() { slot = old; }
    };

    bool BlocksSelection(const std::string &id)
    {
        if (id.empty()) return false;
        if (id == "1") return true;
        const auto *definition = FindDefinition(id);
        return definition && !definition->valid;
    }

    bool IsBlocked(const ChoiceBox &box, int index)
    {
        return index >= 0 && dialog.Matches(box) && static_cast<size_t>(index) < dialog.ids.size()
            && BlocksSelection(dialog.ids[index]);
    }

    // Use FTL's disabled state only while native input code is executing.
    // The value seen by rendering and scripts remains the requirement-derived type.
    class ScopedDisabledChoices
    {
        ChoiceBox &box;
        std::vector<std::pair<size_t, int>> original;

    public:
        explicit ScopedDisabledChoices(ChoiceBox &box) : box(box)
        {
            if (!dialog.Matches(box)) return;
            for (size_t i = 0; i < dialog.ids.size(); ++i)
            {
                if (box.choices[i].type != 1 && BlocksSelection(dialog.ids[i]))
                    original.emplace_back(i, box.choices[i].type);
            }
            for (const auto &entry : original) box.choices[entry.first].type = 1;
            if (IsBlocked(box, box.potentialChoice)) box.potentialChoice = -1;
        }

        ~ScopedDisabledChoices()
        {
            if (!dialog.Matches(box)) return;
            for (const auto &entry : original) box.choices[entry.first].type = entry.second;
            if (IsBlocked(box, box.potentialChoice)) box.potentialChoice = -1;
            if (IsBlocked(box, box.selectedChoice)) box.selectedChoice = -1;
        }
    };

    class ScopedRenderText
    {
        ChoiceBox &box;
        const ChoiceText *choices;
        size_t count;
        std::vector<std::pair<size_t, std::string>> original;

    public:
        explicit ScopedRenderText(ChoiceBox &box) : box(box), choices(box.choices.data()), count(box.choices.size())
        {
            const bool hasDialogTypes = dialog.Matches(box);
            for (size_t i = 0; i < box.choices.size(); ++i)
            {
                const int type = box.choices[i].type;
                const bool hasOverride = type >= 0 && type <= 2 && FindDefinition(nativeIds[type]);
                if (hasOverride || (hasDialogTypes && !dialog.ids[i].empty()))
                    original.emplace_back(i, renderPrefix + std::to_string(i) + "]]" + box.choices[i].text);
            }
            for (auto &entry : original) box.choices[entry.first].text.swap(entry.second);
        }

        ~ScopedRenderText()
        {
            if (box.choices.data() != choices || box.choices.size() != count) return;
            for (auto &entry : original) box.choices[entry.first].text.swap(entry.second);
        }
    };

    void RejectBlockedSelection(CommandGui *gui)
    {
        if (!gui) return;
        auto &box = gui->choiceBox;
        if (IsBlocked(box, box.selectedChoice)) box.selectedChoice = -1;
    }
}

void AEIIChoiceTypes::Parse(rapidxml::xml_node<char> *node)
{
    for (auto *child = node->first_node("type"); child; child = child->next_sibling("type"))
    {
        const auto id = TypeId(child->value());
        if (id.empty())
        {
            hs_log_file("[choiceTypes] Invalid type ID '%s'; skipping definition.\n", child->value());
            continue;
        }

        const int native = NativeType(id);
        ChoiceTypeDefinition definition{NativeColor(native), native != 1};
        if (auto *attribute = child->first_attribute("color"))
        {
            if (!ParseColor(Trim(attribute->value()), definition.color))
                hs_log_file("[choiceTypes] Invalid color '%s' for type %s; using the default.\n", attribute->value(), id.c_str());
        }
        if (auto *attribute = child->first_attribute("valid"))
        {
            auto valid = Trim(attribute->value());
            for (auto &c : valid)
                if (c >= 'A' && c <= 'Z') c += 'a' - 'A';

            if (valid != "true" && valid != "false")
                hs_log_file("[choiceTypes] Invalid valid='%s' for type %s; using the default.\n", attribute->value(), id.c_str());
            else if (native < 0)
                definition.valid = valid == "true";
            else if (definition.valid != (valid == "true"))
                hs_log_file("[choiceTypes] Ignoring valid='%s' for native type %s.\n", attribute->value(), id.c_str());
        }
        definitions[id] = definition;
    }
}

bool AEIIChoiceTypes::SplitTextKey(const std::string &key, std::string &cleanKey, std::string &marker)
{
    if (key.compare(0, sizeof(choicePrefix) - 1, choicePrefix) != 0) return false;
    std::string id;
    return ReadMarker(key, choicePrefix, cleanKey, id, &marker);
}

bool AEIIChoiceTypes::IsRenderingChoices()
{
    return renderingBox != nullptr;
}

bool AEIIChoiceTypes::StripLayoutMarker(const std::string &text, std::string &cleanText)
{
    std::string value;
    return (buildingDialog && ReadMarker(text, choicePrefix, cleanText, value))
        || (renderingBox && ReadMarker(text, renderPrefix, cleanText, value));
}

bool AEIIChoiceTypes::GetRenderColor(const std::string &text, const GL_Color &nativeColor,
                                    std::string &cleanText, GL_Color &color, bool &overrideLegacy)
{
    std::string row;
    if (!renderingBox || !ReadMarker(text, renderPrefix, cleanText, row)) return false;

    const auto &box = *renderingBox;
    size_t index = 0;
    for (const auto digit : row)
    {
        if (index >= box.choices.size()) return false;
        index = index * 10 + (digit - '0');
    }
    if (index >= box.choices.size()) return false;

    static const std::string noType;
    const auto &id = dialog.Matches(box) ? dialog.ids[index] : noType;
    const int native = box.choices[index].type;
    color = nativeColor;
    overrideLegacy = false;

    const ChoiceTypeDefinition *definition = nullptr;
    if (native == 1 || id == "1")
    {
        color = COLOR_CHOICE_GRAY;
        definition = FindDefinition(nativeIds[1]);
    }
    else if (!id.empty() && BlocksSelection(id))
    {
        definition = FindDefinition(id);
    }
    else if (EqualColor(nativeColor, COLOR_CHOICE_YELLOW))
    {
        overrideLegacy = !id.empty();
    }
    else if (!id.empty())
    {
        const auto explicitNative = NativeType(id);
        definition = FindDefinition(id);
        if (!definition && explicitNative < 0) definition = FindDefinition(nativeIds[0]);
        color = NativeColor(explicitNative);
    }
    else if (native >= 0 && native <= 2)
    {
        definition = FindDefinition(nativeIds[native]);
    }

    if (definition)
    {
        color = definition->color;
        overrideLegacy = true;
    }
    return true;
}

HOOK_METHOD(EventsParser, ProcessChoice, (EventTemplate *event, rapidxml::xml_node<char> *node, const std::string &eventName) -> void)
{
    const auto *attribute = node->first_attribute("type");
    const auto count = event->choices.size();
    super(event, node, eventName);
    if (!attribute || event->choices.size() <= count) return;

    auto id = TypeId(attribute->value());
    if (id.empty())
    {
        hs_log_file("[choiceTypes] Invalid choice type '%s' in event '%s'; using type 0.\n", attribute->value(), eventName.c_str());
        id = "0";
    }

    auto &choice = event->choices.back();
    // A native text-list lookup uses this value as a list name during event
    // generation. Keep that key intact.
    if (choice.loadText)
    {
        hs_log_file("[choiceTypes] Type on a choice text list in '%s' is unsupported.\n", eventName.c_str());
        return;
    }
    // FTL copies this value from EventTemplate to LocationEvent, including when
    // the event is reached through a list or an event load. The choice layout
    // and the requirement fields are owned by the game and remain intact.
    choice.text.data.insert(0, choicePrefix + id + "]]");
    hasTypedChoices = true;
}

HOOK_METHOD(CommandGui, NewLocation, (const std::string &mainText, std::vector<ChoiceText> *choices,
                                     ResourceEvent &resources, bool testingEvents) -> void)
{
    if (dialog.box == &choiceBox) dialog = {};
    const ScopedValue<bool> building(buildingDialog, hasTypedChoices);
    super(mainText, choices, resources, testingEvents);

    eventBox = &choiceBox;
    if (!hasTypedChoices) return;

    DialogTypes newDialog;
    for (size_t i = 0; i < choiceBox.choices.size(); ++i)
    {
        std::string cleanText, id;
        auto &choice = choiceBox.choices[i];
        if (!ReadMarker(choice.text, choicePrefix, cleanText, id)) continue;
        choice.text.swap(cleanText);
        if (newDialog.ids.empty()) newDialog.ids.resize(choiceBox.choices.size());
        if (NativeType(id) < 0 && !FindDefinition(id) && warnedUnknownTypes.insert(id).second)
            hs_log_file("[choiceTypes] Undefined choice type %s; using type 0.\n", id.c_str());
        newDialog.ids[i] = std::move(id);
    }
    if (!newDialog.ids.empty())
    {
        newDialog.box = &choiceBox;
        newDialog.choices = choiceBox.choices.data();
    }
    dialog = std::move(newDialog);
}

HOOK_METHOD(CommandGui, ClearLocation, () -> void)
{
    if (dialog.box == &choiceBox) dialog = {};
    if (eventBox == &choiceBox) eventBox = nullptr;
    super();
}

HOOK_METHOD_PRIORITY(ChoiceBox, OnRender, 1000, () -> void)
{
    if (this != eventBox || (!dialog.Matches(*this) && !FindDefinition(nativeIds[0])
        && !FindDefinition(nativeIds[1]) && !FindDefinition(nativeIds[2])))
    {
        return super();
    }
    const ScopedRenderText text(*this);
    const ScopedValue<ChoiceBox *> rendering(renderingBox, this);
    super();
}

HOOK_METHOD_PRIORITY(ChoiceBox, MouseMove, 1000, (int x, int y) -> void)
{
    const ScopedDisabledChoices disabled(*this);
    super(x, y);
}

HOOK_METHOD_PRIORITY(ChoiceBox, MouseClick, 1000, (int x, int y) -> void)
{
    const ScopedDisabledChoices disabled(*this);
    super(x, y);
}

HOOK_METHOD_PRIORITY(ChoiceBox, KeyDown, 1000, (SDLKey sym) -> bool)
{
    const ScopedDisabledChoices disabled(*this);
    return super(sym);
}

#if !(defined(__linux__) && defined(__i386__))
HOOK_METHOD_PRIORITY(ChoiceBox, OnTouch, 1000, (TouchAction action, int id, int x, int y, int initialX, int initialY) -> void)
{
    const ScopedDisabledChoices disabled(*this);
    super(action, id, x, y, initialX, initialY);
}

HOOK_METHOD(ChoiceBox, GetChoice, () -> int)
{
    // GetChoice closes the window if a selection is pending.
    if (IsBlocked(*this, selectedChoice)) selectedChoice = -1;
    return super();
}
#endif

HOOK_METHOD(WorldManager, PauseLoop, () -> void)
{
    RejectBlockedSelection(commandGui);
    super();
}

HOOK_METHOD(WorldManager, OnLoop, () -> void)
{
    RejectBlockedSelection(commandGui);
    super();
}
