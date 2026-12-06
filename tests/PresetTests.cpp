#include "TestHelpers.h"
#include "dsp/WavetableFactory.h"
#include "plugin/PluginProcessor.h"
#include "state/PresetLibrary.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

using namespace nami;
using namespace nami::test;
using Catch::Matchers::WithinAbs;

namespace
{
struct TempDir
{
    juce::File dir = juce::File::createTempFile("nami-presets");
    TempDir() { dir.createDirectory(); }
    ~TempDir() { dir.deleteRecursively(); }
};

EmbeddedWavetable makeTable(int frames)
{
    EmbeddedWavetable t;
    t.name = "Test Table";
    t.numFrames = frames;
    t.frames.resize(static_cast<size_t>(frames) * 2048);
    for (size_t i = 0; i < t.frames.size(); ++i)
        t.frames[i] = static_cast<float>(std::sin(0.001 * static_cast<double>(i * i % 100003)));
    return t;
}

/** Renders a chord through the full processor; returns L. */
std::vector<float> renderChord(NamiProcessor& proc, double seconds)
{
    proc.prepareToPlay(48000.0, 256);
    juce::AudioBuffer<float> buf(2, 256);
    std::vector<float> out;
    const int blocks = static_cast<int>(seconds * 48000.0 / 256.0);
    for (int b = 0; b < blocks; ++b)
    {
        juce::MidiBuffer midi;
        if (b == 0)
            for (int note : { 48, 55, 60, 64 })
                midi.addEvent(juce::MidiMessage::noteOn(1, note, 0.8f), 0);
        buf.clear();
        proc.processBlock(buf, midi);
        out.insert(out.end(), buf.getReadPointer(0), buf.getReadPointer(0) + 256);
    }
    return out;
}
} // namespace

TEST_CASE("Preset JSON round-trip", "[preset]")
{
    PresetData d;
    d.name = "Round Trip";
    d.author = "Tester";
    d.category = "Lead";
    d.tags = { "bright", "wide" };
    ParamValues v;
    v.setDefaults();
    v[P::FilterCutoff] = 432.1f;
    v[P::OscAUnison] = 7.0f;
    v[P::ReverbOn] = 1.0f;
    d.setParams(v);
    CHECK(d.params.size() == 3); // only non-default values are stored
    d.lfoShapes[1] = dsp::LfoShape::square().toString();
    d.fxOrder = { 8, 7, 6, 5, 4, 3, 2, 1, 0 };
    d.wavetables[1] = makeTable(3);

    const auto back = PresetData::fromJson(d.toJson());
    REQUIRE(back.has_value());
    CHECK(back->name == d.name);
    CHECK(back->tags == d.tags);
    CHECK(back->fxOrder == d.fxOrder);
    CHECK(back->lfoShapes == d.lfoShapes);
    CHECK_FALSE(back->wavetables[0].has_value());
    REQUIRE(back->wavetables[1].has_value());
    CHECK(*back->wavetables[1] == *d.wavetables[1]); // bit-exact float32 through base64
    const auto pv = back->getParams();
    CHECK_THAT(pv[P::FilterCutoff], WithinAbs(432.1, 1e-3));
    CHECK(pv[P::OscAUnison] == 7.0f);
    CHECK(pv[P::Polyphony] == paramSpec(P::Polyphony).def);
}

TEST_CASE("Preset loading is tolerant", "[preset]")
{
    CHECK_FALSE(PresetData::fromJson("not json").has_value());
    CHECK_FALSE(PresetData::fromJson(R"({"format":"something-else"})").has_value());
    CHECK_FALSE(PresetData::fromJson(R"({"format":"nami-preset","version":99})").has_value());

    const auto d = PresetData::fromJson(R"({"format":"nami-preset","version":1,"name":"X",
        "params":{"filter_cutoff":99999,"osc_a_unison":3.4,"no_such_param":1,"polyphony":"nan"},
        "wavetables":[{"osc":0,"name":"bad","frames":4,"data":"AAAA"}]})");
    REQUIRE(d.has_value());
    const auto v = d->getParams();
    CHECK(v[P::FilterCutoff] == 20000.0f); // clamped
    CHECK(v[P::OscAUnison] == 3.0f);        // rounded
    CHECK_FALSE(d->wavetables[0].has_value()); // wrong size -> rejected
}

TEST_CASE("Factory bank: 30 valid presets across all categories", "[preset][factory]")
{
    const auto factory = factoryPresetJson();
    CHECK(factory.size() == 30);
    std::set<juce::String> categories, names;
    for (const auto& [file, json] : factory)
    {
        INFO(file);
        const auto d = PresetData::fromJson(json);
        REQUIRE(d.has_value());
        names.insert(d->name);
        categories.insert(d->category);
        CHECK(presetCategories().contains(d->category));
        CHECK(d->tags.size() >= 2);
        for (const auto& [id, value] : d->params)
        {
            INFO(id);
            REQUIRE(paramFromId(id) != P::Count);
            const auto& spec = paramSpec(paramFromId(id));
            CHECK(value >= spec.min);
            CHECK(value <= spec.max);
        }
        // Every routed slot points at a real destination.
        const auto v = d->getParams();
        for (int s = 0; s < kNumModSlots; ++s)
            if (v.asInt(modParam(s, ModField::Source)) != 0)
                CHECK(v.asInt(modParam(s, ModField::Dest)) != 0);
    }
    CHECK(names.size() == factory.size());
    for (const char* c : { "Bass", "Lead", "Pad", "Pluck", "Keys", "FX" })
        CHECK(categories.count(c) == 1);
}

