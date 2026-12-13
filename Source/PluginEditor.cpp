#include "PluginEditor.h"

namespace
{
    namespace Col
    {
        const juce::Colour bg0      { 0xff090c12 };
        const juce::Colour bg1      { 0xff141a26 };
        const juce::Colour panelTop { 0xff1b2231 };
        const juce::Colour panelBot { 0xff131925 };
        const juce::Colour edge     { 0xff2a3448 };
        const juce::Colour text     { 0xffdde5f0 };
        const juce::Colour dim      { 0xff6f7e95 };
        const juce::Colour teal     { 0xff2ee6d0 };
        const juce::Colour violet   { 0xffa070ff };
        const juce::Colour amber    { 0xffffb454 };
        const juce::Colour red      { 0xffff5d73 };
        const juce::Colour green    { 0xff4ade80 };
        const juce::Colour led      { 0xff3dff7a };
    }

    juce::Font makeFont (float h, bool bold = false)
    {
        return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain));
    }

    void drawPanel (juce::Graphics& g, juce::Rectangle<float> r, float corner = 10.0f)
    {
        g.setGradientFill (juce::ColourGradient (Col::panelTop, r.getX(), r.getY(),
                                                 Col::panelBot, r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle (r, corner);
        g.setColour (Col::edge);
        g.drawRoundedRectangle (r.reduced (0.5f), corner, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.04f));
        g.drawLine (r.getX() + corner, r.getY() + 1.5f, r.getRight() - corner, r.getY() + 1.5f);
    }
}

//==============================================================================
// Look and feel
//==============================================================================
class StageLook : public juce::LookAndFeel_V4
{
public:
    StageLook()
    {
        setColour (juce::Slider::textBoxTextColourId, Col::text);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxHighlightColourId, Col::teal.withAlpha (0.35f));
        setColour (juce::Label::textColourId, Col::text);
    }

    juce::Font getLabelFont (juce::Label&) override { return makeFont (13.0f, true); }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider& s) override
    {
        auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (3.0f);
        const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const auto centre  = bounds.getCentre();
        const float angle  = startAngle + pos * (endAngle - startAngle);
        const float arcR   = radius - 3.0f;
        const float thick  = juce::jmax (4.0f, radius * 0.11f);

        const auto accent = s.findColour (juce::Slider::rotarySliderFillColourId);

        // track
        juce::Path track;
        track.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
        g.setColour (juce::Colour (0xff0a0e15));
        g.strokePath (track, juce::PathStrokeType (thick + 2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (juce::Colour (0xff222b3c));
        g.strokePath (track, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // value arc + glow
        if (pos > 0.002f)
        {
            juce::Path val;
            val.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, startAngle, angle, true);

            g.setColour (accent.withAlpha (0.16f));
            g.strokePath (val, juce::PathStrokeType (thick + 8.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (accent.withAlpha (0.28f));
            g.strokePath (val, juce::PathStrokeType (thick + 4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

            g.setGradientFill (juce::ColourGradient (accent.darker (0.3f), bounds.getX(), bounds.getBottom(),
                                                     accent.brighter (0.3f), bounds.getRight(), bounds.getY(), false));
            g.strokePath (val, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        // knob body
        const float bodyR = arcR - thick * 0.5f - 5.0f;
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.fillEllipse (centre.x - bodyR, centre.y - bodyR + 2.5f, bodyR * 2.0f, bodyR * 2.0f);

        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a4458), centre.x, centre.y - bodyR,
                                                 juce::Colour (0xff12161f), centre.x, centre.y + bodyR, false));
        g.fillEllipse (centre.x - bodyR, centre.y - bodyR, bodyR * 2.0f, bodyR * 2.0f);

        const float inner = bodyR * 0.82f;
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1e2533), centre.x, centre.y - inner,
                                                 juce::Colour (0xff2b3446), centre.x, centre.y + inner, false));
        g.fillEllipse (centre.x - inner, centre.y - inner, inner * 2.0f, inner * 2.0f);

        g.setColour (juce::Colours::white.withAlpha (0.08f));
        g.drawEllipse (centre.x - bodyR, centre.y - bodyR, bodyR * 2.0f, bodyR * 2.0f, 1.0f);

        // pointer
        juce::Path p;
        const float pl = inner * 0.78f;
        const float pw = juce::jmax (2.5f, radius * 0.06f);
        p.addRoundedRectangle (-pw * 0.5f, -inner * 0.95f, pw, pl, pw * 0.5f);
        p.applyTransform (juce::AffineTransform::rotation (angle).translated (centre.x, centre.y));
        g.setColour (accent.withAlpha (0.35f));
        g.strokePath (p, juce::PathStrokeType (3.0f));
        g.setColour (accent.brighter (0.4f));
        g.fillPath (p);
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&,
                               bool highlighted, bool down) override
    {
        auto r = b.getLocalBounds().toFloat().reduced (1.5f);
        const bool on = b.getToggleState();
        const auto accent = b.findColour (juce::TextButton::buttonOnColourId);
        const float corner = juce::jmin (9.0f, r.getHeight() * 0.3f);

        if (on)
        {
            g.setColour (accent.withAlpha (0.20f));
            g.fillRoundedRectangle (r.expanded (1.5f), corner + 1.5f);
            g.setGradientFill (juce::ColourGradient (accent.brighter (0.15f), r.getX(), r.getY(),
                                                     accent.darker (0.45f), r.getX(), r.getBottom(), false));
        }
        else
        {
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2a3345), r.getX(), r.getY(),
                                                     juce::Colour (0xff171d29), r.getX(), r.getBottom(), false));
        }

        g.fillRoundedRectangle (r, corner);
        g.setColour (on ? accent.brighter (0.4f).withAlpha (0.8f) : Col::edge);
        g.drawRoundedRectangle (r, corner, 1.0f);

        if (highlighted || down)
        {
            g.setColour (juce::Colours::white.withAlpha (down ? 0.10f : 0.05f));
            g.fillRoundedRectangle (r, corner);
        }
    }

    void drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool) override
    {
        const bool on = b.getToggleState();
        g.setColour (b.findColour (on ? juce::TextButton::textColourOnId : juce::TextButton::textColourOffId));
        g.setFont (makeFont (juce::jmin (13.0f, b.getHeight() * 0.42f), true));
        g.drawText (b.getButtonText(), b.getLocalBounds(), juce::Justification::centred, false);
    }
};

