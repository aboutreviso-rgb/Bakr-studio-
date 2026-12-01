#include "PluginEditor.h"

using namespace btune;
using juce::Colour; using juce::Graphics; using juce::Rectangle; using juce::Path;

namespace
{
constexpr int kW = 960, kH = 620;
const Colour cBg     { 0xff0c0f14 };
const Colour cPanel  { 0xff141921 };
const Colour cEdge   { 0xff262f3c };
const Colour cText   { 0xffe8edf5 };
const Colour cDim    { 0xff8a95a8 };
const Colour cMint   { 0xff35e0b0 };
const Colour cViolet { 0xff9b8cff };
const Colour cGold   { 0xffd4aa63 };
const Colour cRed    { 0xffff5a6e };

juce::String U (const char* s) { return juce::String::fromUTF8 (s); }

const char* kNoteNames[12] = { "Do", "Do#", "R\xc3\xa9", "R\xc3\xa9#", "Mi", "Fa", "Fa#", "Sol", "Sol#", "La", "La#", "Si" };
juce::String noteName (int midi) { return U (kNoteNames[((midi % 12) + 12) % 12]); }
int octaveOf (int midi) { return midi / 12 - 1; }

juce::Font font (float h, bool bold = false) { return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain)); }
}

//==============================================================================
LnF::LnF()
{
    setColour (juce::Label::textColourId, cText);
    setColour (juce::ComboBox::textColourId, cText);
    setColour (juce::ComboBox::arrowColourId, cMint);
    setColour (juce::ComboBox::backgroundColourId, cPanel);
    setColour (juce::ComboBox::outlineColourId, cEdge);
    setColour (juce::PopupMenu::backgroundColourId, Colour (0xff181e27));
    setColour (juce::PopupMenu::textColourId, cText);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, Colour (0xff1f5c4c));
    setColour (juce::PopupMenu::highlightedTextColourId, cText);
    setColour (juce::TextButton::textColourOffId, cText);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::TextButton::textColourOnId, Colour (0xff06110d));
}

juce::Label* LnF::createSliderTextBox (juce::Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setFont (font (13.0f));
    l->setJustificationType (juce::Justification::centred);
    l->setColour (juce::Label::textColourId, cDim);
    l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
    l->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    l->setColour (juce::TextEditor::textColourId, cText);
    l->setColour (juce::TextEditor::backgroundColourId, cPanel);
    return l;
}

