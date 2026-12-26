#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "../CustomLookAndFeel.h"
#include "../Controls/ControlInfo.h"
#include "../../PluginProcessor.h"
#include "../../DSP/ExciterModel.h"
#include "../../DSP/ResonatorModel.h"
#include "../../DSP/BodyModel.h"
#include "../../DSP/PickupModel.h"
#include "../../DSP/FX/PreampDrive.h"
#include "../../DSP/FX/ChorusTremolo.h"
#include "../../DSP/FX/PlateReverb.h"
#include <functional>
#include <vector>

namespace ModelKeys
{
    /** A picture above the knobs of a section, worked out by the section's own sound engine.
        Its handle turns two of the knobs at once: drag anywhere in the picture. */
    class PanelGraph : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
    {
    public:
        struct Axis
        {
            juce::String id, name;
            bool reversed = false; // the parameter gets smaller to the right, or upwards
        };

        PanelGraph(PluginProcessor& p, juce::Colour colour, juce::String titleText, juce::StringArray ids)
            : processor(p), accent(colour), title(std::move(titleText)), watched(std::move(ids))
        {
            for (const auto& id : watched)
                raw.push_back(processor.getAPVTS().getRawParameterValue(id));
            setMouseCursor(juce::MouseCursor::UpDownLeftRightResizeCursor);
            setRepaintsOnMouseActivity(true);
            startTimerHz(24);
        }

        /** What the handle turns. */
        void setAxes(Axis horizontal, Axis vertical)
        {
            if (horizontal.id == axisX.id && vertical.id == axisY.id && horizontal.name == axisX.name)
                return;
            axisX = std::move(horizontal);
            axisY = std::move(vertical);
            const auto attach = [this](const Axis& a) -> std::unique_ptr<juce::ParameterAttachment>
            {
                auto* param = processor.getAPVTS().getParameter(a.id);
                return param == nullptr ? nullptr : std::make_unique<juce::ParameterAttachment>(*param, [this](float) { repaint(); }, &processor.getUndoManager());
            };
            attachX = attach(axisX);
            attachY = attach(axisY);
            setTooltip("Drag sideways for " + axisX.name.toLowerCase() + ", up and down for " + axisY.name.toLowerCase()
                       + ". Shift: finely. Double-click: back to the default");
            repaint();
        }

        void paint(juce::Graphics& g) override
        {
            const auto area = getLocalBounds().toFloat();
            g.setColour(CustomLookAndFeel::bgDark);
            g.fillRoundedRectangle(area, 4.0f);
            {
                juce::Graphics::ScopedSaveState clip(g);
                g.reduceClipRegion(getLocalBounds().reduced(1));
                draw(g, plot());
            }
            const bool lit = isMouseOverOrDragging();
            g.setColour(lit ? accent.withAlpha(0.6f) : CustomLookAndFeel::borderSubtle);
            g.drawRoundedRectangle(area.reduced(0.5f), 4.0f, 1.0f);

            if (attachX != nullptr && attachY != nullptr)
            {
                const auto h = handle();
                g.setColour(accent.withAlpha(lit ? 0.35f : 0.18f));
                g.fillEllipse(h.x - 9.0f, h.y - 9.0f, 18.0f, 18.0f);
                g.setColour(CustomLookAndFeel::bgDark);
                g.fillEllipse(h.x - 5.0f, h.y - 5.0f, 10.0f, 10.0f);
                g.setColour(lit ? juce::Colours::white : accent.brighter(0.3f));
                g.fillEllipse(h.x - 3.5f, h.y - 3.5f, 7.0f, 7.0f);
            }

            g.setFont(juce::FontOptions(10.0f));
            const auto text = lit && attachX != nullptr ? axisX.name + " " + valueText(axisX) + "   " + axisY.name + " " + valueText(axisY) : title;
            g.setColour(lit ? CustomLookAndFeel::textBright : CustomLookAndFeel::textDimmed);
            g.drawFittedText(text, getLocalBounds().reduced(6, 2).removeFromTop(13), juce::Justification::centredLeft, 1, 0.7f);
        }

        void mouseDown(const juce::MouseEvent& e) override
        {
            if (attachX == nullptr || attachY == nullptr || e.mods.isPopupMenu()) return;
            dragging = true;
            last = e.position;
            atX = norm(axisX);
            atY = norm(axisY);
            attachX->beginGesture();
            attachY->beginGesture();
        }