//==============================================================================
// Level meters (two bars, dB scale)
//==============================================================================
class MeterPair : public juce::Component
{
public:
    MeterPair (std::atomic<float>& l, std::atomic<float>& r) : srcL (l), srcR (r) {}

    void tick()
    {
        update (dbL, holdL, holdTimerL, srcL.load());
        update (dbR, holdR, holdTimerR, srcR.load());
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        const float barW = 20.0f;
        const float top = 6.0f, bottom = r.getHeight() - 22.0f;
        const float xL = 8.0f, xR = xL + barW + 6.0f;

        drawBar (g, xL, top, barW, bottom - top, dbL, holdL);
        drawBar (g, xR, top, barW, bottom - top, dbR, holdR);

        // scale
        g.setFont (makeFont (9.5f));
        for (float db : { 0.0f, -6.0f, -12.0f, -24.0f, -36.0f, -48.0f })
        {
            const float y = dbToY (db, top, bottom);
            g.setColour (Col::dim.withAlpha (0.6f));
            g.drawLine (xR + barW + 2.0f, y, xR + barW + 6.0f, y, 1.0f);
            g.setColour (Col::dim);
            g.drawText (juce::String ((int) db), (int) (xR + barW + 7.0f), (int) (y - 6.0f), 24, 12,
                        juce::Justification::centredLeft, false);
        }

        // numeric peak read-outs
        g.setFont (makeFont (11.0f, true));
        g.setColour (colourFor (holdL));
        g.drawText (txt (holdL), (int) xL - 4, (int) bottom + 6, (int) barW + 8, 14, juce::Justification::centred, false);
        g.setColour (colourFor (holdR));
        g.drawText (txt (holdR), (int) xR - 4, (int) bottom + 6, (int) barW + 8, 14, juce::Justification::centred, false);
    }

private:
    static constexpr float minDb = -60.0f;

    static float dbToY (float db, float top, float bottom)
    {
        const float t = juce::jlimit (0.0f, 1.0f, (db - minDb) / (0.0f - minDb));
        return bottom - t * (bottom - top);
    }

    static juce::Colour colourFor (float db)
    {
        if (db > -1.0f)  return Col::red;
        if (db > -9.0f)  return Col::amber;
        return Col::teal;
    }

    static juce::String txt (float db) { return db <= -59.0f ? "-inf" : juce::String (db, 1); }

    void update (float& db, float& hold, int& timer, float linear)
    {
        const float now = juce::Decibels::gainToDecibels (linear, minDb);
        db = now > db ? now : juce::jmax (now, db - 2.5f);

        if (now >= hold) { hold = now; timer = 45; }
        else if (--timer < 0) hold = juce::jmax (now, hold - 1.0f);
    }

