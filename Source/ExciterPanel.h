#pragma once
#include "UI/PostChainUI.h"
// Hybrid Studio — phase 3A post-chain Harmonic Exciter controls.
// Include after Processor has been declared.
#include <array>
#include <memory>
#include <vector>
#include <utility>
class ExciterPanel final : public juce::Component {
    Processor& processor;
    StudioTheme& theme;
    juce::TextButton qualityButton;
    void refreshQuality(){
        const int activeQ=processor.activeExciterQuality.load(), requestedQ=processor.requestedExciterQuality.load();
        const auto label=[](int q){return q?juce::String(q)+"x":juce::String("LEGACY");};
        qualityButton.setButtonText("OS: "+label(activeQ)+(activeQ==requestedQ?juce::String():" > "+label(requestedQ)));
    }
    juce::ToggleButton inChain{"In chain"}, active{"Active"};
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> presenceAttachment, activeAttachment;
    struct Knob {
        juce::Label label;
        juce::Slider slider;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };
    std::vector<std::unique_ptr<Knob>> knobs;
    masterlab::HarmonicExciterReading reading{};

    void addKnob(const juce::String& label, const char* id) {
        auto knob = std::make_unique<Knob>();
        knob->label.setText(label, juce::dontSendNotification);
        knob->label.setJustificationType(juce::Justification::centred);
        knob->label.setColour(juce::Label::textColourId, StudioTheme::creamTitle);
        knob->slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        knob->slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 108, 26);
        knob->slider.setComponentID(id);
        postui::nameControl(knob->slider,knob->label.getText());
        knob->slider.setColour(juce::Slider::rotarySliderFillColourId, StudioTheme::phosphorGreen);
        addAndMakeVisible(knob->label); addAndMakeVisible(knob->slider);
        knob->attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.state, id, knob->slider);
        knobs.push_back(std::move(knob));
    }

public:
    ExciterPanel(Processor& p, StudioTheme& t) : processor(p), theme(t) {
        setComponentID("harmonic-exciter-panel");
        setLookAndFeel(&theme);
        addAndMakeVisible(inChain); addAndMakeVisible(active);
        addAndMakeVisible(qualityButton);qualityButton.setComponentID("exciter-quality");qualityButton.setTitle("Exciter oversampling quality");
        qualityButton.setTooltip("Cycle Legacy, 1x, 2x, 4x and 8x. Prepared 1x-8x modes warm up and crossfade during processing. Entering or leaving Legacy requires host prepare or project reload. Only the exciter is oversampled.");
        qualityButton.onClick=[this]{const int q=processor.requestedExciterQuality.load();processor.requestExciterQuality(q==0?1:q==8?0:q*2);refreshQuality();};refreshQuality();
        inChain.setComponentID("exciter-present"); active.setComponentID("exciter-active");
        presenceAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(p.state, "exciterPresent", inChain);
        activeAttachment   = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(p.state, "exciterOn", active);
        inChain.setTooltip("Adds a dedicated Harmonic Exciter after the legacy 6-module chain. It is not an adjustable parallel branch.");
        active.setTooltip("Bypass the post-chain Harmonic Exciter without discarding settings.");
        for (const auto& entry : std::array<std::pair<const char*, const char*>, 10>{{
            {"LOW", "exciterAmountLow"}, {"MID", "exciterAmountMid"},
            {"HIGH", "exciterAmountHigh"}, {"AIR", "exciterAmountAir"},
            {"EVEN H2", "exciterEven"}, {"ODD H3", "exciterOdd"},
            {"DRIVE dB", "exciterDrive"}, {"IMPACT", "exciterImpact"}, {"DRY / WET", "exciterMix"}, {"OUTPUT dB", "exciterOutput"}
        }}) addKnob(entry.first, entry.second);
    }
    ~ExciterPanel() override { setLookAndFeel(nullptr); }
    void update(const Processor::ResponseFrame& frame) { reading = frame.exciter; refreshQuality(); repaint(); }
    juce::Slider* controlForParameter(const juce::String& id) {
        for (auto& knob : knobs) if (knob->slider.getComponentID() == id) return &knob->slider;
        return nullptr;
    }

    void resized() override {
        inChain.setBounds(20, 14, 114, 26); active.setBounds(142, 14, 90, 26);
        qualityButton.setBounds(235,14,std::min(154,std::max(0,getWidth()-465)),26);
        postui::layout(getWidth(),getHeight(),(int)knobs.size(),5,[&](int i,int x,int y,int w,int h){
            knobs[i]->label.setBounds(x,y,w,20);knobs[i]->slider.setBounds(x,y+20,w,h-24);
            knobs[i]->slider.setTextBoxStyle(juce::Slider::TextBoxBelow,false,std::min(108,w-12),24);
        });
    }

    void paint(juce::Graphics& g) override {
        theme.paintRecessedPanel(g, getLocalBounds().toFloat(), 6.f, true);
        postui::state(g,theme,getWidth(),inChain.getToggleState(),active.getToggleState());
        g.setColour(StudioTheme::creamTitle); g.setFont(theme.boldFont(16.f));
        StudioTheme::paintEngravedText(g, "HARMONIC EXCITER", { 20, 46, getWidth() - 40, 26 }, theme.boldFont(16.f, 0.06f), StudioTheme::creamTitle, juce::Justification::left);
        g.setColour(StudioTheme::bronzeBorder.withAlpha(0.6f)); g.drawHorizontalLine(76, 18.f, static_cast<float>(getWidth() - 18));
        g.setFont(theme.font(10.5f)); g.setColour(StudioTheme::mutedText);

        const int y = getHeight() - 106;
        g.drawText("GENERATED HARMONICS / RMS dBFS", 20, y, getWidth() - 40, 20, juce::Justification::left);
        const std::array<juce::Colour, 4> colours{
            StudioTheme::phosphorGreen, StudioTheme::amberGold, juce::Colour(0xff7ec5d9), juce::Colour(0xffc99be0)};
        for (int i = 0; i < 4; ++i) {
            const int w = (getWidth() - 40) / 4, x = 20 + i * w;
            const float level = reading.generatedRms[static_cast<size_t>(i)];
            const float scaled = juce::jlimit(0.f, 1.f, (juce::Decibels::gainToDecibels(level,-60.f)+60.f)/60.f);
            StudioTheme::paintGlassScreen(g, { static_cast<float>(x), static_cast<float>(y + 24), static_cast<float>(w - 8), 11.f }, 3.f);
            g.setColour(colours[static_cast<size_t>(i)]);
            g.fillRoundedRectangle(static_cast<float>(x + 1), static_cast<float>(y + 25), static_cast<float>(w - 10) * scaled, 9.f, 2.5f);
            g.setFont(theme.font(10.f));g.drawFittedText(juce::String(std::array<const char*,4>{"LOW","MID","HIGH","AIR"}[i])+"  "+postui::db(level),x,y+37,w-8,18,juce::Justification::left,1);
        }
        g.setColour(StudioTheme::mutedText); g.setFont(theme.font(10.f));
        g.drawFittedText(processor.qualityChanging.load()?"QUALITY TRANSITION - warming and crossfading at fixed latency.":processor.requestedExciterQuality.load()!=processor.activeExciterQuality.load()?((processor.requestedExciterQuality.load()==0||processor.activeExciterQuality.load()==0)?"QUALITY PENDING - reload or reprepare to enter/leave Legacy.":"QUALITY PENDING - play audio to warm and switch."):"Exciter quality only. Final true-peak protection is a separate downstream module.",20,getHeight()-30,getWidth()-40,20,juce::Justification::left,1);
    }
};
