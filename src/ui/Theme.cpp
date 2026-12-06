#include "ui/Theme.h"

#include <BinaryData.h>

namespace nami::ui::theme
{
namespace
{
juce::Typeface::Ptr loadEmbedded(const char* originalName)
{
    for (int i = 0; i < NamiData::namedResourceListSize; ++i)
        if (juce::String(NamiData::originalFilenames[i]) == originalName)
        {
            int size = 0;
            if (const char* data = NamiData::getNamedResource(NamiData::namedResourceList[i], size))
                return juce::Typeface::createSystemTypefaceFor(data, static_cast<size_t>(size));
        }
    return nullptr;
}

juce::Typeface::Ptr typeface(Face face)
{
    static const juce::Typeface::Ptr label = loadEmbedded("NotoSans-SemiCondensedSemiBold.ttf");
    static const juce::Typeface::Ptr title = loadEmbedded("NotoSans-CondensedBold.ttf");
    static const juce::Typeface::Ptr mono = loadEmbedded("NotoSansMono-Medium.ttf");
    switch (face)
    {
    case Face::Title: return title;
    case Face::Mono: return mono;
    default: return label;
    }
}
} // namespace

juce::Font font(Face face, float height)
{
    if (auto tf = typeface(face))
        return juce::Font(juce::FontOptions(tf).withHeight(height));
    return juce::Font(juce::FontOptions(height)); // fallback: system sans
}
} // namespace nami::ui::theme
