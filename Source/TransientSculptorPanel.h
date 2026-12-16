#pragma once
#include "UI/PostChainUI.h"
#include <memory>
#include <vector>
class TransientSculptorPanel final : public juce::Component {
    Processor& processor_;
    StudioTheme& theme_;
    juce::ToggleButton present_{"In chain"}, enabled_{"Active"};
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> presentAttachment_, enabledAttachment_;
    struct Knob {
        juce::Label label;
        juce::Slider slider;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };
    std::vector<std::unique_ptr<Knob>> knobs_;
    masterlab::TransientSculptorReading reading_{};

    void addKnob(const char* label, const char* parameter) {
        auto k = std::make_unique<Knob>();
        k->label.setText(label, juce::dontSendNotification);
        k->label.setJustificationType(juce::Justification::centred);
        k->label.setColour(juce::Label::textColourId, StudioTheme::creamTitle);
        k->slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        k->slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 108, 26);
        k->slider.setComponentID(parameter);
        postui::nameControl(k->slider,k->label.getText());
        k->slider.setColour(juce::Slider::rotarySliderFillColourId, StudioTheme::phosphorGreen);
        addAndMakeVisible(k->label); addAndMakeVisible(k->slider);
        k->attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor_.state, parameter, k->slider);
        knobs_.push_back(std::move(k));
    }

public:
    TransientSculptorPanel(Processor& p, StudioTheme& t) : processor_(p), theme_(t) {
        setComponentID("transient-sculptor-panel"); setLookAndFeel(&theme_);
        present_.setComponentID("transient-present"); enabled_.setComponentID("transient-enabled");
        addAndMakeVisible(present_); addAndMakeVisible(enabled_);
        presentAttachment_ = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor_.state, "transientPresent", present_);
        enabledAttachment_ = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor_.state, "transientOn", enabled_);
        for (const auto& item : std::array<std::pair<const char*, const char*>, 8>{{
            {"LOW ATTACK", "transientAttackLow"}, {"MID ATTACK", "transientAttackMid"},
            {"HIGH ATTACK", "transientAttackHigh"}, {"LOW SUSTAIN", "transientSustainLow"},
            {"MID SUSTAIN", "transientSustainMid"}, {"HIGH SUSTAIN", "transientSustainHigh"},
            {"DRY / WET", "transientMix"}, {"OUTPUT dB", "transientOutput"}
        }}) addKnob(item.first, item.second);
    }
    ~TransientSculptorPanel() override { setLookAndFeel(nullptr); }
    void update(const Processor::ResponseFrame& f) { reading_ = f.transient; repaint(); }

    void resized() override {
        present_.setBounds(20, 14, 114, 26); enabled_.setBounds(144, 14, 106, 26);
        postui::layout(getWidth(),getHeight(),(int)knobs_.size(),4,[&](int i,int x,int y,int w,int h){
            knobs_[i]->label.setBounds(x,y,w,20);knobs_[i]->slider.setBounds(x,y+20,w,h-24);
            knobs_[i]->slider.setTextBoxStyle(juce::Slider::TextBoxBelow,false,std::min(108,w-12),24);
        });
    }

    void paint(juce::Graphics& g) override {
        theme_.paintRecessedPanel(g, getLocalBounds().toFloat(), 6.f, true);
        postui::state(g,theme_,getWidth(),present_.getToggleState(),enabled_.getToggleState());
        g.setColour(StudioTheme::creamTitle); g.setFont(theme_.boldFont(16.f));
        StudioTheme::paintEngravedText(g, "TRANSIENT SCULPTOR", { 20, 48, getWidth() - 40, 28 }, theme_.boldFont(16.f, 0.06f), StudioTheme::creamTitle, juce::Justification::left);
        g.setColour(StudioTheme::bronzeBorder.withAlpha(0.6f)); g.drawHorizontalLine(80, 18.f, static_cast<float>(getWidth() - 18));
        g.setColour(StudioTheme::mutedText); g.setFont(theme_.font(11.f));
        const int y=getHeight()-125;postui::row(g,theme_,getWidth(),y,{{"INPUT RMS",postui::db(reading_.inputRms)},{"OUTPUT RMS",postui::db(reading_.outputRms)},{"DELTA RMS",postui::db(reading_.deltaRms)}});
        for (int k = 0; k < 3; ++k) {
            const int colWidth = (getWidth() - 52) / 3, x = 20 + k * colWidth;
            const float strength = juce::jlimit(0.f, 1.f, reading_.modulationRms[k] * 6.f);
            StudioTheme::paintGlassScreen(g, { static_cast<float>(x), static_cast<float>(y + 56), static_cast<float>(colWidth - 12), 11.f }, 3.5f);
            g.setColour(StudioTheme::amberGold);
            g.fillRoundedRectangle(static_cast<float>(x + 1), static_cast<float>(y + 57), static_cast<float>(colWidth - 14) * strength, 9.f, 3.f);
            g.setColour(StudioTheme::creamTitle); g.setFont(theme_.font(9.5f));
            g.drawText(juce::String(std::array<const char*, 3>{"LOW", "MID", "HIGH"}[k]), x, y + 69, colWidth - 12, 16, juce::Justification::left);
        }
        g.setColour(StudioTheme::mutedText); g.setFont(theme_.font(10.f));
        g.drawText("Zero-lookahead post-chain processor. Extreme attack may increase output peaks.",
                   20, y + 95, getWidth() - 40, 22, juce::Justification::left);
    }
};
