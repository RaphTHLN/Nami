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
    const juce::SharedResourcePointer<SharedUiResources> res;
    switch (face)
    {
    case Face::Title: return res->title;
    case Face::Mono: return res->mono;
    default: return res->label;
    }
}
} // namespace

SharedUiResources::SharedUiResources()
    : label(loadEmbedded("Montserrat-SemiBold.otf")),
      title(loadEmbedded("Montserrat-Bold.otf")),
      mono(loadEmbedded("NotoSansMono-Medium.ttf"))
{
}

juce::Font font(Face face, float height)
{
    if (auto tf = typeface(face))
        return juce::Font(juce::FontOptions(tf).withHeight(height));
    return juce::Font(juce::FontOptions(height)); // fallback: system sans
}
} // namespace nami::ui::theme
