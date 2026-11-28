#include "PluginEditor.h"
#include "OniriqueWindowSize.h"
#include "BinaryData.h"

namespace
{
const juce::String pluginName = SOLO_NAME;
using R = juce::Rectangle<float>;
juce::String fr (const char* s) { return juce::String::fromUTF8 (s); }
const juce::Colour& cEmber = onirique::look::ember;
const juce::Colour& cPink = onirique::look::emberPink;
const juce::Colour cBone { 0xfff4ecec };

namespace layout
{
const R face { 20, 70, 1140, 470 };      // la façade
const R strip { 20, 552, 1140, 72 };     // la bande du bas
const juce::Point<float> amountC { 226, 236 }, attackC { 162, 466 }, releaseC { 290, 466 };
const R squashR { 166, 380, 120, 22 };
const float stripX0 = 414.0f, stripW = 162.0f, stripGap = 10.0f, stripY = 82.0f, stripH = 234.0f;
const R graphR { 414, 326, 678, 202 };
}

juce::String hzText (float v) { return v >= 1000.0f ? juce::String (v / 1000.0f, v >= 10000.0f ? 1 : 2) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz"; }

// courbe lisse (Catmull-Rom), comme les analyseurs de VOCALBOX
juce::Path smoothPath (const std::vector<juce::Point<float>>& pt)
{
    juce::Path p;
    const int n = (int) pt.size();
    if (n == 0) return p;
    p.startNewSubPath (pt.front());
    for (int i = 0; i < n - 1; ++i)
    {
        const auto& p0 = pt[(size_t) std::max (0, i - 1)];
        const auto& p1 = pt[(size_t) i];
        const auto& p2 = pt[(size_t) i + 1];
        const auto& p3 = pt[(size_t) std::min (n - 1, i + 2)];
        p.cubicTo (p1 + (p2 - p0) / 6.0f, p2 - (p3 - p1) / 6.0f, p2);
    }
    return p;
}

// un puits sombre (les cases de valeur), liseré braise au survol
void valueWell (juce::Graphics& g, R r, float rad, bool hot)
{
    g.setColour (juce::Colours::black.withAlpha (0.42f));
    g.fillRoundedRectangle (r, rad);
    g.setColour (hot ? cEmber.withAlpha (0.7f) : juce::Colours::white.withAlpha (0.08f));
    g.drawRoundedRectangle (r.reduced (0.5f), rad, 1.0f);
}

// le petit casque de l'écoute de bande
void headphones (juce::Graphics& g, R r, juce::Colour c)
{
    const auto b = r.withSizeKeepingCentre (r.getHeight() * 0.62f, r.getHeight() * 0.56f);
    juce::Path arc;
    arc.addCentredArc (b.getCentreX(), b.getCentreY() + b.getHeight() * 0.1f, b.getWidth() * 0.5f, b.getHeight() * 0.55f, 0.0f,
                       -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, true);
    g.setColour (c);
    g.strokePath (arc, juce::PathStrokeType (std::max (1.0f, r.getHeight() * 0.07f)));
    const float w = b.getWidth() * 0.24f, h = b.getHeight() * 0.42f;
    g.fillRoundedRectangle (R (b.getX() - w * 0.2f, b.getBottom() - h, w, h), w * 0.3f);
    g.fillRoundedRectangle (R (b.getRight() - w * 0.8f, b.getBottom() - h, w, h), w * 0.3f);
}
} // namespace

namespace aetherui
{
//==============================================================================
void Pill::paintButton (juce::Graphics& g, bool over, bool down)
{
    using namespace ui;
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
    const float rad = r.getHeight() * 0.35f;
    g.setColour (juce::Colours::black.withAlpha (down ? 0.55f : 0.38f));
    g.fillRoundedRectangle (r, rad);
    g.setColour (over ? cEmber.withAlpha (0.8f) : cEmber.withAlpha (0.35f));
    g.drawRoundedRectangle (r, rad, 1.0f);
    ui::text (g, getButtonText(), r, font (Face::mono, std::max (7.0f, r.getHeight() * 0.42f), 0.14f), over ? cBone : cPink);
}

//==============================================================================
ValueBox::ValueBox (juce::RangedAudioParameter& p, const juce::String& l)
    : param (p), label (l), attachment (p, [this] (float) { repaint(); })
{
    attachment.sendInitialUpdate();
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
}

juce::Rectangle<float> ValueBox::boxArea() const { return getLocalBounds().toFloat().withTrimmedTop ((float) getHeight() * 0.38f); }

void ValueBox::paint (juce::Graphics& g)
{
    using namespace ui;
    const auto all = getLocalBounds().toFloat();
    const float s = (float) getHeight() / 52.0f;
    text (g, label, all.withHeight (all.getHeight() * 0.34f), font (Face::mono, 8.5f * s, 0.14f), haze, juce::Justification::centredLeft);
    const auto b = boxArea();
    valueWell (g, b, 6.0f * s, isMouseOverOrDragging() && isEnabled());
    text (g, param.getCurrentValueAsText(), b, font (Face::mono, 11.0f * s, 0.04f), isEnabled() ? bone : dim);
}

void ValueBox::mouseDown (const juce::MouseEvent&) { startNorm = param.getValue(); attachment.beginGesture(); }
void ValueBox::mouseDrag (const juce::MouseEvent& e)
{
    const float sens = e.mods.isShiftDown() ? 1200.0f : 240.0f;
    attachment.setValueAsPartOfGesture (param.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, startNorm - (float) e.getDistanceFromDragStartY() / sens)));
}
void ValueBox::mouseUp (const juce::MouseEvent&) { attachment.endGesture(); }
void ValueBox::mouseDoubleClick (const juce::MouseEvent&) { attachment.setValueAsCompleteGesture (param.convertFrom0to1 (param.getDefaultValue())); }
void ValueBox::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    attachment.setValueAsCompleteGesture (param.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, param.getValue() + w.deltaY * 0.05f)));
}

