#pragma once
#include "StudioTheme.h"
// UI-only controls and plots. Receives coherent DSP snapshots from the editor FIFO.
class ModulePanel final : public juce::Component {
    Processor& processor;
    StudioTheme& theme;
    int kind;
    struct Control {
        juce::Label label;
        juce::Slider slider;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };
    juce::Viewport controlsViewport;
    juce::Component controlsContent;
    std::vector<std::unique_ptr<Control>> controls;
    juce::ToggleButton present{"In chain"}, enabled{"Active"}, monoBass{"Mono bass"}, mono{"Mono preview"}, bandOn{"Band active"};
    juce::ComboBox mode, bandChoice, profile, intensity;
    juce::ToggleButton tame{"Tame transients"}, stabilizerDelta{"Delta"}, dynamicsDelta{"Delta"};
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> tameAttachment, stabilizerDeltaAttachment, dynamicsDeltaAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> profileAttachment, intensityAttachment;
    std::unique_ptr<juce::ParameterAttachment> presenceAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> enabledAttachment, monoBassAttachment, monoAttachment, bandAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> modeAttachment;
    Processor::ResponseFrame frame;
    std::array<juce::Point<float>, 1024> scope{};
    std::array<std::array<float, 3>, 240> history{};
    size_t historyHead = 0, historyCount = 0;
    int selectedBand = 1;
    std::array<float, 512> stereoSpectrum{};
    int draggedSplit = -1;
    std::array<juce::TextButton, 4> bandPower, bandSolo;
    juce::ToggleButton deltaMonitor{"Delta"};
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> deltaAttachment;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>, 4> bandPowerAttachments, bandSoloAttachments;
    std::array<juce::Colour, 4> bandColours{
        juce::Colour(0xff8fd4a4), juce::Colour(0xffd7b16d), juce::Colour(0xff7ec5d9), juce::Colour(0xffc99be0)
    };
    juce::Rectangle<float> stereoPlot() const { return { 18.f, 76.f, getWidth() - 36.f, std::max(84.f, (getHeight() - 156.f) * .43f) }; }
    float stereoX(float hz) const {
        auto p = stereoPlot();
        return p.getX() + p.getWidth() * std::log(std::max(20.f, hz) / 20.f) / std::log(static_cast<float>(frame.rate * .5) / 20.f);
    }
    std::array<const char*, 3> splitIds{"stereoLowSplit", "stereoHighSplit", "stereoTopSplit"};
    const juce::Colour accent{StudioTheme::phosphorGreen}, gold{StudioTheme::amberGold}, muted{StudioTheme::mutedText};

    float value(const juce::String& id) const { return processor.state.getRawParameterValue(id)->load(); }

    void add(const char* name, const juce::String& id, const char* suffix = "") {
        auto control = std::make_unique<Control>();
        controlsContent.addAndMakeVisible(control->label);
        controlsContent.addAndMakeVisible(control->slider);
        control->label.setText(name, juce::dontSendNotification);
        control->label.setColour(juce::Label::textColourId, StudioTheme::creamTitle);
        control->slider.setSliderStyle(juce::Slider::LinearHorizontal);
        control->slider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 102, 24);
        control->slider.setTextValueSuffix(suffix);
        control->slider.setComponentID(id);
        control->slider.setTitle(name);
        control->slider.setDescription("Editable parameter value; drag or type.");
        control->slider.setWantsKeyboardFocus(true);
        if (kind == 0)
            control->slider.onDragStart = [this] {
                auto* p = processor.state.getParameter("deqBandOn" + juce::String(selectedBand));
                if (p->getValue() < .5f) {p->beginChangeGesture();p->setValueNotifyingHost(1.f);p->endChangeGesture();}
            };
        control->attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.state, id, control->slider);
        controls.push_back(std::move(control));
    }

    void bindBand() {
        static const std::array<const char*, 7> ids{"deqFreq", "deqGain", "deqQ", "deqThreshold", "deqRange", "deqAttack", "deqRelease"};
        for (size_t i = 0; i < controls.size(); ++i) {
            controls[i]->attachment.reset();
            controls[i]->slider.setComponentID(juce::String(ids[i]) + juce::String(selectedBand));
            controls[i]->attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                processor.state, juce::String(ids[i]) + juce::String(selectedBand), controls[i]->slider);
        }
        bandAttachment.reset();
        bandAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
            processor.state, "deqBandOn" + juce::String(selectedBand), bandOn);
    }