void LnF::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
{
    const auto v = s.getProperties()["accent"];
    const Colour ac = v.isVoid() ? cMint : Colour ((juce::uint32) (juce::int64) v);
    auto r = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (6);
    const float d = juce::jmin (r.getWidth(), r.getHeight());
    const auto c = r.getCentre();
    const float rad = d * 0.5f;
    const bool bipolar = s.getMinimum() < 0 && s.getMaximum() > 0;
    const float ang = a0 + pos * (a1 - a0);
    const float from = bipolar ? (a0 + a1) * 0.5f : a0;

    Path track; track.addCentredArc (c.x, c.y, rad, rad, 0, a0, a1, true);
    g.setColour (Colour (0xff232a35));
    g.strokePath (track, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    Path val; val.addCentredArc (c.x, c.y, rad, rad, 0, juce::jmin (from, ang), juce::jmax (from, ang), true);
    g.setColour (ac.withAlpha (0.22f));
    g.strokePath (val, juce::PathStrokeType (11.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (ac);
    g.strokePath (val, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    auto body = Rectangle<float> (d * 0.66f, d * 0.66f).withCentre (c);
    g.setGradientFill (juce::ColourGradient (Colour (0xff2d3542), body.getX(), body.getY(), Colour (0xff0f1318), body.getRight(), body.getBottom(), false));
    g.fillEllipse (body);
    g.setColour (Colour (0xff3a4454)); g.drawEllipse (body, 1.0f);
    const float pr = body.getWidth() * 0.5f;
    juce::Point<float> p1 (c.x + std::sin (ang) * pr * 0.35f, c.y - std::cos (ang) * pr * 0.35f);
    juce::Point<float> p2 (c.x + std::sin (ang) * pr * 0.85f, c.y - std::cos (ang) * pr * 0.85f);
    g.setColour (cText); g.drawLine ({ p1, p2 }, 3.0f);
}

void LnF::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    auto r = Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setColour (box.findColour (juce::ComboBox::backgroundColourId)); g.fillRoundedRectangle (r, 8.0f);
    g.setColour (cEdge); g.drawRoundedRectangle (r, 8.0f, 1.0f);
    Path arrow; const float ax = (float) w - 16.0f, ay = h * 0.5f;
    arrow.addTriangle (ax - 5, ay - 3, ax + 5, ay - 3, ax, ay + 4);
    g.setColour (cMint); g.fillPath (arrow);
}

void LnF::drawButtonBackground (Graphics& g, juce::Button& b, const Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const bool on = b.getToggleState();
    g.setColour (on ? cMint : (down ? Colour (0xff222a35) : (over ? Colour (0xff1b222c) : cPanel)));
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (on ? cMint : cEdge); g.drawRoundedRectangle (r, 8.0f, 1.0f);
}

//==============================================================================
void PitchGraph::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (cPanel); g.fillRoundedRectangle (r, 12.0f);
    g.setColour (cEdge); g.drawRoundedRectangle (r.reduced (0.5f), 12.0f, 1.0f);
    auto area = r.reduced (12.0f, 10.0f).withTrimmedLeft (44.0f);

    // centre vertical : suit la voix en douceur
    float sum = 0; int cnt = 0;
    for (int k = 0; k < 220; ++k)
    {
        const auto& f = hist[(size_t) ((pos - 1 - k + kLen) % kLen)];
        if (f.out > 0) { sum += f.out; ++cnt; }
    }
    if (cnt > 10) centre += (sum / cnt - centre) * 0.08f;
    const float span = 8.5f;
    const float lo = centre - span, hi = centre + span;
    auto yOf = [&] (float m) { return juce::jmap (m, lo, hi, area.getBottom(), area.getY()); };

    g.saveState();
    g.reduceClipRegion (r.reduced (2.0f).toNearestInt());
    for (int k = (int) std::ceil (lo); k <= (int) std::floor (hi); ++k)
    {
        const float y = yOf ((float) k);
        const bool allowed = (mask >> (((k % 12) + 12) % 12)) & 1;
        g.setColour (allowed ? Colour (0xff2a4a44) : Colour (0xff1c222b));
        g.fillRect (area.getX(), y - (allowed ? 0.75f : 0.5f), area.getWidth(), allowed ? 1.5f : 1.0f);
        g.setColour (allowed ? cMint.withAlpha (0.85f) : cDim.withAlpha (0.45f));
        g.setFont (font (11.5f, allowed));
        g.drawText (noteName (k) + juce::String (octaveOf (k)), Rectangle<float> (r.getX() + 6, y - 8, 46, 16), juce::Justification::centredLeft);
    }

    auto drawLine = [&] (bool out, Colour col, float thick)
    {
        Path p; bool started = false; float prev = -1;
        for (int i = 0; i < kLen; ++i)
        {
            const auto& f = hist[(size_t) ((pos + i) % kLen)];
            const float v = out ? f.out : f.in;
            const float x = area.getX() + area.getWidth() * (float) i / (kLen - 1);
            if (v <= 0 || (prev > 0 && std::abs (v - prev) > 3.0f)) { started = false; prev = v; continue; }
            if (! started) { p.startNewSubPath (x, yOf (v)); started = true; }
            else p.lineTo (x, yOf (v));
            prev = v;
        }
        g.setColour (col.withAlpha (0.25f)); g.strokePath (p, juce::PathStrokeType (thick * 3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (col); g.strokePath (p, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    };
    drawLine (false, Colour (0xff6f7c92), 1.4f);
    drawLine (true, cMint, 2.4f);
    g.restoreState();

    g.setFont (font (12.0f));
    g.setColour (Colour (0xff6f7c92)); g.drawText (U ("\xe2\x80\x94 ta voix"), Rectangle<float> (area.getRight() - 210, r.getY() + 8, 90, 16), juce::Justification::centredRight);
    g.setColour (cMint); g.drawText (U ("\xe2\x80\x94 voix corrig\xc3\xa9" "e"), Rectangle<float> (area.getRight() - 115, r.getY() + 8, 112, 16), juce::Justification::centredRight);
}

//==============================================================================
void NoteDisplay::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (cPanel); g.fillRoundedRectangle (r, 12.0f);
    g.setColour (cEdge); g.drawRoundedRectangle (r.reduced (0.5f), 12.0f, 1.0f);

    g.setColour (cDim); g.setFont (font (12.0f, true));
    g.drawText (U ("NOTE CIBLE"), r.withHeight (34).reduced (14, 0), juce::Justification::centredLeft);

    const bool on = frame.target >= 0 && frame.in > 0;
    auto big = r.withTrimmedTop (28).withHeight (98);
    if (on)
    {
        const juce::String n = noteName (frame.target), o = juce::String (octaveOf (frame.target));
        g.setColour (cText); g.setFont (font (76.0f, true));
        const int nw = juce::GlyphArrangement::getStringWidthInt (font (76.0f, true), n);
        const float x0 = big.getCentreX() - (nw + 26) * 0.5f;
        g.drawText (n, Rectangle<float> (x0, big.getY(), (float) nw + 4, big.getHeight()), juce::Justification::centredLeft);
        g.setColour (cDim); g.setFont (font (26.0f, true));
        g.drawText (o, Rectangle<float> (x0 + nw + 2, big.getY() + 40, 40, 50), juce::Justification::centredLeft);
    }
    else
    {
        g.setColour (cDim.withAlpha (0.6f)); g.setFont (font (64.0f, true));
        g.drawText (U ("\xe2\x80\x94"), big, juce::Justification::centred);
    }

    // écart de la voix par rapport à la note cible
    const float cents = on ? juce::jlimit (-50.0f, 50.0f, (frame.in - (float) frame.target) * 100.0f) : 0.0f;
    shownCents += (cents - shownCents) * 0.35f;
    auto bar = Rectangle<float> (r.getX() + 18, big.getBottom() + 14, r.getWidth() - 36, 14);
    g.setColour (Colour (0xff1d242e)); g.fillRoundedRectangle (bar, 7.0f);
    const float cx = bar.getCentreX();
    g.setColour (cMint.withAlpha (0.25f)); g.fillRect (Rectangle<float> (bar.getWidth() * 0.1f, bar.getHeight()).withCentre ({ cx, bar.getCentreY() }));
    g.setColour (cDim.withAlpha (0.6f)); g.fillRect (cx - 0.5f, bar.getY() - 4, 1.0f, bar.getHeight() + 8);
    if (on)
    {
        const float px = cx + shownCents / 50.0f * bar.getWidth() * 0.5f;
        const Colour col = std::abs (cents) <= 5 ? cMint : (std::abs (cents) <= 20 ? cGold : cRed);
        g.setColour (col); g.fillEllipse (Rectangle<float> (16, 16).withCentre ({ px, bar.getCentreY() }));
    }
    g.setFont (font (11.0f)); g.setColour (cDim);
    g.drawText ("-50", bar.translated (0, 16).withHeight (14), juce::Justification::centredLeft);
    g.drawText ("+50", bar.translated (0, 16).withHeight (14), juce::Justification::centredRight);
    g.drawText ("cents", bar.translated (0, 16).withHeight (14), juce::Justification::centred);

    auto info = Rectangle<float> (r.getX() + 14, bar.getBottom() + 30, r.getWidth() - 28, 22);
    g.setFont (font (15.0f, true));
    if (on)
    {
        const bool ok = std::abs (cents) <= 5;
        g.setColour (ok ? cMint : cText);
        g.drawText (ok ? U ("Ta voix est juste") : (U ("Ta voix : ") + (cents > 0 ? "+" : "") + juce::String (juce::roundToInt (cents)) + " cents"), info, juce::Justification::centred);
        g.setFont (font (13.0f)); g.setColour (cDim);
        const float corr = frame.out - frame.in;
        g.drawText (U ("Correction : ") + (corr >= 0 ? "+" : "") + juce::String (juce::roundToInt (corr * 100.0f)) + " cents", info.translated (0, 22), juce::Justification::centred);
    }
    else
    {
        g.setColour (cDim); g.drawText (U ("En attente de voix\xe2\x80\xa6"), info, juce::Justification::centred);
    }

    // niveau d'entrée
    auto meter = Rectangle<float> (r.getX() + 18, r.getBottom() - 18, r.getWidth() - 36, 6);
    g.setColour (Colour (0xff1d242e)); g.fillRoundedRectangle (meter, 3.0f);
    const float db = juce::Decibels::gainToDecibels (lvl, -60.0f);
    g.setColour (cMint.withAlpha (0.8f));
    g.fillRoundedRectangle (meter.withWidth (meter.getWidth() * juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f)), 3.0f);
    g.setColour (cDim); g.setFont (font (10.5f));
    g.drawText (U ("ENTR\xc3\x89" "E"), meter.translated (0, -14).withHeight (12), juce::Justification::centredLeft);
}

//==============================================================================
static bool isBlack (int pc) { return pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10; }

Rectangle<float> Keyboard::keyRect (int pc) const
{
    auto r = getLocalBounds().toFloat();
    static const int whiteIndex[12] = { 0, 0, 1, 1, 2, 3, 3, 4, 4, 5, 5, 6 };
    const float ww = r.getWidth() / 7.0f;
    if (! isBlack (pc)) return { r.getX() + whiteIndex[pc] * ww, r.getY(), ww, r.getHeight() };
    const float bw = ww * 0.58f;
    return { r.getX() + (whiteIndex[pc] + 1) * ww - bw * 0.5f, r.getY(), bw, r.getHeight() * 0.58f };
}

int Keyboard::hitTest (juce::Point<float> p) const
{
    for (int pc = 0; pc < 12; ++pc) if (isBlack (pc) && keyRect (pc).contains (p)) return pc;
    for (int pc = 0; pc < 12; ++pc) if (! isBlack (pc) && keyRect (pc).contains (p)) return pc;
    return -1;
}

void Keyboard::update (int target, int held)
{
    const int scaleM = proc.scaleNotesMask(), allowed = proc.allowedMask();
    const int sig = (target + 1) * 1000003 + held * 4099 + scaleM * 17 + allowed;
    if (sig == lastSig) return;
    lastSig = sig; targetPc = target; heldMask = held;
    repaint();
}

void Keyboard::paint (Graphics& g)
{
    const int scaleM = proc.scaleNotesMask(), allowed = proc.allowedMask();
    auto draw = [&] (int pc)
    {
        auto k = keyRect (pc).reduced (2.0f, 0.0f);
        const bool black = isBlack (pc), inScale = (scaleM >> pc) & 1, on = (allowed >> pc) & 1;
        Colour fill = black ? Colour (0xff1a1f27) : Colour (0xff2a313c);
        if (on) fill = black ? Colour (0xff1f8f72) : Colour (0xff35e0b0);
        else if (inScale) fill = black ? Colour (0xff3a2228) : Colour (0xff4a2c33);
        if (pc == targetPc && on) fill = black ? cGold.darker (0.2f) : cGold;
        g.setColour (fill);
        g.fillRoundedRectangle (k.withTrimmedTop (-6.0f), 7.0f);
        g.setColour (cBg); g.drawRoundedRectangle (k.withTrimmedTop (-6.0f), 7.0f, 1.5f);

        auto lab = k.removeFromBottom (black ? 22.0f : 26.0f);
        g.setFont (font (black ? 11.5f : 14.0f, true));
        g.setColour (on ? Colour (0xff07120f) : (inScale ? cRed.withAlpha (0.9f) : cDim.withAlpha (0.7f)));
        g.drawText (U (kNoteNames[pc]), lab, juce::Justification::centred);
        if (inScale && ! on)
        {
            auto xr = Rectangle<float> (14, 14).withCentre ({ k.getCentreX(), k.getY() + k.getHeight() * 0.45f });
            g.setColour (cRed); g.drawLine ({ xr.getTopLeft(), xr.getBottomRight() }, 2.0f); g.drawLine ({ xr.getTopRight(), xr.getBottomLeft() }, 2.0f);
        }
        if ((heldMask >> pc) & 1)
        {
            g.setColour (cViolet);
            g.fillEllipse (Rectangle<float> (10, 10).withCentre ({ k.getCentreX(), k.getY() + 14 }));
        }
    };
    for (int pc = 0; pc < 12; ++pc) if (! isBlack (pc)) draw (pc);
    for (int pc = 0; pc < 12; ++pc) if (isBlack (pc)) draw (pc);
}

void Keyboard::mouseDown (const juce::MouseEvent& e)
{
    const int pc = hitTest (e.position);
    if (pc < 0 || ! ((proc.scaleNotesMask() >> pc) & 1)) return;
    auto* p = proc.apvts.getParameter ("off" + juce::String (pc));
    p->beginChangeGesture();
    p->setValueNotifyingHost (p->getValue() > 0.5f ? 0.0f : 1.0f);
    p->endChangeGesture();
    lastSig = -1; update (targetPc, heldMask);
}

//==============================================================================
BakrTuneEditor::BakrTuneEditor (BakrTuneProcessor& p)
    : AudioProcessorEditor (&p), proc (p), keys (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (graph);
    addAndMakeVisible (note);
    addAndMakeVisible (keys);

    auto setupLabel = [this] (juce::Label& l, const juce::String& t)
    {
        l.setText (t, juce::dontSendNotification);
        l.setFont (font (11.5f, true));
        l.setColour (juce::Label::textColourId, cDim);
        addAndMakeVisible (l);
    };
    setupLabel (presetLbl, U ("PR\xc3\x89R\xc3\x89GLAGE"));
    setupLabel (keyLbl, U ("TONALIT\xc3\x89"));
    setupLabel (scaleLbl, U ("GAMME"));
    setupLabel (voiceLbl, U ("TYPE DE VOIX"));
    setupLabel (kbLbl, U ("NOTES AUTORIS\xc3\x89" "ES  \xc2\xb7  touche une note pour la retirer ou la remettre"));

    presetBox.addItemList (BakrTuneProcessor::presetNames(), 1);
    presetBox.setTextWhenNothingSelected (U ("Choisir un style\xe2\x80\xa6"));
    presetBox.onChange = [this] { if (presetBox.getSelectedItemIndex() >= 0) proc.applyPreset (presetBox.getSelectedItemIndex()); };
    addAndMakeVisible (presetBox);

    auto fillChoice = [this] (juce::ComboBox& b, const juce::String& id)
    {
        if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id))) b.addItemList (c->choices, 1);
        addAndMakeVisible (b);
    };
    fillChoice (keyBox, "key"); fillChoice (scaleBox, "scale"); fillChoice (voiceBox, "voice");
    keyAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "key", keyBox);
    scaleAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "scale", scaleBox);
    voiceAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "voice", voiceBox);

    midiBtn.setButtonText (U ("CIBLE MIDI"));
    midiBtn.setClickingTogglesState (true);
    midiBtn.setTooltip (U ("Les notes jou\xc3\xa9" "es au clavier MIDI deviennent les notes cibles"));
    midiAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "midi", midiBtn);
    addAndMakeVisible (midiBtn);

    resetNotesBtn.setButtonText (U ("Toutes les notes"));
    resetNotesBtn.onClick = [this] { for (int i = 0; i < 12; ++i) proc.setParam ("off" + juce::String (i), 0.0f); };
    addAndMakeVisible (resetNotesBtn);

    addKnob ("speed", U ("VITESSE"));
    addKnob ("humanize", U ("HUMANISER"));
    addKnob ("flex", U ("TOL\xc3\x89RANCE"));
    addKnob ("formant", U ("FORMANT"));
    addKnob ("transpose", U ("TRANSPOSER"));
    addKnob ("mix", U ("MIX"));
    addKnob ("output", U ("SORTIE"));
    knobs[3]->getProperties().set ("accent", (juce::int64) cViolet.getARGB());
    knobs[4]->getProperties().set ("accent", (juce::int64) cViolet.getARGB());
    knobs[5]->getProperties().set ("accent", (juce::int64) cGold.getARGB());
    knobs[6]->getProperties().set ("accent", (juce::int64) cGold.getARGB());

    setSize (kW, kH);
    startTimerHz (30);
}