//==============================================================================
ChoiceBox::ChoiceBox (juce::RangedAudioParameter& p, const juce::String& l, juce::StringArray it)
    : label (l), items (std::move (it)), attachment (p, [this] (float v) { index = juce::roundToInt (v); repaint(); })
{
    attachment.sendInitialUpdate();
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void ChoiceBox::paint (juce::Graphics& g)
{
    using namespace ui;
    const auto all = getLocalBounds().toFloat();
    const float s = (float) getHeight() / 52.0f;
    text (g, label, all.withHeight (all.getHeight() * 0.34f), font (Face::mono, 8.5f * s, 0.14f), haze, juce::Justification::centredLeft);
    auto b = all.withTrimmedTop (all.getHeight() * 0.38f);
    valueWell (g, b, 6.0f * s, isMouseOver());
    text (g, items[index], b.withTrimmedLeft (10.0f * s).withTrimmedRight (20.0f * s), font (Face::mono, 10.5f * s, 0.08f), bone, juce::Justification::centredLeft);
    const auto c = R (10 * s, 10 * s).withCentre ({ b.getRight() - 12.0f * s, b.getCentreY() });
    juce::Path chev; chev.startNewSubPath (c.getX(), c.getY() + c.getHeight() * 0.3f); chev.lineTo (c.getCentreX(), c.getBottom() - c.getHeight() * 0.25f); chev.lineTo (c.getRight(), c.getY() + c.getHeight() * 0.3f);
    g.setColour (cEmber);
    g.strokePath (chev, juce::PathStrokeType (1.4f * s));
}

void ChoiceBox::mouseDown (const juce::MouseEvent&)
{
    juce::PopupMenu m;
    m.setLookAndFeel (&getLookAndFeel());   // le menu dans la DA du plugin
    for (int i = 0; i < items.size(); ++i) m.addItem (i + 1, items[i], true, i == index);
    juce::Component::SafePointer<ChoiceBox> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMinimumWidth (getWidth()),
                     [safe] (int r) { if (safe != nullptr && r > 0) safe->attachment.setValueAsCompleteGesture ((float) (r - 1)); });
}

//==============================================================================
ToneStrip::ToneStrip (SoloProcessor& p, int i) : proc (p), index (i)
{
    static const char* tips[4] {
        "LOW : le poids, la profondeur, la chaleur du bas. Ce n'est pas un EQ : AETHER vise un grave plus présent (ou plus léger) et décide lui-même où et quand agir, sans gonfler le bas.",
        "LOW MID : le corps, la densité. En négatif, il enlève le carton et la boue là où ils apparaissent.",
        "HIGH MID : la présence, la définition, l'intelligibilité, sans dureté (le boost est tenu là où l'oreille est la plus sensible).",
        "HIGH : l'air, l'ouverture, la brillance, sans sifflantes (une crête d'aigu n'est jamais boostée)." };
    setTooltip (fr (tips[i]) + fr ("\nGlisse la colonne verticalement pour le niveau, la fréquence en bas horizontalement ; double-clic pour remettre à zéro ; "
                                   "le voyant active ou coupe ; le casque fait écouter la zone."));
    startTimerHz (30);
}

juce::Rectangle<float> ToneStrip::zone (int z) const
{
    R r;
    switch (z)
    {
        case zLed:    r = { 2, 0, 26, 26 }; break;
        case zValue:  r = { 8, 32, 108, 24 }; break;
        case zListen: r = { 122, 32, 32, 24 }; break;
        case zTrack:  r = { 40, 64, 82, 136 }; break;
        default:      r = { 8, 206, 146, 26 }; break;
    }
    return r.transformedBy (juce::AffineTransform::scale (k()));
}

int ToneStrip::zoneAt (juce::Point<float> p) const
{
    for (int z : { zLed, zListen, zValue, zFreq }) if (zone (z).contains (p)) return z;
    if (zone (zTrack).expanded (30.0f * k(), 4.0f).contains (p)) return zTrack;
    return -1;
}

void ToneStrip::set (const juce::String& id, float v) { if (auto* par = proc.apvts.getParameter (id)) par->setValueNotifyingHost (par->convertTo0to1 (v)); }
void ToneStrip::gesture (const juce::String& id, bool begin) { if (auto* par = proc.apvts.getParameter (id)) { if (begin) par->beginChangeGesture(); else par->endChangeGesture(); } }

