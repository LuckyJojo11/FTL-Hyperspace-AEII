#include "AEIIHudLayoutData.h"
#include <boost/property_tree/json_parser.hpp>
#include <sstream>
#include <stdexcept>

namespace
{
    bool AsciiAlnum(char c)
    {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
    }

    bool ValidId(const std::string &id)
    {
        if (id.empty() || id.size() > 128) return false;
        for (char c : id)
            if (!AsciiAlnum(c) && c != '.' && c != '_' && c != '-') return false;
        return true;
    }
}

bool AEIIHud::ValidName(const std::string &name)
{
    if (name.empty() || name.size() > 48 || !AsciiAlnum(name.front()) || name.back() == ' ') return false;
    for (char c : name)
        if (!AsciiAlnum(c) && c != ' ' && c != '_' && c != '-') return false;
    return true;
}

bool AEIIHud::ValidFile(const std::string &file)
{
    return file.size() > 5 && file.substr(file.size() - 5) == ".json"
        && ValidName(file.substr(0, file.size() - 5));
}

AEIIHud::Positions AEIIHud::ReadLayout(const std::string &json)
{
    using boost::property_tree::ptree;
    if (json.size() > maxFileSize) throw std::runtime_error("HUD file exceeds 1 MiB.");
    std::istringstream input(json);
    ptree root;
    boost::property_tree::read_json(input, root);
    if (root.count("format") != 1 || root.get<std::string>("format") != "hyperspace-hud-layout"
        || root.count("version") != 1 || root.get<std::string>("version") != "1" || root.count("elements") != 1)
        throw std::runtime_error("Unsupported HUD layout format or version.");

    Positions result;
    const auto &elements = root.get_child("elements");
    if (!elements.data().empty()) throw std::runtime_error("Invalid HUD elements object.");
    for (const auto &entry : elements)
    {
        Offset position;
        const auto &object = entry.second;
        if (!ValidId(entry.first) || !object.data().empty() || object.count("x") != 1 || object.count("y") != 1
            || !ParseOffset(object.get<std::string>("x"), position.x)
            || !ParseOffset(object.get<std::string>("y"), position.y))
            throw std::runtime_error("Invalid offset for HUD element " + entry.first);
        if (!result.emplace(entry.first, position).second)
            throw std::runtime_error("Duplicate HUD element " + entry.first);
    }
    const auto legacy = result.find("buttons.bottomRight");
    if (legacy != result.end())
    {
        const auto offset = legacy->second;
        for (const char *id : {"buttons.settings", "buttons.hyperspace", "buttons.events"})
            result.emplace(id, offset);
        result.erase(legacy);
    }
    return result;
}

std::string AEIIHud::WriteLayout(const Positions &positions)
{
    std::ostringstream output;
    output << "{\n    \"format\": \"hyperspace-hud-layout\",\n    \"version\": 1,\n    \"elements\": {";
    bool first = true;
    for (const auto &entry : positions)
    {
        if (!ValidId(entry.first) || entry.second == Offset{}) continue;
        if (!first) output << ',';
        first = false;
        output << "\n        \"" << entry.first << "\": {\"x\": " << entry.second.x << ", \"y\": " << entry.second.y << '}';
    }
    if (!first) output << '\n';
    output << "    }\n}\n";
    return output.str();
}