BakrTuneEditor::~BakrTuneEditor() { setLookAndFeel (nullptr); }

void BakrTuneEditor::addKnob (const juce::String& id, const juce::String& title)
{
    auto* s = knobs.add (new juce::Slider (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow));
    s->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 110, 20);
    s->setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    s->setColour (juce::Slider::textBoxTextColourId, cDim);
    s->setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    addAndMakeVisible (s);
    knobAtts.add (new juce::AudioProcessorValueTreeState::SliderAttachment (proc.apvts, id, *s));
    auto* l = knobLabels.add (new juce::Label ({}, title));
    l->setJustificationType (juce::Justification::centred);
    l->setFont (font (12.5f, true));
    l->setColour (juce::Label::textColourId, cText);
    addAndMakeVisible (l);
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
    note.set (lastFrame, proc.inputLevel.load());
    keys.update (lastFrame.target >= 0 ? lastFrame.target % 12 : -1, proc.heldMask.load());
}

void BakrTuneEditor::paint (Graphics& g)
{
    g.fillAll (cBg);
    auto top = getLocalBounds().removeFromTop (70).toFloat();
    g.setGradientFill (juce::ColourGradient (Colour (0xff131922), 0, 0, cBg, 0, top.getBottom(), false));
    g.fillRect (top);
    g.setColour (cEdge); g.fillRect (0.0f, top.getBottom() - 1, (float) getWidth(), 1.0f);

    // logo
    auto logo = Rectangle<float> (20, 17, 36, 36);
    g.setColour (cMint); g.fillRoundedRectangle (logo, 9.0f);
    Path wave;
    for (int i = 0; i <= 24; ++i)
    {
        const float t = (float) i / 24.0f, x = logo.getX() + 6 + t * 24.0f;
        const float y = logo.getCentreY() + std::round (std::sin (t * 6.283f * 1.5f) * 2.0f) * 4.0f;
        if (i == 0) wave.startNewSubPath (x, y); else wave.lineTo (x, y);
    }
    g.setColour (Colour (0xff07120f)); g.strokePath (wave, juce::PathStrokeType (2.6f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
    g.setColour (cText); g.setFont (font (22.0f, true));
    g.drawText ("BAKR", 66, 14, 70, 26, juce::Justification::centredLeft);
    g.setColour (cMint);
    g.drawText ("TUNE", 125, 14, 80, 26, juce::Justification::centredLeft);
    g.setColour (cDim); g.setFont (font (11.0f));
    g.drawText (U ("Correction de justesse en temps r\xc3\xa9" "el"), 66, 38, 220, 16, juce::Justification::centredLeft);

    // bas : panneau des réglages
    auto bottom = Rectangle<float> (20, 470, (float) getWidth() - 40, 136);
    g.setColour (cPanel); g.fillRoundedRectangle (bottom, 12.0f);
    g.setColour (cEdge); g.drawRoundedRectangle (bottom.reduced (0.5f), 12.0f, 1.0f);
    const float kw = bottom.getWidth() / 7.0f;
    g.setColour (cEdge);
    g.fillRect (bottom.getX() + kw * 3, bottom.getY() + 16, 1.0f, bottom.getHeight() - 32);
    g.fillRect (bottom.getX() + kw * 5, bottom.getY() + 16, 1.0f, bottom.getHeight() - 32);
}

void BakrTuneEditor::resized()
{
    // barre du haut
    int x = 250;
    auto place = [&] (juce::Label& l, juce::Component& c, int w)
    {
        l.setBounds (x, 8, w, 16);
        c.setBounds (x, 26, w, 32);
        x += w + 12;
    };
    place (presetLbl, presetBox, 172);
    place (keyLbl, keyBox, 72);
    place (scaleLbl, scaleBox, 160);
    place (voiceLbl, voiceBox, 150);
    midiBtn.setBounds (x, 26, getWidth() - 20 - x, 32);

    graph.setBounds (20, 84, 640, 270);
    note.setBounds (672, 84, getWidth() - 692, 270);

    kbLbl.setBounds (20, 362, 560, 18);
    resetNotesBtn.setBounds (getWidth() - 20 - 140, 360, 140, 24);
    keys.setBounds (20, 388, getWidth() - 40, 70);

    const float kw = (getWidth() - 40) / 7.0f;
    for (int i = 0; i < knobs.size(); ++i)
    {
        const int kx = 20 + (int) (i * kw);
        knobLabels[i]->setBounds (kx, 478, (int) kw, 18);
        knobs[i]->setBounds (kx + 8, 496, (int) kw - 16, 106);
    }
}