void ToneStrip::mouseMove (const juce::MouseEvent& e)
{
    const int z = zoneAt (e.position);
    if (z != hot) { hot = z; repaint(); }
    setMouseCursor (z == zTrack || z == zValue ? juce::MouseCursor::UpDownResizeCursor : z == zFreq ? juce::MouseCursor::LeftRightResizeCursor
                   : z >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

void ToneStrip::mouseDown (const juce::MouseEvent& e)
{
    proc.undo.beginNewTransaction();
    dragging = zoneAt (e.position);
    if (dragging == zLed) { gesture (params::toneOn[index], true); set (params::toneOn[index], get (params::toneOn[index]) > 0.5f ? 0.0f : 1.0f); gesture (params::toneOn[index], false); dragging = -1; }
    else if (dragging == zListen)
    {
        const int cur = juce::roundToInt (get (params::listen)) - 1;
        gesture (params::listen, true); set (params::listen, cur == index ? 0.0f : (float) (index + 1)); gesture (params::listen, false); dragging = -1;
    }
    else if (dragging == zTrack || dragging == zValue) { start = e.position; startLevel = get (params::toneLevel[index]); gesture (params::toneLevel[index], true); }
    else if (dragging == zFreq) { start = e.position; startHz = get (params::toneFreq[index]); gesture (params::toneFreq[index], true); }
    repaint();
}

void ToneStrip::mouseDrag (const juce::MouseEvent& e)
{
    const float fine = e.mods.isShiftDown() ? 0.2f : 1.0f;
    if (dragging == zTrack || dragging == zValue)
    {
        const float dy = (start.y - e.position.y) * fine;
        set (params::toneLevel[index], juce::jlimit (-10.0f, 10.0f, startLevel + dy / (zone (zTrack).getHeight() * 0.5f) * 10.0f));
    }
    else if (dragging == zFreq)
    {
        const float lo = params::toneMinHz[index], hi = params::toneMaxHz[index];
        const float n0 = std::log (startHz / lo) / std::log (hi / lo);
        const float n = juce::jlimit (0.0f, 1.0f, n0 + (e.position.x - start.x) * fine / zone (zFreq).getWidth());
        set (params::toneFreq[index], lo * std::pow (hi / lo, n));
    }
    repaint();
}

void ToneStrip::mouseUp (const juce::MouseEvent&)
{
    if (dragging == zTrack || dragging == zValue) gesture (params::toneLevel[index], false);
    else if (dragging == zFreq) gesture (params::toneFreq[index], false);
    dragging = -1;
}

void ToneStrip::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int z = zoneAt (e.position);
    if (z == zFreq) { gesture (params::toneFreq[index], true); set (params::toneFreq[index], params::toneDefaultHz[index]); gesture (params::toneFreq[index], false); }
    else if (z == zTrack || z == zValue) { gesture (params::toneLevel[index], true); set (params::toneLevel[index], 0.0f); gesture (params::toneLevel[index], false); }
    repaint();
}

void ToneStrip::paint (juce::Graphics& g)
{
    using namespace ui;
    const float s = k();
    g.addTransform (juce::AffineTransform::scale (s));
    const auto col = toneColour (index);
    const bool on = get (params::toneOn[index]) > 0.5f;
    const float level = get (params::toneLevel[index]), hz = get (params::toneFreq[index]);
    const bool listening = juce::roundToInt (get (params::listen)) - 1 == index;
    auto local = [s] (R r) { return r.transformedBy (juce::AffineTransform::scale (1.0f / s)); };

    // le fond de la colonne : verre sombre
    g.setColour (juce::Colours::black.withAlpha (0.22f));
    g.fillRoundedRectangle (R (0, 0, 162, 234), 12.0f);
    g.setColour (juce::Colours::white.withAlpha (isHot() ? 0.09f : 0.05f));
    g.drawRoundedRectangle (R (0.5f, 0.5f, 161, 233), 12.0f, 1.0f);
    // voyant et nom
    {
        const auto c = local (zone (zLed)).getCentre();
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillEllipse (R (16, 16).withCentre (c));
        g.setColour (on ? col : juce::Colours::white.withAlpha (0.2f));
        if (on) g.fillEllipse (R (9, 9).withCentre (c)); else g.drawEllipse (R (9, 9).withCentre (c), 1.2f);
        text (g, params::toneNames[index], R (30, 0, 120, 26), font (Face::display, 10.5f, 0.12f), on ? bone : dim, juce::Justification::centredLeft);
    }
    // valeur et écoute
    {
        const auto vr = local (zone (zValue));
        valueWell (g, vr, 6.0f, hot == zValue || dragging == zValue);
        text (g, (level > 0.05f ? "+" : "") + juce::String (level, 1), vr, font (Face::mono, 12.0f, 0.04f), on ? bone : dim);
        const auto lr = local (zone (zListen));
        valueWell (g, lr, 6.0f, hot == zListen);
        if (listening) { g.setColour (col.withAlpha (0.35f)); g.fillRoundedRectangle (lr.reduced (1.0f), 6.0f); }
        headphones (g, lr, listening ? bone : (hot == zListen ? bone : haze));
    }
    // la glissière : la zone colorée va du centre à la poignée
    {
        const auto t = local (zone (zTrack));
        g.setColour (juce::Colours::black.withAlpha (0.4f));
        g.fillRoundedRectangle (t, 8.0f);
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        for (int i = -2; i <= 2; ++i) g.fillRect (R (t.getX() + 6, t.getCentreY() + (float) i * t.getHeight() * 0.25f, t.getWidth() - 12, 1));
        const float y = t.getCentreY() - level / 10.0f * (t.getHeight() * 0.5f - 6.0f);
        const auto band = R (t.getX() + 4, std::min (y, t.getCentreY()), t.getWidth() - 8, std::abs (y - t.getCentreY()));
        g.setGradientFill (juce::ColourGradient (col.withAlpha (on ? 0.55f : 0.15f), 0, y, col.withAlpha (on ? 0.12f : 0.04f), 0, t.getCentreY(), false));
        g.fillRoundedRectangle (band, 4.0f);
        g.setColour (col.withAlpha (on ? 0.6f : 0.2f));
        g.fillRect (R (t.getX() + 4, t.getCentreY() - 0.5f, t.getWidth() - 8, 1));
        // la poignée : une gélule sombre, son trait de couleur
        const auto h = R (42, 16).withCentre ({ t.getCentreX(), y });
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.fillRoundedRectangle (h.translated (0, 2), 8.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a3134), 0, h.getY(), juce::Colour (0xff1a1416), 0, h.getBottom(), false));
        g.fillRoundedRectangle (h, 8.0f);
        g.setColour (juce::Colours::white.withAlpha (dragging == zTrack || hot == zTrack ? 0.35f : 0.15f));
        g.drawRoundedRectangle (h, 8.0f, 1.0f);
        g.setColour (on ? col : dim);
        g.fillRoundedRectangle (R (18, 3).withCentre (h.getCentre()), 1.5f);
    }
    // la fréquence : sa valeur, et sa position sur une ligne de couleur
    {
        const auto fr2 = local (zone (zFreq));
        valueWell (g, fr2, 6.0f, hot == zFreq || dragging == zFreq);
        text (g, hzText (hz), fr2.withTrimmedBottom (6), font (Face::mono, 11.0f, 0.04f), on ? bone : dim);
        const float n = std::log (hz / params::toneMinHz[index]) / std::log (params::toneMaxHz[index] / params::toneMinHz[index]);
        const R line (fr2.getX() + 8, fr2.getBottom() - 5, fr2.getWidth() - 16, 1.5f);
        g.setColour (col.withAlpha (on ? 0.8f : 0.25f));
        g.fillRect (line);
        g.setColour (on ? cBone : dim);
        g.fillEllipse (R (6, 6).withCentre ({ line.getX() + n * line.getWidth(), line.getCentreY() }));
    }
}

