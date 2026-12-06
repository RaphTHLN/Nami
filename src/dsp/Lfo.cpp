#include "dsp/Lfo.h"

namespace nami::dsp
{
float curveShape(float p, float curve) noexcept
{
    const float a = 7.0f * std::clamp(curve, -1.0f, 1.0f);
    if (std::abs(a) < 1.0e-3f)
        return p;
    return (std::exp(a * p) - 1.0f) / (std::exp(a) - 1.0f);
}

void LfoShape::sanitise()
{
    for (auto& p : points)
    {
        p.x = std::clamp(p.x, 0.0f, 1.0f);
        p.y = std::clamp(p.y, 0.0f, 1.0f);
        p.curve = std::clamp(p.curve, -1.0f, 1.0f);
    }
    std::stable_sort(points.begin(), points.end(), [](const Point& a, const Point& b) { return a.x < b.x; });
    if (points.size() > static_cast<size_t>(kMaxPoints))
        points.resize(static_cast<size_t>(kMaxPoints));
    if (points.empty())
        points = { { 0.0f, 0.5f, 0.0f }, { 1.0f, 0.5f, 0.0f } };
    if (points.front().x > 0.0f)
        points.insert(points.begin(), { 0.0f, points.front().y, 0.0f });
    if (points.back().x < 1.0f)
        points.push_back({ 1.0f, points.front().y, 0.0f });
}

juce::String LfoShape::toString() const
{
    juce::StringArray parts;
    for (const auto& p : points)
        parts.add(juce::String(p.x, 5) + "," + juce::String(p.y, 5) + "," + juce::String(p.curve, 4));
    return parts.joinIntoString(";");
}

LfoShape LfoShape::fromString(const juce::String& s)
{
    LfoShape shape;
    for (const auto& tok : juce::StringArray::fromTokens(s, ";", ""))
    {
        const auto v = juce::StringArray::fromTokens(tok, ",", "");
        if (v.size() >= 2)
            shape.points.push_back({ v[0].getFloatValue(), v[1].getFloatValue(), v.size() > 2 ? v[2].getFloatValue() : 0.0f });
    }
    shape.sanitise();
    return shape;
}

bool LfoShape::operator==(const LfoShape& o) const
{
    if (points.size() != o.points.size())
        return false;
    for (size_t i = 0; i < points.size(); ++i)
        if (std::abs(points[i].x - o.points[i].x) > 1e-5f || std::abs(points[i].y - o.points[i].y) > 1e-5f
            || std::abs(points[i].curve - o.points[i].curve) > 1e-4f)
            return false;
    return true;
}

LfoShape LfoShape::triangle() { return { { { 0.0f, 0.0f, 0.0f }, { 0.5f, 1.0f, 0.0f }, { 1.0f, 0.0f, 0.0f } } }; }
// Four curved quarter-segments. curve = +-0.25 makes each quarter match sin/cos at
// its midpoint exactly (1/(e^(a/2)+1) = 1 - 1/sqrt(2)); max error vs a true sine ~2%.
LfoShape LfoShape::sine()
{
    return { { { 0.0f, 0.5f, -0.25f }, { 0.25f, 1.0f, 0.25f }, { 0.5f, 0.5f, -0.25f }, { 0.75f, 0.0f, 0.25f }, { 1.0f, 0.5f, 0.0f } } };
}
LfoShape LfoShape::sawUp() { return { { { 0.0f, 0.0f, 0.0f }, { 1.0f, 1.0f, 0.0f } } }; }
LfoShape LfoShape::sawDown() { return { { { 0.0f, 1.0f, 0.0f }, { 1.0f, 0.0f, 0.0f } } }; }
LfoShape LfoShape::square() { return { { { 0.0f, 1.0f, 0.0f }, { 0.5f, 1.0f, 0.0f }, { 0.5f, 0.0f, 0.0f }, { 1.0f, 0.0f, 0.0f } } }; }

std::shared_ptr<const LfoTable> LfoTable::render(const LfoShape& in)
{
    auto shape = in;
    shape.sanitise();
    auto table = std::make_shared<LfoTable>();
    const auto& pts = shape.points;

    size_t seg = 0;
    for (int i = 0; i <= kSize; ++i)
    {
        const float x = static_cast<float>(i) / static_cast<float>(kSize);
        while (seg + 2 < pts.size() && x >= pts[seg + 1].x)
            ++seg;
        const auto& a = pts[seg];
        const auto& b = pts[std::min(seg + 1, pts.size() - 1)];
        const float w = b.x - a.x;
        const float p = w > 1.0e-6f ? std::clamp((x - a.x) / w, 0.0f, 1.0f) : 1.0f;
        table->data[static_cast<size_t>(i)] = a.y + (b.y - a.y) * curveShape(p, a.curve);
    }
    table->data[kSize] = table->data[0];
    return table;
}
} // namespace nami::dsp
