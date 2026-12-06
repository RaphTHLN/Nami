#pragma once

#include "state/Preset.h"

namespace nami
{
/** Factory + user preset catalogue with tags, favourites and search.
    Message thread only (does file I/O).

    Layout of the user folder (default: <user app data>/Nami):
      Presets/<Category>/<Name>.namipreset   user presets (JSON, see PresetData)
      favourites.json                         ["factory/<name>", "user/<relative path>", ...] */
class PresetLibrary
{
public:
    struct Entry
    {
        juce::String key;      ///< stable id: "factory/<name>" or "user/<relative path>"
        juce::String name, author, category, description;
        juce::StringArray tags;
        bool isFactory = false;
        bool favourite = false;
        juce::File file;       ///< user presets only
        juce::String json;     ///< factory presets only (embedded)
    };

    struct Query
    {
        juce::String text;      ///< every whitespace-separated word must match name/author/category/tags
        juce::String category;  ///< empty = all
        juce::String tag;       ///< empty = all
        bool favouritesOnly = false;
    };

    static constexpr const char* kExtension = ".namipreset";

    explicit PresetLibrary(juce::File userRoot = defaultUserRoot());

    static juce::File defaultUserRoot();
    juce::File getUserPresetFolder() const { return userRoot.getChildFile("Presets"); }

    /** Re-reads the factory list and the user folder. */
    void rescan();

    const std::vector<Entry>& getEntries() const noexcept { return entries; }
    /** Indices into getEntries(), sorted factory first then by category and name. */
    std::vector<int> search(const Query& q) const;
    juce::StringArray getAllTags() const;
    int indexOf(const juce::String& key) const;

    std::optional<PresetData> load(int index) const;
    /** Writes a user preset (overwrites a user preset with the same category / name). */
    juce::File save(const PresetData& preset);
    bool remove(int index);

    void setFavourite(int index, bool fav);

private:
    void loadFavourites();
    void storeFavourites() const;

    juce::File userRoot;
    std::vector<Entry> entries;
    juce::StringArray favourites;
};

/** The factory presets compiled into the binary, as (name, json) pairs. */
std::vector<std::pair<juce::String, juce::String>> factoryPresetJson();
} // namespace nami