//==============================================================================
ToneGraph::ToneGraph (SoloProcessor& p) : proc (p)
{
    in.fill (-100.0f); gain.fill (0.0f);
    setTooltip (fr ("Le traitement en direct : au-dessus de la ligne, ce qu'AETHER ajoute ; en dessous, ce qu'il enlève. Le liseré lumineux, c'est "
                    "le SQUASH. Glisse les deux bords pour choisir la zone traitée. Survole une colonne de ton pour voir sa contribution."));
}

float ToneGraph::xOf (float hz) const noexcept { return 14.0f + ((float) getWidth() - 28.0f) * std::log (std::max (20.0f, hz) / 20.0f) / std::log (1000.0f); }
float ToneGraph::hzOf (float x) const noexcept { return 20.0f * std::pow (1000.0f, juce::jlimit (0.0f, 1.0f, (x - 14.0f) / ((float) getWidth() - 28.0f))); }

void ToneGraph::mouseMove (const juce::MouseEvent& e)
{
    const float fx = xOf (get (params::from)), tx = xOf (get (params::to));
    const int h = std::abs (e.position.x - fx) < 8.0f ? 4 : std::abs (e.position.x - tx) < 8.0f ? 5 : -1;
    if (h != hover) { hover = h; repaint(); }
    setMouseCursor (h >= 0 ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
}

void ToneGraph::mouseDown (const juce::MouseEvent& e)
{
    mouseMove (e);
    dragging = hover;
    if (dragging >= 0) { proc.undo.beginNewTransaction(); if (auto* p = proc.apvts.getParameter (dragging == 4 ? params::from : params::to)) p->beginChangeGesture(); }
}

void ToneGraph::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging < 0) return;
    float hz = hzOf (e.position.x);
    if (dragging == 4) hz = std::min (hz, get (params::to) * 0.7f); else hz = std::max (hz, get (params::from) * 1.4f);
    if (auto* p = proc.apvts.getParameter (dragging == 4 ? params::from : params::to)) p->setValueNotifyingHost (p->convertTo0to1 (hz));
    repaint();
}

void ToneGraph::mouseUp (const juce::MouseEvent&)
{
    if (dragging >= 0) if (auto* p = proc.apvts.getParameter (dragging == 4 ? params::from : params::to)) p->endChangeGesture();
    dragging = -1;
}

void ToneGraph::tick()
{
    const int s = proc.display.sequence.load (std::memory_order_acquire);
    if (s == seq && glow < 0.002f && hoverTone < 0) return;
    seq = s;
    for (int b = 0; b < aether::kBands; ++b)
    {
        const float x = proc.display.input[(size_t) b].load();
        in[(size_t) b] += (x > in[(size_t) b] ? 0.5f : 0.1f) * (x - in[(size_t) b]);
        gain[(size_t) b] += 0.12f * (proc.display.gain[(size_t) b].load() - gain[(size_t) b]);
    }
    const float m = proc.display.squashMeter.load();
    squashMeter += (m > squashMeter ? 0.4f : 0.08f) * (m - squashMeter);
    glow += 0.1f * (juce::jlimit (0.0f, 1.0f, squashMeter / 4.0f) - glow);
    repaint();
}