        void mouseDrag(const juce::MouseEvent& e) override
        {
            if (!dragging) return;
            const auto area = plot();
            const float speed = e.mods.isShiftDown() ? 0.15f : 1.0f;
            const auto move = [this, speed](const Axis& a, juce::ParameterAttachment& attachment, float& at, float pixels, float length)
            {
                at = juce::jlimit(0.0f, 1.0f, at + (a.reversed ? -1.0f : 1.0f) * speed * pixels / juce::jmax(1.0f, length));
                attachment.setValueAsPartOfGesture(processor.getAPVTS().getParameterRange(a.id).convertFrom0to1(at));
            };
            move(axisX, *attachX, atX, e.position.x - last.x, area.getWidth());
            move(axisY, *attachY, atY, last.y - e.position.y, area.getHeight());
            last = e.position;
            repaint();
        }

        void mouseUp(const juce::MouseEvent&) override
        {
            if (!dragging) return;
            dragging = false;
            attachX->endGesture();
            attachY->endGesture();
        }

        void mouseDoubleClick(const juce::MouseEvent&) override
        {
            for (const auto& [axis, attachment] : { std::pair(&axisX, attachX.get()), std::pair(&axisY, attachY.get()) })
                if (attachment != nullptr)
                    if (auto* param = processor.getAPVTS().getParameter(axis->id))
                        attachment->setValueAsCompleteGesture(param->convertFrom0to1(param->getDefaultValue()));
        }

    protected:
        virtual void compute() = 0;
        virtual void draw(juce::Graphics&, juce::Rectangle<float>) = 0;

        juce::Rectangle<float> plot() const { return getLocalBounds().toFloat().reduced(8.0f, 6.0f).withTrimmedTop(9.0f); }
        float value(const char* id) const { return processor.getAPVTS().getRawParameterValue(id)->load(); }
        juce::String valueText(const Axis& a) const { return ControlInfo::text(value(a.id.toRawUTF8()), ControlInfo::unitOf(a.id, effect())); }
        virtual ControlInfo::Effect effect() const { return ControlInfo::Effect::Other; }

        /** Where the handle sits, on the part of the curve it changes. 0 to 1, from the bottom left. */
        virtual juce::Point<float> anchor() const = 0;

        juce::Point<float> handle() const
        {
            const auto area = plot(), inside = getLocalBounds().toFloat().reduced(8.0f);
            const auto p = anchor();
            return { juce::jlimit(inside.getX(), inside.getRight(), area.getX() + area.getWidth() * p.x),
                     juce::jlimit(inside.getY(), inside.getBottom(), area.getBottom() - area.getHeight() * p.y) };
        }
        static juce::Point<float> onCurve(const std::vector<float>& curve, float x)
        {
            if (curve.empty()) return { x, 0.0f };
            const auto last = static_cast<float>(curve.size() - 1);
            return { x, curve[static_cast<size_t>(juce::jlimit(0.0f, last, std::round(x * last)))] };
        }
        static juce::Point<float> peakOf(const std::vector<float>& curve)
        {
            if (curve.size() < 2) return {};
            const auto at = std::max_element(curve.begin(), curve.end()) - curve.begin();
            return { static_cast<float>(at) / static_cast<float>(curve.size() - 1), curve[static_cast<size_t>(at)] };
        }
        /** Where the curve comes down to `level`. */
        static juce::Point<float> fallsTo(const std::vector<float>& curve, float level)
        {
            for (size_t i = 1; i < curve.size(); ++i)
                if (curve[i] < level) return { static_cast<float>(i) / static_cast<float>(curve.size() - 1), std::max(0.0f, curve[i]) };
            return { 1.0f, level };
        }
        float norm(const Axis& a) const
        {
            const auto* param = processor.getAPVTS().getParameter(a.id);
            return param != nullptr ? param->getValue() : 0.0f;
        }

