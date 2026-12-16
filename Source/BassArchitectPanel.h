#pragma once
#include "UI/PostChainUI.h"
#include <memory>
#include <vector>
// Post-graph Bass Architect panel, separate from the six-family routing UI.
class BassArchitectPanel final : public juce::Component {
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
    masterlab::BassArchitectReading reading_{};

    void knob(const char* title, const char* id) {
        auto k = std::make_unique<Knob>();
        k->label.setText(title, juce::dontSendNotification);
        k->label.setJustificationType(juce::Justification::centred);
        k->label.setColour(juce::Label::textColourId, StudioTheme::creamTitle);
        k->slider.setComponentID(id);
        postui::nameControl(k->slider,k->label.getText());
        k->slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        k->slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 108, 26);
        k->slider.setColour(juce::Slider::rotarySliderFillColourId, StudioTheme::phosphorGreen);
        addAndMakeVisible(k->label); addAndMakeVisible(k->slider);
        k->attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor_.state, id, k->slider);
        knobs_.push_back(std::move(k));
    }

public:
    BassArchitectPanel(Processor& processor, StudioTheme& theme) : processor_(processor), theme_(theme) {
        setComponentID("bass-architect-panel");
        setLookAndFeel(&theme_);
        present_.setComponentID("bass-present"); enabled_.setComponentID("bass-enabled");
        addAndMakeVisible(present_); addAndMakeVisible(enabled_);
        presentAttachment_ = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor_.state, "bassPresent", present_);
        enabledAttachment_ = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor_.state, "bassOn", enabled_);
        knob("SUB LEVEL", "bassSub"); knob("BASS BODY", "bassBody");
        knob("HARMONICS", "bassHarmonics"); knob("MONO SUB", "bassMono");
        knob("DRY / WET", "bassMix"); knob("OUTPUT dB", "bassOutput");
        present_.setTooltip("Optional final post-chain Bass Architect processor. Off in legacy presets.");
        enabled_.setTooltip("Enables the bass processing without changing the six-module routing order.");
    }
    ~BassArchitectPanel() override { setLookAndFeel(nullptr); }
    void update(const Processor::ResponseFrame& r) { reading_ = r.bass; repaint(); }

    void resized() override {
        present_.setBounds(20, 14, 114, 26); enabled_.setBounds(144, 14, 106, 26);
        postui::layout(getWidth(),getHeight(),(int)knobs_.size(),3,[&](int i,int x,int y,int w,int h){
            knobs_[i]->label.setBounds(x,y,w,20);knobs_[i]->slider.setBounds(x,y+20,w,h-24);
            knobs_[i]->slider.setTextBoxStyle(juce::Slider::TextBoxBelow,false,std::min(108,w-12),24);
        });
    }

    void paint(juce::Graphics& g) override {
        theme_.paintRecessedPanel(g, getLocalBounds().toFloat(), 6.f, true);
        postui::state(g,theme_,getWidth(),present_.getToggleState(),enabled_.getToggleState());
        g.setColour(StudioTheme::creamTitle); g.setFont(theme_.boldFont(16.f));
        StudioTheme::paintEngravedText(g, "BASS ARCHITECT", { 20, 48, getWidth() - 40, 28 }, theme_.boldFont(16.f, 0.06f), StudioTheme::creamTitle, juce::Justification::left);
        g.setColour(StudioTheme::bronzeBorder.withAlpha(0.6f)); g.drawHorizontalLine(80, 18.f, static_cast<float>(getWidth() - 18));
        g.setColour(StudioTheme::mutedText); g.setFont(theme_.font(11.f));
        const int y=getHeight()-110;postui::row(g,theme_,getWidth(),y,{{"INPUT RMS",postui::db(reading_.inputRms)},{"OUTPUT RMS",postui::db(reading_.outputRms)},{"DELTA RMS",postui::db(reading_.deltaRms)},{"LOW RMS",postui::db(reading_.lowRms)}});
        StudioTheme::paintGlassScreen(g, { 20.f, static_cast<float>(y + 56), static_cast<float>(getWidth() - 40), 12.f }, 4.f);
        g.setColour(StudioTheme::phosphorGreen);
        g.fillRoundedRectangle(21.f, static_cast<float>(y + 57), static_cast<float>(getWidth() - 42) * juce::jlimit(0.f, 1.f, reading_.deltaRms * 5.f), 10.f, 3.f);
        g.setColour(StudioTheme::mutedText); g.setFont(theme_.font(10.f));
        g.drawText("Post-limiter processing can exceed the ceiling. Sub stereo-to-mono may reduce anti-phase bass.",
                   20, y + 79, getWidth() - 40, 22, juce::Justification::left);
    }
};