void ToneGraph::paint (juce::Graphics& g)
{
    using namespace ui;
    const auto all = getLocalBounds().toFloat();
    const float W = all.getWidth(), H = all.getHeight(), my = midY();
    g.setColour (juce::Colour (0xff0b0809));
    g.fillRoundedRectangle (all, 12.0f);
    juce::Graphics::ScopedSaveState ss (g);
    juce::Path clip; clip.addRoundedRectangle (all, 12.0f);
    g.reduceClipRegion (clip);
    g.setGradientFill (juce::ColourGradient (cEmber.withAlpha (0.06f + 0.22f * glow), W * 0.5f, 0, juce::Colours::transparentBlack, W * 0.5f, H * 0.6f, false));
    g.fillRect (all);
    // les fréquences, en haut
    for (float hz : { 32.0f, 63.0f, 125.0f, 250.0f, 500.0f, 1000.0f, 2000.0f, 4000.0f, 8000.0f, 16000.0f })
    {
        g.setColour (juce::Colours::white.withAlpha (0.045f));
        g.fillRect (R (xOf (hz), 22, 1, H - 26));
        text (g, hz >= 1000.0f ? juce::String ((int) (hz / 1000.0f)) + "k" : juce::String ((int) hz), R (xOf (hz) - 18, 4, 36, 14), font (Face::mono, 8.5f, 0.04f), dim);
    }
    g.setColour (juce::Colours::white.withAlpha (0.1f));
    g.fillRect (R (10, my, W - 20, 1));

    // ton son : surface pâle derrière tout
    {
        float top = -200.0f;
        for (auto v : in) top = std::max (top, v);
        std::vector<juce::Point<float>> pts;
        for (int b = 0; b < aether::kBands; ++b)
            pts.push_back ({ xOf (aether::bandHz (b)), juce::jlimit (22.0f, H - 4.0f, 24.0f + (top + 4.0f - in[(size_t) b]) / 60.0f * (H - 30.0f)) });
        auto p = smoothPath (pts);
        juce::Path f (p); f.lineTo (pts.back().x, H); f.lineTo (pts.front().x, H); f.closeSubPath();
        g.setGradientFill (juce::ColourGradient (cBone.withAlpha (0.08f), 0, 22, cBone.withAlpha (0.0f), 0, H, false));
        g.fillPath (f);
        g.setColour (cBone.withAlpha (0.14f));
        g.strokePath (p, juce::PathStrokeType (1.0f, juce::PathStrokeType::curved));
    }

    // la correction réelle
    std::vector<juce::Point<float>> pc;
    for (int b = 0; b < aether::kBands; ++b) pc.push_back ({ xOf (aether::bandHz (b)), my - juce::jlimit (-15.0f, 15.0f, gain[(size_t) b]) * dbScale() });
    pc.insert (pc.begin(), { 0.0f, pc.front().y });
    pc.push_back ({ W, pc.back().y });
    const auto cp = smoothPath (pc);
    {
        juce::Path area (cp); area.lineTo (W, my); area.lineTo (0, my); area.closeSubPath();
        {
            juce::Graphics::ScopedSaveState s2 (g);
            g.reduceClipRegion (R (0, 0, W, my).toNearestInt());
            g.setGradientFill (juce::ColourGradient (cBone.withAlpha (0.45f), 0, my - 15 * dbScale(), cBone.withAlpha (0.05f), 0, my, false));
            g.fillPath (area);
        }
        {
            juce::Graphics::ScopedSaveState s2 (g);
            g.reduceClipRegion (R (0, my, W, H - my).toNearestInt());
            g.setGradientFill (juce::ColourGradient (cEmber.withAlpha (0.08f), 0, my, cEmber.withAlpha (0.65f), 0, my + 15 * dbScale(), false));
            g.fillPath (area);
        }
        if (glow > 0.01f)
        {
            g.setColour (cPink.withAlpha (0.25f * glow));
            g.strokePath (cp, juce::PathStrokeType (6.0f + 10.0f * glow, juce::PathStrokeType::curved));
        }
        g.setColour (cBone.withAlpha (0.95f));
        g.strokePath (cp, juce::PathStrokeType (1.7f, juce::PathStrokeType::curved));
    }

    // la contribution de la colonne de ton survolée
    if (hoverTone >= 0 && get (params::toneOn[hoverTone]) > 0.5f)
    {
        std::vector<juce::Point<float>> pt;
        const float c = std::log2 (get (params::toneFreq[hoverTone]) / 1000.0f), db = aether::toneDb (get (params::toneLevel[hoverTone]));
        for (int b = 0; b < aether::kBands; ++b) pt.push_back ({ xOf (aether::bandHz (b)), my - db * aether::toneShape (hoverTone, aether::bandOct (b), c) * dbScale() * 0.8f });
        juce::Path tp = smoothPath (pt), d;
        const float dashes[] { 5.0f, 4.0f };
        juce::PathStrokeType (1.5f).createDashedStroke (d, tp, dashes, 2);
        g.setColour (toneColour (hoverTone).withAlpha (0.95f));
        g.fillPath (d);
        g.setColour (toneColour (hoverTone).withAlpha (0.35f));
        g.fillRect (R (xOf (get (params::toneFreq[hoverTone])) - 0.5f, 22, 1, H - 26));
    }

    // la zone FROM-TO
    const float fx = xOf (get (params::from)), tx = xOf (get (params::to));
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillRect (R (0, 0, fx, H)); g.fillRect (R (tx, 0, W - tx, H));
    for (int k : { 4, 5 })
    {
        const float x = k == 4 ? fx : tx;
        g.setColour (cBone.withAlpha (hover == k || dragging == k ? 0.95f : 0.5f));
        g.fillRoundedRectangle (R (6, 40).withCentre ({ juce::jlimit (4.0f, W - 4.0f, x), H * 0.55f }), 3.0f);
    }
}
} // namespace aetherui

