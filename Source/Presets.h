// Minimal Simple Reverb by Creative Audio Tools - presets and the .catmsr preset file format.
//
// .catmsr = plain-text JSON, one preset per file:
//   { "format": "catmsr", "version": 1, "plugin": "Minimal Simple Reverb", "name": "My Hall",
//     "room": 65.0, "stereo": 85.0, "damping": 40.0, "wet": 25.0 }       (all values 0..100 = knob percent)
#pragma once

#include <juce_core/juce_core.h>
#include <array>

namespace msr
{
struct PresetValues
{
    float room = 50.0f, stereo = 80.0f, damping = 40.0f, wet = 25.0f;

    bool nearlyEquals (const PresetValues& o, float tol = 0.5f) const
    {
        return std::abs (room - o.room) <= tol && std::abs (stereo - o.stereo) <= tol
               && std::abs (damping - o.damping) <= tol && std::abs (wet - o.wet) <= tol;
    }
};

struct FactoryPreset { const char* name; PresetValues v; };

inline constexpr int kNumFactory = 8;
inline const std::array<FactoryPreset, kNumFactory>& factoryPresets()
{
    static const std::array<FactoryPreset, kNumFactory> list { {
        { "Default",    { 50.0f,  80.0f, 40.0f, 25.0f } },
        { "Small Room", { 15.0f,  70.0f, 45.0f, 18.0f } },
        { "Room",       { 30.0f,  75.0f, 45.0f, 20.0f } },
        { "Chamber",    { 42.0f,  80.0f, 50.0f, 22.0f } },
        { "Plate",      { 40.0f, 100.0f, 15.0f, 25.0f } },
        { "Hall",       { 65.0f,  85.0f, 40.0f, 25.0f } },
        { "Large Hall", { 80.0f,  90.0f, 45.0f, 28.0f } },
        { "Cathedral",  { 95.0f, 100.0f, 55.0f, 30.0f } },
    } };
    return list;
}

namespace presetfile
{
    inline constexpr const char* extension = ".catmsr";
    inline constexpr const char* wildcard = "*.catmsr";

    // Folder where producers' presets are kept (shown in the preset menu).
    inline juce::File userFolder()
    {
        auto d = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
       #if JUCE_MAC
        d = d.getChildFile ("Application Support");
       #endif
        return d.getChildFile ("Creative Audio Tools").getChildFile ("Minimal Simple Reverb").getChildFile ("Presets");
    }

    inline juce::Array<juce::File> userPresets()
    {
        juce::Array<juce::File> files;
        auto dir = userFolder();
        if (dir.isDirectory())
            files = dir.findChildFiles (juce::File::findFiles, false, wildcard);
        files.sort();
        return files;
    }

    inline bool write (const juce::File& file, const PresetValues& v, const juce::String& name)
    {
        auto* o = new juce::DynamicObject();
        o->setProperty ("format", "catmsr");
        o->setProperty ("version", 1);
        o->setProperty ("plugin", "Minimal Simple Reverb");
        o->setProperty ("name", name);
        o->setProperty ("room", (double) v.room);
        o->setProperty ("stereo", (double) v.stereo);
        o->setProperty ("damping", (double) v.damping);
        o->setProperty ("wet", (double) v.wet);
        const auto text = juce::JSON::toString (juce::var (o));
        file.getParentDirectory().createDirectory();
        return file.replaceWithText (text, false, false, "\n");
    }

    // Returns an empty string on success, otherwise a short error message.
    inline juce::String read (const juce::File& file, PresetValues& out, juce::String& name)
    {
        if (! file.existsAsFile())
            return "File not found.";
        if (file.getSize() > 64 * 1024)
            return "This is not a Minimal Simple Reverb preset (file too large).";

        juce::var root;
        if (juce::JSON::parse (file.loadFileAsString(), root).failed() || ! root.isObject())
            return "This is not a valid .catmsr preset.";
        if (root.getProperty ("format", {}).toString() != "catmsr")
            return "This is not a Minimal Simple Reverb preset.";
        if ((int) root.getProperty ("version", 0) < 1)
            return "Unsupported preset version.";

        auto num = [&root] (const char* key, float& dst) {
            const auto v = root.getProperty (key, {});
            if (! (v.isDouble() || v.isInt() || v.isInt64()))
                return false;
            const double d = (double) v;
            if (! std::isfinite (d))
                return false;
            dst = juce::jlimit (0.0f, 100.0f, (float) d);
            return true;
        };
        PresetValues p;
        if (! (num ("room", p.room) && num ("stereo", p.stereo) && num ("damping", p.damping) && num ("wet", p.wet)))
            return "The preset is missing one of Room, Stereo, Damping, Wet.";

        out = p;
        name = root.getProperty ("name", {}).toString().trim().substring (0, 60);
        if (name.isEmpty())
            name = file.getFileNameWithoutExtension();
        return {};
    }
} // namespace presetfile
} // namespace msr