    void drawBar (juce::Graphics& g, float x, float top, float w, float h, float db, float hold) const
    {
        juce::Rectangle<float> bar (x, top, w, h);
        g.setColour (juce::Colour (0xff070a10));
        g.fillRoundedRectangle (bar, 3.0f);

        const float y = dbToY (db, top, top + h);
        juce::ColourGradient grad (Col::red, 0.0f, top, Col::teal.darker (0.2f), 0.0f, top + h, false);
        grad.addColour (0.12, Col::amber);
        grad.addColour (0.35, Col::teal);
        g.setGradientFill (grad);

        g.saveState();
        g.reduceClipRegion (juce::Rectangle<int> ((int) x, (int) y, (int) w, (int) (top + h - y + 1)));
        g.fillRoundedRectangle (bar.reduced (1.5f), 2.0f);
        g.restoreState();

        const float hy = dbToY (hold, top, top + h);
        g.setColour (colourFor (hold).brighter (0.3f));
        g.fillRect (x + 1.5f, hy - 1.0f, w - 3.0f, 2.0f);

        g.setColour (Col::edge);
        g.drawRoundedRectangle (bar, 3.0f, 1.0f);
    }

    std::atomic<float>& srcL;
    std::atomic<float>& srcR;
    float dbL = -60.0f, dbR = -60.0f, holdL = -60.0f, holdR = -60.0f;
    int holdTimerL = 0, holdTimerR = 0;
};

//==============================================================================
// Goniometer (vectorscope) - L/R rotated 45 degrees so mono is a vertical line
//==============================================================================
class Goniometer : public juce::Component
{
public:
    explicit Goniometer (StageWideProcessor& p) : proc (p) {}

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        drawPanel (g, r);

        auto area = r.reduced (12.0f);
        const float side = juce::jmin (area.getWidth(), area.getHeight());
        auto sq = juce::Rectangle<float> (side, side).withCentre (area.getCentre());
        const auto c = sq.getCentre();
        const float rad = side * 0.5f;

        // screen
        g.setColour (juce::Colour (0xff05070b));
        g.fillRoundedRectangle (sq.expanded (6.0f), 8.0f);
        g.setColour (Col::edge.withAlpha (0.7f));
        g.drawRoundedRectangle (sq.expanded (6.0f), 8.0f, 1.0f);

        // graticule
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.drawEllipse (c.x - rad, c.y - rad, rad * 2.0f, rad * 2.0f, 1.0f);
        g.drawEllipse (c.x - rad * 0.5f, c.y - rad * 0.5f, rad, rad, 1.0f);
        g.drawLine (c.x, sq.getY(), c.x, sq.getBottom(), 1.0f);
        g.drawLine (sq.getX(), c.y, sq.getRight(), c.y, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        const float d = rad * 0.7071f;
        g.drawLine (c.x - d, c.y - d, c.x + d, c.y + d, 1.0f);
        g.drawLine (c.x - d, c.y + d, c.x + d, c.y - d, 1.0f);

        g.setFont (makeFont (10.5f, true));
        g.setColour (Col::dim);
        g.drawText ("L", (int) (c.x - d - 14), (int) (c.y - d - 6), 14, 12, juce::Justification::centred, false);
        g.drawText ("R", (int) (c.x + d), (int) (c.y - d - 6), 14, 12, juce::Justification::centred, false);
        g.drawText ("M", (int) c.x - 7, (int) sq.getY() + 2, 14, 12, juce::Justification::centred, false);
        g.drawText ("S", (int) (sq.getRight() - 14), (int) c.y - 14, 12, 12, juce::Justification::centred, false);

        // trace
        constexpr int N = 700;
        const int pos = proc.scopePos.load (std::memory_order_acquire);
        juce::Path line;

        g.saveState();
        g.reduceClipRegion (sq.expanded (4.0f).toNearestInt());

        for (int i = 0; i < N; ++i)
        {
            const int idx = (pos - N + i + StageWideProcessor::scopeSize) & (StageWideProcessor::scopeSize - 1);
            const float l = proc.scopeL[(size_t) idx];
            const float rr = proc.scopeR[(size_t) idx];

            const float sx = std::tanh ((rr - l) * 0.7071f * 2.2f);
            const float sy = std::tanh ((l + rr) * 0.7071f * 2.2f);
            const float px = c.x + sx * rad * 0.95f;
            const float py = c.y - sy * rad * 0.95f;

            if (i == 0) line.startNewSubPath (px, py); else line.lineTo (px, py);

            const float age = (float) i / (float) N;
            if ((i & 1) == 0)
            {
                g.setColour (Col::teal.withAlpha (0.10f + 0.65f * age * age));
                g.fillEllipse (px - 1.3f, py - 1.3f, 2.6f, 2.6f);
            }
        }

        g.setColour (Col::teal.withAlpha (0.10f));
        g.strokePath (line, juce::PathStrokeType (1.0f));
        g.restoreState();
    }
private:
    StageWideProcessor& proc;
};