//==============================================================================
SoloEditor::SoloEditor (SoloProcessor& proc)
    : AudioProcessorEditor (proc), processor (proc),
      amount (p (params::amount), "AMOUNT", knobLook), attack (p (params::attack), "ATTACK", knobLook), release (p (params::release), "RELEASE", knobLook),
      graph (proc), delta (p (params::delta), "DELTA"),
      quality (p (params::quality), "QUALITY", params::qualityNames), stereo (p (params::stereo), "STEREO MODE", params::stereoNames),
      link (p (params::link), "LINK"), cal (p (params::squashCal), "SQUASH CAL"), trim (p (params::wetTrim), "WET TRIM"),
      mix (p (params::mix), "MIX"), output (p (params::output), "OUTPUT"), input (p (params::input), "INPUT"),
      bypass (p (params::bypass), "BYPASS"),
      bar (proc.presets, proc.apvts, "AETHER", {}, baseWidth, baseWidth)
{
    onirique::look::load();
    setLookAndFeel (&menuLook);
    bar.onThemeChanged = [this]
    {
        renderBackground();
        std::function<void (juce::Component&)> all = [&all] (juce::Component& k) { k.repaint(); for (auto* ch : k.getChildren()) all (*ch); };
        all (*this);
    };
    {
        int sz = 0;
        if (const char* data = BinaryData::getNamedResource ("logo_png", sz))
            logo = juce::ImageFileFormat::loadFrom (data, (size_t) sz);
    }
    for (int k = 0; k < 4; ++k) addAndMakeVisible (strips.add (new aetherui::ToneStrip (proc, k)));
    for (juce::Component* c : std::initializer_list<juce::Component*> { &amount, &attack, &release, &graph, &delta, &quality, &stereo, &link,
                                                                         &cal, &trim, &mix, &output, &input, &setCal, &setTrim, &bypass })
        addAndMakeVisible (c);
    amount.setTip (fr ("AMOUNT : l'intensité du remodelage. De 0 à 7, des corrections de plus en plus franches, indépendantes du niveau (la dynamique "
                       "est gardée). Au-dessus de 7 : le SQUASH, une compression qui dépend de la fréquence, vers le haut et vers le bas, pour plus "
                       "de densité, de détails et de grain."));
    attack.setTip (fr ("ATTACK : la vitesse à laquelle une zone qui ressort est coupée. Rapide pour tenir les sifflantes et les attaques, lent pour garder le punch."));
    release.setTip (fr ("RELEASE : la vitesse à laquelle les corrections se relâchent quand la zone redescend."));
    delta.setTooltip (fr ("DELTA : n'écouter que ce qu'AETHER change (ce qu'il ajoute et ce qu'il enlève)."));
    quality.setTooltip (fr ("QUALITY : NORMAL (21 ms de latence à 48 kHz), HIGH (analyse deux fois plus fine, 43 ms, pour les bus et le piano), "
                            "LOW LAT (aucune latence, pour enregistrer à travers AETHER). La latence est déclarée au DAW."));
    stereo.setTooltip (fr ("STEREO MODE : LINKED (les deux côtés analysés et traités ensemble, l'image ne bouge pas), M/S (le milieu et les côtés "
                           "traités chacun selon leur contenu), L/R (gauche et droite séparés)."));
    link.setTooltip (fr ("LINK (modes M/S et L/R) : 0 %, chaque canal est analysé seul ; 100 %, les deux sont analysés ensemble."));
    cal.setTooltip (fr ("SQUASH CAL : la sensibilité du SQUASH. Plus haut, il compresse plus tôt. SET la cale sur le niveau de ton son (référence -18 dB)."));
    trim.setTooltip (fr ("WET TRIM : le niveau du son traité avant le MIX. SET le cale sur le niveau de l'entrée, pour comparer une couleur et pas un volume."));
    mix.setTooltip (fr ("MIX : le son traité mêlé au son d'origine, en phase à toutes les valeurs (traitement parallèle)."));
    output.setTooltip (fr ("OUTPUT : le niveau de sortie."));
    input.setTooltip (fr ("INPUT : le niveau qui entre dans l'analyse et le SQUASH (le son d'origine du MIX n'est pas touché)."));
    setCal.setTooltip (fr ("Cale SQUASH CAL sur le niveau de ton son (joue un passage typique d'abord)."));
    setTrim.setTooltip (fr ("Cale WET TRIM sur le niveau de l'entrée (joue un passage typique d'abord)."));
    bypass.setTooltip (fr ("BYPASS : le son d'origine, en fondu, à la même latence."));
    setCal.onClick = [this] { processor.autoSquashCal(); };
    setTrim.onClick = [this] { processor.autoWetTrim(); };

    addAndMakeVisible (bar);
    bar.setBrand (300, [this] (juce::Graphics& g, juce::Rectangle<float> area) { paintTitle (g, area); });
    addMouseListener (this, true);

#if SOLO_LICENCE
    licenseOverlay = std::make_unique<onirique::license::Overlay> (pluginName, processor.license);
    addAndMakeVisible (*licenseOverlay);
   #if ONIRIQUE_UI_TEST
    if (juce::SystemStats::getEnvironmentVariable ("ONIRIQUE_UI_TEST", {}).contains ("nolicense"))
        licenseOverlay->setVisible (false);
   #endif
#endif

    auto heightFor = [] (int w) { return juce::roundToInt ((float) w * (float) baseHeight / (float) baseWidth); };
    const int minW = juce::roundToInt (baseWidth * 0.6f), maxW = baseWidth * 2;
    const auto sz = onirique::window::openingSize (processor.apvts.state, pluginName, { baseWidth, heightFor (baseWidth) },
                                                   { minW, heightFor (minW) }, { maxW, heightFor (maxW) });
    setResizable (true, true);
    setResizeLimits (minW, heightFor (minW), maxW, heightFor (maxW));
    getConstrainer()->setFixedAspectRatio ((double) baseWidth / (double) baseHeight);
    setSize (sz.x, heightFor (sz.x));
    sizeReady = true;
    onirique::window::remember (processor.apvts.state, getWidth(), getHeight());
    startTimerHz (60);

    if (auto* png = std::getenv ("ONIRIQUE_UI_PNG"))
    {
        const juce::String path (png);
        juce::Component::SafePointer<SoloEditor> safe (this);
        juce::Timer::callAfterDelay (3500, [safe, path]
        {
            if (safe == nullptr) return;
            juce::Image img (juce::Image::ARGB, safe->getWidth() * 2, safe->getHeight() * 2, true, juce::SoftwareImageType());
            { juce::Graphics g (img); g.addTransform (juce::AffineTransform::scale (2.0f)); safe->paintEntireComponent (g, true); }
            juce::File f (path); f.deleteFile();
            if (auto os = f.createOutputStream()) juce::PNGImageFormat().writeImageToStream (img, *os);
        });
    }
}

SoloEditor::~SoloEditor()
{
    stopTimer();
    juce::PopupMenu::dismissAllActiveMenus();
    removeMouseListener (this);
    setLookAndFeel (nullptr);
    onirique::window::rememberOnThisComputer (pluginName, getWidth(), getHeight());
}

