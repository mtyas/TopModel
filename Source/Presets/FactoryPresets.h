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
    };

    class FactoryPresets
    {
    public:
        static std::vector<Preset> getAll();
    };
}