//==============================================================================
// Phase correlation bar
//==============================================================================
class CorrelationBar : public juce::Component
{
public:
    explicit CorrelationBar (std::atomic<float>& c) : src (c) {}

    void tick()
    {
        const float target = src.load();
        shown += (target - shown) * 0.35f;
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        drawPanel (g, r, 8.0f);

        g.setFont (makeFont (11.0f, true));
        g.setColour (Col::dim);
        g.drawText ("PHASE CORRELATION", r.reduced (12.0f, 0.0f).withTrimmedBottom (6.0f), juce::Justification::centredLeft, false);

        auto bar = juce::Rectangle<float> (r.getX() + 160.0f, r.getY() + 7.0f, r.getWidth() - 160.0f - 74.0f, 10.0f);
        g.setColour (juce::Colour (0xff070a10));
        g.fillRoundedRectangle (bar, 5.0f);

        const float cx = bar.getCentreX();
        const float vx = cx + shown * (bar.getWidth() * 0.5f);
        auto fill = juce::Rectangle<float> (juce::jmin (cx, vx), bar.getY(), std::abs (vx - cx), bar.getHeight());

        const auto col = shown < 0.0f ? Col::red : (shown < 0.35f ? Col::amber : Col::green);
        g.setColour (col.withAlpha (0.25f));
        g.fillRoundedRectangle (fill.expanded (0.0f, 2.0f), 5.0f);
        g.setColour (col);
        g.fillRoundedRectangle (fill, 4.0f);

        g.setColour (Col::dim);
        for (float t : { -1.0f, -0.5f, 0.0f, 0.5f, 1.0f })
            g.fillRect (cx + t * bar.getWidth() * 0.5f - 0.5f, bar.getBottom() + 2.0f, 1.0f, 3.0f);

        g.setFont (makeFont (9.5f));
        g.drawText ("-1", (int) bar.getX() - 4, (int) bar.getBottom() + 5, 16, 10, juce::Justification::centred, false);
        g.drawText ("+1", (int) bar.getRight() - 12, (int) bar.getBottom() + 5, 16, 10, juce::Justification::centred, false);

        g.setColour (juce::Colours::white);
        g.fillRoundedRectangle (vx - 1.5f, bar.getY() - 3.0f, 3.0f, bar.getHeight() + 6.0f, 1.5f);

        g.setFont (makeFont (13.0f, true));
        g.setColour (col);
        g.drawText ((shown >= 0 ? "+" : "") + juce::String (shown, 2),
                    juce::Rectangle<float> (bar.getRight() + 6.0f, r.getY(), 62.0f, r.getHeight() - 6.0f),
                    juce::Justification::centredLeft, false);
    }

private:
    std::atomic<float>& src;
    float shown = 1.0f;
};

//==============================================================================
// Crossover display: draggable marker, plus the resulting stereo-width curve
//==============================================================================
class FreqDisplay : public juce::Component
{
public:
    FreqDisplay (juce::AudioProcessorValueTreeState& s)
        : apvts (s),
          freqParam (*s.getParameter ("bassFreq")),
          widthRaw (s.getRawParameterValue ("width")),
          safeRaw (s.getRawParameterValue ("safeBass")),
          freqRaw (s.getRawParameterValue ("bassFreq"))
    {
        setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        drawPanel (g, r);

        g.setFont (makeFont (11.0f, true));
        g.setColour (Col::dim);
        g.drawText ("STEREO WIDTH BY FREQUENCY", r.reduced (12.0f, 8.0f).removeFromTop (14.0f),
                    juce::Justification::centredLeft, false);

        plot = r.reduced (14.0f, 0.0f).withTrimmedTop (30.0f).withTrimmedBottom (24.0f);

        g.setColour (juce::Colour (0xff05070b));
        g.fillRoundedRectangle (plot.expanded (4.0f), 6.0f);

        // grid
        g.setFont (makeFont (9.5f));
        for (float f : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f })
        {
            const float x = freqToX (f);
            g.setColour (juce::Colours::white.withAlpha (0.06f));
            g.drawLine (x, plot.getY(), x, plot.getBottom(), 1.0f);
            g.setColour (Col::dim);
            g.drawText (f >= 1000.0f ? juce::String (f / 1000.0f, 0) + "k" : juce::String ((int) f),
                        (int) x - 16, (int) plot.getBottom() + 6, 32, 12, juce::Justification::centred, false);
        }

