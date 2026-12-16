#pragma once
#include "UI/PostChainUI.h"
#include <memory>
#include <vector>
// Fixed-latency post-chain safety stage. All host parameter attachments are real.
class FinalTruePeakPanel final : public juce::Component {
    Processor& processor_;
    StudioTheme& theme_;
    juce::ToggleButton included_{"In chain"}, enabled_{"Active"};
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> includedAttachment_, enabledAttachment_;
    struct Knob {
        juce::Label name;
        juce::Slider slider;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };
    std::vector<std::unique_ptr<Knob>> knobs_;
    masterlab::FinalTruePeakReading reading_{};

    void addKnob(const char* caption, const char* parameter) {
        auto k = std::make_unique<Knob>();
        k->name.setText(caption, juce::dontSendNotification);
        k->name.setJustificationType(juce::Justification::centred);
        k->name.setColour(juce::Label::textColourId, StudioTheme::creamTitle);
        k->slider.setComponentID(parameter);
        postui::nameControl(k->slider,k->name.getText());
        k->slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        k->slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 120, 26);
        k->slider.setColour(juce::Slider::rotarySliderFillColourId, StudioTheme::phosphorGreen);
        addAndMakeVisible(k->name); addAndMakeVisible(k->slider);
        k->attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor_.state, parameter, k->slider);
        knobs_.push_back(std::move(k));
    }

public:
    FinalTruePeakPanel(Processor& p, StudioTheme& t) : processor_(p), theme_(t) {
        setLookAndFeel(&theme_); setComponentID("final-true-peak-panel");
        included_.setComponentID("true-peak-present"); enabled_.setComponentID("true-peak-enabled");
        addAndMakeVisible(included_); addAndMakeVisible(enabled_);
        includedAttachment_ = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(p.state, "truePeakPresent", included_);
        enabledAttachment_  = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(p.state, "truePeakOn", enabled_);
        addKnob("CEILING dBTP (TARGET)", "truePeakCeiling");
        addKnob("RELEASE ms", "truePeakRelease");
        addKnob("DRIVE dB", "truePeakDrive");
        included_.setTooltip("Adds final limiter after every other DSP stage. Host latency includes fixed 128 samples even when off.");
    }
    ~FinalTruePeakPanel() override { setLookAndFeel(nullptr); }
    void update(const Processor::ResponseFrame& response) { reading_ = response.truePeak; repaint(); }

    void resized() override {
        included_.setBounds(20, 14, 114, 26); enabled_.setBounds(144, 14, 104, 26);
        postui::layout(getWidth(),getHeight(),(int)knobs_.size(),3,[&](int i,int x,int y,int w,int h){
            knobs_[i]->name.setBounds(x,y,w,20);knobs_[i]->slider.setBounds(x,y+20,w,h-24);
            knobs_[i]->slider.setTextBoxStyle(juce::Slider::TextBoxBelow,false,std::min(108,w-12),24);
        });
    }

    void paint(juce::Graphics& g) override {
        theme_.paintRecessedPanel(g, getLocalBounds().toFloat(), 6.f, true);
        postui::state(g,theme_,getWidth(),included_.getToggleState(),enabled_.getToggleState());
        g.setColour(StudioTheme::creamTitle);
        g.setFont(theme_.boldFont(16.f));
        StudioTheme::paintEngravedText(g, "FINAL TRUE-PEAK", { 20, 48, getWidth() - 40, 28 }, theme_.boldFont(16.f, 0.06f), StudioTheme::creamTitle, juce::Justification::left);
        g.setColour(StudioTheme::bronzeBorder.withAlpha(0.6f)); g.drawHorizontalLine(80, 18.f, static_cast<float>(getWidth() - 18));
        g.setColour(StudioTheme::creamText); g.setFont(theme_.font(12.f));
        const int y=getHeight()-126;postui::row(g,theme_,getWidth(),y,{{"INPUT TP ESTIMATE",postui::db(reading_.detectedTruePeak)},{"OUTPUT SAMPLE PEAK",postui::db(reading_.outputSamplePeak)},{"GAIN REDUCTION",juce::String(reading_.gainReductionDb,1)+" dB"}});
        StudioTheme::paintGlassScreen(g, { 20.f, static_cast<float>(y + 56), static_cast<float>(getWidth() - 40), 14.f }, 4.f);
        g.setColour(StudioTheme::phosphorGreen);
        g.fillRoundedRectangle(21.f, static_cast<float>(y + 57), static_cast<float>(getWidth() - 42) * juce::jlimit(0.f, 1.f, reading_.gainReductionDb / 18.f), 12.f, 3.f);
        g.setColour(StudioTheme::mutedText); g.setFont(theme_.font(10.f));
        g.drawText("Experimental 4x detector, 128 samples fixed PDC. Reconstructed output ceiling is not yet formally certified.",
                   20, y + 83, getWidth() - 40, 24, juce::Justification::left);
    }
};
