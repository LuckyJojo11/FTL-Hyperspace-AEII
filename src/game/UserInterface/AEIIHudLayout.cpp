#include "AEIIHudLayout.h"
#include "CommandConsole.h"
#include <boost/algorithm/string.hpp>
#include <boost/filesystem.hpp>
#include <boost/filesystem/fstream.hpp>
#include <memory>
#include <sstream>
#include <stdexcept>

namespace
{
    namespace fs = boost::filesystem;
    using namespace AEIIHud;

    struct Definition
    {
        std::string name;
        std::string file;
        bool exported;
    };

    State active;
    ResourceControl *resources = nullptr;
    std::map<std::string, Definition> configured, layouts;
    std::string defaultName = "vanilla";
    Offset translation;

    std::string Key(std::string name)
    {
        boost::trim(name);
        return boost::to_lower_copy(name);
    }

    fs::path Directory()
    {
        const fs::path profile(FileHelper::getUserFolder());
        return fs::absolute(profile.empty() ? fs::path("hud_layouts") : profile / "hud_layouts");
    }

    void WriteFile(const fs::path &path, const std::string &contents)
    {
        fs::create_directories(path.parent_path());
        const auto temporary = path.parent_path() / fs::unique_path(".hud-%%%%-%%%%.tmp");
        try
        {
            fs::ofstream out(temporary, std::ios::binary);
            if (!out) throw std::runtime_error("Cannot open output file.");
            out << contents;
            out.close();
            if (!out) throw std::runtime_error("Cannot write output file.");
            fs::rename(temporary, path);
        }
        catch (...)
        {
            boost::system::error_code error;
            fs::remove(temporary, error);
            throw;
        }
    }

    std::string Load(const Definition &definition)
    {
        if (definition.exported)
        {
            fs::ifstream in(Directory() / definition.file, std::ios::binary);
            if (!in) throw std::runtime_error("Cannot open the exported file.");
            std::string data(maxFileSize + 1, '\0');
            in.read(&data[0], static_cast<std::streamsize>(data.size()));
            data.resize(static_cast<size_t>(in.gcount()));
            return data;
        }

        if (!resources) throw std::runtime_error("Game resources are unavailable.");
        std::unique_ptr<char[]> data(resources->LoadFile("data/" + definition.file));
        if (!data) throw std::runtime_error("File is missing from game resources.");
        size_t length = 0;
        while (length <= maxFileSize && data[length] != '\0') ++length;
        if (length > maxFileSize) throw std::runtime_error("HUD file exceeds 1 MiB.");
        return std::string(data.get(), length);
    }
}

AEIIHud::State &AEIIHud::Current()
{
    return active;
}

void AEIIHud::ReloadList()
{
    layouts = configured;
    try
    {
        const auto directory = Directory();
        if (!fs::is_directory(directory)) return;
        for (fs::directory_iterator it(directory), end; it != end; ++it)
        {
            const auto file = it->path().filename().string();
            if (!ValidFile(file) || !fs::is_regular_file(it->path())) continue;
            const auto name = "Local " + file.substr(0, file.size() - 5);
            layouts.emplace(Key(name), Definition{name, file, true});
        }
    }
    catch (const std::exception &error) { Message(std::string("Cannot list HUD exports: ") + error.what()); }
}

std::vector<std::string> AEIIHud::Names()
{
    std::vector<std::string> names{"Vanilla"};
    for (const auto &entry : layouts) names.push_back(entry.second.name);
    return names;
}

bool AEIIHud::Activate(const std::string &name)
{
    const auto key = Key(name);
    if (key == "vanilla")
    {
        active = {};
        return true;
    }

    const auto found = layouts.find(key);
    if (found == layouts.end())
    {
        Message("Unknown HUD layout " + name);
        return false;
    }

    try
    {
        State loaded;
        loaded.name = found->second.name;
        loaded.positions = ReadLayout(Load(found->second));
        active = std::move(loaded);
        return true;
    }
    catch (const std::exception &error)
    {
        active = {};
        Message(found->second.file + " - " + error.what() + " Using Vanilla.");
        return false;
    }
}

bool AEIIHud::Export(std::string name)
{
    boost::trim(name);
    if (!boost::ends_with(name, ".json")) name += ".json";
    if (!ValidFile(name))
    {
        Message("Enter a plain file name using letters, digits, spaces, '-' or '_'.");
        return false;
    }

    try
    {
        const auto path = Directory() / name;
        WriteFile(path, WriteLayout(active.positions));
        ReloadList();
        active.name = "Local " + name.substr(0, name.size() - 5);
        Message("HUD layout saved: " + path.string());
        return true;
    }
    catch (const std::exception &error)
    {
        Message(std::string("HUD export failed: ") + error.what());
        return false;
    }
}

