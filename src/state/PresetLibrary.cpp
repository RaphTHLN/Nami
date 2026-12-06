#include "state/PresetLibrary.h"

#include <BinaryData.h>

namespace nami
{
std::vector<std::pair<juce::String, juce::String>> factoryPresetJson()
{
    std::vector<std::pair<juce::String, juce::String>> out;
    for (int i = 0; i < NamiData::namedResourceListSize; ++i)
    {
        const juce::String original = NamiData::originalFilenames[i];
        if (!original.endsWithIgnoreCase(".json"))
            continue;
        int size = 0;
        if (const char* data = NamiData::getNamedResource(NamiData::namedResourceList[i], size))
            out.emplace_back(original.upToLastOccurrenceOf(".", false, false),
                             juce::String::fromUTF8(data, size));
    }
    return out;
}

juce::File PresetLibrary::defaultUserRoot()
{
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("Nami");
}

PresetLibrary::PresetLibrary(juce::File root) : userRoot(std::move(root))
{
    rescan();
}

namespace
{
PresetLibrary::Entry entryFrom(const PresetData& d)
{
    PresetLibrary::Entry e;
    e.name = d.name;
    e.author = d.author;
    e.category = d.category.isNotEmpty() ? d.category : juce::String("Other");
    e.description = d.description;
    e.tags = d.tags;
    return e;
}

juce::String sanitiseFileName(const juce::String& s)
{
    auto r = juce::File::createLegalFileName(s.trim());
    return r.isNotEmpty() ? r : juce::String("Untitled");
}
} // namespace

void PresetLibrary::rescan()
{
    loadFavourites();
    entries.clear();

    for (const auto& [fileName, json] : factoryPresetJson())
        if (auto d = PresetData::fromJson(json))
        {
            auto e = entryFrom(*d);
            e.key = "factory/" + d->name;
            e.isFactory = true;
            e.json = json;
            entries.push_back(std::move(e));
        }

    const auto folder = getUserPresetFolder();
    for (const auto& f : folder.findChildFiles(juce::File::findFiles, true, juce::String("*") + kExtension))
        if (auto d = PresetData::fromJson(f.loadFileAsString()))
        {
            auto e = entryFrom(*d);
            e.key = "user/" + f.getRelativePathFrom(folder).replaceCharacter('\\', '/');
            e.file = f;
            entries.push_back(std::move(e));
        }

    for (auto& e : entries)
        e.favourite = favourites.contains(e.key);

    std::stable_sort(entries.begin(), entries.end(), [](const Entry& a, const Entry& b) {
        if (a.isFactory != b.isFactory)
            return a.isFactory;
        const auto cats = presetCategories();
        const int ca = cats.indexOf(a.category), cb = cats.indexOf(b.category);
        if (ca != cb)
            return (ca < 0 ? 1000 : ca) < (cb < 0 ? 1000 : cb);
        return a.name.compareNatural(b.name) < 0;
    });
}

std::vector<int> PresetLibrary::search(const Query& q) const
{
    const auto words = juce::StringArray::fromTokens(q.text.toLowerCase(), true);
    std::vector<int> out;
    for (int i = 0; i < static_cast<int>(entries.size()); ++i)
    {
        const auto& e = entries[static_cast<size_t>(i)];
        if (q.favouritesOnly && !e.favourite)
            continue;
        if (q.category.isNotEmpty() && !e.category.equalsIgnoreCase(q.category))
            continue;
        if (q.tag.isNotEmpty() && !e.tags.contains(q.tag, true))
            continue;
        const auto haystack = (e.name + " " + e.author + " " + e.category + " " + e.tags.joinIntoString(" ")).toLowerCase();
        bool all = true;
        for (const auto& w : words)
            all = all && haystack.contains(w);
        if (all)
            out.push_back(i);
    }
    return out;
}

juce::StringArray PresetLibrary::getAllTags() const
{
    juce::StringArray tags;
    for (const auto& e : entries)
        for (const auto& t : e.tags)
            tags.addIfNotAlreadyThere(t.toLowerCase());
    tags.sortNatural();
    return tags;
}

int PresetLibrary::indexOf(const juce::String& key) const
{
    for (size_t i = 0; i < entries.size(); ++i)
        if (entries[i].key == key)
            return static_cast<int>(i);
    return -1;
}

std::optional<PresetData> PresetLibrary::load(int index) const
{
    if (index < 0 || index >= static_cast<int>(entries.size()))
        return std::nullopt;
    const auto& e = entries[static_cast<size_t>(index)];
    return PresetData::fromJson(e.isFactory ? e.json : e.file.loadFileAsString());
}

juce::File PresetLibrary::save(const PresetData& preset)
{
    const auto category = preset.category.isNotEmpty() ? preset.category : juce::String("Other");
    const auto folder = getUserPresetFolder().getChildFile(sanitiseFileName(category));
    folder.createDirectory();
    const auto file = folder.getChildFile(sanitiseFileName(preset.name) + kExtension);
    if (!file.replaceWithText(preset.toJson()))
        return {};
    rescan();
    return file;
}

bool PresetLibrary::remove(int index)
{
    if (index < 0 || index >= static_cast<int>(entries.size()) || entries[static_cast<size_t>(index)].isFactory)
        return false;
    const auto key = entries[static_cast<size_t>(index)].key;
    const bool ok = entries[static_cast<size_t>(index)].file.deleteFile();
    favourites.removeString(key);
    storeFavourites();
    rescan();
    return ok;
}

void PresetLibrary::setFavourite(int index, bool fav)
{
    if (index < 0 || index >= static_cast<int>(entries.size()))
        return;
    auto& e = entries[static_cast<size_t>(index)];
    e.favourite = fav;
    if (fav)
        favourites.addIfNotAlreadyThere(e.key);
    else
        favourites.removeString(e.key);
    storeFavourites();
}

void PresetLibrary::loadFavourites()
{
    favourites.clear();
    const auto v = juce::JSON::parse(userRoot.getChildFile("favourites.json"));
    if (const auto* arr = v.getArray())
        for (const auto& k : *arr)
            favourites.addIfNotAlreadyThere(k.toString());
}

void PresetLibrary::storeFavourites() const
{
    juce::Array<juce::var> arr;
    for (const auto& k : favourites)
        arr.add(k);
    userRoot.createDirectory();
    userRoot.getChildFile("favourites.json").replaceWithText(juce::JSON::toString(arr));
}
} // namespace nami
