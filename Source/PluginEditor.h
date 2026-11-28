#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "ui/Controls.h"
#include "ui/OniriqueBar.h"
#if SOLO_LICENCE
 #include "License/LicenseOverlay.h"
#endif

namespace aetherui
{
/** les couleurs des quatre contrôles de ton (dans la palette braise d'ONIRIQUE) */
inline juce::Colour toneColour (int k)
{
    static const juce::Colour c[4] { juce::Colour (0xffd6404f), juce::Colour (0xffe8875f), juce::Colour (0xffff8e9a), juce::Colour (0xfff4d8d8) };
    return c[juce::jlimit (0, 3, k)];
}

//==============================================================================
/** Une pastille-bouton dans la DA (SET). */
class Pill : public juce::Button
{
public:
    explicit Pill (const juce::String& t) : juce::Button (t) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void setScale (float s) { scale = s; repaint(); }
    void paintButton (juce::Graphics&, bool over, bool down) override;
private:
    float scale = 1.0f;
};

//==============================================================================
/** Une case de valeur (puits sombre, chiffres mono) liée à un réglage : glisser verticalement (Maj : fin), molette,
    double-clic pour la valeur d'usine. Sert à la bande du bas. */
class ValueBox : public juce::Component, public juce::SettableTooltipClient
{
public:
    ValueBox (juce::RangedAudioParameter& p, const juce::String& label);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void setScale (float s) { scale = s; repaint(); }
    juce::Rectangle<float> boxArea() const;
private:
    juce::RangedAudioParameter& param;
    juce::String label;
    juce::ParameterAttachment attachment;
    float startNorm = 0.0f, scale = 1.0f;
};

/** Une case de choix (QUALITY, STEREO MODE) : un clic ouvre un menu dans la DA du plugin. */
class ChoiceBox : public juce::Component, public juce::SettableTooltipClient
{
public:
    ChoiceBox (juce::RangedAudioParameter& p, const juce::String& label, juce::StringArray items);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void setScale (float s) { scale = s; repaint(); }
private:
    juce::String label;
    juce::StringArray items;
    juce::ParameterAttachment attachment;
    int index = 0;
    float scale = 1.0f;
};

//==============================================================================
//  Une colonne de ton (LOW, LOW MID, HIGH MID, HIGH) : son voyant marche / arrêt, son nom, sa valeur, son écoute de
//  bande, la glissière verticale (la zone colorée part du centre jusqu'à la poignée : ce que la cible gagne ou perd),
//  et sa fréquence de référence en bas (glisser horizontalement). Double-clic : remise à zéro ; Maj : réglage fin.
//==============================================================================
class ToneStrip : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    ToneStrip (SoloProcessor& p, int index);
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { hot = -1; repaint(); }
    bool isHot() const noexcept { return isMouseOverOrDragging (true); }

private:
    enum Zone { zLed = 0, zValue, zListen, zTrack, zFreq };
    juce::Rectangle<float> zone (int z) const;
    int zoneAt (juce::Point<float>) const;
    float k() const noexcept { return (float) getWidth() / 162.0f; }
    void timerCallback() override { repaint(); }
    float get (const juce::String& id) const { return proc.apvts.getRawParameterValue (id)->load(); }
    void set (const juce::String& id, float v);
    void gesture (const juce::String& id, bool begin);

    SoloProcessor& proc;
    int index;
    int hot = -1, dragging = -1;
    juce::Point<float> start;
    float startLevel = 0, startHz = 0;
};

//==============================================================================
//  Le graphe du traitement : ton son en fond (surface pâle), la courbe réelle des corrections autour de la ligne
//  médiane (boosts au-dessus, coupes en dessous), la part du SQUASH en liseré lumineux, la zone FROM-TO (les deux
//  bords à glisser). Quand une colonne de ton est survolée, sa contribution à la cible se dessine dans sa couleur.
//==============================================================================
class ToneGraph : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit ToneGraph (SoloProcessor& p);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
    void tick();
    void setHoverTone (int k) { if (k != hoverTone) { hoverTone = k; repaint(); } }

private:
    float xOf (float hz) const noexcept;
    float hzOf (float x) const noexcept;
    float midY() const noexcept { return (float) getHeight() * 0.52f; }
    float dbScale() const noexcept { return (float) getHeight() * 0.36f / 15.0f; }
    float get (const juce::String& id) const { return proc.apvts.getRawParameterValue (id)->load(); }

    SoloProcessor& proc;
    std::array<float, aether::kBands> in {}, gain {};
    float squashMeter = 0.0f, glow = 0.0f;
    int hover = -1, hoverTone = -1, dragging = -1, seq = -1;
};
} // namespace aetherui

//==============================================================================
//  L'interface, organisée comme les grands façonneurs de ton, dans la DA ONIRIQUE (façade de métal sombre brossé,
//  liseré braise, oreilles de rack, barre Nuit) : à gauche le grand AMOUNT (son arc SQUASH et son témoin), ATTACK et
//  RELEASE ; à droite les quatre colonnes de ton, et dessous le graphe du traitement ; la bande du bas : QUALITY,
//  STEREO MODE, LINK, SQUASH CAL (SET), WET TRIM (SET), MIX, OUTPUT, INPUT, BYPASS.
//==============================================================================
class SoloEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit SoloEditor (SoloProcessor&);
    ~SoloEditor() override;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override { processor.undo.beginNewTransaction(); }

    static constexpr int baseWidth = 1180, baseHeight = 640;

private:
    juce::RangedAudioParameter& p (const juce::String& id) { return *processor.apvts.getParameter (id); }
    void renderBackground();
    void paintTitle (juce::Graphics&, juce::Rectangle<float> area) const;
    void timerCallback() override;
    float scale() const { return (float) getWidth() / (float) baseWidth; }

    SoloProcessor& processor;
    ui::FontScope fonts;
    ui::KnobLook knobLook;
    ui::MenuLook menuLook;
    juce::Image background, logo;
    juce::TooltipWindow tooltips { this, 600 };

    ui::Knob amount, attack, release;
    juce::OwnedArray<aetherui::ToneStrip> strips;
    aetherui::ToneGraph graph;
    ui::Switch delta;
    aetherui::ChoiceBox quality, stereo;
    aetherui::ValueBox link, cal, trim, mix, output, input;
    aetherui::Pill setCal { "SET" }, setTrim { "SET" };
    ui::Switch bypass;
    float squashShown = 0.0f, squashGlow = 0.0f;
    bool linkShown = true;

    onirique::nuit::Bar bar;
    bool sizeReady = false;
    int themeSeen = -1;
#if SOLO_LICENCE
    std::unique_ptr<onirique::license::Overlay> licenseOverlay;
#endif

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SoloEditor)
};
