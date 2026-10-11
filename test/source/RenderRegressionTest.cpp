#include <gtest/gtest.h>
#include <juzi/juzi.h>

#include "helpers/AudioAnalysis.h"
#include "helpers/SynthHarness.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <map>

namespace
{
using namespace juzi::test;

constexpr double sampleRate = 48000.0;
constexpr double noteOffTime = 1.0;
constexpr double renderTime = 4.25;
constexpr double bandComparisonFloorDb = -60.0;
constexpr std::array<double, 10> octaveBandEdges {
    20.0, 40.0, 80.0, 160.0, 315.0, 630.0, 1250.0, 2500.0, 5000.0, 10000.0
};

const juce::StringArray factoryPresets {
    "Init", "Dual Lead", "Noise Sweep", "Pluck", "Saw Pad", "Wobble Bass"
};

struct Fingerprint
{
    double peak = 0.0;
    double rms = 0.0;
    std::array<double, 3> envelope {};
    std::array<double, octaveBandEdges.size() - 1> octaveBandsDb {};
    double centroid = 0.0;
    double releaseSeconds = 0.0;
};

Fingerprint renderFingerprint (const juce::String& preset, juce::AudioBuffer<float>* exported = nullptr)
{
    SynthHarness harness (sampleRate, 512);
    if (! harness.loadFactoryPreset (preset))
        throw std::runtime_error ("Missing factory preset: " + preset.toStdString());

    auto audio = harness.render (renderTime,
        { noteOn (0.0, 60), noteOff (noteOffTime, 60) });
    const auto held = view (audio, sampleRate, 0.1, noteOffTime);
    const Spectrum spectrum (held, sampleRate);
    Fingerprint result;
    result.peak = peak (held);
    result.rms = rms (held);
    result.envelope = {
        rms (view (audio, sampleRate, 0.0, 0.1)),
        rms (view (audio, sampleRate, 0.25, 0.5)),
        rms (view (audio, sampleRate, 0.75, noteOffTime))
    };

    for (size_t i = 0; i < result.octaveBandsDb.size(); ++i)
        result.octaveBandsDb[i] = spectrum.bandPowerDb (octaveBandEdges[i], octaveBandEdges[i + 1]);

    result.centroid = spectrum.spectralCentroid (20.0, sampleRate / 2.0);
    const auto tail = view (audio, sampleRate, noteOffTime, renderTime);
    const auto last = lastSampleAbove (tail.data, tail.numSamples, 1.0e-6f);
    result.releaseSeconds = last < 0 ? 0.0 : static_cast<double> (last + 1) / sampleRate;

    if (exported != nullptr)
        *exported = std::move (audio);

    return result;
}

juce::var fingerprintToVar (const Fingerprint& fingerprint)
{
    auto result = juce::var (new juce::DynamicObject());
    result.getDynamicObject()->setProperty ("peak", fingerprint.peak);
    result.getDynamicObject()->setProperty ("rms", fingerprint.rms);
    result.getDynamicObject()->setProperty ("envelope", juce::var (juce::Array<juce::var> {
        fingerprint.envelope[0], fingerprint.envelope[1], fingerprint.envelope[2] }));

    juce::Array<juce::var> bands;
    for (const auto level : fingerprint.octaveBandsDb)
        bands.add (level);
    result.getDynamicObject()->setProperty ("octaveBandsDb", bands);
    result.getDynamicObject()->setProperty ("centroid", fingerprint.centroid);
    result.getDynamicObject()->setProperty ("releaseSeconds", fingerprint.releaseSeconds);
    return result;
}

Fingerprint fingerprintFromVar (const juce::var& value)
{
    Fingerprint result;
    result.peak = value["peak"];
    result.rms = value["rms"];
    result.centroid = value["centroid"];
    result.releaseSeconds = value["releaseSeconds"];

    const auto envelope = value["envelope"];
    const auto bands = value["octaveBandsDb"];
    if (! envelope.isArray() || envelope.size() != static_cast<int> (result.envelope.size())
        || ! bands.isArray() || bands.size() != static_cast<int> (result.octaveBandsDb.size()))
        throw std::runtime_error ("Malformed render fingerprint entry");

    for (size_t i = 0; i < result.envelope.size(); ++i)
        result.envelope[i] = envelope[static_cast<int> (i)];
    for (size_t i = 0; i < result.octaveBandsDb.size(); ++i)
        result.octaveBandsDb[i] = bands[static_cast<int> (i)];
    return result;
}

juce::File referenceFile()
{
    return juce::File (JUZI_TEST_SOURCE_DIR).getChildFile ("reference/render_fingerprints.json");
}

bool environmentIsSet (const char* name, const char* expected = nullptr)
{
    const auto value = juce::SystemStats::getEnvironmentVariable (name, {});
    return expected == nullptr ? value.isNotEmpty() : value == expected;
}

juce::var makeReferenceDocument (const std::map<juce::String, Fingerprint>& values)
{
    auto document = juce::var (new juce::DynamicObject());
    document.getDynamicObject()->setProperty ("version", 1);

    auto presets = juce::var (new juce::DynamicObject());
    for (const auto& [name, fingerprint] : values)
        presets.getDynamicObject()->setProperty (name, fingerprintToVar (fingerprint));
    document.getDynamicObject()->setProperty ("presets", presets);
    document.getDynamicObject()->setProperty ("tolerances", juce::var (new juce::DynamicObject()));
    auto* tolerances = document.getDynamicObject()->getProperty ("tolerances").getDynamicObject();
    tolerances->setProperty ("peak", 0.04);
    tolerances->setProperty ("rms", 0.025);
    tolerances->setProperty ("envelope", 0.02);
    tolerances->setProperty ("octaveBandsDb", 2.0);
    tolerances->setProperty ("centroid", 150.0);
    tolerances->setProperty ("releaseSeconds", 0.025);
    return document;
}

void exportWave (const juce::String& preset, const juce::AudioBuffer<float>& audio)
{
    const auto directory = juce::File (juce::SystemStats::getEnvironmentVariable ("JUZI_RENDER_DIR", {}));
    if (! directory.isDirectory() && ! directory.createDirectory())
        throw std::runtime_error ("Could not create JUZI_RENDER_DIR");

    const auto file = directory.getChildFile (preset + ".wav");
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::OutputStream> stream (file.createOutputStream());
    if (stream == nullptr)
        throw std::runtime_error ("Could not create render WAV: " + file.getFullPathName().toStdString());
    auto writer = wav.createWriterFor (stream, juce::AudioFormatWriterOptions {}
                                                  .withSampleRate (sampleRate)
                                                  .withNumChannels (audio.getNumChannels())
                                                  .withBitsPerSample (24));
    if (writer == nullptr)
        throw std::runtime_error ("Could not create render WAV writer");

    writer->writeFromAudioSampleBuffer (audio, 0, audio.getNumSamples());
}

} // namespace

