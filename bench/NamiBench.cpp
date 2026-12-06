// CPU benchmark: renders the full plugin (NamiProcessor) offline and reports the
// cost as a percentage of one core in real time.
//
//   NamiBench [--quick] [--seconds N] [--block N] [--rate HZ]
//
// Each scenario plays an 8-note chord held for the whole run.

#include "plugin/PluginProcessor.h"

#include <chrono>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

using namespace nami;

namespace
{
struct Scenario
{
    const char* name;
    std::function<void(juce::AudioProcessorValueTreeState&)> setup;
};

void set(juce::AudioProcessorValueTreeState& s, P p, float plainValue)
{
    auto* param = s.getParameter(paramSpec(p).id);
    param->setValueNotifyingHost(param->convertTo0to1(plainValue));
}

struct Result
{
    double cpuPercent;
    double worstBlockPercent;
};

Result run(const Scenario& sc, double sampleRate, int blockSize, double seconds)
{
    NamiProcessor proc;
    sc.setup(proc.getState());
    proc.updateWavetables();
    proc.setPlayConfigDetails(0, 2, sampleRate, blockSize);
    proc.prepareToPlay(sampleRate, blockSize);

    juce::AudioBuffer<float> buffer(2, blockSize);
    juce::MidiBuffer midi;
    const int chord[8] = { 36, 43, 48, 52, 55, 60, 64, 67 };

    // Warm-up (also lets voices reach sustain).
    for (int b = 0; b < 200; ++b)
    {
        midi.clear();
        if (b == 0)
            for (int i = 0; i < 8; ++i)
                midi.addEvent(juce::MidiMessage::noteOn(1, chord[i], 0.9f), i);
        proc.processBlock(buffer, midi);
    }

    const int numBlocks = static_cast<int>(seconds * sampleRate / blockSize);
    midi.clear();
    using clock = std::chrono::steady_clock;
    double worst = 0.0;
    const auto start = clock::now();
    for (int b = 0; b < numBlocks; ++b)
    {
        const auto t0 = clock::now();
        proc.processBlock(buffer, midi);
        worst = std::max(worst, std::chrono::duration<double>(clock::now() - t0).count());
    }
    const double elapsed = std::chrono::duration<double>(clock::now() - start).count();
    const double audio = numBlocks * blockSize / sampleRate;
    const double blockDuration = blockSize / sampleRate;
    return { 100.0 * elapsed / audio, 100.0 * worst / blockDuration };
}
} // namespace

int main(int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juceInit;

    double seconds = 10.0, rate = 48000.0;
    int block = 128;
    for (int i = 1; i < argc; ++i)
    {
        const std::string a = argv[i];
        if (a == "--quick")
            seconds = 2.0;
        else if (a == "--seconds" && i + 1 < argc)
            seconds = std::atof(argv[++i]);
        else if (a == "--block" && i + 1 < argc)
            block = std::atoi(argv[++i]);
        else if (a == "--rate" && i + 1 < argc)
            rate = std::atof(argv[++i]);
    }

    const std::vector<Scenario> scenarios {
        { "1 osc, 8 voices, no unison", [](auto& s) { set(s, P::Polyphony, 8); } },
        { "TARGET: 1 osc, 8 voices x 16 unison + LP24",
          [](auto& s) {
              set(s, P::Polyphony, 8);
              set(s, P::OscAUnison, 16);
              set(s, P::OscAWtPos, 0.4f);
              set(s, P::FilterOn, 1);
          } },
        { "2 osc, 8 voices x 16 unison + LP24",
          [](auto& s) {
              set(s, P::Polyphony, 8);
              set(s, P::OscAUnison, 16);
              set(s, P::OscBOn, 1);
              set(s, P::OscBUnison, 16);
              set(s, P::OscAWtPos, 0.4f);
              set(s, P::OscBWtPos, 0.7f);
              set(s, P::FilterOn, 1);
          } },
        { "2 osc x 16 unison, warp Bend+ & FM, sub, noise, ladder",
          [](auto& s) {
              set(s, P::Polyphony, 8);
              set(s, P::OscAUnison, 16);
              set(s, P::OscBOn, 1);
              set(s, P::OscBUnison, 16);
              set(s, P::OscAWarpMode, 7);
              set(s, P::OscAWarpAmount, 0.4f);
              set(s, P::OscBWarpMode, 2);
              set(s, P::OscBWarpAmount, 0.5f);
              set(s, P::SubOn, 1);
              set(s, P::NoiseOn, 1);
              set(s, P::FilterOn, 1);
              set(s, P::FilterType, 9);
          } },
        { "1 osc, 8 voices, all 9 FX on (OTT, dist x4 OS, reverb...)",
          [](auto& s) {
              set(s, P::Polyphony, 8);
              for (auto p : { P::DistOn, P::ChorusOn, P::PhaserOn, P::FlangerOn, P::DelayOn, P::ReverbOn, P::CompOn,
                              P::EqOn, P::FfxOn })
                  set(s, p, 1);
              set(s, P::CompMode, 1);
          } },
    };

    std::printf("Nami CPU benchmark  -  %.0f Hz, block %d, %.0f s per scenario\n", rate, block, seconds);
    std::printf("%-58s %10s %14s\n", "scenario", "CPU %core", "worst block %");
    for (const auto& sc : scenarios)
    {
        const auto r = run(sc, rate, block, seconds);
        std::printf("%-58s %9.2f%% %13.1f%%\n", sc.name, r.cpuPercent, r.worstBlockPercent);
    }
    return 0;
}