void SoloEditor::timerCallback()
{
    if (onirique::look::changedSince (themeSeen) && bar.onThemeChanged) bar.onThemeChanged();
    graph.tick();
    int hk = -1;
    for (int k = 0; k < 4; ++k) if (strips[k]->isHot()) hk = k;
    graph.setHoverTone (hk);
    // LINK ne sert qu'en M/S et L/R
    const bool split = juce::roundToInt (processor.apvts.getRawParameterValue (params::stereo)->load()) != 0;
    if (split != linkShown) { linkShown = split; link.setEnabled (split); link.setAlpha (split ? 1.0f : 0.4f); }
    // le témoin SQUASH
    const float m = processor.display.squashMeter.load();
    const float before = squashShown;
    squashShown += (m > squashShown ? 0.4f : 0.08f) * (m - squashShown);
    const float amt = processor.apvts.getRawParameterValue (params::amount)->load();
    const float gT = juce::jlimit (0.0f, 1.0f, (amt - 7.0f) / 3.0f);
    squashGlow += 0.15f * (gT - squashGlow);
    if (std::abs (before - squashShown) > 0.005f || std::abs (gT - squashGlow) > 0.002f)
        repaint (R (40, 70, 360, 360).transformedBy (juce::AffineTransform::scale (scale())).toNearestInt());
}

//==============================================================================
void SoloEditor::resized()
{
    const float s = scale();
    auto place = [s] (juce::Component& c, R r) { c.setBounds (R (r.getX() * s, r.getY() * s, r.getWidth() * s, r.getHeight() * s).toNearestInt()); };
    auto knob = [&] (ui::Knob& k, juce::Point<float> c, juce::Point<float> sz) { place (k, R (sz.x, sz.y).withCentre (c)); k.setScale (s); };

    knob (amount, layout::amountC, { 236, 250 });
    knob (attack, layout::attackC, { 110, 122 });
    knob (release, layout::releaseC, { 110, 122 });
    for (int k = 0; k < 4; ++k)
        place (*strips[k], R (layout::stripX0 + (float) k * (layout::stripW + layout::stripGap), layout::stripY, layout::stripW, layout::stripH));
    place (graph, layout::graphR);
    place (delta, R (layout::graphR.getRight() - 96, layout::graphR.getBottom() - 30, 88, 24)); delta.setScale (s);
    // la bande du bas : libellés au-dessus, cases dessous
    const float y = 556, h = 52;
    place (quality, R (44, y, 128, h)); quality.setScale (s);
    place (stereo, R (184, y, 128, h)); stereo.setScale (s);
    place (link, R (324, y, 76, h)); link.setScale (s);
    place (setCal, R (418, y + 22, 38, 24)); setCal.setScale (s);
    place (cal, R (460, y, 84, h)); cal.setScale (s);
    place (setTrim, R (562, y + 22, 38, 24)); setTrim.setScale (s);
    place (trim, R (604, y, 84, h)); trim.setScale (s);
    place (mix, R (706, y, 84, h)); mix.setScale (s);
    place (output, R (802, y, 84, h)); output.setScale (s);
    place (input, R (898, y, 84, h)); input.setScale (s);
    place (bypass, R (1010, y + 20, 124, 28)); bypass.setScale (s);

#if SOLO_LICENCE
    const int pillW = licenseOverlay != nullptr ? licenseOverlay->pillWidth() : 0;
#else
    const int pillW = 0;
#endif
    bar.setPillWidth (pillW);
    bar.place (s, getLocalBounds());
#if SOLO_LICENCE
    if (licenseOverlay != nullptr)
        licenseOverlay->fit (getLocalBounds(), s, bar.getPillArea(), juce::Justification::centredRight);
#endif
    renderBackground();
    if (sizeReady) onirique::window::remember (processor.apvts.state, getWidth(), getHeight());
}