        /** Strokes values (0 at the bottom, 1 at the top) and shades what is below or between them and `base`. */
        void drawCurve(juce::Graphics& g, juce::Rectangle<float> area, const std::vector<float>& values, juce::Colour colour, float base = 0.0f, float thickness = 1.6f) const
        {
            if (values.size() < 2) return;
            juce::Path line;
            const auto at = [&](size_t i) { return juce::Point<float>(area.getX() + area.getWidth() * static_cast<float>(i) / static_cast<float>(values.size() - 1),
                                                                      area.getBottom() - area.getHeight() * juce::jlimit(-0.05f, 1.05f, values[i])); };
            line.startNewSubPath(at(0));
            for (size_t i = 1; i < values.size(); ++i)
                line.lineTo(at(i));
            if (base >= 0.0f)
            {
                auto fill = line;
                const float y = area.getBottom() - area.getHeight() * base;
                fill.lineTo(area.getRight(), y);
                fill.lineTo(area.getX(), y);
                fill.closeSubPath();
                g.setColour(colour.withAlpha(0.14f));
                g.fillPath(fill);
            }
            g.setColour(colour);
            g.strokePath(line, juce::PathStrokeType(thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        static void note(juce::Graphics& g, juce::Rectangle<float> area, const juce::String& t, juce::Justification j)
        {
            g.setFont(juce::FontOptions(9.0f));
            g.setColour(CustomLookAndFeel::textDimmed.withAlpha(0.8f));
            g.drawText(t, area, j);
        }

        /** Level in dB from 40 Hz to 16 kHz of something that changes little signals in proportion. */
        static std::vector<float> response(const std::function<float(float)>& process, const std::function<void()>& reset, double fs)
        {
            constexpr int order = 13, size = 1 << order, points = 120;
            std::vector<float> data(static_cast<size_t>(size) * 2, 0.0f);
            constexpr float push = 0.001f;
            reset();
            for (int i = 0; i < size; ++i) data[static_cast<size_t>(i)] = -process(0.0f);
            reset();
            for (int i = 0; i < size; ++i) data[static_cast<size_t>(i)] += process(i == 0 ? push : 0.0f);
            juce::dsp::FFT fft(order);
            fft.performFrequencyOnlyForwardTransform(data.data());
            std::vector<float> result;
            for (int i = 0; i < points; ++i)
            {
                const double freq = 40.0 * std::pow(400.0, i / static_cast<double>(points - 1));
                const double bin = freq * size / fs;
                const auto lower = static_cast<size_t>(bin);
                const auto part = static_cast<float>(bin - static_cast<double>(lower));
                const float level = (data[lower] * (1.0f - part) + data[lower + 1] * part) / push;
                result.push_back(juce::Decibels::gainToDecibels(level, -100.0f));
            }
            return result;
        }

        static void frequencyGrid(juce::Graphics& g, juce::Rectangle<float> area)
        {
            for (const auto& [freq, text] : { std::pair(100.0, "100"), std::pair(1000.0, "1k"), std::pair(10000.0, "10k") })
            {
                const float x = area.getX() + area.getWidth() * static_cast<float>(std::log(freq / 40.0) / std::log(400.0));
                g.setColour(juce::Colours::white.withAlpha(0.06f));
                g.drawVerticalLine(juce::roundToInt(x), area.getY(), area.getBottom());
                note(g, { x + 2.0f, area.getBottom() - 10.0f, 30.0f, 10.0f }, text, juce::Justification::centredLeft);
            }
        }

        PluginProcessor& processor;
        const juce::Colour accent;
        juce::String title;

    private:
        void timerCallback() override
        {
            if (!isShowing()) return;
            std::vector<float> now;
            for (const auto* r : raw)
                now.push_back(r->load());
            now.push_back(static_cast<float>(processor.getTempo()));
            if (now != seen)
            {
                seen = std::move(now);
                compute();
                repaint();
            }
        }

        juce::StringArray watched;
        std::vector<std::atomic<float>*> raw;
        std::vector<float> seen;
        Axis axisX, axisY;
        std::unique_ptr<juce::ParameterAttachment> attachX, attachY;
        juce::Point<float> last;
        float atX = 0.0f, atY = 0.0f;
        bool dragging = false;
    };

    /** The force of the stroke, the pick, the bow or the grains on the string, for a C4 played firmly. */
    class ExciterGraph : public PanelGraph
    {
    public:
        explicit ExciterGraph(PluginProcessor& p)
            : PanelGraph(p, CustomLookAndFeel::accentAmber, "Force on the string",
                         { "exciterType", "hardness", "contactPos", "stiffness", "strikeClick", "bowSpeed", "bowForce", "rosinGrit", "particleDensity", "particleScatter" }) {}

    private:
        juce::Point<float> anchor() const override
        {
            if (static_cast<ExciterType>(static_cast<int>(value("exciterType"))) == ExciterType::Noise)
                return { juce::jlimit(0.05f, 1.0f, value("particleScatter") / 150.0f), 0.5f + 0.4f * value("particleDensity") };
            return peakOf(curve);
        }

        void compute() override
        {
            const auto type = static_cast<ExciterType>(static_cast<int>(value("exciterType")));
            if (type == ExciterType::Bow) setAxes({ "bowSpeed", "Speed" }, { "bowForce", "Force" });
            else if (type == ExciterType::Noise) setAxes({ "particleScatter", "Scatter" }, { "particleDensity", "Density" });
            else if (type == ExciterType::Pluck) setAxes({ "stiffness", "Snap", true }, { "hardness", "Hardness" });
            else setAxes({ "strikeClick", "Click" }, { "hardness", "Hardness" });

            constexpr double fs = 48000.0;
            constexpr float c4 = 261.63f;
            ExciterModel model;
            model.prepare(fs);
            model.trigger(c4, 0.8f, type, value("hardness"), value("contactPos"), value("stiffness"), value("bowSpeed"), value("bowForce"),
                          value("strikeClick"), value("rosinGrit"), value("particleDensity"), value("particleScatter"));
            std::vector<float> force;
            force.push_back(0.0f);
            const bool bow = type == ExciterType::Bow, grains = type == ExciterType::Noise;
            if (bow) // three swings of the string, once the bow is moving
                for (int i = 0; i < 4800; ++i) model.processSample();
            const int length = bow ? 550 : (grains ? 7200 : 200);
            for (int i = 0; i < length; ++i) force.push_back(model.processSample());
            if (!bow && !grains) // as long as the stroke is, and a little after
            {
                size_t last = 0;
                float peak = 0.0f;
                for (const float f : force) peak = std::max(peak, std::abs(f));
                for (size_t i = 0; i < force.size(); ++i)
                    if (std::abs(force[i]) > 0.02f * peak) last = i;
                force.resize(std::min(force.size(), last + last / 5 + 4));
            }
            bipolar = bow || grains;
            span = bow ? juce::String("11 ms") : (grains ? juce::String("150 ms") : juce::String(static_cast<double>(force.size()) / 48.0, 1) + " ms");
            const float scale = bow ? 0.03f : (grains ? 0.45f : (type == ExciterType::Pluck ? 2.0f : 1.0f));
            curve.clear();
            const size_t step = grains ? 12 : 1;
            for (size_t i = 0; i < force.size(); i += step)
            {
                float peak = 0.0f;
                for (size_t j = i; j < std::min(i + step, force.size()); ++j)
                    if (std::abs(force[j]) > std::abs(peak)) peak = force[j];
                const float level = std::tanh(1.3f * peak / scale) / 1.1f; // never leaves the picture
                curve.push_back(bipolar ? 0.5f + 0.5f * level : 0.06f + 0.9f * level);
            }
        }

        void draw(juce::Graphics& g, juce::Rectangle<float> area) override
        {
            drawCurve(g, area, curve, accent, bipolar ? 0.5f : 0.06f);
            note(g, area, span, juce::Justification::topRight);
        }

        std::vector<float> curve;
        bool bipolar = false;
        juce::String span;
    };

    /** What both resonator pictures are drawn from: the partials of a C4 with the current settings. */
    struct ResonatorPicture
    {
        static ResonatorModel build(const std::function<float(const char*)>& value)
        {
            ResonatorModel model;
            model.prepare(sampleRate);
            model.setExtras({ static_cast<ResonatorType>(static_cast<int>(value("morphTo"))), value("morph"),
                              static_cast<ResonatorModel::Preparation>(static_cast<int>(value("prepObject"))), value("prepAmount"), value("prepPos") });
            model.configure(261.63f, static_cast<ResonatorType>(static_cast<int>(value("resonatorType"))), value("decayTime"), value("brightness"), value("inharmonicity"),
                            value("contactPos"), value("pickupPos"), 0.8f, 0.0f, 60.0f, value("beatingBloom"), value("materialBalance"));
            return model;
        }
        static float strength(const ResonatorModel::Mode& m) { return std::abs(m.excCoupling * m.pickupCoupling * m.inputGain); }
        static juce::StringArray ids()
        {
            return { "resonatorType", "decayTime", "brightness", "inharmonicity", "contactPos", "pickupPos", "beatingBloom", "materialBalance", "damperRelease",
                     "morph", "morphTo", "prepObject", "prepAmount", "prepPos" };
        }
        static constexpr double sampleRate = 48000.0;
    };

    /** The partials: how high, how strong and (the brighter the line) how long they ring. */
    class PartialsGraph : public PanelGraph
    {
    public:
        explicit PartialsGraph(PluginProcessor& p) : PanelGraph(p, CustomLookAndFeel::accentCyan, "Partials of a C4", ResonatorPicture::ids()) {}

    private:
        struct Line { float x, height, ring; };

        juce::Point<float> anchor() const override { return lines.empty() ? juce::Point<float>() : juce::Point<float>(lines.back().x, lines.back().height); }

        void compute() override
        {
            const auto type = static_cast<ResonatorType>(static_cast<int>(value("resonatorType")));
            if (type == ResonatorType::String || type == ResonatorType::Plate) setAxes({ "inharmonicity", "Inharmonic" }, { "brightness", "Brightness" });
            else if (type == ResonatorType::Membrane) setAxes({ "damperRelease", "Muffle" }, { "brightness", "Tension" });
            else setAxes({ "materialBalance", "Material" }, { "brightness", "Brightness" });

            const auto model = ResonatorPicture::build([this](const char* id) { return value(id); });
            float loudest = 1.0e-9f;
            for (const auto& m : model.getModes())
                if (m.active) loudest = std::max(loudest, ResonatorPicture::strength(m));
            lines.clear();
            for (const auto& m : model.getModes())
            {
                if (!m.active) continue;
                const float db = juce::Decibels::gainToDecibels(ResonatorPicture::strength(m) / loudest, -100.0f);
                const float seconds = -6.9f / static_cast<float>(ResonatorPicture::sampleRate * std::log(std::min(0.9999999, static_cast<double>(m.openR))));
                lines.push_back({ static_cast<float>(std::log(m.baseFreq / 40.0f) / std::log(400.0)), juce::jlimit(0.03f, 1.0f, 1.0f + db / 54.0f),
                                  juce::jlimit(0.25f, 1.0f, 0.3f + 0.35f * std::log10(1.0f + 20.0f * seconds)) });
            }
        }

        void draw(juce::Graphics& g, juce::Rectangle<float> area) override
        {
            for (const auto& l : lines)
            {
                g.setColour(accent.withAlpha(l.ring));
                g.fillRoundedRectangle(area.getX() + area.getWidth() * l.x - 1.2f, area.getBottom() - area.getHeight() * l.height, 2.4f, area.getHeight() * l.height, 1.0f);
            }
            frequencyGrid(g, area);
        }

        std::vector<Line> lines;
    };

    /** How a held note dies away, and (dashed) what is left of it once the key is let go. */
    class DecayGraph : public PanelGraph
    {
    public:
        explicit DecayGraph(PluginProcessor& p) : PanelGraph(p, CustomLookAndFeel::accentCyan, "How long it rings", ResonatorPicture::ids())
        {
            setAxes({ "decayTime", "Decay" }, { "damperRelease", "Damper" });
        }

    private:
        static double timeAt(double x) { return 0.05 + 11.95 * std::pow(x, 2.5); } // the scale of the Decay knob

        juce::Point<float> anchor() const override { return fallsTo(open, 0.12f); }

        void compute() override
        {
            const auto model = ResonatorPicture::build([this](const char* id) { return value(id); });
            const double damper = juce::jlimit(0.05, 1.0, static_cast<double>(value("damperRelease")));
            const auto level = [&](double seconds, bool damped)
            {
                double power = 0.0;
                for (size_t i = 0; i < model.getModes().size(); ++i)
                {
                    const auto& m = model.getModes()[i];
                    if (!m.active) continue;
                    // as in ResonatorModel::applyDamper
                    const double faster = damped ? 1.0 / juce::jlimit(0.02, 1.0, damper / (1.0 + 0.5 * static_cast<double>(i))) : 1.0;
                    power += std::pow(static_cast<double>(ResonatorPicture::strength(m)), 2.0) * std::exp(2.0 * std::log(static_cast<double>(m.openR)) * faster * seconds * ResonatorPicture::sampleRate);
                }
                return 10.0 * std::log10(power + 1.0e-20);
            };
            const double start = level(0.0, false);
            open.clear();
            closed.clear();
            for (int i = 0; i <= 80; ++i)
            {
                open.push_back(static_cast<float>(1.0 + (level(timeAt(i / 80.0), false) - start) / 60.0));
                closed.push_back(static_cast<float>(1.0 + (level(timeAt(i / 80.0), true) - start) / 60.0));
            }
        }

        void draw(juce::Graphics& g, juce::Rectangle<float> area) override
        {
            for (const double t : { 0.2, 1.0, 3.0, 8.0 })
            {
                const float x = area.getX() + area.getWidth() * static_cast<float>(std::pow((t - 0.05) / 11.95, 0.4));
                g.setColour(juce::Colours::white.withAlpha(0.06f));
                g.drawVerticalLine(juce::roundToInt(x), area.getY(), area.getBottom());
                note(g, { x + 2.0f, area.getBottom() - 10.0f, 30.0f, 10.0f }, juce::String(t, t < 1.0 ? 1 : 0) + " s", juce::Justification::centredLeft);
            }
            drawCurve(g, area, closed, accent.withAlpha(0.45f), -1.0f, 1.2f);
            drawCurve(g, area, open, accent);
        }

        std::vector<float> open, closed;
    };

    /** A drum's pitch after the stroke. */
    class PitchFallGraph : public PanelGraph
    {
    public:
        explicit PitchFallGraph(PluginProcessor& p) : PanelGraph(p, CustomLookAndFeel::accentCyan, "Pitch after the stroke", { "pitchDropAmount", "pitchDropDecay" })
        {
            setAxes({ "pitchDropDecay", "Time" }, { "pitchDropAmount", "Bend" });
        }

    private:
        juce::Point<float> anchor() const override { return onCurve(curve, juce::jlimit(0.0f, 1.0f, value("pitchDropDecay") / 600.0f)); }

        void compute() override
        {
            curve.clear();
            const double tau = value("pitchDropDecay") * 0.001;
            for (int i = 0; i <= 80; ++i)
                curve.push_back(static_cast<float>(value("pitchDropAmount") / 24.0 * std::exp(-0.6 * i / 80.0 / tau)));
        }
        void draw(juce::Graphics& g, juce::Rectangle<float> area) override
        {
            drawCurve(g, area, curve, accent);
            note(g, area, "0.6 s", juce::Justification::topRight);
        }
        std::vector<float> curve;
    };

    class BodyGraph : public PanelGraph
    {
    public:
        explicit BodyGraph(PluginProcessor& p) : PanelGraph(p, CustomLookAndFeel::accentAmber, "What the body adds", { "bodyType", "bodySize", "bodyResonance", "bodyMix" })
        {
            setAxes({ "bodySize", "Size", true }, { "bodyResonance", "Resonance" });
        }

    private:
        juce::Point<float> anchor() const override { return peakOf(curve); }

        void compute() override
        {
            BodyModel model;
            model.prepare(48000.0);
            model.configure(static_cast<BodyType>(static_cast<int>(value("bodyType"))), value("bodySize"), value("bodyResonance"), value("bodyMix"));
            curve = response([&](float x) { return model.processSample(x); }, [&] { model.reset(); }, 48000.0);
            // The diffusers leave narrow ripples: show the shape the ear follows
            auto smooth = curve;
            for (int i = 0; i < static_cast<int>(curve.size()); ++i)
            {
                float sum = 0.0f, count = 0.0f;
                for (int j = std::max(0, i - 3); j <= std::min(static_cast<int>(curve.size()) - 1, i + 3); ++j, ++count)
                    sum += curve[static_cast<size_t>(j)];
                smooth[static_cast<size_t>(i)] = 0.5f + sum / count / 28.0f; // -14 to +14 dB
            }
            curve = std::move(smooth);
        }
        void draw(juce::Graphics& g, juce::Rectangle<float> area) override
        {
            frequencyGrid(g, area);
            if (const auto name = processor.getBodyRecordingName(); name.isNotEmpty())
                note(g, area, "Your recording: " + name, juce::Justification::centred);
            else
                drawCurve(g, area, curve, accent, 0.5f);
        }
        std::vector<float> curve;
    };

    class PickupGraph : public PanelGraph
    {
    public:
        explicit PickupGraph(PluginProcessor& p) : PanelGraph(p, CustomLookAndFeel::accentOrange, "What the pickup hears", { "pickupType", "pickupDrive", "pickupTone" })
        {
            setAxes({ "pickupTone", "Tone" }, { "pickupDrive", "Drive" });
        }

    private:
        juce::Point<float> anchor() const override { return onCurve(curve, 0.55f + 0.4f * value("pickupTone")); }

        void compute() override
        {
            PickupModel model;
            model.prepare(48000.0);
            model.configure(static_cast<PickupType>(static_cast<int>(value("pickupType"))), value("pickupDrive"), value("pickupTone"));
            curve = response([&](float x) { return model.processSample(x); }, [&] { model.reset(); }, 48000.0);
            const float loudest = *std::max_element(curve.begin(), curve.end());
            for (auto& v : curve) v = 0.85f + (v - loudest) / 36.0f;
        }
        void draw(juce::Graphics& g, juce::Rectangle<float> area) override
        {
            frequencyGrid(g, area);
            drawCurve(g, area, curve, accent);
        }
        std::vector<float> curve;
    };

    /** A plain wave before (grey) and after the preamp. */
    class PreampGraph : public PanelGraph
    {
    public:
        explicit PreampGraph(PluginProcessor& p) : PanelGraph(p, CustomLookAndFeel::accentAmber, "A wave through it", { "preampMode", "preampDrive", "preampTone", "preampLevel" })
        {
            setAxes({ "preampTone", "Tone" }, { "preampDrive", "Drive" });
        }

    private:
        juce::Point<float> anchor() const override { return peakOf(after); }

        void compute() override
        {
            PreampDrive model;
            model.prepare(48000.0);
            model.reset();
            model.configure(static_cast<PreampType>(static_cast<int>(value("preampMode"))), value("preampDrive"), value("preampTone"), value("preampLevel"));
            before.clear();
            after.clear();
            constexpr int period = 160, warm = period * 30;
            for (int i = 0; i < warm + 2 * period; ++i)
            {
                const float in = 0.5f * std::sin(juce::MathConstants<float>::twoPi * static_cast<float>(i) / static_cast<float>(period));
                float l = in, r = in;
                model.process(l, r);
                if (i < warm) continue;
                before.push_back(0.5f + 0.36f * in);
                after.push_back(0.5f + 0.5f * std::tanh(0.72f * l) / 0.9f);
            }
        }
        void draw(juce::Graphics& g, juce::Rectangle<float> area) override
        {
            drawCurve(g, area, before, CustomLookAndFeel::textDimmed.withAlpha(0.5f), -1.0f, 1.0f);
            drawCurve(g, area, after, accent, 0.5f);
        }
        std::vector<float> before, after;
    };

    /** The sweep of the modulation effects over two seconds, or the echoes of a click. */
    class ModulationGraph : public PanelGraph
    {
    public:
        explicit ModulationGraph(PluginProcessor& p)
            : PanelGraph(p, CustomLookAndFeel::accentCyan, "Two seconds of it",
                         { "chorusTremoloMode", "chorusRate", "chorusDepth", "chorusMix", "delaySync", "modShape", "modChance", "flutterDepth", "flutterRate" })
        {
        }

    private:
        ModulationType mode() const { return static_cast<ModulationType>(static_cast<int>(value("chorusTremoloMode"))); }
        bool echoes() const { return mode() == ModulationType::Delay; }
        ControlInfo::Effect effect() const override
        {
            return echoes() ? ControlInfo::Effect::Delay : (mode() == ModulationType::WowFlutter ? ControlInfo::Effect::WowFlutter : ControlInfo::Effect::Other);
        }

        juce::Point<float> anchor() const override
        {
            if (echoes()) return { delay / span, 0.5f + 0.4f * std::sqrt(value("chorusMix")) }; // the first echo
            const float turns = mode() == ModulationType::WowFlutter ? ChorusTremolo::wowRateAt(value("chorusRate")) : value("chorusRate");
            return onCurve(left, juce::jmin(1.0f, 0.25f / turns / 2.0f)); // the first crest
        }

        void compute() override
        {
            const float mix = value("chorusMix"), depth = value("chorusDepth"), rate = value("chorusRate");
            const float synced = PluginProcessor::syncedDelay(static_cast<int>(value("delaySync")), processor.getTempo());
            if (echoes()) setAxes(synced > 0.0f ? Axis { "chorusMix", "Mix" } : Axis { "chorusRate", "Time" }, { "chorusDepth", "Repeats" });
            else if (mode() == ModulationType::WowFlutter) setAxes({ "flutterDepth", "Flutter" }, { "chorusDepth", "Wow" });
            else setAxes({ "chorusRate", "Rate", true }, { "chorusDepth", "Depth" });
            left.clear();
            right.clear();
            delay = synced > 0.0f ? synced : static_cast<float>(ChorusTremolo::delayAt(rate));
            span = echoes() ? std::max(2.0f, 3.0f * delay) : 2.0f;
            title = echoes() && span > 2.0f ? juce::String(span, 1) + " seconds of it" : juce::String("Two seconds of it");
            if (echoes())
            {
                constexpr int columns = 200;
                const int step = juce::roundToInt(span * 48000.0f / columns);
                ChorusTremolo::Motion motion;
                motion.delaySeconds = synced;
                ChorusTremolo model;
                model.prepare(48000.0);
                model.configure(ModulationType::Delay, rate, depth, mix, motion);
                for (int c = 0; c < columns; ++c)
                {
                    float l = 0.0f, r = 0.0f;
                    for (int i = 0; i < step; ++i)
                    {
                        float a = c == 0 && i < 48 ? 1.0f : 0.0f, b = a;
                        model.process(a, b);
                        l = std::max(l, std::abs(a));
                        r = std::max(r, std::abs(b));
                    }
                    left.push_back(l);
                    right.push_back(r);
                }
                return;
            }
            const bool tape = mode() == ModulationType::WowFlutter;
            constexpr float points = 200.0f; // in a second
            const auto turns = [](float hz) { return juce::MathConstants<float>::twoPi * hz / points; };
            Wobble slow, quick;
            slow.reset();
            quick.reset(0x1B56C4E9u);
            slow.set(turns(tape ? ChorusTremolo::wowRateAt(rate) : rate), static_cast<ModulationShape>(static_cast<int>(value("modShape"))), value("modChance"), 0.8f);
            quick.set(turns(tape ? value("flutterRate") : rate * 4.5f + 1.0f), ModulationShape::Sine, tape ? value("modChance") : 0.0f, 1.0f);
            const float quickDepth = tape ? 0.3f * value("flutterDepth") : (mode() == ModulationType::Ensemble ? 0.3f * depth : 0.0f);
            const float slowDepth = tape || mode() == ModulationType::Ensemble ? 0.7f * depth : depth;
            for (int i = 0; i <= 400; ++i)
            {
                const float a = slow.at(0.0f, 0), b = mode() == ModulationType::Tremolo ? -a : slow.at(tape ? 0.45f : 1.5707963f, 1);
                left.push_back(0.5f + 0.46f * (slowDepth * a + quickDepth * quick.at(0.0f, 0)));
                right.push_back(0.5f + 0.46f * (slowDepth * b + quickDepth * quick.at(tape ? 0.85f : 1.5707963f, 1)));
                slow.advance();
                quick.advance();
            }
        }

        void draw(juce::Graphics& g, juce::Rectangle<float> area) override
        {
            if (echoes())
            {
                const float w = area.getWidth() / static_cast<float>(std::max<size_t>(1, left.size())), mid = area.getCentreY();
                for (size_t i = 0; i < left.size(); ++i)
                {
                    const float x = area.getX() + w * static_cast<float>(i), half = area.getHeight() * 0.5f;
                    const auto tall = [half](float v) { return half * std::sqrt(juce::jlimit(0.0f, 1.0f, v)); };
                    g.setColour(accent);
                    g.fillRect(x, mid - tall(left[i]), std::max(1.5f, w), tall(left[i]));
                    g.setColour(accent.withAlpha(0.55f));
                    g.fillRect(x, mid, std::max(1.5f, w), tall(right[i]));
                }
                return;
            }
            const float heard = 0.25f + 0.75f * value("chorusMix");
            drawCurve(g, area, right, accent.withAlpha(0.4f * heard), -1.0f, 1.2f);
            drawCurve(g, area, left, accent.withAlpha(heard), -1.0f);
        }

        float delay = 0.3f, span = 2.0f;
        std::vector<float> left, right;
    };

    /** The tail a single click leaves in the space. */
    class ReverbGraph : public PanelGraph
    {
    public:
        explicit ReverbGraph(PluginProcessor& p) : PanelGraph(p, juce::Colour(0xffb9a7ff), "The tail of a click", { "reverbType", "reverbSize", "reverbDamp" })
        {
            model.prepare(48000.0);
            setAxes({ "reverbSize", "Size" }, { "reverbDamp", "Damp", true });
        }

    private:
        juce::Point<float> anchor() const override { return fallsTo(curve, 0.12f); }

        void compute() override
        {
            model.reset();
            model.configure(static_cast<PlateReverb::Type>(static_cast<int>(value("reverbType"))), value("reverbSize"), value("reverbDamp"), 1.0f);
            constexpr int columns = 100, step = 1200; // 2.5 seconds
            curve.clear();
            float loudest = 1.0e-6f;
            for (int c = 0; c < columns; ++c)
            {
                double power = 0.0;
                for (int i = 0; i < step; ++i)
                {
                    float l = c == 0 && i < 24 ? 0.5f : 0.0f, r = l;
                    model.process(l, r);
                    power += static_cast<double>(l * l + r * r);
                }
                curve.push_back(static_cast<float>(std::sqrt(power / step)));
                loudest = std::max(loudest, curve.back());
            }
            for (auto& v : curve) v = 0.95f + juce::Decibels::gainToDecibels(v / loudest, -100.0f) / 60.0f;
        }
        void draw(juce::Graphics& g, juce::Rectangle<float> area) override
        {
            drawCurve(g, area, curve, accent);
            note(g, area, "2.5 s", juce::Justification::topRight);
        }
        PlateReverb model;
        std::vector<float> curve;
    };

    /** Splits a section under its lists into the picture and the row of knobs. */
    inline juce::Rectangle<int> takeGraphArea(juce::Rectangle<int>& area, int rows = 1)
    {
        const int knobs = juce::jlimit(74, rows * (rows > 1 ? 88 : 112), area.getHeight() * (rows > 1 ? 70 : 55) / 100);
        auto graph = area.removeFromTop(std::max(0, area.getHeight() - knobs));
        return graph.reduced(2, 3);
    }

    /** Spreads the knobs over rows of at most `perRow`; a shorter last row is centred. */
    inline void layOutKnobs(juce::Rectangle<int> area, const std::vector<juce::Component*>& knobs, int perRow)
    {
        const int count = static_cast<int>(knobs.size());
        if (count == 0) return;
        const int rows = (count + perRow - 1) / perRow, columns = juce::jmin(perRow, (count + rows - 1) / rows);
        const int width = area.getWidth() / columns, height = area.getHeight() / rows;
        for (int i = 0; i < count; ++i)
        {
            const int row = i / columns, inRow = row == rows - 1 ? count - row * columns : columns;
            const int x = area.getX() + (area.getWidth() - inRow * width) / 2 + (i % columns) * width;
            knobs[static_cast<size_t>(i)]->setBounds(juce::Rectangle<int>(x, area.getY() + row * height, width, height).reduced(2, 1));
        }
    }
}
