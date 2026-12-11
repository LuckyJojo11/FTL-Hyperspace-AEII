#pragma once

#include <map>
#include <string>

class AEIIShipLimits
{
public:
    static int Get(const std::string &key);
    static std::string Set(const std::string &key, int value);
    static std::string Add(const std::string &key, int delta);
    static int RandomCrew(int count);
};

#ifndef SWIG
struct ShipManager;
namespace rapidxml { template<class Ch> class xml_node; }

struct AEIILimitChange
{
    std::string key;
    int value;
    bool relative;

    bool Parse(rapidxml::xml_node<char> *node);
    void Apply() const;
};

namespace AEIILimits
{
    bool Command(const std::string &input);
    int Crew(ShipManager *ship);
    int Systems(ShipManager *ship);
    int Reactor(ShipManager *ship);
    int CrewPerPage(ShipManager *ship);
    bool HasOverride(ShipManager *ship, const std::string &key);
    void ApplySystem(ShipManager *ship, int systemId);
    void Reset(ShipManager *ship);
    void BeginLoad();
    bool ReadVariable(const std::string &name, int value);
    void FinishLoad(ShipManager *ship);
    const std::map<std::string, int> &SaveValues(ShipManager *ship);
    extern const std::string savePrefix;
}
#endif
