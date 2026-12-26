#include "PresetManager.h"

namespace ModelKeys
{
    PresetManager::PresetManager(juce::AudioProcessorValueTreeState& apvts, juce::UndoManager& undoManager)
        : state(apvts), undo(undoManager)
    {
    }

    void PresetManager::addListener(Listener* listener)
    {
        listeners.add(listener);
    }

    void PresetManager::removeListener(Listener* listener)
    {
        listeners.remove(listener);
    }

    void PresetManager::initialize()
    {
        refreshPresetList();
        if (!presets.empty())
        {
            selectPreset(0);
        }
    }

    juce::File PresetManager::getUserPresetDirectory()
    {
        auto baseDir = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory);
        auto dir = baseDir.getChildFile("TopModel").getChildFile("Presets");
        if (!dir.exists())
        {
            auto legacyDir = baseDir.getChildFile("ModelKeys").getChildFile("Presets");
            if (legacyDir.exists())
                return legacyDir;
            dir.createDirectory();
        }
        return dir;
    }

    juce::File PresetManager::getDeletedPresetsFile()
    {
        return getUserPresetDirectory().getChildFile("deleted_presets.txt");
    }

    void PresetManager::refreshPresetList()
    {
        // 1. Read set of erased factory preset names
        std::vector<std::string> deletedPresets;
        auto delFile = getDeletedPresetsFile();
        if (delFile.existsAsFile())
        {
            auto lines = juce::StringArray::fromLines(delFile.loadFileAsString());
            for (const auto& line : lines)
            {
                auto trimmed = line.trim().toStdString();
                if (!trimmed.empty())
                    deletedPresets.push_back(trimmed);
            }
        }

        // 2. Load factory presets, filtering out deleted ones
        presets.clear();
        auto allFactory = FactoryPresets::getAll();
        for (const auto& fp : allFactory)
        {
            if (std::find(deletedPresets.begin(), deletedPresets.end(), fp.name) == deletedPresets.end())
            {
                presets.push_back(fp);
            }
        }

        // 3. Load user presets from disk (overwriting factory presets with matching name)
        auto userDir = getUserPresetDirectory();
        auto presetFiles = userDir.findChildFiles(juce::File::findFiles, false, "*.xml");

        for (const auto& file : presetFiles)
        {
            auto xml = juce::parseXML(file);
            if (xml != nullptr && (xml->hasTagName("TopModelPreset") || xml->hasTagName("ModelKeysPreset")))
            {
                Preset p;
                p.name = xml->getStringAttribute("name", file.getFileNameWithoutExtension()).toStdString();
                p.category = xml->getStringAttribute("category", "User").toStdString();

                auto* paramsElem = xml->getChildByName("Parameters");
                if (paramsElem != nullptr)
                {
                    for (auto* child : paramsElem->getChildIterator())
                    {
                        if (child->hasTagName("Param"))
                        {
                            auto id = child->getStringAttribute("id").toStdString();
                            auto val = static_cast<float>(child->getDoubleAttribute("value", 0.0));
                            p.parameters[id] = val;
                        }
                    }
                }

                if (const auto* recording = xml->getChildByName("BodyRecording"))
                {
                    p.bodyRecording = recording->getAllSubText().trim().toStdString();
                    p.bodyRecordingName = recording->getStringAttribute("name").toStdString();
                }

                // Check if an existing preset has this name -> overwrite it!
                auto it = std::find_if(presets.begin(), presets.end(),
                                       [&](const Preset& ep) { return ep.name == p.name; });
                if (it != presets.end())
                {
                    *it = p; // Overwrite factory or earlier preset!
                }
                else
                {
                    presets.push_back(p);
                }
            }
        }

        own.clear();
        for (const auto& file : presetFiles)
            if (const auto xml = juce::parseXML(file); xml != nullptr && (xml->hasTagName("TopModelPreset") || xml->hasTagName("ModelKeysPreset")))
                own.push_back(xml->getStringAttribute("name", file.getFileNameWithoutExtension()).toStdString());

        // 4. The categories, in the order of the presets
        categories.assign(1, "All");
        for (const auto& p : presets)
        {
            if (std::find(categories.begin(), categories.end(), p.category) == categories.end())
            {
                categories.push_back(p.category);
            }
        }

        if (currentPresetIndex >= static_cast<int>(presets.size()))
            currentPresetIndex = static_cast<int>(presets.size()) - 1;
        if (currentPresetIndex < 0 && !presets.empty())
            currentPresetIndex = 0;

        listeners.call(&Listener::presetListUpdated);
    }

    const Preset* PresetManager::getCurrentPreset() const
    {
        if (currentPresetIndex >= 0 && currentPresetIndex < static_cast<int>(presets.size()))
            return &presets[currentPresetIndex];
        return nullptr;
    }

    void PresetManager::selectPreset(int index)
    {
        if (index >= 0 && index < static_cast<int>(presets.size()))
        {
            currentPresetIndex = index;
            applyPresetToAPVTS(presets[currentPresetIndex]);
            listeners.call(&Listener::presetChanged, presets[currentPresetIndex], currentPresetIndex);
        }
    }

    void PresetManager::selectPresetByName(const std::string& name)
    {
        for (size_t i = 0; i < presets.size(); ++i)
        {
            if (presets[i].name == name)
            {
                selectPreset(static_cast<int>(i));
                return;
            }
        }
    }

    void PresetManager::nextPreset(const std::string& categoryFilter)
    {
        if (presets.empty()) return;

        int nextIdx = (currentPresetIndex + 1) % static_cast<int>(presets.size());
        if (categoryFilter != "All")
        {
            int attempts = 0;
            while (presets[nextIdx].category != categoryFilter && attempts < static_cast<int>(presets.size()))
            {
                nextIdx = (nextIdx + 1) % static_cast<int>(presets.size());
                attempts++;
            }
        }
        selectPreset(nextIdx);
    }

    void PresetManager::prevPreset(const std::string& categoryFilter)
    {
        if (presets.empty()) return;

        int prevIdx = currentPresetIndex - 1;
        if (prevIdx < 0) prevIdx = static_cast<int>(presets.size()) - 1;

        if (categoryFilter != "All")
        {
            int attempts = 0;
            while (presets[prevIdx].category != categoryFilter && attempts < static_cast<int>(presets.size()))
            {
                prevIdx = prevIdx - 1;
                if (prevIdx < 0) prevIdx = static_cast<int>(presets.size()) - 1;
                attempts++;
            }
        }
        selectPreset(prevIdx);
    }

    // About the keyboard in use, not the sound
    static bool belongsToPlayer(const std::string& id)
    {
        return id == "mpe" || id == "mpeBend" || id == "bendRange" || id == "aftertouch";
    }

    void PresetManager::applyPresetToAPVTS(const Preset& preset)
    {
        undo.beginNewTransaction("Load Preset: " + preset.name);

        // Older presets don't know these, and must sound as they always have
        auto parameters = preset.parameters;
        if (parameters.count("flutterDepth") == 0 && parameters.count("chorusDepth") != 0 && parameters.count("chorusRate") != 0)
        {
            parameters["flutterDepth"] = parameters["chorusDepth"];
            parameters["flutterRate"] = oldFlutterRate(parameters["chorusRate"]);
        }
        for (const char* id : { "delaySync", "modShape", "modChance", "flutterDepth", "flutterRate", "rollRate", "strumTime", "inputMode", "inputLevel", "morphTo", "morph", "prepObject", "prepAmount", "prepPos" })
            if (auto* param = state.getParameter(id))
                parameters.try_emplace(id, param->convertFrom0to1(param->getDefaultValue()));

        for (const auto& [paramId, val] : parameters)
        {
            if (belongsToPlayer(paramId))
                continue;
            if (auto* param = state.getParameter(paramId))
            {
                auto range = state.getParameterRange(paramId);
                float normalized = range.convertTo0to1(val);
                param->setValueNotifyingHost(normalized);

                auto child = state.state.getChildWithProperty("id", juce::String(paramId));
                if (child.isValid())
                {
                    child.setProperty("value", val, &undo);
                }
            }
        }
        setBodyRecording(preset.bodyRecording, preset.bodyRecordingName);
        state.state.setProperty(presetNameProperty, juce::String(preset.name), nullptr);
    }

    void PresetManager::projectLoaded()
    {
        const auto name = state.state.getProperty(presetNameProperty).toString().toStdString();
        for (size_t i = 0; i < presets.size(); ++i)
            if (presets[i].name == name)
            {
                currentPresetIndex = static_cast<int>(i);
                juce::MessageManager::callAsync([alive = std::weak_ptr<int>(life), this] { if (!alive.expired()) listeners.call(&Listener::presetListUpdated); });
            }
    }

    void PresetManager::setBodyRecording(const juce::String& data, const juce::String& name)
    {
        if (state.state.getProperty(bodyRecordingProperty).toString() == data)
            return;
        // The name goes first: whoever hears of the new recording can already read it
        if (data.isEmpty())
        {
            state.state.removeProperty(bodyRecordingNameProperty, &undo);
            state.state.removeProperty(bodyRecordingProperty, &undo);
            return;
        }
        state.state.setProperty(bodyRecordingNameProperty, name, &undo);
        state.state.setProperty(bodyRecordingProperty, data, &undo);
    }

    bool PresetManager::isOwn(int index) const
    {
        return index >= 0 && index < static_cast<int>(presets.size()) && std::find(own.begin(), own.end(), presets[static_cast<size_t>(index)].name) != own.end();
    }

    juce::StringArray PresetManager::getOwnCategories() const
    {
        juce::StringArray names { "User" };
        for (int i = 0; i < static_cast<int>(presets.size()); ++i)
            if (isOwn(i))
                names.addIfNotAlreadyThere(presets[static_cast<size_t>(i)].category);
        for (const auto& c : categories)
            if (c != "All" && !juce::String(c).startsWith("V1 "))
                names.addIfNotAlreadyThere(c);
        return names;
    }

    bool PresetManager::renamePreset(int index, const std::string& newName)
    {
        if (!isOwn(index) || newName.empty()) return false;
        const auto oldName = presets[static_cast<size_t>(index)].name;
        if (newName == oldName || std::any_of(presets.begin(), presets.end(), [&](const Preset& p) { return p.name == newName; })) return false;
        const auto folder = getUserPresetDirectory();
        const auto target = folder.getChildFile(juce::File::createLegalFileName(newName) + ".xml");
        if (target.existsAsFile()) return false;
        for (const auto& file : folder.findChildFiles(juce::File::findFiles, false, "*.xml"))
            if (const auto xml = juce::parseXML(file); xml != nullptr && xml->getStringAttribute("name", file.getFileNameWithoutExtension()).toStdString() == oldName)
            {
                xml->setAttribute("name", newName);
                if (!xml->writeTo(target) || !file.deleteFile()) return false;
                const auto current = getCurrentPreset() != nullptr ? getCurrentPreset()->name : std::string();
                refreshPresetList();
                const auto wanted = current == oldName ? newName : current;
                for (size_t i = 0; i < presets.size(); ++i)
                    if (presets[i].name == wanted) currentPresetIndex = static_cast<int>(i);
                listeners.call(&Listener::presetListUpdated);
                return true;
            }
        return false;
    }

    bool PresetManager::saveUserPreset(const std::string& name, const std::string& category)
    {
        if (name.empty()) return false;

        auto userDir = getUserPresetDirectory();
        auto file = userDir.getChildFile(juce::File::createLegalFileName(name) + ".xml");

        auto xml = std::make_unique<juce::XmlElement>("TopModelPreset");
        xml->setAttribute("name", name);
        xml->setAttribute("category", category.empty() ? "User" : category);

        auto* paramsElem = xml->createNewChildElement("Parameters");

        for (auto* param : state.processor.getParameters())
        {
            if (auto* pWithId = dynamic_cast<juce::AudioProcessorParameterWithID*>(param); pWithId != nullptr && !belongsToPlayer(pWithId->paramID.toStdString()))
            {
                auto* child = paramsElem->createNewChildElement("Param");
                child->setAttribute("id", pWithId->paramID);
                auto range = state.getParameterRange(pWithId->paramID);
                child->setAttribute("value", range.convertFrom0to1(param->getValue()));
            }
        }

        if (const auto data = state.state.getProperty(bodyRecordingProperty).toString(); data.isNotEmpty())
        {
            auto* recording = xml->createNewChildElement("BodyRecording");
            recording->setAttribute("name", state.state.getProperty(bodyRecordingNameProperty).toString());
            recording->addTextElement(data);
        }

        if (xml->writeTo(file))
        {
            // If this preset was previously marked deleted, un-delete it!
            auto delFile = getDeletedPresetsFile();
            if (delFile.existsAsFile())
            {
                auto lines = juce::StringArray::fromLines(delFile.loadFileAsString());
                juce::StringArray remaining;
                for (const auto& line : lines)
                {
                    if (line.trim().toStdString() != name && !line.trim().isEmpty())
                        remaining.add(line.trim());
                }
                delFile.replaceWithText(remaining.joinIntoString("\n"));
            }

            refreshPresetList();
            selectPresetByName(name);
            return true;
        }

        return false;
    }

    bool PresetManager::deletePreset(int index)
    {
        if (index >= 0 && index < static_cast<int>(presets.size()))
        {
            return deletePresetByName(presets[index].name);
        }
        return false;
    }

    bool PresetManager::deletePresetByName(const std::string& name)
    {
        if (name.empty()) return false;

        bool foundOrDeleted = false;
        const auto current = getCurrentPreset() != nullptr ? getCurrentPreset()->name : std::string();

        // 1. Delete user XML file if it exists
        auto userDir = getUserPresetDirectory();
        auto file = userDir.getChildFile(juce::File::createLegalFileName(name) + ".xml");
        if (file.existsAsFile())
        {
            file.deleteFile();
            foundOrDeleted = true;
        }

        // 2. If it is in the factory presets library, record in deleted_presets.txt
        auto factory = FactoryPresets::getAll();
        bool isFactory = false;
        for (const auto& fp : factory)
        {
            if (fp.name == name)
            {
                isFactory = true;
                break;
            }
        }

        if (isFactory && !foundOrDeleted)
        {
            auto delFile = getDeletedPresetsFile();
            auto lines = delFile.existsAsFile() ? juce::StringArray::fromLines(delFile.loadFileAsString()) : juce::StringArray();
            bool alreadyInList = false;
            for (const auto& l : lines)
            {
                if (l.trim().toStdString() == name) { alreadyInList = true; break; }
            }
            if (!alreadyInList)
            {
                lines.add(juce::String(name));
                delFile.replaceWithText(lines.joinIntoString("\n"));
            }
            foundOrDeleted = true;
        }

        if (foundOrDeleted)
        {
            refreshPresetList();
            const auto same = std::find_if(presets.begin(), presets.end(), [&](const Preset& p) { return p.name == current; });
            if (same != presets.end())
                currentPresetIndex = static_cast<int>(same - presets.begin());
            if (!presets.empty() && (current == name || same == presets.end()))
                selectPreset(currentPresetIndex);
            listeners.call(&Listener::presetListUpdated);
            return true;
        }

        return false;
    }

    void PresetManager::restoreFactoryPresets()
    {
        auto delFile = getDeletedPresetsFile();
        if (delFile.existsAsFile())
            delFile.deleteFile();

        refreshPresetList();
        if (!presets.empty())
            selectPreset(0);
    }
}