namespace juzi::test
{
int updateRenderReferences();

int updateRenderReferences()
{
    std::map<juce::String, Fingerprint> measured;
    for (const auto& name : factoryPresets)
        measured.emplace (name, renderFingerprint (name));

    const auto file = referenceFile();
    return file.getParentDirectory().createDirectory()
        && file.replaceWithText (juce::JSON::toString (makeReferenceDocument (measured), true)) ? 0 : 1;
}
}

TEST (RenderRegression, FactoryPresetFingerprintsMatchTheReference)
{
    std::map<juce::String, Fingerprint> measured;
    for (const auto& name : factoryPresets)
    {
        juce::AudioBuffer<float> audio;
        measured.emplace (name, renderFingerprint (name, environmentIsSet ("JUZI_RENDER_DIR") ? &audio : nullptr));
        if (environmentIsSet ("JUZI_RENDER_DIR"))
            exportWave (name, audio);
    }

    const auto file = referenceFile();
    if (environmentIsSet ("JUZI_UPDATE_REFERENCES", "1"))
    {
        if (! file.getParentDirectory().createDirectory())
            FAIL() << "Could not create " << file.getParentDirectory().getFullPathName();
        ASSERT_TRUE (file.replaceWithText (juce::JSON::toString (makeReferenceDocument (measured), true)));
        SUCCEED();
        return;
    }

    const auto parsed = juce::JSON::parse (file);
    ASSERT_TRUE (parsed.isObject()) << "Missing or invalid " << file.getFullPathName()
                                   << "; set JUZI_UPDATE_REFERENCES=1 to generate it";
    const auto references = parsed["presets"];
    const auto tolerances = parsed["tolerances"];
    ASSERT_TRUE (references.isObject());

    for (const auto& name : factoryPresets)
    {
        SCOPED_TRACE (name);
        ASSERT_TRUE (references.hasProperty (name)) << "reference missing factory preset";
        const auto expected = fingerprintFromVar (references.getProperty (name, {}));
        const auto actual = measured.at (name);
        if (name == "Noise Sweep")
            EXPECT_GT (actual.peak, actual.rms * 2.5) << "noise crest factor";
        else
            EXPECT_NEAR (actual.peak, expected.peak, static_cast<double> (tolerances["peak"]));
        EXPECT_NEAR (actual.rms, expected.rms, static_cast<double> (tolerances["rms"]));
        EXPECT_NEAR (actual.centroid, expected.centroid, static_cast<double> (tolerances["centroid"]));
        EXPECT_NEAR (actual.releaseSeconds, expected.releaseSeconds,
                     static_cast<double> (tolerances["releaseSeconds"]));

        for (size_t i = 0; i < actual.envelope.size(); ++i)
            EXPECT_NEAR (actual.envelope[i], expected.envelope[i],
                         static_cast<double> (tolerances["envelope"])) << "envelope segment " << i;
        for (size_t i = 0; i < actual.octaveBandsDb.size(); ++i)
            EXPECT_NEAR (std::max (actual.octaveBandsDb[i], bandComparisonFloorDb),
                         std::max (expected.octaveBandsDb[i], bandComparisonFloorDb),
                         static_cast<double> (tolerances["octaveBandsDb"])) << "octave band " << i;
    }
}