public:
    juce::Slider* controlForParameter(const juce::String& id) {
        for (auto& control : controls) if (control->slider.getComponentID() == id) return &control->slider;
        return nullptr;
    }

    ModulePanel(Processor& p, StudioTheme& t, int type) : processor(p), theme(t), kind(type) {
        setLookAndFeel(&theme);
        addAndMakeVisible(controlsViewport);
        controlsViewport.setViewedComponent(&controlsContent, false);
        controlsViewport.setScrollBarsShown(true, false);

        const char* presence = kind == 3 ? "stabilizerPresent" : kind == 0 ? "dynamicEqPresent" : (kind == 1 ? "dynamicsPresent" : "stereoPresent");
        const char* on       = kind == 3 ? "stabilizerOn"      : kind == 0 ? "dynamicEqOn"      : (kind == 1 ? "dynamicsOn"      : "stereoOn");
        addAndMakeVisible(present); addAndMakeVisible(enabled);
        present.setComponentID(juce::String(presence)); enabled.setComponentID(on);
        presenceAttachment = std::make_unique<juce::ParameterAttachment>(*processor.state.getParameter(presence),
            [this](float v) { present.setToggleState(v > .5f, juce::dontSendNotification); }, nullptr);
        presenceAttachment->sendInitialUpdate();
        enabledAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor.state, on, enabled);
        present.onClick = [this] { processor.setModulePresentUI(kind == 3 ? 5 : kind, present.getToggleState()); };
        // Presence and bypass are separate controls; host automation must not insert a removed module.
        present.setTooltip("Add or remove this processor from the signal chain. Settings are retained; changes crossfade.");
        enabled.setTooltip("Bypass this module independently without removing it. No added latency.");

        if (kind == 0) {
            add("Frequency", "deqFreq1", " Hz"); add("Static gain", "deqGain1", " dB"); add("Q", "deqQ1");
            add("Threshold", "deqThreshold1", " dBFS"); add("Dynamic range", "deqRange1", " dB");
            add("Attack", "deqAttack1", " ms"); add("Release", "deqRelease1", " ms");
            addAndMakeVisible(bandChoice); addAndMakeVisible(bandOn);
            for (int i = 1; i <= 3; ++i) bandChoice.addItem("Band " + juce::String(i), i);
            bandChoice.setSelectedId(1);
            bandChoice.onChange = [this] { selectedBand = juce::jlimit(1,3,bandChoice.getSelectedId()); bindBand(); repaint(); };
            bindBand();
        }
        if (kind == 1) {
            add("Threshold", "dynThreshold", " dBFS"); add("Ratio", "dynRatio", ":1");
            add("Upward maximum", "upwardAmount", " dB"); add("Upward threshold", "upwardThreshold", " dBFS");
            add("Attack", "dynAttack", " ms"); add("Release", "dynRelease", " ms");
            add("Knee", "dynKnee", " dB"); add("Makeup", "dynMakeup", " dB");
            add("Dry / wet", "dynMix"); add("Punch", "dynPunch", " %");
            addAndMakeVisible(mode); mode.addItem("Digital", 1); mode.addItem("Analog", 2);
            modeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(processor.state, "dynamicsMode", mode);
            mode.setTooltip("Digital: clean gain processing. Analog: slower detector, wider knee and the existing mild arctangent colour. No hardware-emulation or oversampling claim.");
            addAndMakeVisible(intensity); intensity.setComponentID("dynamics-intensity");
            for (const char* name : {"Legacy", "Clean", "Strong", "Extreme"}) intensity.addItem(name, intensity.getNumItems() + 1);
            intensityAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(processor.state, "dynamicsIntensity", intensity);
            intensity.setTooltip("Explicit gain-reduction profile. Legacy preserves old behavior; Strong and Extreme increase measured reduction without hidden makeup gain.");
            addAndMakeVisible(dynamicsDelta); dynamicsDelta.setComponentID("dynamics-delta");
            dynamicsDeltaAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor.state, "dynDelta", dynamicsDelta);
            dynamicsDelta.setTooltip("Listen to the exact processed-minus-input contribution after Dry/Wet.");
        }
        if (kind == 3) {
            add("Amount", "stabilizerAmount", " %"); add("Speed (slow at 100)", "stabilizerSpeed", " %");
            add("Smoothing", "stabilizerSmoothing", " %"); add("Low", "stabilizerLow", " %");
            add("Mid", "stabilizerMid", " %"); add("High", "stabilizerHigh", " %");
            addAndMakeVisible(mode); mode.addItem("Shape", 1); mode.addItem("Cut", 2);
            modeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(processor.state, "stabilizerMode", mode);
            addAndMakeVisible(profile); profile.addItem("Neutral", 1); profile.addItem("Electronic", 2); profile.addItem("Acoustic", 3);
            profileAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(processor.state, "stabilizerProfile", profile);
            addAndMakeVisible(intensity); intensity.setComponentID("stabilizer-intensity");
            for (const char* name : {"Legacy", "Clean", "Strong", "Extreme"}) intensity.addItem(name, intensity.getNumItems() + 1);
            intensityAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(processor.state, "stabilizerIntensity", intensity);
            intensity.setTooltip("Bounded correction authority. Legacy preserves old presets; Clean, Strong and Extreme add spectral-support and continuous transient protection.");
            addAndMakeVisible(tame); addAndMakeVisible(stabilizerDelta);
            tameAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor.state, "stabilizerTame", tame);
            stabilizerDeltaAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor.state, "stabilizerDelta", stabilizerDelta);
        }
        if (kind == 2) {
            add("Low width", "stereoLowWidth", " x"); add("Mid width", "stereoMidWidth", " x");
            add("High width", "stereoHighWidth", " x"); add("Air width", "stereoAirWidth", " x");
            add("Low split", "stereoLowSplit", " Hz"); add("Mid split", "stereoHighSplit", " Hz");
            add("Top split", "stereoTopSplit", " Hz"); add("Balance", "stereoBalance");
            add("Amount", "stereoAmount"); add("Stereoize", "stereoizeAmount");
            controls.back()->slider.setTooltip("Optional bass-protected Mid-to-Side phase rotation. 0 preserves legacy width. Added Side cancels in mono; stereo level and peaks can rise. Use Mono preview to compare.");
            addAndMakeVisible(monoBass); addAndMakeVisible(mono);
            monoBassAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor.state, "stereoMonoBass", monoBass);
            monoAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor.state, "stereoMono", mono);
            addAndMakeVisible(deltaMonitor);
            deltaAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor.state, "stereoDelta", deltaMonitor);
            for (size_t i = 0; i < 4; ++i) {
                auto suffix = juce::String(static_cast<int>(i) + 1);
                for (auto* b : {&bandPower[i], &bandSolo[i]}) { controlsContent.addAndMakeVisible(b); b->setClickingTogglesState(true); }
                bandPower[i].setButtonText("On"); bandSolo[i].setButtonText("S");
                bandPower[i].setTitle("Stereo band "+suffix+" processing");bandSolo[i].setTitle("Stereo band "+suffix+" solo");
                bandPower[i].setComponentID("stereo-band-on-"+suffix);bandSolo[i].setComponentID("stereo-band-solo-"+suffix);
                bandPower[i].setTooltip("Band processing on/off; disabled width returns to unity.");
                bandSolo[i].setTooltip("Audition this frequency band. Multiple solos may be combined.");
                bandPowerAttachments[i] = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor.state, "stereoBandOn" + suffix, bandPower[i]);
                bandSoloAttachments[i] = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor.state, "stereoSolo" + suffix, bandSolo[i]);
            }
        }
    }

    ~ModulePanel() override { endSplit(); controlsViewport.setViewedComponent(nullptr, false); setLookAndFeel(nullptr); }
    void updateSpectrum(const std::array<float, 512>& values) { stereoSpectrum = values; }
    void fadeSpectrum(){for(auto& v:stereoSpectrum)v*=.78f;repaint();}
    void visibilityChanged() override {if(!isVisible())endSplit();}

    void mouseDown(const juce::MouseEvent& event) override {
        if (kind != 2 || event.mods.isPopupMenu()) return;
        endSplit();
        auto p = stereoPlot();
        if (!p.expanded(0, 14).contains(event.position)) return;
        for (int i = 0; i < 3; ++i)
            if (std::abs(event.position.x - stereoX(value(splitIds[i]))) < 14) {
                draggedSplit = i;
                processor.beginUiTransaction("Stereo crossover");
                processor.state.getParameter(splitIds[i])->beginChangeGesture();
                break;
            }
    }

    void mouseDrag(const juce::MouseEvent& event) override {
        if (draggedSplit < 0) return;
        auto p = stereoPlot();
        auto* parameter = processor.state.getParameter(splitIds[draggedSplit]);
        float hz = 20.f * std::pow(static_cast<float>(frame.rate * .5) / 20.f, std::clamp((event.position.x - p.getX()) / p.getWidth(), 0.f, 1.f));
        auto range = parameter->getNormalisableRange();
        hz = std::clamp(hz, range.start, range.end);
        parameter->setValueNotifyingHost(parameter->convertTo0to1(hz));
        repaint();
    }

    void mouseUp(const juce::MouseEvent&) override {endSplit();}
    void endSplit() {
        if (draggedSplit >= 0) {
            processor.state.getParameter(splitIds[draggedSplit])->endChangeGesture();
            processor.finishUiTransaction();
            draggedSplit = -1;
        }
    }

    void updateScope(const std::array<juce::Point<float>, 1024>& points) { scope = points; }
    void update(const Processor::ResponseFrame& f) {
        frame = f;
        if(kind==1){history[historyHead] = { f.dynamics.reduction, f.dynamics.upward, f.dynamics.punch };
        historyHead = (historyHead + 1) % history.size();
        historyCount = std::min(history.size(), historyCount + 1);}
        if(isVisible())repaint();
    }

    void resized() override {
        present.setBounds(getWidth() - 220, 10, 104, 26);
        enabled.setBounds(getWidth() - 108, 10, 96, 26);
        const int side = std::min(340, getWidth() / 2 - 20);
        const int left = getWidth() - side - 14;
        const int row = kind == 2 ? 52 : juce::jlimit(44, 72, (getHeight()-140)/std::max(1, static_cast<int>(controls.size())));
        controlsViewport.setBounds(left + 12, 86, side - 24, getHeight() - 140);
        controlsContent.setSize(side - 40, static_cast<int>(controls.size()) * row);
        controlsViewport.setScrollBarThickness(10);
        for (size_t i = 0; i < controls.size(); ++i) {
            int y = static_cast<int>(i) * row;
            controls[i]->label.setBounds(0, y, side - 40, 18);
            controls[i]->slider.setBounds(0, y + 19, side - 40, std::min(32,row-21));
        }
        if (kind == 2) {
            controlsViewport.setBounds(18, static_cast<int>(stereoPlot().getBottom()) + 30, static_cast<int>(getWidth() * .44f), getHeight() - static_cast<int>(stereoPlot().getBottom()) - 82);
            controlsContent.setSize(controlsViewport.getWidth() - 14, controlsViewport.getHeight());
            const int column = controlsContent.getWidth() / 4;
            for (size_t i = 0; i < controls.size(); ++i) {
                auto& c = *controls[i];
                c.label.setVisible(i < 4); c.slider.setVisible(i < 4);
                if (i < 4) {
                    c.label.setBounds(static_cast<int>(i) * column, 0, column, 20);
                    c.slider.setSliderStyle(juce::Slider::LinearVertical);
                    c.slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, column - 8, 22);
                    c.slider.setColour(juce::Slider::trackColourId, bandColours[i]);
                    c.slider.setColour(juce::Slider::thumbColourId, bandColours[i]);
                    c.slider.setBounds(static_cast<int>(i) * column + 4, 52, column - 8, controlsContent.getHeight() - 54);
                    bandPower[i].setBounds(static_cast<int>(i) * column + 3, 23, column / 2 - 4, 22);
                    bandSolo[i].setBounds(static_cast<int>(i) * column + column / 2 + 1, 23, column / 2 - 4, 22);
                }
            }
            for (int i : {7, 8, 9}) { addAndMakeVisible(controls[i]->label); addAndMakeVisible(controls[i]->slider); }
            controls[7]->label.setBounds(getWidth() - 275, 44, 68, 24);
            controls[7]->slider.setTextBoxStyle(juce::Slider::TextBoxRight,false,64,22);
            controls[7]->slider.setBounds(getWidth() - 205, 44, 186, 24);
            controls[8]->label.setBounds(300, getHeight() - 42, 58, 26);
            controls[8]->slider.setBounds(358, getHeight() - 42, (getWidth() - 404) / 2 - 26, 26);
            controls[8]->slider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 48, 22);
            controls[9]->slider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 48, 22);
            controls[9]->label.setBounds(getWidth() / 2 + 164, getHeight() - 42, 65, 26);
            controls[9]->slider.setBounds(getWidth() / 2 + 229, getHeight() - 42, getWidth() / 2 - 248, 26);
            deltaMonitor.setBounds(280, 10, 86, 26);
            monoBass.setBounds(18, getHeight() - 42, 134, 26);
            mono.setBounds(156, getHeight() - 42, 140, 26);
        }
        mode.setBounds(left + 12, 48, (kind == 3 ? (side - 36) / 3 : kind == 1 ? (side - 30) / 2 : side - 24), 26);
        if (kind == 1) {
            intensity.setBounds(left + side / 2, 48, side / 2 - 12, 26);
            dynamicsDelta.setBounds(getWidth() - 106, getHeight() - 40, 92, 26);
        }
        if (kind == 3) {
            const int column = (side - 36) / 3;
            profile.setBounds(left + 18 + column, 48, column, 26);
            intensity.setBounds(left + 24 + column * 2, 48, column, 26);
            tame.setBounds(left + 12, getHeight() - 40, side - 108, 26);
            stabilizerDelta.setBounds(getWidth() - 106, getHeight() - 40, 92, 26);
        }
        bandChoice.setBounds(left + 12, 48, side / 2 - 12, 26);
        bandOn.setBounds(left + side / 2 + 6, 48, side / 2 - 18, 26);
        if (kind != 2) {
            monoBass.setBounds(left + 12, getHeight() - 40, side / 2 - 12, 26);
            mono.setBounds(left + side / 2 + 6, getHeight() - 40, side / 2 - 18, 26);
        }
    }

    void paint(juce::Graphics& g) override {
        theme.paintRecessedPanel(g, getLocalBounds().toFloat(), 6.f, true);
        g.setColour(StudioTheme::creamTitle);
        g.setFont(theme.boldFont(15.f));
        StudioTheme::paintEngravedText(g, kind == 3 ? "STABILIZER" : kind == 0 ? "DYNAMIC EQ" : (kind == 1 ? "SMART DYNAMICS" : "STEREO ARCHITECT"),
                   { 18, 8, getWidth() - 260, 28 }, theme.boldFont(15.5f, 0.06f), StudioTheme::creamTitle, juce::Justification::left);

        const int side = std::min(340, getWidth() / 2 - 20);
        const float right = getWidth() - side - 14.f;
        const float plotWidth = right - 26.f;

        if (kind != 2) {
            StudioTheme::paintGlassScreen(g, { 16.f, 44.f, plotWidth, getHeight() - 78.f }, 5.f);
            theme.paintRecessedPanel(g,{right,42.f,static_cast<float>(side),getHeight()-56.f},5.f,false);
        }

        g.setColour(muted);
        g.setFont(theme.font(10.f));
        g.drawText(kind==2?"Drag the crossover markers to adjust bands. Mono and Delta are monitoring controls.":"Module settings remain available when bypassed. Chain order is edited in EQ view.",
                   18, getHeight() - 26, getWidth() - 36, 18, juce::Justification::left);

        if (kind == 3) {
            const float x = 44.f, y = 96.f, w = plotWidth - 46.f, h = getHeight() - 196.f;
            g.setColour(muted);
            g.drawText("Actual adaptive response  /  octave-band DSP", 28, 54, static_cast<int>(plotWidth) - 24, 20, juce::Justification::left);
            g.setFont(theme.font(9.5f));
            for (int db = -12; db <= 12; db += 3) {
                float yy = y + h * .5f - db * h / 24.f;
                g.setColour(db == 0 ? accent.withAlpha(.42f) : muted.withAlpha(.12f));
                g.drawLine(x, yy, x + w, yy);
                g.setColour(muted);
                g.drawText(juce::String(db), 18, static_cast<int>(yy) - 7, 22, 14, juce::Justification::right);
            }
            for (float hz : {40.f, 100.f, 300.f, 1000.f, 3000.f, 10000.f}) {
                if(hz>frame.rate*.5)continue;
                float xx = x + w * std::log(hz / 20.f) / std::log(static_cast<float>(frame.rate * .5) / 20.f);
                g.setColour(muted.withAlpha(.12f));
                g.drawLine(xx, y, xx, y + h);
                g.setColour(muted);
                g.drawText(hz >= 1000.f ? juce::String(hz / 1000.f, 0) + "k" : juce::String(hz, 0), static_cast<int>(xx) - 18, static_cast<int>(y + h) + 4, 36, 16, juce::Justification::centred);
            }
            juce::Path path;
            for (int i = 0; i < 400; ++i) {
                double hz = 20.0 * std::pow(frame.rate * .5 / 20.0, i / 399.0);
                std::complex<double> transfer{1.0, 0.0};
                for (const auto& filter : frame.stabilizerBands) transfer *= filter.response(frame.rate, hz);
                transfer = (1.0 - frame.stabilizerMix) + static_cast<double>(frame.stabilizerMix) * transfer;
                float db = static_cast<float>(20.0 * std::log10(std::max(1e-12, std::abs(transfer))));
                float xx = x + w * i / 399.f, yy = y + h * .5f - std::clamp(db, -12.f, 12.f) * h / 24.f;
                if (i == 0) path.startNewSubPath(xx, yy); else path.lineTo(xx, yy);
            }
            g.setColour(accent);
            g.strokePath(path, juce::PathStrokeType(2.f));
            g.setColour(muted);
            g.drawText("Shape: bounded cuts/boosts    Cut: attenuation only", 28, getHeight() - 62, static_cast<int>(plotWidth) - 24, 18, juce::Justification::left);
        }
        if (kind == 1) {
            const float x = 44.f, y = 84.f, w = plotWidth - 46.f, h = std::max(50.f, (getHeight() - 176.f) * .56f);
            auto px = [&](float db) { return x + w * (db + 60.f) / 60.f; };
            auto py = [&](float db) { return y + h - h * (std::clamp(db, -60.f, 12.f) + 60.f) / 72.f; };
            g.setColour(muted);
            g.drawText("TRANSFER  /  input vs output dBFS (before colour)", 28, 54, static_cast<int>(plotWidth) - 24, 18, juce::Justification::left);
            for (int db = -60; db <= 0; db += 12) {
                g.setColour(muted.withAlpha(.15f));
                g.drawLine(px(static_cast<float>(db)), y, px(static_cast<float>(db)), y + h);
                g.drawLine(x, py(static_cast<float>(db)), x + w, py(static_cast<float>(db)));
            }
            g.setColour(muted);
            g.setFont(theme.font(9.5f));
            for (int db = -60; db <= 0; db += 12)
                g.drawText(juce::String(db), static_cast<int>(px(static_cast<float>(db))) - 16, static_cast<int>(y + h) + 3, 32, 14, juce::Justification::centred);
            const int intensityMode = std::clamp(static_cast<int>(value("dynamicsIntensity")), 0, 3);
            const float grScale = std::array<float, 4>{1.f, .8f, 1.4f, 1.9f}[intensityMode];
            const float upScale = std::array<float, 4>{1.f, .85f, 1.2f, 1.45f}[intensityMode];
            juce::Path path;
            for (int i = 0; i <= 120; ++i) {
                float in = -60.f + i * .5f;
                float out = in - masterlab::SmartCompressor::reduction(in, value("dynThreshold"), value("dynRatio"), value("dynKnee") + (value("dynamicsMode") > .5f ? 3.f : 0.f)) * grScale
                          + masterlab::SmartCompressor::upward(in, value("upwardThreshold"), value("upwardAmount")) * upScale + value("dynMakeup");
                float outMixed = in + 20.f * std::log10(std::max(1e-9f, 1.f - value("dynMix") + value("dynMix") * masterlab::dbGain(out - in)));
                if (i == 0) path.startNewSubPath(px(in), py(outMixed)); else path.lineTo(px(in), py(outMixed));
            }
            g.setColour(muted.withAlpha(.45f)); g.drawLine(px(-60.f),py(-60.f),px(0.f),py(0.f),1.f);
            g.setFont(theme.font(9.f));for(int db=-60;db<=0;db+=12){g.setColour(muted);g.drawText(juce::String(db),18,(int)py((float)db)-7,24,14,juce::Justification::right);}
            g.setColour(accent); g.strokePath(path, juce::PathStrokeType(2.f));
            g.setColour(gold); float input = std::clamp(frame.dynamics.inputDb, -60.f, 0.f);
            g.drawVerticalLine(static_cast<int>(px(input)), y, y + h);
            const float historyY = y + h + 38.f, historyH = std::max(24.f, getHeight() - historyY - 64.f);
            StudioTheme::paintGlassScreen(g,{x-8.f,historyY-3.f,w+14.f,historyH+9.f},4.f);
            for(int db : {0,6,12,18}) { const float yy=historyY+historyH-db*historyH/18.f;g.setColour(muted.withAlpha(.15f));g.drawHorizontalLine(static_cast<int>(yy),x,x+w); }
            g.setColour(muted); g.drawText("Gain history / GUI snapshots", 28, static_cast<int>(historyY) - 20, static_cast<int>(plotWidth) - 24, 18, juce::Justification::left);
            for (int c = 0; c < 3; ++c) {
                juce::Path line;
                for (size_t i = 0; i < historyCount; ++i) {
                    auto item = history[(historyHead + history.size() - historyCount + i) % history.size()];
                    float xx = x + w * i / std::max<size_t>(1, historyCount - 1);
                    float yy = historyY + historyH - std::clamp(item[c] / 18.f, 0.f, 1.f) * historyH;
                    if (i == 0) line.startNewSubPath(xx, yy); else line.lineTo(xx, yy);
                }
                g.setColour(c == 0 ? gold : (c == 1 ? accent : juce::Colour(0xff7ec5d9)));
                g.strokePath(line, juce::PathStrokeType(1.6f));
            }
            g.setColour(gold); g.drawText("Down " + juce::String(frame.dynamics.reduction, 1) + " dB", 28, getHeight() - 54, 145, 18, juce::Justification::left);
            g.setColour(accent); g.drawText("Up " + juce::String(frame.dynamics.upward, 1) + " dB", 180, getHeight() - 54, 145, 18, juce::Justification::left);
            g.setColour(juce::Colour(0xff7ec5d9));g.drawText("Punch "+juce::String(frame.dynamics.punch,1)+" dB",330,getHeight()-54,155,18,juce::Justification::left);
        }
        if (kind == 2) {
            const auto p = stereoPlot();
            StudioTheme::paintGlassScreen(g, p, 5.f);
            std::array<float, 5> edges{p.getX(), stereoX(value(splitIds[0])), stereoX(value(splitIds[1])), stereoX(value(splitIds[2])), p.getRight()};
            for(auto& edge:edges)edge=juce::jlimit(p.getX(),p.getRight(),edge);
            std::sort(edges.begin()+1,edges.end()-1);
            for (int band = 0; band < 4; ++band) {
                g.setColour(bandColours[band].withAlpha(.05f));
                g.fillRect(edges[band], p.getY(), edges[band + 1] - edges[band], p.getHeight());
            }
            g.setFont(theme.font(9.5f));
            for (float hz : {20.f, 60.f, 100.f, 300.f, 1000.f, 3000.f, 10000.f, 20000.f}) {
                if (hz > frame.rate * .5) continue;
                float x = stereoX(hz);
                g.setColour(muted.withAlpha(.13f));
                g.drawVerticalLine(static_cast<int>(x), p.getY(), p.getBottom());
                g.setColour(muted);
                g.drawText(hz >= 1000.f ? juce::String(hz / 1000.f, 0) + "k" : juce::String(hz, 0), static_cast<int>(x) - 18, static_cast<int>(p.getBottom()) + 3, 36, 15, juce::Justification::centred);
            }
            for (int db = -90; db <= 0; db += 30) {
                g.setColour(muted.withAlpha(.1f));
                float y = p.getBottom() - p.getHeight() * (db + 100.f) / 100.f;
                g.drawHorizontalLine(static_cast<int>(y), p.getX(), p.getRight());
            }
            juce::Path spec;
            for (size_t i = 0; i < stereoSpectrum.size(); ++i) {
                float x = p.getX() + p.getWidth() * i / (stereoSpectrum.size() - 1);
                float db = masterlab::levelDb(stereoSpectrum[i]);
                float y = p.getBottom() - p.getHeight() * std::clamp((db + 100.f) / 100.f, 0.f, 1.f);
                if (i == 0) spec.startNewSubPath(x, y); else spec.lineTo(x, y);
            }
            auto fill = spec; fill.lineTo(p.getRight(), p.getBottom()); fill.lineTo(p.getX(), p.getBottom()); fill.closeSubPath();
            g.setColour(accent.withAlpha(.12f)); g.fillPath(fill);
            g.setColour(accent.withAlpha(.72f)); g.strokePath(spec, juce::PathStrokeType(1.3f));
            for (int i = 0; i < 3; ++i) {
                float x = edges[i + 1];
                g.setColour(bandColours[i]);
                g.drawVerticalLine(static_cast<int>(x), p.getY(), p.getBottom());
                g.fillRoundedRectangle(x - 5.f, p.getY() - 6.f, 10.f, 20.f, 4.f);
                g.setColour(StudioTheme::creamTitle);
                g.drawText(juce::String(value(splitIds[i]), 0) + " Hz", static_cast<int>(x) - 42, static_cast<int>(p.getY()) + 16, 84, 16, juce::Justification::centred);
            }
            g.setColour(muted); g.setFont(theme.font(10.5f));
            g.drawText((value("stereoPresent") < .5f ? "REMOVED FROM CHAIN" : value("stereoOn") < .5f ? "BYPASSED" : value("routingMode") > .5f ? "ACTIVE / PARALLEL: branch averaged" : "ACTIVE / SERIAL"),
                       22, 46, getWidth() - 320, 20, juce::Justification::left);

            const float sx = getWidth() * .49f, sy = p.getBottom() + 30.f, sw = getWidth() - sx - 20.f, sh = getHeight() - sy - 50.f;
            const float cx = sx + sw * .5f, cy = sy + sh - 32.f, radius = std::max(20.f, std::min(sw * .42f, sh - 56.f));
            StudioTheme::paintGlassScreen(g, { sx, sy, sw, sh }, 5.f);
            g.setColour(StudioTheme::creamTitle); g.setFont(theme.boldFont(10.f));
            g.drawText("OUTPUT VECTORSCOPE", static_cast<int>(sx) + 12, static_cast<int>(sy) + 7, static_cast<int>(sw) - 24, 18, juce::Justification::left);
            juce::Path arc;
            for (int i = 0; i <= 100; ++i) {
                float a = juce::MathConstants<float>::pi * i / 100.f;
                float x = cx - radius * std::cos(a), y = cy - radius * std::sin(a);
                if (i == 0) arc.startNewSubPath(x, y); else arc.lineTo(x, y);
            }
            arc.closeSubPath();
            g.setColour(muted.withAlpha(.25f)); g.strokePath(arc, juce::PathStrokeType(1.f));
            g.drawLine(cx, cy, cx, cy - radius);
            g.drawLine(cx - radius * .7071f, cy - radius * .7071f, cx, cy);
            g.drawLine(cx + radius * .7071f, cy - radius * .7071f, cx, cy);
            g.setColour(accent.withAlpha(.5f));
            for (auto pt : scope) {
                if(std::abs(pt.x)+std::abs(pt.y)<.0001f)continue;
                float s = std::clamp(-pt.x * .5f, -1.f, 1.f), m = std::clamp(std::abs(pt.y) * .5f, 0.f, 1.f);
                if (s * s + m * m > 1.f) { float n = 1.f / std::sqrt(s * s + m * m); s *= n; m *= n; }
                g.fillEllipse(cx + s * radius - 1.f, cy - m * radius - 1.f, 2.f, 2.f);
            }
            const float corr = std::clamp(frame.outputReading.correlation, -1.f, 1.f);
            g.setColour(muted.withAlpha(.25f)); g.fillRoundedRectangle(sx + 16.f, sy + sh - 16.f, sw - 32.f, 5.f, 2.f);
            g.setColour(corr < 0.f ? StudioTheme::clipRed : accent); g.fillEllipse(sx + 16.f + (sw - 32.f) * (corr + 1.f) * .5f - 4.f, sy + sh - 18.f, 9.f, 9.f);
            g.setColour(muted); g.setFont(theme.font(10.f));
            g.drawText((corr < 0.f ? "CHECK MONO / C " : "Correlation ") + juce::String(corr, 3), static_cast<int>(sx) + 14, static_cast<int>(sy + sh) - 38, static_cast<int>(sw) - 28, 18, juce::Justification::left);
            for (int band = 0; band < 4; ++band) {
                g.setColour(bandColours[band]); g.setFont(theme.font(9.5f));
                float x = 18.f + band * (getWidth() * .44f - 14.f) / 4.f;
                g.drawFittedText("W " + juce::String(frame.stereo.width[band], 2) + " / C " + juce::String(frame.stereo.correlation[band], 2),
                                 static_cast<int>(x), static_cast<int>(p.getBottom()) + 15, static_cast<int>((getWidth() * .44f - 14.f) / 4.f) - 2, 16, juce::Justification::centred, 1);
            }
        }
        if (kind == 0) {
            g.setColour(muted);
            g.drawText("Live filter response  /  gold: selected band", 28, 54, static_cast<int>(plotWidth) - 24, 18, juce::Justification::left);
            const float x = 42.f, y = 90.f, w = plotWidth - 40.f, h = std::max(50.f, getHeight() - 216.f);
            for (int db = -12; db <= 12; db += 6) {
                float yy = y + h * .5f - db * h / 24.f;
                g.setColour(db == 0 ? accent.withAlpha(.42f) : muted.withAlpha(.15f));
                g.drawLine(x, yy, x + w, yy);
                g.setColour(muted);
                g.drawText(juce::String(db), 18, static_cast<int>(yy) - 7, 20, 14, juce::Justification::right);
            }
            g.setColour(muted);
            g.drawText("20 Hz", 42, static_cast<int>(y + h) + 2, 60, 16, juce::Justification::left);
            g.drawText("Nyquist", static_cast<int>(x + w) - 65, static_cast<int>(y + h) + 2, 65, 16, juce::Justification::right);
            for (int band = 0; band < 3; ++band) {
                juce::Path path;
                for (int i = 0; i < 256; ++i) {
                    double hz = 20.0 * std::pow(frame.rate * .5 / 20.0, i / 255.0);
                    float db = static_cast<float>(20.0 * std::log10(std::max(1e-9, std::abs((1.0 - frame.dynamicBlends[band]) + static_cast<double>(frame.dynamicBlends[band]) * frame.dynamicBands[band].response(frame.rate, hz)))));
                    float yy = y + h * .5f - std::clamp(db, -12.f, 12.f) * h / 24.f;
                    if (i == 0) path.startNewSubPath(x, yy); else path.lineTo(x + w * i / 255.f, yy);
                }
                g.setColour(juce::Colour(std::array<juce::uint32, 3>{0xffd7b16d, 0xff8fd4a4, 0xffc99be0}[static_cast<size_t>(band)]).withAlpha(band == selectedBand - 1 ? 1.f : .65f));
                g.strokePath(path, juce::PathStrokeType(2.f));
                const auto bandColour=juce::Colour(std::array<juce::uint32,3>{0xffd7b16d,0xff8fd4a4,0xffc99be0}[static_cast<size_t>(band)]);
                const float cell=(plotWidth-34.f)/3.f;
                const juce::Rectangle<float> card(28.f+band*cell,y+h+24.f,cell-8.f,50.f);
                StudioTheme::paintGlassScreen(g,card,4.f);
                g.setColour(bandColour);g.setFont(theme.boldFont(10.f));
                g.drawFittedText("BAND "+juce::String(band+1),card.toNearestInt().withHeight(20),juce::Justification::centred,1);
                g.setColour(StudioTheme::creamTitle);g.setFont(theme.boldFont(14.f));
                g.drawFittedText(juce::String(frame.dynamicGain[band],1)+" dB",card.toNearestInt().withTrimmedTop(20),juce::Justification::centred,1);
            }
        }
    }
};
