#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <iostream>

namespace
{
constexpr double rate = 44100.0;
constexpr int blockSize = 512;

struct TestPlayHead final : juce::AudioPlayHead
{
    juce::int64 samples = 0;
    bool playing = true;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo pos;
        pos.setBpm(120.0);
        pos.setTimeInSamples(samples);
        pos.setTimeInSeconds(static_cast<double>(samples) / rate);
        pos.setPpqPosition(static_cast<double>(samples) * 2.0 / rate);
        pos.setTimeSignature(TimeSignature{4, 4});
        pos.setIsPlaying(playing);
        return pos;
    }
};

int fail(const juce::String& message)
{
    std::cerr << "FAIL: " << message.toStdString() << std::endl;
    return 1;
}
}

int main(int argc, char** argv)
{
    if (argc != 2) return fail("Expected a VST3 bundle path");
    juce::ScopedJuceInitialiser_GUI juceInit;
    juce::AudioPluginFormatManager formats;
    auto* vst3 = new juce::VST3PluginFormat();
    formats.addFormat(vst3);
    juce::OwnedArray<juce::PluginDescription> descriptions;
    vst3->findAllTypesForFile(descriptions, juce::File(argv[1]).getFullPathName());
    if (descriptions.size() != 1) return fail("Expected exactly one VST3 class");
    const auto& desc = *descriptions[0];
    if (!desc.isInstrument) return fail("VST3 class is not classified as an instrument");
    juce::String error;
    auto instance = formats.createPluginInstance(desc, rate, blockSize, error);
    if (!instance) return fail("Instantiation: " + error);
    if (!instance->acceptsMidi() || !instance->producesMidi())
        return fail("Missing MIDI input/output event bus");
    if (instance->getTotalNumOutputChannels() != 2 || instance->getTotalNumInputChannels() != 0)
        return fail("Expected stereo audio output and no audio input");
    TestPlayHead playHead;
    instance->setPlayHead(&playHead);
    instance->setRateAndBufferSizeDetails(rate, blockSize);
    instance->prepareToPlay(rate, blockSize);
    juce::AudioBuffer<float> audio(2, blockSize);
    juce::MidiBuffer midi;
    int notes = 0;
    for (int i = 0; i < 690; ++i)
    {
        audio.clear();
        midi.clear();
        instance->processBlock(audio, midi);
        for (const auto event : midi)
            if (event.getMessage().isNoteOn() && event.getMessage().getChannel() == 10)
                ++notes;
        for (int channel = 0; channel < audio.getNumChannels(); ++channel)
            if (audio.getMagnitude(channel, 0, blockSize) != 0.0f)
                return fail("MIDI generator produced audio");
        playHead.samples += blockSize;
    }
    instance->releaseResources();
    instance->setPlayHead(nullptr);
    if (notes == 0) return fail("No channel-10 note-on events observed in host playback");
    std::cout << "PASS: instrument category, VST3 instantiation, MIDI I/O, stereo silent output, "
              << notes << " channel-10 note-ons" << std::endl;
    return 0;
}
