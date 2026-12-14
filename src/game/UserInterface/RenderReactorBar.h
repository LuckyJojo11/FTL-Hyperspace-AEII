#pragma once
#include "Global.h"
#include "rapidxml.hpp"
#include <sstream>
#include <iomanip>

namespace AEIIHud
{
    void ConfigureReactorDisplay(rapidxml::xml_node<char> *root);
    int VisibleReactorBars();
}