void AEIIHud::Remember()
{
    try { WriteFile(Directory() / "active-layout", Key(active.name) + '\n'); }
    catch (const std::exception &error) { Message(std::string("Cannot save layout preference: ") + error.what()); }
}

void AEIIHud::Configure(ResourceControl *owner, rapidxml::xml_node<char> *root)
{
    resources = owner;
    configured.clear();
    defaultName = "vanilla";
    for (auto node = root->first_node("hudLayouts"); node; node = node->next_sibling("hudLayouts"))
    {
        if (auto name = node->first_attribute("default")) defaultName = Key(name->value());
        for (auto child = node->first_node("layout"); child; child = child->next_sibling("layout"))
        {
            const auto name = child->first_attribute("name");
            const auto file = child->first_attribute("file");
            if (!name || !file || !ValidName(name->value()) || !ValidFile(file->value()))
            {
                hs_log_file("[AEII HUD] Invalid hudLayouts entry.\n");
                continue;
            }
            const auto key = Key(name->value());
            if (key == "vanilla" || key == "list" || key == "reload" || boost::starts_with(key, "local ")
                || !configured.emplace(key, Definition{name->value(), file->value(), false}).second)
                hs_log_file("[AEII HUD] Duplicate or reserved layout name %s.\n", name->value());
        }
    }

    ReloadList();
    active = {};
    std::string preferred;
    try
    {
        fs::ifstream in(Directory() / "active-layout");
        char name[64] = {};
        if (in.getline(name, sizeof(name))) preferred = Key(name);
    }
    catch (const std::exception &error) { hs_log_file("[AEII HUD] Preference: %s\n", error.what()); }
    if (!preferred.empty() && (preferred == "vanilla" || layouts.count(preferred))) Activate(preferred);
    else Activate(defaultName);
}

bool AEIIHud::Command(CommandGui *gui, const std::string &command)
{
    std::istringstream input(command);
    std::string verb, name;
    input >> verb;
    verb = Key(verb);
    if (verb != "hudlayout" && verb != "hudeditor") return false;

    std::getline(input, name);
    boost::trim(name);
    if (verb == "hudeditor")
    {
        if (name.empty()) StartEditor(gui);
        else if (Key(name) == "close") CloseEditor();
        else if (Key(name) == "status") EditorStatus();
        else if (Key(name) == "debug on") SetEditorDebug(true);
        else if (Key(name) == "debug off") SetEditorDebug(false);
        else Message("Usage: HUDEDITOR [CLOSE|STATUS|DEBUG ON|DEBUG OFF]");
        return true;
    }
    const auto key = Key(name);
    if (key == "list")
    {
        std::string list = "HUD layouts";
        for (const auto &entry : Names())
        {
            const auto line = entry + (active.name == entry ? " (active)" : "");
            hs_log_file("[AEII HUD] %s\n", line.c_str());
            if (list.size() < 450) list += "\n" + line;
        }
        Message(list);
    }
    else if (key == "reload")
    {
        const auto current = Key(active.name);
        ReloadList();
        active = {};
        if (current == "vanilla" || layouts.count(current)) Activate(current);
        else Message("Active HUD layout file is missing. Using Vanilla.");
        Message("HUD layout active: " + active.name);
    }
    else if (key.empty()) Message("Usage: HUDLAYOUT <name|LIST|VANILLA|RELOAD>");
    else if (Activate(name))
    {
        Remember();
        Message("HUD layout active: " + active.name);
    }
    return true;
}

AEIIHud::Offset AEIIHud::GetOffset(const char *id)
{
    if (active.positions.empty()) return {};
#if defined(__linux__) && !defined(__amd64__)
    // These input handlers are inlined in ELF32.
    const std::string element(id);
    if (element == "systems" || element == "systems.subsystems" || element == "ship.status" || element == "resources") return {};
#endif
    const auto found = active.positions.find(id);
    return found == active.positions.end() ? Offset{} : found->second;
}

AEIIHud::Bounds AEIIHud::ResourceBounds(const ShipStatus &status)
{
    return {status.location.x + 212, status.location.y, 245, 39};
}

AEIIHud::Offset AEIIHud::Translation()
{
    return translation;
}

AEIIHud::RenderScope::RenderScope(const char *id) : offset(GetOffset(id))
{
    if (offset == Offset{}) return;
    CSurface::GL_PushMatrix();
    CSurface::GL_Translate(static_cast<float>(offset.x), static_cast<float>(offset.y), 0.f);
    translation.x += offset.x;
    translation.y += offset.y;
}

AEIIHud::RenderScope::RenderScope(const char *id, Bounds bounds)
    : RenderScope((Record(id, bounds), id))
{
}

AEIIHud::RenderScope::~RenderScope()
{
    if (offset == Offset{}) return;
    translation.x -= offset.x;
    translation.y -= offset.y;
    CSurface::GL_PopMatrix();
}
