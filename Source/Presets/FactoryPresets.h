#pragma once

#include <string>
#include <vector>
#include <map>

namespace ModelKeys
{
    struct Preset
    {
        std::string name;
        std::string category;
        std::map<std::string, float> parameters;
        std::string bodyRecording {}, bodyRecordingName {}; // user presets only
        std::string about {}; // a line for the browser
    };

    /** Since version 1.2; in NewPresets.cpp. */
    void addNewPresets(std::vector<Preset>& list);

    class FactoryPresets
    {
    public:
        static std::vector<Preset> getAll();
    };
}