TEST_CASE("Every factory preset renders a sane signal", "[preset][factory][render]")
{
    for (const auto& [file, json] : factoryPresetJson())
    {
        INFO(file);
        NamiProcessor proc;
        const auto d = PresetData::fromJson(json);
        REQUIRE(d.has_value());
        proc.applyPreset(*d);
        CHECK(proc.getCurrentPresetName() == d->name);
        const auto out = renderChord(proc, 1.5);
        CHECK(allFinite(out));
        const float peak = peakAbs(out);
        double e = 0;
        for (float x : out)
            e += static_cast<double>(x) * x;
        const double rmsDb = 10.0 * std::log10(e / static_cast<double>(out.size()) + 1e-30);
        INFO("peak " << peak << " rms " << rmsDb << " dB");
        CHECK(peak < 2.5f);    // loud but not broken (chord of 4 notes, -6 dB master)
        CHECK(rmsDb > -50.0);  // not silent
        CHECK(std::abs(mean(out)) < 0.02);
    }
}

TEST_CASE("Processor capture/apply round-trip with an imported table", "[preset][state]")
{
    NamiProcessor a;
    const auto t = makeTable(5);
    a.setUserWavetable(1, dsp::WavetableBuilder::build(t.name, t.frames.data(), t.numFrames));
    a.getState().getParameter("filter_cutoff")->setValueNotifyingHost(0.3f);
    a.getState().getParameter("osc_b_on")->setValueNotifyingHost(1.0f);
    auto shape = dsp::LfoShape::sawUp();
    shape.points.back().curve = 0.5f;
    a.setLfoShape(3, shape);
    a.setFxOrder({ 1, 0, 2, 3, 4, 5, 6, 7, 8 });

    const auto preset = a.capturePreset();
    REQUIRE(preset.wavetables[1].has_value());
    CHECK(preset.wavetables[1]->numFrames == 5);

    NamiProcessor b;
    b.applyPreset(*PresetData::fromJson(preset.toJson()));
    CHECK(b.getCurrentWavetable(1)->getName() == "Test Table");
    CHECK(b.getCurrentWavetable(1)->getNumFrames() == 5);
    CHECK_THAT(b.getState().getParameter("filter_cutoff")->getValue(), WithinAbs(0.3, 1e-4));
    CHECK(b.getLfoShape(3).toString() == a.getLfoShape(3).toString());
    CHECK(b.getFxOrder() == a.getFxOrder());

    // Loading another preset resets what it does not mention (and drops the user table).
    PresetData init;
    init.name = "Init";
    b.applyPreset(init);
    CHECK_THAT(b.getState().getParameter("filter_cutoff")->getValue(),
               WithinAbs(paramRange(P::FilterCutoff).convertTo0to1(paramSpec(P::FilterCutoff).def), 1e-4));
    CHECK(b.getCurrentWavetable(1)->getName() == "Basic Shapes");
}

TEST_CASE("Imported tables are restored from the host session", "[preset][state]")
{
    NamiProcessor a;
    const auto t = makeTable(2);
    a.setUserWavetable(0, dsp::WavetableBuilder::build(t.name, t.frames.data(), t.numFrames));
    juce::MemoryBlock blob;
    a.getStateInformation(blob);

    NamiProcessor b;
    b.setStateInformation(blob.getData(), static_cast<int>(blob.getSize()));
    REQUIRE(b.getCurrentWavetable(0) != nullptr);
    CHECK(b.getCurrentWavetable(0)->getName() == "Test Table");
    const auto& fa = a.getCurrentWavetable(0)->getSourceFrames();
    const auto& fb = b.getCurrentWavetable(0)->getSourceFrames();
    REQUIRE(fa.size() == fb.size());
    float worst = 0.0f;
    for (size_t i = 0; i < fa.size(); ++i)
        worst = std::max(worst, std::abs(fa[i] - fb[i]));
    CHECK(worst < 1.0e-5f); // rebuilt from the stored source frames (re-normalisation is idempotent)
}

TEST_CASE("Preset library: search, tags, favourites, user presets", "[preset][library]")
{
    TempDir tmp;
    {
        PresetLibrary lib(tmp.dir);
        CHECK(lib.getEntries().size() == 30);
        CHECK(lib.getEntries().front().isFactory);

        PresetLibrary::Query q;
        q.category = "Bass";
        CHECK(lib.search(q).size() == 7);
        q = {};
        q.text = "REESE dnb";
        REQUIRE(lib.search(q).size() == 1);
        CHECK(lib.getEntries()[static_cast<size_t>(lib.search(q)[0])].name == "Reese Mover");
        q = {};
        q.tag = "wobble";
        CHECK(lib.search(q).size() == 1);
        CHECK(lib.getAllTags().contains("unison"));

        lib.setFavourite(lib.indexOf("factory/Acid Line"), true);
        PresetData mine;
        mine.name = "My Lead";
        mine.category = "Lead";
        mine.tags = { "mine", "test" };
        const auto f = lib.save(mine);
        CHECK(f.existsAsFile());
        CHECK(lib.getEntries().size() == 31);
    }
    {
        PresetLibrary lib(tmp.dir); // fresh instance: favourites and user presets persisted
        PresetLibrary::Query q;
        q.favouritesOnly = true;
        REQUIRE(lib.search(q).size() == 1);
        CHECK(lib.getEntries()[static_cast<size_t>(lib.search(q)[0])].name == "Acid Line");

        const int idx = lib.indexOf("user/Lead/My Lead.namipreset");
        REQUIRE(idx >= 0);
        CHECK_FALSE(lib.getEntries()[static_cast<size_t>(idx)].isFactory);
        CHECK(lib.load(idx)->name == "My Lead");
        CHECK_FALSE(lib.remove(lib.indexOf("factory/Acid Line"))); // factory presets are read-only
        CHECK(lib.remove(idx));
        CHECK(lib.getEntries().size() == 30);
    }
}