void SoloEditor::renderBackground()
{
    const float k = juce::jmax (1.0f, (float) juce::Component::getApproximateScaleFactorForComponent (this));
    background = juce::Image (juce::Image::ARGB, juce::jmax (1, juce::roundToInt ((float) getWidth() * k)),
                              juce::jmax (1, juce::roundToInt ((float) getHeight() * k)), true);
    juce::Graphics g (background);
    g.drawImageAt (onirique::da::backdrop (background.getWidth(), background.getHeight(), scale() * k), 0, 0);
    g.addTransform (juce::AffineTransform::scale (scale() * k));
    using namespace ui;

    // ---- la façade : métal sombre brossé, liseré braise, oreilles de rack vissées (comme MULTI-B)
    const auto f = layout::face;
    onirique::da::softGlowRect (g, f, 18.0f, juce::Colours::black.withAlpha (0.6f), 26.0f, 10.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff221b1d), 0.0f, f.getY(), juce::Colour (0xff0f0b0c), 0.0f, f.getBottom(), false));
    g.fillRoundedRectangle (f, 18.0f);
    {
        juce::Graphics::ScopedSaveState ss (g);
        juce::Path round; round.addRoundedRectangle (f, 18.0f);
        g.reduceClipRegion (round);
        juce::Random rnd (4004);
        for (float y = f.getY() + 1.5f; y < f.getBottom(); y += 2.0f)
        {
            g.setColour (juce::Colours::white.withAlpha (0.008f + 0.016f * rnd.nextFloat()));
            g.drawHorizontalLine (juce::roundToInt (y), f.getX(), f.getRight());
        }
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.05f), 0.0f, f.getY(), juce::Colours::white.withAlpha (0.0f), 0.0f, f.getY() + 90.0f, false));
        g.fillRect (f.withHeight (90.0f));
    }
    g.setColour (accent.withAlpha (0.45f));
    g.drawRoundedRectangle (f.reduced (0.5f), 18.0f, 1.2f);
    for (const auto& ear : { R (f.getX(), f.getY(), 44, f.getHeight()), R (f.getRight() - 44, f.getY(), 44, f.getHeight()) })
    {
        g.setColour (juce::Colours::black.withAlpha (0.28f));
        g.fillRoundedRectangle (ear.reduced (6, 10), 10.0f);
        for (float yy : { ear.getY() + 34.0f, ear.getBottom() - 34.0f })
        {
            const auto sc = R (16, 16).withCentre ({ ear.getCentreX(), yy });
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff57494d), sc.getX(), sc.getY(), juce::Colour (0xff181314), sc.getRight(), sc.getBottom(), false));
            g.fillEllipse (sc);
            g.setColour (juce::Colours::black.withAlpha (0.65f));
            g.drawLine (sc.getX() + 4, sc.getCentreY() - 2, sc.getRight() - 4, sc.getCentreY() + 2, 1.6f);
        }
    }
    // la colonne de gauche : un caisson pour AMOUNT, ATTACK et RELEASE
    {
        const R col (60, 82, 334, 446);
        g.setColour (juce::Colours::black.withAlpha (0.22f));
        g.fillRoundedRectangle (col, 14.0f);
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        g.drawRoundedRectangle (col.reduced (0.5f), 14.0f, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.fillRect (R (84, 412, 286, 1));
    }
    // le cadre du graphe
    {
        const auto sr = layout::graphR;
        onirique::da::softGlowRect (g, sr, 12.0f, juce::Colours::black.withAlpha (0.55f), 14.0f, 4.0f);
        g.setColour (juce::Colours::white.withAlpha (0.08f));
        g.drawRoundedRectangle (sr.expanded (1.5f), 13.0f, 1.0f);
    }
    // ---- la bande du bas (verre)
    onirique::da::glass (g, layout::strip, 16.0f, 1.0f);
}

void SoloEditor::paintTitle (juce::Graphics& g, juce::Rectangle<float> area) const
{
    using namespace ui;
    const float cy = 25.0f;
    float x = area.getX();
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    if (logo.isValid()) g.drawImage (logo, R (x, cy - 13, 28, 26), juce::RectanglePlacement::centred);
    x += 38;
    text (g, "ONIRIQUE", R (x, cy - 16, 120, 14), font (Face::display, 11.0f, 0.14f), bone.withAlpha (0.75f), juce::Justification::centredLeft);
    const juce::String name = "AETHER";
    text (g, name, R (x - 1, cy - 4, 160, 22), font (Face::display, 20.0f, 0.1f), accent, juce::Justification::centredLeft);
    const float w = juce::GlyphArrangement::getStringWidth (font (Face::display, 20.0f, 0.1f), name);
    text (g, "ADAPTIVE TONE SHAPER", R (x + w + 10, cy + 1, 170, 14), font (Face::body, 8.5f, 0.14f), dim, juce::Justification::centredLeft);
}

void SoloEditor::paint (juce::Graphics& g)
{
    if (background.isValid()) g.drawImage (background, getLocalBounds().toFloat());
    else g.fillAll (ui::ink);
    using namespace ui;
    g.addTransform (juce::AffineTransform::scale (scale()));
    // la zone SQUASH d'AMOUNT : l'arc de 7 à 10 autour du potard, qui s'allume quand on y entre
    auto& par = p (params::amount);
    const float p7 = par.convertTo0to1 (7.0f);
    const float a0 = juce::degreesToRadians (-135.0f + 270.0f * p7), a1 = juce::degreesToRadians (135.0f);
    const auto c = layout::amountC.translated (0, -12);
    const float r = 124.0f;
    juce::Path arc; arc.addCentredArc (c.x, c.y, r, r, 0.0f, a0, a1, true);
    g.setColour (cPink.withAlpha (0.2f + 0.5f * squashGlow));
    g.strokePath (arc, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    if (squashGlow > 0.02f)
    {
        g.setColour (cPink.withAlpha (0.14f * squashGlow));
        g.strokePath (arc, juce::PathStrokeType (12.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    juce::GlyphArrangement ga;
    const auto lp = c.getPointOnCircumference (r + 22.0f, (a0 + a1) * 0.5f);
    text (g, "SQUASH", R (64, 12).withCentre (lp), font (Face::mono, 8.0f, 0.16f), cPink.withAlpha (0.5f + 0.5f * squashGlow));
}

void SoloEditor::paintOverChildren (juce::Graphics& g)
{
    using namespace ui;
    g.addTransform (juce::AffineTransform::scale (scale()));
    // le témoin SQUASH sous AMOUNT : sa LED, sa compression moyenne
    const auto r = layout::squashR;
    const bool active = squashGlow > 0.05f;
    g.setColour (juce::Colours::black.withAlpha (0.4f));
    g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    g.setColour (active ? cPink.withAlpha (0.3f + 0.6f * juce::jlimit (0.0f, 1.0f, squashShown / 3.0f)) : juce::Colours::white.withAlpha (0.08f));
    g.drawRoundedRectangle (r.reduced (0.5f), r.getHeight() * 0.5f, 1.0f);
    onirique::da::led (g, { r.getX() + 12, r.getCentreY() }, 3.5f, active ? juce::jlimit (0.3f, 1.0f, squashShown / 2.0f + 0.3f) : 0.0f);
    text (g, active ? "SQUASH  " + juce::String (squashShown, 1) + " dB" : juce::String ("SQUASH OFF"), r.withTrimmedLeft (18),
          font (Face::mono, 9.0f, 0.12f), active ? cBone : dim);
}
