// Developer tool (never shipped).
//   msr_snapshot out.png     renders the editor to PNG
//   msr_snapshot --selftest  checks presets / .catmsr files / state round trip
#include "../Source/PluginEditor.h"

static int fails = 0;
#define CHECK(c) do { if (! (c)) { ++fails; std::printf ("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

static int selfTest()
{
    using namespace msr;
    auto tmp = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("msr_selftest");
    tmp.deleteRecursively(); tmp.createDirectory();

    for (const auto& f : factoryPresets())
    {
        CHECK (f.v.room >= 0 && f.v.room <= 100 && f.v.stereo >= 0 && f.v.stereo <= 100);
        CHECK (f.v.damping >= 0 && f.v.damping <= 100 && f.v.wet >= 0 && f.v.wet <= 100);
        const auto file = tmp.getChildFile (juce::String (f.name) + ".catmsr");
        CHECK (presetfile::write (file, f.v, f.name));
        PresetValues r; juce::String n;
        CHECK (presetfile::read (file, r, n).isEmpty());
        CHECK (r.nearlyEquals (f.v, 0.001f) && n == f.name);
    }
    // Bad files are rejected with a message, never crash
    auto bad = [&] (const char* name, const juce::String& text) {
        auto f = tmp.getChildFile (name); f.replaceWithText (text);
        PresetValues r; juce::String n;
        const bool rejected = presetfile::read (f, r, n).isNotEmpty();
        if (! rejected) std::printf ("not rejected: %s\n", name);
        CHECK (rejected);
    };
    bad ("empty.catmsr", "");
    bad ("junk.catmsr", "hello \x01\x02 world {{{");
    bad ("array.catmsr", "[1,2,3]");
    bad ("wrongformat.catmsr", R"({"format":"other","version":1,"room":1,"stereo":1,"damping":1,"wet":1})");
    bad ("missing.catmsr", R"({"format":"catmsr","version":1,"room":1,"stereo":1,"damping":1})");
    bad ("strings.catmsr", R"({"format":"catmsr","version":1,"room":"x","stereo":1,"damping":1,"wet":1})");
    bad ("nover.catmsr", R"({"format":"catmsr","room":1,"stereo":1,"damping":1,"wet":1})");
    { PresetValues r; juce::String n; CHECK (presetfile::read (tmp.getChildFile ("nonexistent.catmsr"), r, n).isNotEmpty()); }
    { auto f = tmp.getChildFile ("huge.catmsr"); f.replaceWithText (juce::String::repeatedString ("x", 100000)); PresetValues r; juce::String n; CHECK (presetfile::read (f, r, n).isNotEmpty()); }
    // Out-of-range values are clamped; missing name falls back to the file name
    {
        auto f = tmp.getChildFile ("Clamp Me.catmsr");
        f.replaceWithText (R"({"format":"catmsr","version":1,"room":250,"stereo":-30,"damping":55.5,"wet":1e9})");
        PresetValues r; juce::String n;
        CHECK (presetfile::read (f, r, n).isEmpty());
        CHECK (r.room == 100.0f && r.stereo == 0.0f && std::abs (r.damping - 55.5f) < 1e-3f && r.wet == 100.0f);
        CHECK (n == "Clamp Me");
    }

    // Processor: apply preset -> host parameters, state round trip, match tracking
    MinimalSimpleReverbAudioProcessor proc;
    proc.prepareToPlay (48000.0, 512);
    CHECK (proc.presetName() == "Default" && proc.presetStillMatches());
    const auto hall = factoryPresets()[5];
    proc.applyPreset (hall.v, hall.name);
    CHECK (proc.currentValues().nearlyEquals (hall.v, 0.2f) && proc.presetStillMatches() && proc.presetName() == "Hall");
    juce::MemoryBlock mb; proc.getStateInformation (mb);
    MinimalSimpleReverbAudioProcessor p2; p2.prepareToPlay (48000.0, 512);
    p2.setStateInformation (mb.getData(), (int) mb.getSize());
    CHECK (p2.currentValues().nearlyEquals (hall.v, 0.2f) && p2.presetName() == "Hall" && p2.presetStillMatches());
    p2.apvts.getParameter ("wet")->setValueNotifyingHost (0.9f);   // moving a knob -> Custom
    CHECK (! p2.presetStillMatches());
    // old project without the preset tag opens fine
    { MinimalSimpleReverbAudioProcessor p3; p3.apvts.state.removeProperty ("preset", nullptr); p3.apvts.state.removeProperty ("presetVals", nullptr); CHECK (p3.presetStillMatches()); }
    // garbage state does not crash
    { const char junk[] = "not xml"; p2.setStateInformation (junk, (int) sizeof junk); }

    tmp.deleteRecursively();
    std::printf ("selftest: %d failures\n", fails);
    return fails == 0 ? 0 : 1;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc > 1 && juce::String (argv[1]) == "--selftest")
        return selfTest();

    MinimalSimpleReverbAudioProcessor proc;
    proc.prepareToPlay (48000.0, 512);
    MinimalSimpleReverbAudioProcessorEditor ed (proc);
    auto img = ed.createComponentSnapshot (ed.getLocalBounds(), true, 2.0f);
    juce::File out (argc > 1 ? argv[1] : "snapshot.png");
    out.deleteFile();
    juce::FileOutputStream os (out);
    juce::PNGImageFormat().writeImageToStream (img, os);
    return 0;
}
