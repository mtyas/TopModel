#include "VisualizerComponent.h"
#include <cmath>
#include <algorithm>
#include "Controls/ControlInfo.h"

namespace ModelKeys
{
    static inline float getModeSpatialShape(ResonatorType type, int m, float x)
    {
        // x in [0.0, 1.0] along resonator body
        switch (type)
        {
            case ResonatorType::ClampedTine:
            case ResonatorType::ClampedReed:
            {
                // Clamped at x = 0, free vibrating tip at x = 1
                if (m == 0)
                    return 1.0f - std::cos(1.5707963f * x);
                const float k = (static_cast<float>(m) + 0.5f) * 3.14159265f;
                return std::sin(k * x) * (0.25f + 0.75f * x);
            }
            case ResonatorType::FreeBar:
            {
                // Free bar with acoustic nodes at x = 0.224 and 0.776
                const float n1 = 0.224f, n2 = 0.776f;
                if (m == 0)
                    return -1.6f * (x - n1) * (x - n2);
                return std::cos(static_cast<float>(m + 1) * 3.14159265f * x);
            }
            case ResonatorType::Membrane:
            case ResonatorType::SteelPan:
            {
                // Clamped circular boundary at edges, antinode at center
                const float r = std::abs(2.0f * x - 1.0f);
                if (m == 0)
                    return std::max(0.0f, 1.0f - r * r);
                return (1.0f - r * r) * std::sin(static_cast<float>(m + 1) * 3.14159265f * x);
            }
            case ResonatorType::Plate:
            {
                return std::sin(static_cast<float>(m + 1) * 3.14159265f * x) * std::cos(static_cast<float>(m) * 1.5707963f * x);
            }
            case ResonatorType::String:
            default:
            {
                // Fixed-fixed ideal string: sin((m+1)*pi*x)
                return std::sin(static_cast<float>(m + 1) * 3.14159265f * x);
            }
        }
    }

    VisualizerComponent::VisualizerComponent(PluginProcessor& p)
        : processor(p)
    {
        setTooltip("Drag the tool, the pickup or the object along the string, or up and down");
        startTimerHz(60);
    }

    VisualizerComponent::~VisualizerComponent()
    {
        stopTimer();
    }

    void VisualizerComponent::resized()
    {
    }

    void VisualizerComponent::timerCallback()
    {
        animPhase += 0.12f;
        if (animPhase > 2.0f * 3.14159265f)
            animPhase -= 2.0f * 3.14159265f;

        bowDrawPhase += 0.08f;
        if (bowDrawPhase > 2.0f * 3.14159265f)
            bowDrawPhase -= 2.0f * 3.14159265f;

        // 1. Scan active voices for highest vibration energy
        const auto& voices = processor.getVoiceManager().getVoices();
        const Voice* activeVoice = nullptr;
        float maxEnergy = 0.0f;
        bool anyActive = false;

        for (const auto& v : voices)
        {
            if (v.isActive())
            {
                anyActive = true;
                const float e = v.getEnergy();
                if (e > maxEnergy)
                {
                    maxEnergy = e;
                    activeVoice = &v;
                }
            }
        }

        // Detect note-on trigger for hammer strike rebound animation
        if (anyActive && !lastVoiceActive)
            impactAnim = 1.0f;
        lastVoiceActive = anyActive;

        // Smoothly decay hammer rebound
        impactAnim *= 0.82f;

        // 2. Track modal amplitude envelopes with perceptual square-root scaling
        if (activeVoice != nullptr)
        {
            smoothedEnergy = smoothedEnergy * 0.85f + maxEnergy * 0.15f;
            const auto& modes = activeVoice->getResonator().getModes();
            for (size_t m = 0; m < 8; ++m)
            {
                if (modes[m].active)
                {
                    // Exact modal phasor magnitude: sqrt(x^2 + y^2)
                    const float amp1 = std::sqrt(modes[m].x * modes[m].x + modes[m].y * modes[m].y);
                    const float amp2 = std::sqrt(modes[m].x2 * modes[m].x2 + modes[m].y2 * modes[m].y2);
                    const float totalAmp = amp1 + 0.7f * amp2;

                    // Perceptual gamma curve so decaying vibration remains clearly animated across note decay
                    const float targetVisAmp = std::clamp(std::pow(totalAmp * 45.0f, 0.52f), 0.0f, 1.25f);
                    if (targetVisAmp > smoothedAmps[m])
                        smoothedAmps[m] = targetVisAmp; // Fast attack
                    else
                        smoothedAmps[m] = smoothedAmps[m] * 0.92f + targetVisAmp * 0.08f; // Smooth musical decay
                }
                else
                {
                    smoothedAmps[m] *= 0.85f;
                }
            }
        }
        else
        {
            smoothedEnergy *= 0.80f;
            for (size_t m = 0; m < 8; ++m)
                smoothedAmps[m] *= 0.86f;
        }

        repaint();
    }

