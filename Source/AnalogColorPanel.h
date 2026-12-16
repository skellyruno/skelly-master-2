#pragma once
#include "UI/PostChainUI.h"
// Dedicated Hybrid Studio colour panel. Included after Processor declaration.
#include <memory>
#include <vector>
class AnalogColorPanel final : public juce::Component {
    Processor& processor_;
    StudioTheme& theme_;
    juce::ToggleButton included_{"In chain"}, enabled_{"Active"}, autoGain_{"Level compensation"};
    juce::ComboBox mode_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> presentAttach_, onAttach_, gainAttach_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> modeAttach_;
    struct Control {
        juce::Label label;
        juce::Slider slider;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };
    std::vector<std::unique_ptr<Control>> controls_;
    masterlab::AnalogColorReading reading_{};

    void addControl(const char* title, const char* parameter) {
        auto c = std::make_unique<Control>();
        c->label.setText(title, juce::dontSendNotification);
        c->label.setJustificationType(juce::Justification::centred);
        c->label.setColour(juce::Label::textColourId, StudioTheme::creamTitle);
        c->slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        c->slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 108, 26);
        c->slider.setComponentID(parameter);
        postui::nameControl(c->slider,c->label.getText());
        c->slider.setColour(juce::Slider::rotarySliderFillColourId, StudioTheme::phosphorGreen);
        addAndMakeVisible(c->label); addAndMakeVisible(c->slider);
        c->attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor_.state, parameter, c->slider);
        controls_.push_back(std::move(c));
    }

public:
    AnalogColorPanel(Processor& processor, StudioTheme& theme) : processor_(processor), theme_(theme) {
        setComponentID("analog-color-panel");
        setLookAndFeel(&theme_);
        included_.setComponentID("analog-present"); enabled_.setComponentID("analog-enabled"); autoGain_.setComponentID("analog-auto-gain");
        addAndMakeVisible(included_); addAndMakeVisible(enabled_); addAndMakeVisible(autoGain_); addAndMakeVisible(mode_);
        mode_.setComponentID("analog-model");
        mode_.addItem("Tube", 1); mode_.addItem("Tape", 2); mode_.addItem("Transformer", 3); mode_.addItem("Solid State", 4);
        presentAttach_ = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor.state, "analogPresent", included_);
        onAttach_      = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor.state, "analogOn", enabled_);
        gainAttach_    = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor.state, "analogAutoGain", autoGain_);
        modeAttach_    = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(processor.state, "analogMode", mode_);
        addControl("DRIVE", "analogDrive"); addControl("BIAS", "analogBias"); addControl("TONE", "analogTone");
        addControl("COMPRESSION", "analogDynamics"); addControl("IMPACT", "analogImpact");
        addControl("DRY / WET", "analogMix"); addControl("OUTPUT", "analogOutput");
        included_.setTooltip("Analog Color is an optional post-chain processor after Harmonic Exciter.");
        mode_.setTooltip("Four original distinct saturation algorithms. These are not hardware circuit clones.");
    }
    ~AnalogColorPanel() override { setLookAndFeel(nullptr); }
    void update(const Processor::ResponseFrame& r) { reading_ = r.analog; repaint(); }

    void resized() override {
        included_.setBounds(20, 14, 114, 26); enabled_.setBounds(144, 14, 102, 26);
        autoGain_.setBounds(256, 14, 174, 26); mode_.setBounds(440, 14, 190, 26);
        postui::layout(getWidth(),getHeight(),(int)controls_.size(),4,[&](int i,int x,int y,int w,int h){
            controls_[i]->label.setBounds(x,y,w,20);controls_[i]->slider.setBounds(x,y+20,w,h-24);
            controls_[i]->slider.setTextBoxStyle(juce::Slider::TextBoxBelow,false,std::min(108,w-12),24);
        });
    }

    void paint(juce::Graphics& g) override {
        theme_.paintRecessedPanel(g, getLocalBounds().toFloat(), 6.f, true);
        postui::state(g,theme_,getWidth(),included_.getToggleState(),enabled_.getToggleState());
        g.setColour(StudioTheme::creamTitle);
        g.setFont(theme_.boldFont(16.f));
        StudioTheme::paintEngravedText(g, "ANALOG COLOR", { 20, 48, getWidth() - 40, 28 }, theme_.boldFont(16.f, 0.06f), StudioTheme::creamTitle, juce::Justification::left);
        g.setColour(StudioTheme::bronzeBorder.withAlpha(0.6f)); g.drawHorizontalLine(80, 18.f, static_cast<float>(getWidth() - 18));
        const int y=getHeight()-110;postui::row(g,theme_,getWidth(),y,{{"INPUT RMS",postui::db(reading_.inputRms)},{"OUTPUT RMS",postui::db(reading_.outputRms)},{"DELTA RMS",postui::db(reading_.deltaRms)}});
        StudioTheme::paintGlassScreen(g, { 20.f, static_cast<float>(y + 56), static_cast<float>(getWidth() - 40), 12.f }, 4.f);
        g.setColour(StudioTheme::amberGold);
        g.fillRoundedRectangle(21.f, static_cast<float>(y + 57), static_cast<float>(getWidth() - 42) * juce::jlimit(0.f, 1.f, reading_.deltaRms * 4.f), 10.f, 3.f);
        g.setColour(StudioTheme::mutedText); g.setFont(theme_.font(10.f));
        g.drawText("Experimental 1x: high-frequency aliasing possible. Processing after limiter may exceed sample-peak ceiling.",
                   20, getHeight() - 32, getWidth() - 40, 22, juce::Justification::left);
    }
};
