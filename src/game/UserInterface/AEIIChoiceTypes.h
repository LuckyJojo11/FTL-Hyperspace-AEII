#pragma once

#include "Global.h"

namespace AEIIChoiceTypes
{
    void Parse(rapidxml::xml_node<char> *node);

    // The marker is internal metadata. Neither measurement nor rendering sees it.
    bool IsRenderingChoices();
    bool StripLayoutMarker(const std::string &text, std::string &cleanText);
    bool GetRenderColor(const std::string &text, const GL_Color &nativeColor,
                        std::string &cleanText, GL_Color &color, bool &overrideLegacy);

    // Localized choice text must retain its metadata when the key is resolved.
    bool SplitTextKey(const std::string &key, std::string &cleanKey, std::string &marker);
}