    void VisualizerComponent::paint(juce::Graphics& g)
    {
        auto bounds = getLocalBounds().toFloat().reduced(2.0f);
        const auto lit = [this](Part part, juce::Colour c) { return (dragged == Part::None ? hovered : dragged) == part ? c.brighter(0.5f) : c; };

        // 1. Dark container background with subtle radial vignette
        g.setColour(CustomLookAndFeel::bgCard.darker(0.35f));
        g.fillRoundedRectangle(bounds, 6.0f);

        g.setColour(CustomLookAndFeel::borderSubtle);
        g.drawRoundedRectangle(bounds, 6.0f, 1.0f);

        const float midY = bounds.getCentreY();
        const float spanX = bounds.getWidth() - 44.0f;
        const float startX = bounds.getX() + 22.0f;
        const float endX = startX + spanX;

        // Grid lines (studio oscilloscope reference marks)
        g.setColour(juce::Colour(0x0affffff));
        g.drawLine(startX - 10.0f, midY, endX + 10.0f, midY, 1.0f);
        for (float x = startX; x <= endX + 1.0f; x += spanX * 0.125f)
        {
            g.drawLine(x, bounds.getY() + 10.0f, x, bounds.getBottom() - 10.0f, 0.6f);
        }

        auto& apvts = processor.getAPVTS();
        const auto excType = static_cast<ExciterType>(static_cast<int>(*apvts.getRawParameterValue("exciterType")));
        const auto resType = static_cast<ResonatorType>(static_cast<int>(*apvts.getRawParameterValue("resonatorType")));
        const float contactPos = *apvts.getRawParameterValue("contactPos");
        const float pickupPos = *apvts.getRawParameterValue("pickupPos");

        // 2. Compute Standing Wave Paths (Outline & Translucent Underglow Fill)
        juce::Path wavePath;
        juce::Path fillPath;
        const int numPoints = 140;
        const float maxAmp = bounds.getHeight() * 0.36f;

        wavePath.startNewSubPath(startX, midY);
        fillPath.startNewSubPath(startX, midY);

        float waveDispAtPickup = 0.0f;

        for (int i = 0; i <= numPoints; ++i)
        {
            const float normX = static_cast<float>(i) / static_cast<float>(numPoints);
            const float px = startX + normX * spanX;
            float disp = 0.0f;

            for (int m = 0; m < 8; ++m)
            {
                if (smoothedAmps[m] > 0.001f)
                {
                    const float spatial = getModeSpatialShape(resType, m, normX);
                    const float timeOsc = std::sin(animPhase * (1.0f + 0.60f * static_cast<float>(m)) + static_cast<float>(m) * 1.35f);
                    disp += smoothedAmps[m] * spatial * timeOsc * 0.44f;
                }
            }

            disp = std::tanh(disp * 0.9f); // rounds off strong swings instead of cutting them flat
            const float py = midY - disp * maxAmp;

            if (std::abs(normX - pickupPos) < (0.5f / static_cast<float>(numPoints)))
                waveDispAtPickup = disp;

            if (i == 0)
            {
                wavePath.startNewSubPath(px, py);
                fillPath.startNewSubPath(px, py);
            }
            else
            {
                wavePath.lineTo(px, py);
                fillPath.lineTo(px, py);
            }
        }

        fillPath.lineTo(endX, midY);
        fillPath.lineTo(startX, midY);
        fillPath.closeSubPath();

        // 3. Render Standing Wave Glow & Core
        // Translucent gradient area fill
        juce::ColourGradient fillGrad(CustomLookAndFeel::accentCyan.withAlpha(0.12f), startX, midY - maxAmp * 0.5f,
                                      CustomLookAndFeel::accentCyan.withAlpha(0.01f), startX, midY + maxAmp * 0.5f, false);
        g.setGradientFill(fillGrad);
        g.fillPath(fillPath);

        // Luminous outer wave bloom
        g.setColour(CustomLookAndFeel::accentCyan.withAlpha(0.25f));
        g.strokePath(wavePath, juce::PathStrokeType(6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Crisp inner wave line
        g.setColour(CustomLookAndFeel::accentCyan.brighter(0.3f));
        g.strokePath(wavePath, juce::PathStrokeType(2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // 4. Draw Resonator Mechanical Mounts
        if (resType == ResonatorType::ClampedTine || resType == ResonatorType::ClampedReed)
        {
            // Clamped Left Tonebar bracket
            g.setColour(CustomLookAndFeel::borderSubtle.brighter(0.6f));
            g.fillRect(startX - 8.0f, midY - 20.0f, 8.0f, 40.0f);
            g.setColour(CustomLookAndFeel::accentAmber);
            g.drawRect(startX - 8.0f, midY - 20.0f, 8.0f, 40.0f, 1.0f);
        }
        else
        {
            // Left & Right bridge frets
            g.setColour(CustomLookAndFeel::borderSubtle.brighter(0.4f));
            g.fillRect(startX - 5.0f, midY - 16.0f, 5.0f, 32.0f);
            g.fillRect(endX, midY - 16.0f, 5.0f, 32.0f);
        }

        // 5. Draw Contact Exciter (with Spring/Strike Rebound & Bow Motion)
        const float contactPixelX = startX + contactPos * spanX;
        float exciterOffset = 18.0f;

        if (excType == ExciterType::Strike)
        {
            // Hammer strikes down on note trigger, then springs back up
            exciterOffset = 18.0f - impactAnim * 14.0f;
        }
        else if (excType == ExciterType::Bow)
        {
            // Bow rests directly on string during active sustain
            exciterOffset = lastVoiceActive ? 5.0f : 16.0f;
        }
        else if (excType == ExciterType::Pluck)
        {
            // Plectrum deflection
            exciterOffset = 16.0f - impactAnim * 10.0f;
        }
        else // Noise
        {
            exciterOffset = 14.0f;
        }

        const float contactPixelY = midY - exciterOffset;
        const juce::Colour exciterCol = lit(Part::Exciter, CustomLookAndFeel::accentAmber);
        g.setColour(exciterCol);

        if (excType == ExciterType::Strike)
        {
            // Piano / Marimba hammer head
            g.fillRoundedRectangle(contactPixelX - 7.0f, contactPixelY - 11.0f, 14.0f, 10.0f, 3.0f);
            g.drawLine(contactPixelX, contactPixelY - 11.0f, contactPixelX, contactPixelY - 26.0f, 2.0f);
            if (impactAnim > 0.3f)
            {
                // Impact flash spark
                g.setColour(juce::Colours::white.withAlpha(impactAnim * 0.7f));
                g.fillEllipse(contactPixelX - 4.0f, midY - 4.0f, 8.0f, 8.0f);
            }
        }
        else if (excType == ExciterType::Pluck)
        {
            // Plectrum pick triangle
            juce::Path pick;
            pick.startNewSubPath(contactPixelX, contactPixelY);
            pick.lineTo(contactPixelX - 7.0f, contactPixelY - 14.0f);
            pick.lineTo(contactPixelX + 7.0f, contactPixelY - 14.0f);
            pick.closeSubPath();
            g.fillPath(pick);
        }
        else if (excType == ExciterType::Bow)
        {
            // Bow hair cross-section with horizontal draw motion
            const float bowShift = lastVoiceActive ? std::sin(bowDrawPhase * 2.0f) * 6.0f : 0.0f;
            g.fillRoundedRectangle(contactPixelX - 3.0f + bowShift, contactPixelY - 14.0f, 6.0f, 14.0f, 2.0f);
            // Lateral bow stick-slip arrows
            g.drawLine(contactPixelX - 10.0f + bowShift, contactPixelY - 7.0f, contactPixelX + 10.0f + bowShift, contactPixelY - 7.0f, 1.5f);
            if (lastVoiceActive)
            {
                // Rosin friction shimmer spark
                g.setColour(CustomLookAndFeel::accentAmber.withAlpha(0.6f));
                g.fillEllipse(contactPixelX - 3.0f, midY - 3.0f, 6.0f, 6.0f);
            }
        }
        else // Noise particles
        {
            for (int k = -2; k <= 2; ++k)
            {
                const float pDisp = lastVoiceActive ? std::sin(animPhase * 3.0f + k * 1.5f) * 3.0f : 0.0f;
                g.fillEllipse(contactPixelX + k * 5.0f - 2.0f, contactPixelY - 8.0f + pDisp, 4.0f, 4.0f);
            }
        }

        // Contact label
        g.setFont(juce::FontOptions(10.0f).withStyle("Bold"));
        g.setColour(exciterCol);
        const auto labelAt = [&](float x, float y, const juce::String& text)
        {
            const float w = 200.0f;
            g.drawText(text, juce::Rectangle<float>(juce::jlimit(bounds.getX() + 4.0f, bounds.getRight() - w - 4.0f, x - w * 0.5f), y, w, 14.0f),
                       x - w * 0.5f < bounds.getX() + 4.0f ? juce::Justification::centredLeft
                                                           : (x + w * 0.5f > bounds.getRight() - 4.0f ? juce::Justification::centredRight : juce::Justification::centred), false);
        };
        const bool roomRight = contactPixelX + 14.0f + 200.0f < bounds.getRight() - 4.0f; // beside the tool, not under it
        g.drawText(describe(Part::Exciter), juce::Rectangle<float>(roomRight ? contactPixelX + 14.0f : contactPixelX - 214.0f, bounds.getY() + 22.0f, 200.0f, 14.0f),
                   roomRight ? juce::Justification::centredLeft : juce::Justification::centredRight, false);

        // An object on the string rides on it
        if (const int object = static_cast<int>(*apvts.getRawParameterValue("prepObject")); object > 0)
        {
            const float where = this->where(Part::Object);
            const float ox = startX + where * spanX, size = 5.0f + 5.0f * *apvts.getRawParameterValue("prepAmount");
            float swing = 0.0f;
            for (int m = 0; m < 8; ++m)
                if (smoothedAmps[m] > 0.001f)
                    swing += smoothedAmps[m] * getModeSpatialShape(resType, m, where) * std::sin(animPhase * (1.0f + 0.60f * static_cast<float>(m)) + static_cast<float>(m) * 1.35f) * 0.44f;
            const float oy = midY - std::tanh(swing * 0.9f) * maxAmp;
            g.setColour(lit(Part::Object, CustomLookAndFeel::textDimmed.brighter(0.5f)));
            g.fillRoundedRectangle(ox - size * 0.6f, oy - size, size * 1.2f, size * 2.0f, object == 1 ? size * 0.5f : 1.5f);
            g.setFont(juce::FontOptions(10.0f).withStyle("Bold"));
            labelAt(ox, std::abs(where - pickupPos) * spanX < 170.0f ? midY - maxAmp - 4.0f : bounds.getBottom() - 18.0f, describe(Part::Object));
        }

        // 6. Draw Pickup Transducer Probe (with Dynamic Magnetic Flux Glow)
        const float pickupPixelX = startX + pickupPos * spanX;
        const float pickupPixelY = midY + 16.0f;

        const juce::Colour pickupCol = lit(Part::Pickup, CustomLookAndFeel::accentOrange);
        g.setColour(pickupCol);

        // Sensor Coil / Magnet Core
        g.fillRoundedRectangle(pickupPixelX - 8.0f, pickupPixelY, 16.0f, 8.0f, 2.0f);
        g.drawLine(pickupPixelX, pickupPixelY + 8.0f, pickupPixelX, pickupPixelY + 22.0f, 2.0f);

        // Pulsing magnetic flux lines responding to passing wave displacement
        const float fluxScale = 1.0f + std::abs(waveDispAtPickup) * 0.6f;
        const float fluxAlpha = 0.25f + std::abs(waveDispAtPickup) * 0.45f;
        g.setColour(pickupCol.withAlpha(std::clamp(fluxAlpha, 0.1f, 0.85f)));
        g.drawEllipse(pickupPixelX - 12.0f * fluxScale, pickupPixelY - 8.0f, 24.0f * fluxScale, 14.0f, 1.2f);

        // Pickup label
        g.setFont(juce::FontOptions(10.0f).withStyle("Bold"));
        g.setColour(pickupCol);
        labelAt(pickupPixelX, bounds.getBottom() - 18.0f, describe(Part::Pickup));

        // 7. Geometry Mode Badge in top-left
        juce::String geoName = "STRING";
        if (resType == ResonatorType::ClampedTine) geoName = "CLAMPED TINE";
        else if (resType == ResonatorType::FreeBar) geoName = "FREE BAR";
        else if (resType == ResonatorType::Membrane) geoName = "DRUM HEAD, FROM THE SIDE";
        else if (resType == ResonatorType::Plate) geoName = "METAL PLATE, FROM THE SIDE";
        else if (resType == ResonatorType::ClampedReed) geoName = "CLAMPED REED";
        else if (resType == ResonatorType::SteelPan) geoName = "STEEL PAN, FROM THE SIDE";

        if (const float morph = *apvts.getRawParameterValue("morph"); morph > 0.0f)
        {
            const int target = static_cast<int>(*apvts.getRawParameterValue("morphTo"));
            if (target != static_cast<int>(resType))
                geoName += " > " + juce::StringArray { "STRING", "TINE", "BAR", "MEMBRANE", "PLATE", "REED", "PAN" }[target] + " " + juce::String(juce::roundToInt(morph * 100.0f)) + "%";
        }

        const int activeVoices = processor.getVoiceManager().getActiveVoiceCount();
        const auto top = juce::Rectangle<float>(bounds.getX() + 10.0f, bounds.getY() + 5.0f, bounds.getWidth() - 20.0f, 16.0f);
        g.setFont(juce::FontOptions(11.0f).withStyle("Bold"));
        g.setColour(CustomLookAndFeel::accentCyan.withAlpha(0.8f));
        g.drawText(geoName, top, juce::Justification::centredLeft);
        g.setColour(CustomLookAndFeel::textDimmed);
        g.setFont(juce::FontOptions(11.0f));
        g.drawText(activeVoices > 0 ? juce::String(activeVoices) + (activeVoices == 1 ? " voice" : " voices")
                                    : juce::String("Drag the tools"), top, juce::Justification::centredRight);
    }

    juce::Rectangle<float> VisualizerComponent::plot() const
    {
        const auto bounds = getLocalBounds().toFloat().reduced(2.0f);
        return bounds.withTrimmedLeft(22.0f).withTrimmedRight(22.0f);
    }

    std::pair<juce::String, juce::String> VisualizerComponent::parametersOf(Part part) const
    {
        switch (part)
        {
            case Part::Exciter:
                switch (static_cast<ExciterType>(static_cast<int>(*processor.getAPVTS().getRawParameterValue("exciterType"))))
                {
                    case ExciterType::Bow:    return { "contactPos", "bowForce" };
                    case ExciterType::Noise:  return { "contactPos", "particleDensity" };
                    case ExciterType::Strike:
                    case ExciterType::Pluck:  break;
                }
                return { "contactPos", "hardness" };
            case Part::Pickup: return { "pickupPos", "pickupDrive" };
            case Part::Object: return { "prepPos", "prepAmount" };
            case Part::None:   break;
        }
        return {};
    }

    float VisualizerComponent::where(Part part) const { return *processor.getAPVTS().getRawParameterValue(parametersOf(part).first); }

    juce::String VisualizerComponent::describe(Part part) const
    {
        const auto [x, y] = parametersOf(part);
        const auto text = [this](const juce::String& id) { return ControlInfo::text(*processor.getAPVTS().getRawParameterValue(id), ControlInfo::unitOf(id)); };
        const auto type = static_cast<int>(*processor.getAPVTS().getRawParameterValue("exciterType"));
        const auto name = part == Part::Exciter ? juce::StringArray { "HAMMER", "PICK", "BOW", "GRAINS" }[type]
                        : part == Part::Pickup  ? juce::String("PICKUP")
                                                : juce::StringArray { "", "RUBBER", "BOLT", "SCREW", "PAPER" }[static_cast<int>(*processor.getAPVTS().getRawParameterValue("prepObject"))];
        auto result = name + "  " + text(x);
        if (part == (dragged == Part::None ? hovered : dragged)) // what up and down does
            result += "   " + juce::String(part == Part::Exciter ? (type == 2 ? "force " : (type == 3 ? "density " : "hardness ")) : (part == Part::Pickup ? "drive " : "size ")) + text(y);
        return result;
    }

    VisualizerComponent::Part VisualizerComponent::partAt(juce::Point<float> position) const
    {
        const auto area = plot();
        const bool upper = position.y < area.getCentreY();
        auto best = Part::None;
        float nearest = 26.0f;
        for (const auto part : { Part::Exciter, Part::Pickup, Part::Object })
        {
            if (part == Part::Object && *processor.getAPVTS().getRawParameterValue("prepObject") < 0.5f)
                continue;
            float distance = std::abs(position.x - (area.getX() + where(part) * area.getWidth()));
            if ((part == Part::Exciter && !upper) || (part == Part::Pickup && upper))
                distance += 12.0f; // the other half belongs to the other tool, unless there is nothing else near
            if (distance < nearest)
            {
                nearest = distance;
                best = part;
            }
        }
        return best;
    }

    void VisualizerComponent::mouseMove(const juce::MouseEvent& e)
    {
        hovered = partAt(e.position);
        setMouseCursor(hovered != Part::None ? juce::MouseCursor::UpDownLeftRightResizeCursor : juce::MouseCursor::NormalCursor);
    }

    void VisualizerComponent::mouseExit(const juce::MouseEvent&) { hovered = Part::None; }

    void VisualizerComponent::mouseDown(const juce::MouseEvent& e)
    {
        dragged = partAt(e.position);
        if (dragged == Part::None || e.mods.isPopupMenu())
        {
            dragged = Part::None;
            return;
        }
        auto& apvts = processor.getAPVTS();
        const auto [x, y] = parametersOf(dragged);
        along = std::make_unique<juce::ParameterAttachment>(*apvts.getParameter(x), [](float) {}, &processor.getUndoManager());
        across = std::make_unique<juce::ParameterAttachment>(*apvts.getParameter(y), [](float) {}, &processor.getUndoManager());
        alongValue = *apvts.getRawParameterValue(x);
        acrossValue = apvts.getParameter(y)->getValue();
        lastPosition = e.position;
        along->beginGesture();
        across->beginGesture();
    }

    void VisualizerComponent::mouseDrag(const juce::MouseEvent& e)
    {
        if (dragged == Part::None) return;
        auto& apvts = processor.getAPVTS();
        const auto [x, y] = parametersOf(dragged);
        const float speed = e.mods.isShiftDown() ? 0.15f : 1.0f;
        const auto range = apvts.getParameterRange(x);
        alongValue = std::clamp(alongValue + speed * (e.position.x - lastPosition.x) / plot().getWidth(), range.start, range.end);
        acrossValue = std::clamp(acrossValue + speed * (lastPosition.y - e.position.y) / 120.0f, 0.0f, 1.0f);
        along->setValueAsPartOfGesture(alongValue);
        across->setValueAsPartOfGesture(apvts.getParameterRange(y).convertFrom0to1(acrossValue));
        lastPosition = e.position;
    }

    void VisualizerComponent::mouseUp(const juce::MouseEvent&)
    {
        if (dragged == Part::None) return;
        along->endGesture();
        across->endGesture();
        along.reset();
        across.reset();
        dragged = Part::None;
    }

    void VisualizerComponent::mouseDoubleClick(const juce::MouseEvent& e)
    {
        const auto part = partAt(e.position);
        if (part == Part::None) return;
        const auto [x, y] = parametersOf(part);
        for (const auto& id : { x, y })
            if (auto* param = processor.getAPVTS().getParameter(id))
                juce::ParameterAttachment(*param, [](float) {}, &processor.getUndoManager()).setValueAsCompleteGesture(param->convertFrom0to1(param->getDefaultValue()));
    }
}