        const float y100 = widthToY (1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.12f));
        const float dash[] = { 3.0f, 3.0f };
        g.drawDashedLine (juce::Line<float> (plot.getX(), y100, plot.getRight(), y100), dash, 2, 1.0f);

        // curve: effective side gain vs frequency (matches the DSP: LR4 split)
        const float fc    = freqRaw->load();
        const float W     = widthRaw->load() * 0.01f;
        const bool  safe  = safeRaw->load() > 0.5f;

        juce::Path curve, fill;
        const int steps = (int) plot.getWidth();
        for (int i = 0; i <= steps; ++i)
        {
            const float x = plot.getX() + (float) i;
            const float f = xToFreq (x);
            const float u = f / fc;
            const float u4 = u * u * u * u;
            const float hp = u4 / (1.0f + u4);
            const float eff = (safe ? 0.0f : 1.0f) * (1.0f - hp) + hp * W;
            const float y = widthToY (eff);
            if (i == 0) { curve.startNewSubPath (x, y); fill.startNewSubPath (x, plot.getBottom()); fill.lineTo (x, y); }
            else        { curve.lineTo (x, y); fill.lineTo (x, y); }
        }
        fill.lineTo (plot.getRight(), plot.getBottom());
        fill.closeSubPath();

        g.saveState();
        g.reduceClipRegion (plot.toNearestInt());

        const float mx = freqToX (fc);
        g.setColour (Col::amber.withAlpha (0.06f));
        g.fillRect (plot.getX(), plot.getY(), mx - plot.getX(), plot.getHeight());

        g.setGradientFill (juce::ColourGradient (Col::teal.withAlpha (0.38f), 0.0f, plot.getY(),
                                                 Col::violet.withAlpha (0.05f), 0.0f, plot.getBottom(), false));
        g.fillPath (fill);
        g.setColour (Col::teal.withAlpha (0.25f));
        g.strokePath (curve, juce::PathStrokeType (4.5f));
        g.setColour (Col::teal);
        g.strokePath (curve, juce::PathStrokeType (1.8f));
        g.restoreState();

        // zone captions
        g.setFont (makeFont (9.5f, true));
        g.setColour (Col::amber.withAlpha (0.8f));
        g.drawText (safe ? "BASS: MONO" : "BASS: UNTOUCHED", (int) plot.getX() + 4, (int) plot.getY() + 3, 90, 12,
                    juce::Justification::centredLeft, false);
        g.setColour (Col::teal.withAlpha (0.8f));
        g.drawText ("WIDENED", (int) plot.getRight() - 64, (int) plot.getY() + 3, 60, 12,
                    juce::Justification::centredRight, false);

        // handle
        g.setColour (Col::amber.withAlpha (hover || dragging ? 0.35f : 0.18f));
        g.fillRect (mx - 4.0f, plot.getY(), 8.0f, plot.getHeight());
        g.setColour (Col::amber);
        g.drawLine (mx, plot.getY(), mx, plot.getBottom(), 1.6f);

        juce::Path tri;
        tri.addTriangle (mx - 5.0f, plot.getBottom() + 0.5f, mx + 5.0f, plot.getBottom() + 0.5f, mx, plot.getBottom() - 7.0f);
        g.fillPath (tri);

        auto tag = juce::Rectangle<float> (54.0f, 16.0f).withCentre ({ mx, plot.getY() + 26.0f });
        tag = tag.withX (juce::jlimit (plot.getX(), plot.getRight() - tag.getWidth(), tag.getX()));
        g.setColour (juce::Colour (0xff0b0f16).withAlpha (0.92f));
        g.fillRoundedRectangle (tag, 5.0f);
        g.setColour (Col::amber);
        g.drawRoundedRectangle (tag, 5.0f, 1.0f);
        g.setFont (makeFont (11.0f, true));
        g.drawText (juce::String (juce::roundToInt (fc)) + " Hz", tag, juce::Justification::centred, false);
    }

    void mouseMove (const juce::MouseEvent& e) override { setHover (isNearHandle (e.position.x)); }
    void mouseExit (const juce::MouseEvent&) override { setHover (false); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        dragging = true;
        freqParam.beginChangeGesture();
        setFromX (e.position.x);
    }
    void mouseDrag (const juce::MouseEvent& e) override { setFromX (e.position.x); }
    void mouseUp (const juce::MouseEvent&) override
    {
        dragging = false;
        freqParam.endChangeGesture();
        repaint();
    }
    void mouseDoubleClick (const juce::MouseEvent&) override
    {
        freqParam.beginChangeGesture();
        freqParam.setValueNotifyingHost (freqParam.getDefaultValue());
        freqParam.endChangeGesture();
    }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override
    {
        const float f = freqRaw->load() * std::pow (1.04f, w.deltaY * 5.0f);
        freqParam.beginChangeGesture();
        freqParam.setValueNotifyingHost (freqParam.convertTo0to1 (f));
        freqParam.endChangeGesture();
    }

