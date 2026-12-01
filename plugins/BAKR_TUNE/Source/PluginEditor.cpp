#include "PluginEditor.h"

using namespace btune;
using juce::Colour; using juce::Graphics; using juce::Rectangle; using juce::Path; using juce::Point;

namespace
{
constexpr int kW = 1120, kH = 630;
const Colour cBg      { 0xff06050b };
const Colour cPanelA  { 0xff1a1630 };
const Colour cPanelB  { 0xff0b0a14 };
const Colour cText    { 0xffeef0fa };
const Colour cDim     { 0xff9a97b8 };
const Colour cPurple  { 0xff9b4dff };
const Colour cViolet  { 0xff6a2bff };
const Colour cCyan    { 0xff23c8ff };
const Colour cGreen   { 0xff2bff88 };
const Colour cAmber   { 0xffffb547 };
const Colour cRed     { 0xffff4d6a };

const char* kNames[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
juce::String noteName (int m) { return kNames[((m % 12) + 12) % 12]; }

juce::Font font (float h, int style = juce::Font::plain) { return juce::Font (juce::FontOptions (h, style)); }
juce::Font bold (float h) { return font (h, juce::Font::bold); }

// Panneau à coins coupés (style de la maquette)
Path chamfer (Rectangle<float> r, float c)
{
    Path p;
    p.startNewSubPath (r.getX() + c, r.getY());
    p.lineTo (r.getRight() - c, r.getY()); p.lineTo (r.getRight(), r.getY() + c);
    p.lineTo (r.getRight(), r.getBottom() - c); p.lineTo (r.getRight() - c, r.getBottom());
    p.lineTo (r.getX() + c, r.getBottom()); p.lineTo (r.getX(), r.getBottom() - c);
    p.lineTo (r.getX(), r.getY() + c); p.closeSubPath();
    return p;
}

void panel (Graphics& g, Rectangle<float> r, Colour glow, float cut = 16.0f)
{
    const auto p = chamfer (r, cut);
    g.setColour (glow.withAlpha (0.10f)); g.strokePath (chamfer (r.expanded (2.0f), cut + 1), juce::PathStrokeType (4.0f));
    g.setGradientFill (juce::ColourGradient (cPanelA, r.getX(), r.getY(), cPanelB, r.getX(), r.getBottom(), false));
    g.fillPath (p);
    g.setGradientFill (juce::ColourGradient (Colour (0xff3a3266), r.getX(), r.getY(), Colour (0xff1a1630), r.getX(), r.getBottom(), false));
    g.strokePath (p, juce::PathStrokeType (1.4f));
}

void pill (Graphics& g, Rectangle<float> r, const juce::String& text, float fh = 17.0f)
{
    g.setColour (Colour (0xff07060d)); g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    g.setColour (Colour (0xff2c2848)); g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.2f);
    g.setColour (cText); g.setFont (bold (fh));
    g.drawText (text, r, juce::Justification::centred);
}

void glowText (Graphics& g, const juce::String& t, Rectangle<float> r, const juce::Font& f, Colour c)
{
    g.setFont (f);
    for (int k = 3; k >= 1; --k)
    {
        g.setColour (c.withAlpha (0.10f));
        for (float dx : { -1.0f, 1.0f }) for (float dy : { -1.0f, 1.0f })
            g.drawText (t, r.translated (dx * k, dy * k), juce::Justification::centred);
    }
    g.setColour (c); g.drawText (t, r, juce::Justification::centred);
}

Path checkMark (Rectangle<float> r)
{
    Path p;
    p.startNewSubPath (r.getX(), r.getCentreY());
    p.lineTo (r.getX() + r.getWidth() * 0.38f, r.getBottom());
    p.lineTo (r.getRight(), r.getY());
    return p;
}
}

//==============================================================================
LnF::LnF()
{
    setColour (juce::ComboBox::textColourId, cText);
    setColour (juce::ComboBox::backgroundColourId, Colour (0xff0a0913));
    setColour (juce::ComboBox::outlineColourId, Colour (0xff2c2848));
    setColour (juce::PopupMenu::backgroundColourId, Colour (0xff141126));
    setColour (juce::PopupMenu::textColourId, cText);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, Colour (0xff4a23a8));
    setColour (juce::PopupMenu::highlightedTextColourId, cText);
    setColour (juce::PopupMenu::headerTextColourId, cDim);
    setColour (juce::TextButton::textColourOffId, cText);
    setColour (juce::TextButton::textColourOnId, cText);
}

juce::Font LnF::getComboBoxFont (juce::ComboBox&) { return font (19.0f); }
juce::Font LnF::getPopupMenuFont() { return font (16.0f); }
juce::Font LnF::getTextButtonFont (juce::TextButton&, int) { return font (18.0f); }

void LnF::positionComboBoxText (juce::ComboBox& box, juce::Label& l)
{
    l.setBounds (10, 1, box.getWidth() - 36, box.getHeight() - 2);
    l.setFont (getComboBoxFont (box));
}

void LnF::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    auto r = Rectangle<float> (0, 0, (float) w, (float) h).reduced (1.0f);
    g.setColour (box.findColour (juce::ComboBox::backgroundColourId)); g.fillRoundedRectangle (r, 8.0f);
    g.setColour (Colour (0xff2c2848)); g.drawRoundedRectangle (r, 8.0f, 1.2f);
    Path a; const float ax = (float) w - 18.0f, ay = h * 0.5f;
    a.addTriangle (ax - 7, ay - 4, ax + 7, ay - 4, ax, ay + 5);
    g.setColour (cText); g.fillPath (a);
}

