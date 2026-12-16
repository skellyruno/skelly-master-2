#pragma once
#include "Processor.h"
#include "StudioTheme.h"

// Hybrid Studio Phase 2A: controls and meters use APVTS plus snapshots copied by
// Processor on the audio thread. Painting never analyses or changes audio.
class ParallelPanel final : public juce::Component {
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    Processor& processor;
    StudioTheme& theme;
    Processor::ResponseFrame frame;
    std::array<juce::Slider, 6> trim, mix;
    std::array<juce::Label, 6> trimLabel, mixLabel;
    std::array<std::unique_ptr<SliderAttachment>, 6> trimAttachment, mixAttachment;
    juce::ToggleButton compensated{"Normalize branch weights"};
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> compensatedAttachment;
    const juce::Colour muted{StudioTheme::mutedText}, accent{StudioTheme::phosphorGreen}, warning{StudioTheme::amberGold};
    static constexpr std::array<const char*, 6> names{"DYNAMIC EQ", "DYNAMICS", "STEREO", "SPECTRAL EQ", "LIMITER", "STABILIZER"};
    static constexpr std::array<const char*, 6> trimIds{"parallelTrimDynamicEq", "parallelTrimDynamics", "parallelTrimStereo", "parallelTrimEq", "parallelTrimLimiter", "parallelTrimStabilizer"};
    static constexpr std::array<const char*, 6> mixIds{"parallelMixDynamicEq", "parallelMixDynamics", "parallelMixStereo", "parallelMixEq", "parallelMixLimiter", "parallelMixStabilizer"};

public:
    ParallelPanel(Processor& p, StudioTheme& t) : processor(p), theme(t) {
        setLookAndFeel(&theme);
        setComponentID("parallel-panel");
        addAndMakeVisible(compensated);
        compensated.setComponentID("parallel-compensated");
        compensated.setTooltip("Off preserves legacy equal 1/N averaging. On divides by the live sum of branch gains so identical branches remain at unity while trims change their relative weight.");
        compensatedAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor.state, "parallelCompensated", compensated);
        for (size_t i = 0; i < 6; ++i) {
            for (auto* slider : {&trim[i], &mix[i]}) {
                addAndMakeVisible(slider);
                slider->setSliderStyle(juce::Slider::LinearHorizontal);
                slider->setTextBoxStyle(juce::Slider::TextBoxRight, false, 58, 22);
            }
            addAndMakeVisible(trimLabel[i]); addAndMakeVisible(mixLabel[i]);
            trimLabel[i].setText("TRIM", juce::dontSendNotification);
            mixLabel[i].setText("WET", juce::dontSendNotification);
            for (auto* label : {&trimLabel[i], &mixLabel[i]}) {
                label->setColour(juce::Label::textColourId, StudioTheme::creamTitle);
                label->setFont(theme.font(10.f));
            }
            trim[i].setRange(-24, 12, .1); trim[i].setTextValueSuffix(" dB"); trim[i].setComponentID(trimIds[i]);
            trim[i].setTitle(juce::String(names[i])+" trim");mix[i].setTitle(juce::String(names[i])+" wet mix");
            trim[i].setTooltip("Gain of this aligned branch before summing. Legacy mode keeps the denominator at the number of present branches.");
            mix[i].setRange(0, 1, .01); mix[i].setComponentID(mixIds[i]);
            mix[i].setTooltip("Aligned dry/wet inside this branch. 0 is delayed dry; 1 is the module output.");
            trimAttachment[i] = std::make_unique<SliderAttachment>(processor.state, trimIds[i], trim[i]);
            mixAttachment[i]  = std::make_unique<SliderAttachment>(processor.state, mixIds[i], mix[i]);
        }
    }
    ~ParallelPanel() override { setLookAndFeel(nullptr); }

    void update(const Processor::ResponseFrame& next) { frame = next; repaint(); }

    void resized() override {
        compensated.setBounds(getWidth() - 230, 10, 212, 26);
        const int gap = 10, columns = 3, cardWidth = (getWidth() - 36 - gap * (columns - 1)) / columns;
        const int top = 54, rowHeight = std::max(130, (getHeight() - top - 34) / 2);
        for (int i = 0; i < 6; ++i) {
            const int column = i % 3, row = i / 3, x = 18 + column * (cardWidth + gap), y = top + row * rowHeight;
            trimLabel[i].setBounds(x + 12, y + 58, 42, 20);
            trim[i].setBounds(x + 54, y + 57, cardWidth - 66, 23);
            mixLabel[i].setBounds(x + 12, y + 86, 42, 20);
            mix[i].setBounds(x + 54, y + 85, cardWidth - 66, 23);
        }
    }

    void paint(juce::Graphics& g) override {
        theme.paintRecessedPanel(g, getLocalBounds().toFloat(), 6.f, true);
        g.setColour(StudioTheme::creamTitle);
        g.setFont(theme.boldFont(15.f));
        g.drawText("PARALLEL BRANCH MIXER", 18, 8, getWidth() - 260, 26, juce::Justification::left);
        g.setColour(muted);
        g.setFont(theme.font(10.5f));
        g.drawText(frame.parallel.compensated ? "NORMALIZED WEIGHTS  /  relative trims" : "LEGACY 1/N  /  trims can change total level",
                   18, 32, getWidth() - 36, 18, juce::Justification::left);

        const int gap = 10, columns = 3, cardWidth = (getWidth() - 36 - gap * (columns - 1)) / columns;
        const int top = 54, rowHeight = std::max(130, (getHeight() - top - 34) / 2);
        for (int i = 0; i < 6; ++i) {
            const int column = i % 3, row = i / 3, x = 18 + column * (cardWidth + gap), y = top + row * rowHeight;
            const bool present = frame.parallel.present[i], enabled = frame.parallel.enabled[i];
            g.setColour(StudioTheme::panelDark);
            g.fillRoundedRectangle(static_cast<float>(x), static_cast<float>(y), static_cast<float>(cardWidth), static_cast<float>(rowHeight - 10), 5.f);
            g.setColour((present && enabled ? StudioTheme::bronzeBright : StudioTheme::bronzeDim).withAlpha(0.8f));
            g.drawRoundedRectangle(static_cast<float>(x), static_cast<float>(y), static_cast<float>(cardWidth), static_cast<float>(rowHeight - 10), 5.f, 1.f);

            g.setColour(present && enabled ? accent : muted.withAlpha(.38f));
            g.fillEllipse(static_cast<float>(x + 12), static_cast<float>(y + 13), 7.f, 7.f);
            g.setColour(StudioTheme::creamTitle);
            g.setFont(theme.boldFont(10.5f));
            g.drawFittedText(names[i], x + 26, y + 7, cardWidth - 38, 18, juce::Justification::left,1);

            const float db = juce::Decibels::gainToDecibels(frame.parallel.rms[i], -60.f);
            const float normal = juce::jlimit(0.f, 1.f, (db + 60.f) / 60.f);
            g.setColour(StudioTheme::glassBg);
            g.fillRoundedRectangle(x + 12.f, y + 32.f, cardWidth - 24.f, 7.f, 3.f);
            g.setColour(present && enabled ? accent : muted.withAlpha(.25f));
            g.fillRoundedRectangle(x + 12.f, y + 32.f, (cardWidth - 24.f) * normal, 7.f, 3.f);
            g.setColour(muted);
            g.setFont(theme.font(9.f));
            const juce::String status = !present ? "REMOVED" : (!enabled ? "BYPASSED" : "RMS "+juce::String(db, 1) + " dBFS");
            g.drawText(status, x + 12, y + 41, cardWidth - 24, 14, juce::Justification::right);
        }
        g.setColour(frame.parallel.limiterBypassed ? warning : muted);
        g.setFont(theme.font(10.f));
        g.drawText(frame.parallel.limiterBypassed ? "LIMITER IS ONE BRANCH: other branches bypass its ceiling"
                                                  : "Meters show actual post-trim branch RMS from bounded DSP snapshots",
                   18, getHeight() - 24, getWidth() - 36, 18, juce::Justification::centred);
    }
};