private:
    static constexpr float fMin = 20.0f, fMax = 4000.0f;

    float freqToX (float f) const
    {
        const float t = std::log (f / fMin) / std::log (fMax / fMin);
        return plot.getX() + juce::jlimit (0.0f, 1.0f, t) * plot.getWidth();
    }
    float xToFreq (float x) const
    {
        const float t = juce::jlimit (0.0f, 1.0f, (x - plot.getX()) / plot.getWidth());
        return fMin * std::pow (fMax / fMin, t);
    }
    float widthToY (float eff) const
    {
        const float t = juce::jlimit (0.0f, 1.0f, eff / 2.0f);
        return plot.getBottom() - t * plot.getHeight();
    }
    bool isNearHandle (float x) const { return std::abs (x - freqToX (freqRaw->load())) < 12.0f; }
    void setHover (bool h) { if (hover != h) { hover = h; repaint(); } }

    void setFromX (float x)
    {
        const float f = xToFreq (x);
        freqParam.setValueNotifyingHost (freqParam.convertTo0to1 (f));
    }

    juce::AudioProcessorValueTreeState& apvts;
    juce::RangedAudioParameter& freqParam;
    std::atomic<float>* widthRaw;
    std::atomic<float>* safeRaw;
    std::atomic<float>* freqRaw;
    juce::Rectangle<float> plot;
    bool hover = false, dragging = false;
};


//==============================================================================
// Panel-style switch: label on the panel, LED + ON/OFF pill on the right
//==============================================================================
class LedToggle : public juce::Button
{
public:
    LedToggle() : juce::Button ("ledToggle") {}

    void paintButton (juce::Graphics& g, bool highlighted, bool down) override
    {
        auto r = getLocalBounds().toFloat().reduced (1.0f);
        const bool on = getToggleState();
        const auto accent = findColour (juce::TextButton::buttonOnColourId);

        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff222a3a), r.getX(), r.getY(),
                                                 juce::Colour (0xff151b27), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle (r, 8.0f);
        g.setColour (on ? accent.withAlpha (0.45f) : Col::edge);
        g.drawRoundedRectangle (r, 8.0f, 1.0f);

        if (highlighted || down)
        {
            g.setColour (juce::Colours::white.withAlpha (down ? 0.08f : 0.04f));
            g.fillRoundedRectangle (r, 8.0f);
        }

        // label
        g.setFont (makeFont (12.5f, true));
        g.setColour (on ? Col::text : Col::dim);
        g.drawText (getButtonText(), r.withTrimmedLeft (12.0f).withTrimmedRight (72.0f),
                    juce::Justification::centredLeft, false);

        // pill
        auto pill = juce::Rectangle<float> (60.0f, juce::jmin (20.0f, r.getHeight() - 6.0f))
                        .withCentre ({ r.getRight() - 8.0f - 30.0f, r.getCentreY() });
        g.setColour (juce::Colour (0xff080b11));
        g.fillRoundedRectangle (pill, pill.getHeight() * 0.5f);
        g.setColour (on ? accent.withAlpha (0.6f) : Col::edge);
        g.drawRoundedRectangle (pill, pill.getHeight() * 0.5f, 1.0f);

        // LED
        const float d = 9.0f;
        juce::Rectangle<float> led (d, d);
        led.setCentre (pill.getX() + 13.0f, pill.getCentreY());
        if (on)
        {
            g.setColour (accent.withAlpha (0.18f));
            g.fillEllipse (led.expanded (6.0f));
            g.setColour (accent.withAlpha (0.35f));
            g.fillEllipse (led.expanded (3.0f));
            g.setGradientFill (juce::ColourGradient (accent.brighter (0.7f), led.getCentreX(), led.getY(),
                                                     accent, led.getCentreX(), led.getBottom(), false));
            g.fillEllipse (led);
        }
        else
        {
            g.setColour (juce::Colour (0xff1c2330));
            g.fillEllipse (led);
            g.setColour (Col::edge);
            g.drawEllipse (led, 1.0f);
        }

        g.setFont (makeFont (11.0f, true));
        g.setColour (on ? accent : Col::dim);
        g.drawText (on ? "ON" : "OFF", pill.withTrimmedLeft (22.0f).withTrimmedRight (4.0f),
                    juce::Justification::centred, false);
    }
};