void LnF::drawButtonBackground (Graphics& g, juce::Button& b, const Colour&, bool over, bool)
{
    if (b.getProperties()["flat"]) return;
    auto r = b.getLocalBounds().toFloat().reduced (2.0f);
    if (b.getToggleState())
    {
        g.setColour (cPurple.withAlpha (0.35f)); g.drawRoundedRectangle (r.expanded (1.5f), 10.0f, 4.0f);
        g.setGradientFill (juce::ColourGradient (Colour (0xff8a3dff), r.getX(), r.getY(), Colour (0xff4b16c9), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle (r, 9.0f);
        g.setColour (Colour (0xffc9a5ff)); g.drawRoundedRectangle (r, 9.0f, 1.5f);
    }
    else
    {
        g.setGradientFill (juce::ColourGradient (Colour (0xff1d1a2e), r.getX(), r.getY(), Colour (0xff0e0c18), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle (r, 9.0f);
        g.setColour (over ? Colour (0xff57508a) : Colour (0xff35304f)); g.drawRoundedRectangle (r, 9.0f, 1.2f);
    }
}

void LnF::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
{
    const auto v = s.getProperties()["accent"];
    const Colour ac = v.isVoid() ? cPurple : Colour ((juce::uint32) (juce::int64) v);
    const bool small = s.getProperties()["small"];
    auto r = Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    const float d = juce::jmin (r.getWidth(), r.getHeight());
    const auto c = r.getCentre();
    const float rad = d * 0.5f - (small ? 4.0f : 14.0f);
    const bool bipolar = s.getMinimum() < 0 && s.getMaximum() > 0;
    const float ang = a0 + pos * (a1 - a0);
    const float from = bipolar ? (a0 + a1) * 0.5f : a0;

    if (! small)
    {
        const int nt = 21;
        for (int i = 0; i < nt; ++i)
        {
            const float a = a0 + (a1 - a0) * i / (nt - 1);
            const bool lit = (a >= juce::jmin (from, ang) - 0.01f && a <= juce::jmax (from, ang) + 0.01f);
            const float r1 = rad + 7, r2 = rad + (i % 5 == 0 ? 14.0f : 11.0f);
            g.setColour (lit ? ac.withAlpha (0.95f) : Colour (0xff3b3658));
            g.drawLine (c.x + std::sin (a) * r1, c.y - std::cos (a) * r1, c.x + std::sin (a) * r2, c.y - std::cos (a) * r2, 1.6f);
        }
    }
    const float th = small ? 4.0f : 6.0f;
    Path track; track.addCentredArc (c.x, c.y, rad, rad, 0, a0, a1, true);
    g.setColour (Colour (0xff1c1930)); g.strokePath (track, juce::PathStrokeType (th, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    Path val; val.addCentredArc (c.x, c.y, rad, rad, 0, juce::jmin (from, ang), juce::jmax (from, ang), true);
    g.setColour (ac.withAlpha (0.18f)); g.strokePath (val, juce::PathStrokeType (th * 3.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (ac.withAlpha (0.35f)); g.strokePath (val, juce::PathStrokeType (th * 1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (ac.brighter (0.3f)); g.strokePath (val, juce::PathStrokeType (th, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // bouton en métal brossé
    const float br = rad * (small ? 0.72f : 0.76f);
    auto body = Rectangle<float> (br * 2, br * 2).withCentre (c);
    g.setColour (Colour (0x99000000)); g.fillEllipse (body.translated (0, 4).expanded (3));
    g.setGradientFill (juce::ColourGradient (Colour (0xff9a9caa), c.x - br * 0.5f, c.y - br * 0.9f, Colour (0xff1b1c22), c.x + br * 0.5f, c.y + br, false));
    g.fillEllipse (body);
    for (int k = 1; k < 9; ++k)
    {
        g.setColour (Colour ((juce::uint8) 255, (juce::uint8) 255, (juce::uint8) 255, (juce::uint8) (k % 2 ? 10 : 20)));
        g.drawEllipse (body.reduced (br * k / 10.0f), 1.0f);
    }
    g.setGradientFill (juce::ColourGradient (Colour (0x55ffffff), c.x - br, c.y - br, Colour (0x00ffffff), c.x, c.y, false));
    g.fillEllipse (body.reduced (2));
    g.setColour (Colour (0xff0d0c14)); g.drawEllipse (body, 1.5f);
    const Point<float> p1 (c.x + std::sin (ang) * br * 0.35f, c.y - std::cos (ang) * br * 0.35f);
    const Point<float> p2 (c.x + std::sin (ang) * br * 0.9f, c.y - std::cos (ang) * br * 0.9f);
    g.setColour (ac.withAlpha (0.45f)); g.drawLine ({ p1, p2 }, 6.0f);
    g.setColour (Colour (0xfff3eaff)); g.drawLine ({ p1, p2 }, 2.5f);
}

//==============================================================================
KnobPanel::KnobPanel (juce::AudioProcessorValueTreeState& st, const juce::String& id, const juce::String& t,
                      Colour a, const juce::String& l, const juce::String& h, bool sm)
    : slider (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox),
      att (st, id, slider), title (t), lo (l), hi (h), accent (a), small (sm)
{
    slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.22f, juce::MathConstants<float>::pi * 2.78f, true);
    slider.getProperties().set ("accent", (juce::int64) a.getARGB());
    slider.getProperties().set ("small", sm);
    auto* prm = st.getParameter (id);
    slider.setDoubleClickReturnValue (true, (double) prm->convertFrom0to1 (prm->getDefaultValue()));
    slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible (slider);
}

void KnobPanel::resized()
{
    auto r = getLocalBounds();
    if (small) slider.setBounds (r.withTrimmedTop (22).withTrimmedBottom (34).reduced (8, 0));
    else slider.setBounds (r.withTrimmedTop (40).withTrimmedBottom (48).reduced (14, 0));
}

void KnobPanel::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    if (! small) panel (g, r, accent);
    g.setColour (cText);
    g.setFont (bold (small ? 15.0f : 20.0f));
    g.drawText (title, small ? r.withHeight (22.0f) : r.withHeight (44.0f).withTrimmedTop (8.0f), juce::Justification::centred);

    const juce::String val = slider.getTextFromValue (slider.getValue());
    auto pr = small ? Rectangle<float> (r.getCentreX() - 34, r.getBottom() - 26, 68, 24)
                    : Rectangle<float> (r.getCentreX() - 66, r.getBottom() - 46, 132, 32);
    pill (g, pr, val, small ? 14.0f : 19.0f);
    g.setColour (cDim); g.setFont (font (small ? 10.5f : 15.0f));
    if (small)
    {
        g.drawText (lo, Rectangle<float> (r.getX() + 4, pr.getY() - 18, 28, 14), juce::Justification::centredLeft);
        g.drawText (hi, Rectangle<float> (r.getRight() - 32, pr.getY() - 18, 28, 14), juce::Justification::centredRight);
    }
    else
    {
        g.drawText (lo, Rectangle<float> (r.getX() + 14, pr.getY() - 24, 40, 20), juce::Justification::centredLeft);
        g.drawText (hi, Rectangle<float> (r.getRight() - 54, pr.getY() - 24, 40, 20), juce::Justification::centredRight);
    }
}

//==============================================================================
void TuneGauge::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    const auto c = r.getCentre();
    const float R = juce::jmin (r.getWidth(), r.getHeight()) * 0.5f - 8.0f;
    auto circle = [&] (float rad) { return Rectangle<float> (rad * 2, rad * 2).withCentre (c); };

    // halo violet -> cyan
    for (int k = 5; k >= 1; --k)
    {
        g.setGradientFill (juce::ColourGradient (cPurple.withAlpha (0.09f), c.x - R, c.y, cCyan.withAlpha (0.09f), c.x + R, c.y, false));
        g.drawEllipse (circle (R + (float) k * 1.6f), 2.0f);
    }
    g.setColour (Colour (0xff07060d)); g.fillEllipse (circle (R));
    g.setGradientFill (juce::ColourGradient (cPurple, c.x - R, c.y, cCyan, c.x + R, c.y, false));
    g.drawEllipse (circle (R), 3.0f);
    g.setGradientFill (juce::ColourGradient (Colour (0xff141029), c.x, c.y - R, Colour (0xff050409), c.x, c.y + R, false));
    g.fillEllipse (circle (R - 5));

    const bool voiced = frame.in > 0 && frame.target >= 0;
    const float cents = voiced ? juce::jlimit (-50.0f, 50.0f, (frame.in - (float) frame.target) * 100.0f) : 0.0f;
    shownCents += (cents - shownCents) * 0.3f;

    // graduations : gauche violet, droite cyan, plus vives vers le bas
    const int nt = 96;
    for (int i = 0; i < nt; ++i)
    {
        const float a = juce::MathConstants<float>::twoPi * i / nt;
        const float s = std::sin (a), co = std::cos (a);
        if (std::abs (s) < 0.04f && co > 0) continue;   // place de l'aiguille
        const float lower = juce::jlimit (0.0f, 1.0f, (0.35f - co) / 1.35f);
        const bool major = i % 4 == 0;
        const float r1 = R - 14, r2 = R - (major ? 30.0f : 24.0f) - lower * 12.0f;
        g.setColour ((s < 0 ? cPurple : cCyan).withAlpha (0.22f + 0.78f * lower * lower));
        g.drawLine (c.x + s * r1, c.y - co * r1, c.x + s * r2, c.y - co * r2, major ? 2.6f : 1.6f);
    }
    // aiguille des cents
    {
        const float a = shownCents / 50.0f * 0.75f;
        const float r1 = R - 4, r2 = R - 40;
        const Point<float> p1 (c.x + std::sin (a) * r1, c.y - std::cos (a) * r1), p2 (c.x + std::sin (a) * r2, c.y - std::cos (a) * r2);
        g.setColour (Colour (0x55ff9be0)); g.drawLine ({ p1, p2 }, 8.0f);
        g.setColour (Colour (0xffffeef6)); g.drawLine ({ p1, p2 }, 3.0f);
    }
    // disque intérieur
    const float ri = R - 50;
    g.setGradientFill (juce::ColourGradient (Colour (0xff17132e), c.x, c.y - ri, Colour (0xff040308), c.x, c.y + ri, false));
    g.fillEllipse (circle (ri));
    g.setColour (cViolet.withAlpha (0.45f)); g.drawEllipse (circle (ri), 1.5f);

    const juce::String big = voiced ? noteName (frame.target) : juce::String ("-");
    glowText (g, big, Rectangle<float> (c.x - 110, c.y - ri * 0.9f, 220, ri * 1.0f), bold (big.length() > 1 ? 88.0f : 104.0f), cCyan);
    glowText (g, scaleName, Rectangle<float> (c.x - 120, c.y + ri * 0.08f, 240, 32), bold (scaleName.length() > 10 ? 18.0f : 25.0f), Colour (0xff4fd8ff));

    // pastille d'état
    auto st = Rectangle<float> (172, 42).withCentre ({ c.x, c.y + ri * 0.72f });
    Colour col = cDim; juce::String txt = "Waiting...";
    bool ok = false;
    if (voiced)
    {
        const float a = std::abs (cents);
        if (a <= 5.0f) { col = cGreen; txt = "In Tune"; ok = true; }
        else if (cents < 0) { col = a > 20 ? cRed : cAmber; txt = "Flat " + juce::String (juce::roundToInt (cents)); }
        else { col = a > 20 ? cRed : cAmber; txt = "Sharp +" + juce::String (juce::roundToInt (cents)); }
    }
    g.setColour (col.withAlpha (0.14f)); g.fillRoundedRectangle (st, 21.0f);
    g.setColour (col.withAlpha (0.30f)); g.drawRoundedRectangle (st.expanded (2), 22.0f, 4.0f);
    g.setColour (col); g.drawRoundedRectangle (st, 21.0f, 2.2f);
    const auto tf = bold (23.0f);
    g.setFont (tf);
    const int tw = juce::GlyphArrangement::getStringWidthInt (tf, txt);
    const float tx = st.getCentreX() - (tw + (ok ? 28.0f : 0.0f)) * 0.5f;
    g.drawText (txt, Rectangle<float> (tx, st.getY(), (float) tw + 4, st.getHeight()), juce::Justification::centredLeft);
    if (ok) g.strokePath (checkMark (Rectangle<float> (tx + tw + 10, st.getCentreY() - 7, 17, 14)), juce::PathStrokeType (3.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

//==============================================================================
void PitchGraph::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setGradientFill (juce::ColourGradient (Colour (0xff0b1640), r.getX(), r.getY(), Colour (0xff050a1e), r.getX(), r.getBottom(), false));
    g.fillRoundedRectangle (r, 10.0f);
    g.setColour (Colour (0xff2b3d7a)); g.drawRoundedRectangle (r.reduced (0.5f), 10.0f, 1.4f);
    auto area = r.reduced (10.0f, 10.0f).withTrimmedLeft (44.0f);
    const bool large = area.getHeight() > 250;

    float sum = 0; int cnt = 0;
    for (int k = 0; k < 220; ++k)
    {
        const auto& f = hist[(size_t) ((pos - 1 - k + kLen) % kLen)];
        if (f.out > 0) { sum += f.out; ++cnt; }
    }
    if (cnt > 10) centre += (sum / cnt - centre) * 0.08f;
    const float span = large ? 12.0f : 13.0f;
    const float lo = centre - span, hi = centre + span;
    auto yOf = [&] (float m) { return juce::jmap (m, lo, hi, area.getBottom(), area.getY()); };

    g.saveState();
    g.reduceClipRegion (r.reduced (2.0f).toNearestInt());
    g.setColour (Colour (0xff15245a));
    for (float x = area.getX(); x <= area.getRight(); x += 34.0f) g.drawVerticalLine ((int) x, area.getY(), area.getBottom());
    for (int k = (int) std::ceil (lo); k <= (int) std::floor (hi); ++k)
    {
        const float y = yOf ((float) k);
        const int pc = ((k % 12) + 12) % 12;
        const bool allowed = (mask >> pc) & 1;
        g.setColour (pc == 0 ? Colour (0xff3a57b0) : (allowed ? Colour (0xff1d3170) : Colour (0xff111c45)));
        g.fillRect (area.getX(), y - 0.5f, area.getWidth(), pc == 0 ? 1.4f : 1.0f);
        if (pc == 0 || large)
        {
            g.setColour (pc == 0 ? cText : (allowed ? Colour (0xff8fa6e8) : Colour (0xff4a5a8f)));
            g.setFont (bold (pc == 0 ? 18.0f : 12.0f));
            g.drawText (noteName (k) + juce::String (k / 12 - 1), Rectangle<float> (r.getX() + 8, y - 10, 44, 20), juce::Justification::centredLeft);
        }
    }

    auto line = [&] (bool out, Colour col, float th, bool dots)
    {
        Path p; bool started = false; float prev = -1;
        std::vector<Point<float>> pts;
        for (int i = 0; i < kLen; ++i)
        {
            const auto& f = hist[(size_t) ((pos + i) % kLen)];
            const float v = out ? f.out : f.in;
            const float x = area.getX() + area.getWidth() * (float) i / (kLen - 1);
            if (v <= 0 || (prev > 0 && std::abs (v - prev) > 3.0f)) { started = false; prev = v; continue; }
            const Point<float> pt (x, yOf (v));
            if (! started) { p.startNewSubPath (pt); started = true; } else p.lineTo (pt);
            if (dots && i % 40 == 0) pts.push_back (pt);
            prev = v;
        }
        g.setColour (col.withAlpha (0.18f)); g.strokePath (p, juce::PathStrokeType (th * 4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (col); g.strokePath (p, juce::PathStrokeType (th, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        for (auto& pt : pts) { g.setColour (Colour (0xffe8fbff)); g.fillEllipse (Rectangle<float> (6, 6).withCentre (pt)); }
    };
    line (false, cPurple.withAlpha (0.85f), 1.6f, false);
    line (true, cCyan, 2.6f, true);
    g.restoreState();
}

//==============================================================================
void Switch::paintButton (Graphics& g, bool, bool)
{
    auto r = getLocalBounds().toFloat().reduced (3.0f);
    const bool on = getToggleState();
    if (on)
    {
        g.setColour (cPurple.withAlpha (0.3f)); g.drawRoundedRectangle (r.expanded (1), r.getHeight() * 0.5f, 4.0f);
        g.setGradientFill (juce::ColourGradient (Colour (0xff7a2cff), r.getX(), r.getY(), Colour (0xffb04dff), r.getRight(), r.getY(), false));
    }
    else g.setColour (Colour (0xff1c1930));
    g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    g.setColour (on ? Colour (0xffd4b3ff) : Colour (0xff3b3658)); g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.5f);
    const float d = r.getHeight() - 8;
    const float kx = on ? r.getRight() - d - 4 : r.getX() + 4;
    g.setGradientFill (juce::ColourGradient (Colour (0xffffffff), kx, r.getY(), on ? Colour (0xffd9c4ff) : Colour (0xff8a87a6), kx, r.getBottom(), false));
    g.fillEllipse (kx, r.getY() + 4, d, d);
    g.setColour (on ? cText : cDim); g.setFont (bold (22.0f));
    g.drawText (on ? "ON" : "OFF", on ? r.withTrimmedRight (d + 4) : r.withTrimmedLeft (d + 4), juce::Justification::centred);
}

//==============================================================================
static bool blackKey (int m) { const int pc = m % 12; return pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10; }
static int whiteIndex (int m) { static const int wi[12] = { 0, 0, 1, 1, 2, 3, 3, 4, 4, 5, 5, 6 }; return (m / 12) * 7 + wi[m % 12]; }

Rectangle<float> Piano::keyRect (int m) const
{
    auto r = getLocalBounds().toFloat();
    const int w0 = whiteIndex (kLo), nWhite = whiteIndex (kHi) - w0 + 1;
    const float ww = r.getWidth() / nWhite;
    const int wi = whiteIndex (m) - w0;
    if (! blackKey (m)) return { r.getX() + wi * ww, r.getY(), ww, r.getHeight() };
    const float bw = ww * 0.6f;
    return { r.getX() + (wi + 1) * ww - bw * 0.5f, r.getY(), bw, r.getHeight() * 0.62f };
}

int Piano::hit (Point<float> p) const
{
    for (int m = kLo; m <= kHi; ++m) if (blackKey (m) && keyRect (m).contains (p)) return m;
    for (int m = kLo; m <= kHi; ++m) if (! blackKey (m) && keyRect (m).contains (p)) return m;
    return -1;
}

void Piano::update (int t, int held)
{
    const int sig = (t + 1) * 1000003 + held * 4099 + proc.scaleNotesMask() * 17 + proc.allowedMask();
    if (sig == lastSig) return;
    lastSig = sig; target = t; heldMask = held;
    repaint();
}

void Piano::paint (Graphics& g)
{
    const int scaleM = proc.scaleNotesMask(), allowed = proc.allowedMask();
    auto draw = [&] (int m)
    {
        const int pc = m % 12;
        auto k = keyRect (m);
        const bool black = blackKey (m), on = (allowed >> pc) & 1, inScale = (scaleM >> pc) & 1;
        if (! black)
        {
            k = k.reduced (1.0f, 0.0f);
            Colour top = Colour (0xfffdfdff), bot = Colour (0xffcfd0dc);
            if (! on) { top = inScale ? Colour (0xffe0a9b3) : Colour (0xff9a9aac); bot = inScale ? Colour (0xffa86b78) : Colour (0xff6c6c80); }
            if ((heldMask >> pc) & 1) { top = Colour (0xffa6ecff); bot = Colour (0xff4fc8f0); }
            if (m == target) { top = Colour (0xffd6b8ff); bot = Colour (0xff9b4dff); }
            g.setGradientFill (juce::ColourGradient (top, k.getX(), k.getY(), bot, k.getX(), k.getBottom(), false));
            g.fillRoundedRectangle (k.withTrimmedTop (-6), 4.0f);
            g.setColour (Colour (0xff2a2836)); g.drawRoundedRectangle (k.withTrimmedTop (-6), 4.0f, 1.0f);
            if (pc == 0)
            {
                g.setColour (Colour (0xff55536a)); g.setFont (bold (10.0f));
                g.drawText ("C" + juce::String (m / 12 - 1), k.withTrimmedTop (k.getHeight() - 15), juce::Justification::centred);
            }
        }
        else
        {
            Colour top = Colour (0xff3b3a48), bot = Colour (0xff050508);
            if (! on && inScale) { top = Colour (0xff6a2a36); bot = Colour (0xff2a0c12); }
            if ((heldMask >> pc) & 1) { top = Colour (0xff3fb8e0); bot = Colour (0xff0d4a63); }
            if (m == target) { top = Colour (0xffb07cff); bot = Colour (0xff5a1fd0); }
            g.setColour (Colour (0x88000000)); g.fillRoundedRectangle (k.translated (1.5f, 2.0f), 3.0f);
            g.setGradientFill (juce::ColourGradient (top, k.getX(), k.getY(), bot, k.getX(), k.getBottom(), false));
            g.fillRoundedRectangle (k, 3.0f);
            g.setColour (Colour (0x40ffffff)); g.fillRect (k.getX() + 2, k.getBottom() - 6, k.getWidth() - 4, 2.0f);
        }
    };
    for (int m = kLo; m <= kHi; ++m) if (! blackKey (m)) draw (m);
    for (int m = kLo; m <= kHi; ++m) if (blackKey (m)) draw (m);
    g.setGradientFill (juce::ColourGradient (cPurple.withAlpha (0.8f), 0, 0, cCyan.withAlpha (0.8f), (float) getWidth(), 0, false));
    g.fillRect (0.0f, 0.0f, (float) getWidth(), 2.0f);
}

void Piano::mouseDown (const juce::MouseEvent& e)
{
    const int m = hit (e.position);
    if (m < 0) return;
    const int pc = m % 12;
    if (! ((proc.scaleNotesMask() >> pc) & 1)) return;
    auto* p = proc.apvts.getParameter ("off" + juce::String (pc));
    p->beginChangeGesture(); p->setValueNotifyingHost (p->getValue() > 0.5f ? 0.0f : 1.0f); p->endChangeGesture();
    lastSig = -1; update (target, heldMask);
}

//==============================================================================
void LedMeter::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    const int n = 18;
    const float h = r.getHeight() / n;
    for (int i = 0; i < n; ++i)
    {
        const float db = -54.0f + 54.0f * (float) (i + 1) / n;
        const Colour col = db > -3 ? cRed : (db > -12 ? Colour (0xffffd23a) : Colour (0xff35e06a));
        const bool lit = level >= db - 54.0f / n;
        g.setColour (lit ? col : col.withAlpha (0.12f));
        g.fillRect (Rectangle<float> (r.getX(), r.getBottom() - (float) (i + 1) * h + 1, r.getWidth(), h - 2));
    }
}

//==============================================================================
BakrTuneEditor::BakrTuneEditor (BakrTuneProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      speed (p.apvts, "speed", "Retune Speed", cPurple, "0", "400"),
      flex (p.apvts, "flex", "Flex-Tune", cCyan, "0", "100"),
      human (p.apvts, "humanize", "Humanize", cPurple, "0", "100"),
      mix (p.apvts, "mix", "Mix", cCyan, "0", "100"),
      formant (p.apvts, "formant", "Formant", cPurple, "-100", "+100", true),
      detune (p.apvts, "detune", "Detune", cCyan, "-50", "+50", true),
      transpose (p.apvts, "transpose", "Transpose", cPurple, "-12", "+12", true),
      piano (p)
{
    setLookAndFeel (&lnf);
    for (auto* c : std::initializer_list<juce::Component*> { &graph, &speed, &flex, &human, &mix, &gauge, &formant, &detune, &transpose, &piano, &meterIn, &meterOut })
        addAndMakeVisible (c);

    auto fillChoice = [this] (juce::ComboBox& b, const juce::String& id)
    {
        if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id))) b.addItemList (c->choices, 1);
        addAndMakeVisible (b);
    };
    fillChoice (keyBox, "key"); fillChoice (scaleBox, "scale");
    keyAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "key", keyBox);
    scaleAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "scale", scaleBox);

    const char* modes[3] = { "Auto", "Graph", "Classic" };
    const char* tips[3] = { "Auto : correction moderne", "Graph : grande courbe de hauteur", "Classic : correction franche, a l'ancienne" };
    for (int i = 0; i < 3; ++i)
    {
        modeBtn[i].setButtonText (modes[i]);
        modeBtn[i].setTooltip (tips[i]);
        modeBtn[i].onClick = [this, i] { proc.setParam ("mode", (float) i); };
        addAndMakeVisible (modeBtn[i]);
    }

    corrAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "correction", corrSwitch);
    addAndMakeVisible (corrSwitch);

    gearBtn.getProperties().set ("flat", true);
    gearBtn.setTooltip ("Reglages : styles, type de voix, MIDI, diapason, sortie");
    gearBtn.onClick = [this] { showSettings(); };
    addAndMakeVisible (gearBtn);

    proc.apvts.addParameterListener ("mode", this);
    setSize (kW, kH);
    updateMode();
    startTimerHz (30);
}

BakrTuneEditor::~BakrTuneEditor()
{
    proc.apvts.removeParameterListener ("mode", this);
    setLookAndFeel (nullptr);
}

void BakrTuneEditor::updateMode()
{
    const int mode = juce::jlimit (0, 2, (int) proc.apvts.getRawParameterValue ("mode")->load());
    for (int i = 0; i < 3; ++i) modeBtn[i].setToggleState (i == mode, juce::dontSendNotification);
    graphMode = mode == 1;
    for (auto* c : std::initializer_list<juce::Component*> { &speed, &flex, &human, &mix, &gauge, &corrSwitch, &formant, &detune, &transpose })
        c->setVisible (! graphMode);
    resized();
    repaint();
}

void BakrTuneEditor::showSettings()
{
    juce::PopupMenu m, styles, voice, a4m, outm;
    const auto& pn = BakrTuneProcessor::presetNames();
    for (int i = 0; i < pn.size(); ++i) styles.addItem (100 + i, pn[i]);
    const int v = (int) proc.apvts.getRawParameterValue ("voice")->load();
    const char* voices[4] = { "Soprano", "Alto / Tenor", "Low Male", "Instrument" };
    for (int i = 0; i < 4; ++i) voice.addItem (200 + i, voices[i], true, v == i);
    const float a4 = proc.apvts.getRawParameterValue ("a4")->load();
    for (int hz : { 432, 435, 438, 440, 442, 444, 446 }) a4m.addItem (300 + hz - 430, "A = " + juce::String (hz) + " Hz", true, std::abs (a4 - (float) hz) < 0.05f);
    const float od = proc.apvts.getRawParameterValue ("output")->load();
    for (int db : { -6, -3, 0, 3, 6 }) outm.addItem (400 + db + 12, (db > 0 ? "+" : "") + juce::String (db) + " dB", true, std::abs (od - (float) db) < 0.05f);
    const bool midi = proc.apvts.getRawParameterValue ("midi")->load() > 0.5f;

    m.addSectionHeader ("BAKR TUNE PRO");
    m.addSubMenu ("Styles (presets)", styles);
    m.addSubMenu ("Voice type", voice);
    m.addItem (500, "MIDI target (notes from a MIDI keyboard)", true, midi);
    m.addItem (501, "Reset all notes");
    m.addSeparator();
    m.addSubMenu ("Tuning reference", a4m);
    m.addSubMenu ("Output gain", outm);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&gearBtn),
        [sp = juce::Component::SafePointer<BakrTuneEditor> (this), midi] (int r)
        {
            if (sp == nullptr || r == 0) return;
            auto& pr = sp->proc;
            if (r >= 100 && r < 200) pr.applyPreset (r - 100);
            else if (r >= 200 && r < 300) pr.setParam ("voice", (float) (r - 200));
            else if (r >= 300 && r < 400) pr.setParam ("a4", (float) (r - 300 + 430));
            else if (r >= 400 && r < 500) pr.setParam ("output", (float) (r - 400 - 12));
            else if (r == 500) pr.setParam ("midi", midi ? 0.0f : 1.0f);
            else if (r == 501) for (int i = 0; i < 12; ++i) pr.setParam ("off" + juce::String (i), 0.0f);
        });
}

void BakrTuneEditor::pullFrames()
{
    const int ready = proc.fifo.getNumReady();
    if (ready > 0)
    {
        int s1, n1, s2, n2;
        proc.fifo.prepareToRead (ready, s1, n1, s2, n2);
        for (int i = 0; i < n1; ++i) { graph.push (proc.frames[(size_t) (s1 + i)]); lastFrame = proc.frames[(size_t) (s1 + i)]; }
        for (int i = 0; i < n2; ++i) { graph.push (proc.frames[(size_t) (s2 + i)]); lastFrame = proc.frames[(size_t) (s2 + i)]; }
        proc.fifo.finishedRead (n1 + n2);
    }
    graph.setMask (proc.allowedMask());
    graph.repaint();
    gauge.set (lastFrame, scaleBox.getText());
    piano.update (lastFrame.out > 0 ? (int) std::lround (lastFrame.out) : -1, proc.heldMask.load());
    meterIn.set (proc.inputPeak.load());
    meterOut.set (proc.outputLevel.load());
    barPhase += 0.08f;
    repaint (0, 0, kW, 112);
}

void BakrTuneEditor::paintHeader (Graphics& g)
{
    auto top = Rectangle<float> (0, 0, (float) kW, 112);
    g.setColour (cBg); g.fillRect (top);
    g.setGradientFill (juce::ColourGradient (cViolet.withAlpha (0.45f), 120, 40, cViolet.withAlpha (0.0f), 480, 40, true)); g.fillRect (top);
    g.setGradientFill (juce::ColourGradient (Colour (0x661f6dff), 1000, 50, Colour (0x001f6dff), 640, 50, true)); g.fillRect (top);

    // barres d'égaliseur animées par le niveau de sortie
    const float lvl = juce::jlimit (0.0f, 1.0f, juce::Decibels::gainToDecibels (proc.outputLevel.load(), -60.0f) / 60.0f + 1.0f);
    juce::Random rnd (42);
    for (int side = 0; side < 2; ++side)
    {
        const float x0 = side == 0 ? 160.0f : 700.0f, x1 = side == 0 ? 390.0f : 1040.0f;
        for (float x = x0; x < x1; x += 7.0f)
        {
            const float base = 0.25f + 0.75f * rnd.nextFloat();
            const float anim = 0.55f + 0.45f * std::sin (barPhase * (1.0f + rnd.nextFloat()) + x * 0.05f);
            const float h = 74.0f * base * (0.35f + 0.65f * anim * (0.3f + 0.7f * lvl));
            const Colour col = side == 0 ? cPurple : Colour (0xff2f7dff);
            g.setGradientFill (juce::ColourGradient (col.withAlpha (0.75f), x, 104 - h, col.withAlpha (0.04f), x, 104, false));
            g.fillRect (x, 104 - h, 4.0f, h);
        }
    }

    // micro stylisé
    {
        auto head = Rectangle<float> (64, 8, 46, 62);
        g.setColour (cViolet.withAlpha (0.30f)); g.fillRoundedRectangle (head.expanded (8), 30.0f);
        g.setGradientFill (juce::ColourGradient (Colour (0xff4a4c5e), head.getX(), head.getY(), Colour (0xff121219), head.getRight(), head.getBottom(), false));
        g.fillRoundedRectangle (head, 23.0f);
        g.setColour (Colour (0x55c9a5ff));
        for (float y = head.getY() + 8; y < head.getBottom() - 6; y += 5) g.drawHorizontalLine ((int) y, head.getX() + 6, head.getRight() - 6);
        for (float x = head.getX() + 8; x < head.getRight() - 6; x += 5) g.drawVerticalLine ((int) x, head.getY() + 6, head.getBottom() - 6);
        g.setColour (cPurple); g.drawRoundedRectangle (head, 23.0f, 2.0f);
        Path yoke; yoke.addCentredArc (head.getCentreX(), head.getCentreY() + 6, 32, 36, 0, juce::MathConstants<float>::pi * 0.6f, juce::MathConstants<float>::pi * 1.4f, true);
        g.setColour (Colour (0xff3a3650)); g.strokePath (yoke, juce::PathStrokeType (4.0f));
        g.fillRect (head.getCentreX() - 2, head.getBottom() + 12, 4.0f, 30.0f);
    }

    // plaque centrale
    Path plate;
    plate.startNewSubPath (365, 0); plate.lineTo (755, 0); plate.lineTo (708, 112); plate.lineTo (412, 112); plate.closeSubPath();
    g.setGradientFill (juce::ColourGradient (Colour (0xff100d1c), 560, 0, Colour (0xff050409), 560, 112, false)); g.fillPath (plate);
    g.setColour (Colour (0xff2b2546)); g.strokePath (plate, juce::PathStrokeType (1.5f));

    // couronne
    {
        Path crown; const float cx = 560, cy = 6;
        crown.startNewSubPath (cx - 28, cy + 24); crown.lineTo (cx - 32, cy + 6); crown.lineTo (cx - 15, cy + 15);
        crown.lineTo (cx, cy); crown.lineTo (cx + 15, cy + 15); crown.lineTo (cx + 32, cy + 6); crown.lineTo (cx + 28, cy + 24); crown.closeSubPath();
        g.setColour (cPurple.withAlpha (0.35f)); g.strokePath (crown, juce::PathStrokeType (6.0f));
        g.setGradientFill (juce::ColourGradient (Colour (0xffd8b4ff), cx, cy, Colour (0xff7a2cff), cx, cy + 24, false)); g.fillPath (crown);
        for (int i = -1; i <= 1; ++i) { g.setColour (Colour (0xffe9d6ff)); g.fillEllipse (cx + (float) i * 32.0f - 3.5f, (i == 0 ? cy : cy + 6) - 3.5f, 7, 7); }
    }

    // logo chromé
    auto logoPath = [] (const juce::String& t, float size, float cy)
    {
        juce::GlyphArrangement ga; ga.addLineOfText (font (size, juce::Font::bold | juce::Font::italic), t, 0, 0);
        Path p; ga.createPath (p);
        const auto b = p.getBounds();
        p.applyTransform (juce::AffineTransform::translation (560 - b.getCentreX(), cy - b.getCentreY()));
        return p;
    };
    {
        auto p = logoPath ("Bakr", 60.0f, 58.0f);
        const auto bb = p.getBounds();
        g.setColour (cPurple.withAlpha (0.35f)); g.strokePath (p, juce::PathStrokeType (7.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (Colour (0xff0b0a12)); g.strokePath (p, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        juce::ColourGradient chrome (Colour (0xffffffff), 0, bb.getY(), Colour (0xff6d7183), 0, bb.getBottom(), false);
        chrome.addColour (0.48, Colour (0xffd9dce6)); chrome.addColour (0.52, Colour (0xff7c8092)); chrome.addColour (0.8, Colour (0xffe9ebf2));
        g.setGradientFill (chrome); g.fillPath (p);
    }
    {
        auto p = logoPath ("Tune Pro", 33.0f, 96.0f);
        const auto bb = p.getBounds();
        g.setColour (cPurple.withAlpha (0.4f)); g.strokePath (p, juce::PathStrokeType (5.0f));
        g.setGradientFill (juce::ColourGradient (Colour (0xffe7c9ff), 0, bb.getY(), Colour (0xffa24dff), 0, bb.getBottom(), false));
        g.fillPath (p);
    }

    // « Perfect Your Voice »
    g.setColour (cText); g.setFont (font (26.0f, juce::Font::italic));
    g.drawText ("Perfect Your Voice", Rectangle<float> (790, 30, 240, 34), juce::Justification::centred);
    Path sw; sw.startNewSubPath (820, 72); sw.quadraticTo (900, 64, 1004, 60);
    g.setGradientFill (juce::ColourGradient (cPurple.withAlpha (0.0f), 820, 0, cPurple, 1004, 0, false));
    g.strokePath (sw, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // roue dentée
    auto gr = gearBtn.getBounds().toFloat();
    g.setColour (Colour (0xff0d0b16)); g.fillRoundedRectangle (gr, 8.0f);
    g.setColour (Colour (0xff35304f)); g.drawRoundedRectangle (gr, 8.0f, 1.2f);
    {
        const auto c = gr.getCentre();
        Path gear;
        for (int i = 0; i < 8; ++i)
        {
            Path t; t.addRoundedRectangle (-3.0f, -13.0f, 6.0f, 7.0f, 1.0f);
            t.applyTransform (juce::AffineTransform::rotation (juce::MathConstants<float>::twoPi * i / 8));
            gear.addPath (t);
        }
        gear.addEllipse (-9.5f, -9.5f, 19.0f, 19.0f);
        gear.applyTransform (juce::AffineTransform::translation (c.x, c.y));
        g.setColour (cText); g.fillPath (gear);
        g.setColour (Colour (0xff0d0b16)); g.fillEllipse (c.x - 4, c.y - 4, 8, 8);
    }
}

void BakrTuneEditor::paint (Graphics& g)
{
    g.fillAll (cBg);
    g.setGradientFill (juce::ColourGradient (Colour (0xff100c22), 560, 112, cBg, 560, (float) kH, false));
    g.fillRect (0, 112, kW, kH - 112);
    g.setGradientFill (juce::ColourGradient (cViolet.withAlpha (0.5f), 0, 300, cViolet.withAlpha (0.0f), 26, 300, false)); g.fillRect (0, 112, 26, 420);
    g.setGradientFill (juce::ColourGradient (Colour (0x802f7dff), (float) kW, 300, Colour (0x002f7dff), kW - 26.0f, 300, false)); g.fillRect (kW - 26, 112, 26, 420);

    paintHeader (g);

    panel (g, { 40, 120, 372, 46 }, cPurple, 10.0f);
    panel (g, { 708, 120, 372, 46 }, cPurple, 10.0f);
    g.setColour (cText); g.setFont (bold (19.0f));
    g.drawText ("Key :", 54, 120, 56, 46, juce::Justification::centredLeft);
    g.drawText ("Scale :", 214, 120, 70, 46, juce::Justification::centredLeft);
    g.drawText ("Mode :", 722, 120, 70, 46, juce::Justification::centredLeft);

    if (! graphMode)
    {
        panel (g, { 22, 398, 198, 92 }, cPurple, 12.0f);
        Path wave; const float wx = 36, wy = 420;
        for (int i = 0; i <= 40; ++i)
        {
            const float t = (float) i / 40.0f;
            const float y = wy + std::sin (t * 22.0f) * 11.0f * std::sin (t * juce::MathConstants<float>::pi);
            if (i == 0) wave.startNewSubPath (wx + t * 38, y); else wave.lineTo (wx + t * 38, y);
        }
        g.setColour (cPurple.withAlpha (0.35f)); g.strokePath (wave, juce::PathStrokeType (5.0f));
        g.setColour (Colour (0xffd36bff)); g.strokePath (wave, juce::PathStrokeType (2.0f));
        g.setColour (cText); g.setFont (bold (22.0f));
        g.drawText ("Correction", 82, 404, 134, 32, juce::Justification::centredLeft);

        panel (g, { 842, 394, 258, 142 }, cCyan, 12.0f);
        g.setColour (cText); g.setFont (bold (19.0f));
        g.drawText ("Advanced", 842, 398, 258, 26, juce::Justification::centred);
        Path tri; tri.addTriangle (1070, 407, 1084, 407, 1077, 415);
        g.fillPath (tri);
    }
    panel (g, { 22, 496, 198, 40 }, cPurple, 10.0f);
    {
        Path bolt; bolt.startNewSubPath (45, 503); bolt.lineTo (36, 518); bolt.lineTo (43, 518); bolt.lineTo (38, 530); bolt.lineTo (51, 513); bolt.lineTo (44, 513); bolt.closeSubPath();
        g.setColour (cText); g.fillPath (bolt);
        g.setFont (bold (15.0f)); g.drawText ("Latency", 58, 496, 70, 40, juce::Justification::centredLeft);
        const double fs = proc.getSampleRate() > 0 ? proc.getSampleRate() : 44100.0;
        pill (g, { 130, 502, 82, 28 }, juce::String (juce::roundToInt (proc.getLatencySamples() * 1000.0 / fs)) + " ms", 17.0f);
    }

    g.setColour (Colour (0xff8a86a8));
    auto f = font (15.0f); f.setExtraKerningFactor (0.45f); g.setFont (f);
    g.drawText ("BAKR AUDIO TECHNOLOGY", 340, 610, 440, 20, juce::Justification::centred);
    g.setGradientFill (juce::ColourGradient (cPurple.withAlpha (0.0f), 150, 0, cPurple, 350, 0, false)); g.fillRect (150.0f, 619.5f, 200.0f, 1.5f);
    g.setGradientFill (juce::ColourGradient (cPurple, 770, 0, cPurple.withAlpha (0.0f), 970, 0, false)); g.fillRect (770.0f, 619.5f, 200.0f, 1.5f);
}

void BakrTuneEditor::resized()
{
    gearBtn.setBounds (1066, 10, 44, 40);
    keyBox.setBounds (106, 126, 98, 34);
    scaleBox.setBounds (284, 126, 122, 34);
    for (int i = 0; i < 3; ++i) modeBtn[i].setBounds (796 + i * 94, 124, 90, 38);

    speed.setBounds (12, 176, 210, 208);
    flex.setBounds (228, 176, 192, 208);
    human.setBounds (700, 176, 192, 208);
    mix.setBounds (898, 176, 210, 208);
    gauge.setBounds (410, 122, 300, 300);

    corrSwitch.setBounds (60, 440, 124, 44);
    if (graphMode) graph.setBounds (22, 176, 1086, 312);
    else graph.setBounds (232, 398, 598, 138);

    formant.setBounds (850, 424, 82, 110);
    detune.setBounds (930, 424, 82, 110);
    transpose.setBounds (1010, 424, 82, 110);

    piano.setBounds (54, 546, 1012, 62);
    meterIn.setBounds (16, 544, 26, 66);
    meterOut.setBounds (1078, 544, 26, 66);
}
