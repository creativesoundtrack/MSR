// Developer tool: renders the editor to PNG (never shipped). Usage: msr_snapshot out.png
#include "../Source/PluginEditor.h"

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    MinimalSimpleReverbAudioProcessor proc;
    proc.prepareToPlay (48000.0, 512);
    MinimalSimpleReverbAudioProcessorEditor ed (proc);
    const float scale = 2.0f;
    auto img = ed.createComponentSnapshot (ed.getLocalBounds(), true, scale);
    juce::File out (argc > 1 ? argv[1] : "snapshot.png");
    out.deleteFile();
    juce::FileOutputStream os (out);
    juce::PNGImageFormat().writeImageToStream (img, os);
    return 0;
}