//==============================================================================
// Main panel
//==============================================================================
class MainPanel : public juce::Component, private juce::Timer
{
public:
    explicit MainPanel (StageWideProcessor& p)
        : proc (p),
          gonio (p),
          corr (p.correlation),
          freq (p.apvts),
          inMeter (p.inPeakL, p.inPeakR),
          outMeter (p.outPeakL, p.outPeakR)
    {
        setLookAndFeel (&look);

        addAndMakeVisible (gonio);
        addAndMakeVisible (corr);
        addAndMakeVisible (freq);
        addAndMakeVisible (inMeter);
        addAndMakeVisible (outMeter);

        setupKnob (inKnob,   inLabel,   "INPUT",          "inGain",   inAtt,   Col::teal,   0.0);
        setupKnob (outKnob,  outLabel,  "OUTPUT",         "outGain",  outAtt,  Col::teal,   0.0);
        setupKnob (freqKnob, freqLabel, "FREQUENCY",      "bassFreq", freqAtt, Col::amber,  210.0);
        setupKnob (surKnob,  surLabel,  "SURROUND",       "surround", surAtt,  Col::violet, 30.0);
        setupKnob (widKnob,  widLabel,  "WIDTH",          "width",    widAtt,  Col::teal,   130.0);
        setupKnob (diaKnob,  diaLabel,  "DIALOGUE SPACE", "dialogue", diaAtt,  Col::amber,  0.0);

        setupButton (safeBtn,  "BASS PROTECTION", "safeBass",  safeAtt,  Col::led);
        setupButton (headBtn,  "HEADPHONES",      "headphone", headAtt,  Col::led);
        setupButton (monoBtn,  "MONO CHECK",      "monoCheck", monoAtt,  Col::amber);
        setupButton (bypBtn,   "BYPASS",          "bypass",    bypAtt,   Col::red);

        startTimerHz (30);
    }

    ~MainPanel() override
    {
        stopTimer();
        setLookAndFeel (nullptr);
    }

    void paint (juce::Graphics& g) override
    {
        auto full = getLocalBounds().toFloat();

        g.setGradientFill (juce::ColourGradient (Col::bg1, 0.0f, 0.0f, Col::bg0, 0.0f, full.getBottom(), false));
        g.fillAll();

        // header
        auto head = full.removeFromTop (52.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1d2535), 0.0f, 0.0f,
                                                 juce::Colour (0xff10151f), 0.0f, head.getBottom(), false));
        g.fillRect (head);
        g.setGradientFill (juce::ColourGradient (Col::teal, 0.0f, 0.0f, Col::violet, head.getWidth(), 0.0f, false));
        g.fillRect (0.0f, head.getBottom() - 2.0f, head.getWidth(), 2.0f);

        // logo mark
        const float lx = 20.0f, ly = 15.0f;
        for (int i = 0; i < 3; ++i)
        {
            const float h = 10.0f + (float) i * 6.0f;
            g.setColour (i == 1 ? Col::teal : Col::teal.withAlpha (0.55f));
            g.fillRoundedRectangle (lx + (float) i * 8.0f, ly + 11.0f - h * 0.5f + 6.0f - 6.0f, 4.0f, h, 2.0f);
        }

        const auto titleFont = makeFont (24.0f, true);
        juce::GlyphArrangement ga1, ga2;
        ga1.addLineOfText (titleFont, "STAGE", 0.0f, 0.0f);
        ga2.addLineOfText (titleFont, "WIDE", 0.0f, 0.0f);
        const float w1 = ga1.getBoundingBox (0, -1, true).getWidth() + 3.0f;
        const float w2 = ga2.getBoundingBox (0, -1, true).getWidth() + 3.0f;

        g.setColour (Col::text);
        g.setFont (titleFont);
        g.drawText ("STAGE", juce::Rectangle<float> (54.0f, 8.0f, w1, 30.0f), juce::Justification::centredLeft, false);
        g.setColour (Col::teal);
        g.drawText ("WIDE", juce::Rectangle<float> (54.0f + w1, 8.0f, w2, 30.0f), juce::Justification::centredLeft, false);
        g.setColour (Col::dim);
        g.setFont (makeFont (11.0f));
        g.drawText ("BASS-SAFE STEREO ENHANCER FOR MUSIC BEDS", (int) (54.0f + w1 + w2 + 26.0f), 8, 400, 30,
                    juce::Justification::centredLeft, false);

        // side panels
        drawPanel (g, { 12.0f, 60.0f, 116.0f, 428.0f });
        drawPanel (g, { 652.0f, 60.0f, 116.0f, 428.0f });

        // knob panel
        drawPanel (g, { 140.0f, 358.0f, 500.0f, 130.0f });

        // highlight behind the WIDTH knob
        auto wcell = juce::Rectangle<float> (372.0f, 360.0f, 152.0f, 124.0f);
        g.setGradientFill (juce::ColourGradient (Col::teal.withAlpha (0.10f), wcell.getCentreX(), wcell.getCentreY(),
                                                 Col::teal.withAlpha (0.0f), wcell.getX(), wcell.getY(), true));
        g.fillRoundedRectangle (wcell, 10.0f);
    }

    void resized() override
    {
        // left / right columns
        inLabel.setBounds (12, 66, 116, 16);
        inKnob.setBounds (16, 82, 108, 104);
        inMeter.setBounds (16, 194, 108, 286);

        outLabel.setBounds (652, 66, 116, 16);
        outKnob.setBounds (656, 82, 108, 104);
        outMeter.setBounds (656, 194, 108, 286);

        // centre
        gonio.setBounds (140, 60, 252, 252);
        freq.setBounds (402, 60, 238, 156);
        safeBtn.setBounds (402, 223, 238, 27);
        headBtn.setBounds (402, 253, 238, 27);
        monoBtn.setBounds (402, 283, 238, 27);
        corr.setBounds (140, 320, 500, 32);

        // knobs (frequency | surround | WIDTH | dialogue)
        layoutKnob (freqLabel, freqKnob, 140, 116, 84);
        layoutKnob (surLabel,  surKnob,  256, 116, 84);
        layoutKnob (widLabel,  widKnob,  372, 152, 84);
        layoutKnob (diaLabel,  diaKnob,  524, 116, 84);

        bypBtn.setBounds (656, 12, 100, 28);
    }

private:
    void layoutKnob (juce::Label& label, juce::Slider& knob, int x, int w, int knobH)
    {
        label.setBounds (x, 362, w, 16);
        knob.setBounds (x, 378, w, knobH + 22);
    }

    void setupKnob (juce::Slider& s, juce::Label& l, const juce::String& title, const juce::String& id,
                    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>& att,
                    juce::Colour accent, double defaultValue)
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 84, 20);
        s.setRotaryParameters (juce::MathConstants<float>::pi * 1.2f, juce::MathConstants<float>::pi * 2.8f, true);
        s.setColour (juce::Slider::rotarySliderFillColourId, accent);
        s.setColour (juce::Slider::textBoxTextColourId, Col::text);
        s.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        s.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colour (0xff0b0f16));
        s.setColour (juce::Slider::textBoxHighlightColourId, Col::teal.withAlpha (0.35f));
        s.setDoubleClickReturnValue (true, defaultValue);
        addAndMakeVisible (s);

        l.setText (title, juce::dontSendNotification);
        l.setJustificationType (juce::Justification::centred);
        l.setColour (juce::Label::textColourId, Col::dim);
        l.setInterceptsMouseClicks (false, false);
        addAndMakeVisible (l);

        att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, s);
    }

    void setupButton (juce::Button& b, const juce::String& text, const juce::String& id,
                      std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>& att,
                      juce::Colour accent)
    {
        b.setButtonText (text);
        b.setClickingTogglesState (true);
        b.setColour (juce::TextButton::buttonOnColourId, accent);
        b.setColour (juce::TextButton::textColourOnId, juce::Colour (0xff0a0e15));
        b.setColour (juce::TextButton::textColourOffId, Col::dim);
        addAndMakeVisible (b);
        att = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, id, b);
    }

    void timerCallback() override
    {
        inMeter.tick();
        outMeter.tick();
        corr.tick();
        gonio.repaint();
        freq.repaint();

    }

    StageWideProcessor& proc;
    StageLook look;

    Goniometer gonio;
    CorrelationBar corr;
    FreqDisplay freq;
    MeterPair inMeter, outMeter;

    juce::Slider inKnob, outKnob, freqKnob, surKnob, widKnob, diaKnob;
    juce::Label  inLabel, outLabel, freqLabel, surLabel, widLabel, diaLabel;
    LedToggle safeBtn, headBtn, monoBtn;
    juce::TextButton bypBtn;

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> inAtt, outAtt, freqAtt, surAtt, widAtt, diaAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> safeAtt, headAtt, monoAtt, bypAtt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainPanel)
};

//==============================================================================
StageWideEditor::StageWideEditor (StageWideProcessor& p)
    : AudioProcessorEditor (&p), panel (std::make_unique<MainPanel> (p))
{
    addAndMakeVisible (*panel);

    setResizable (true, true);
    setResizeLimits (baseWidth * 3 / 4, baseHeight * 3 / 4, baseWidth * 2, baseHeight * 2);
    getConstrainer()->setFixedAspectRatio ((double) baseWidth / (double) baseHeight);
    setSize (baseWidth, baseHeight);
}

StageWideEditor::~StageWideEditor() = default;

void StageWideEditor::paint (juce::Graphics& g)
{
    g.fillAll (Col::bg0);
}

void StageWideEditor::resized()
{
    panel->setBounds (0, 0, baseWidth, baseHeight);
    panel->setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) baseWidth));
}
