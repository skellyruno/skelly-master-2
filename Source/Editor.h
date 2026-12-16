#pragma once
#include "Analysis.h"
#include "StudioTheme.h"
#include "UI/OGMachinedSkull.h"
#include "ModulePanel.h"
#include "ParallelPanel.h"
#include "ExciterPanel.h"
#include "AnalogColorPanel.h"
#include "BassArchitectPanel.h"
#include "TransientSculptorPanel.h"
#include "FinalTruePeakPanel.h"
#include "UI/ModuleBrowser.h"

// Included after Processor. GUI work and FFT never run in the audio callback.
class Editor final : public juce::AudioProcessorEditor,
                     public juce::DragAndDropContainer,
                     public juce::DragAndDropTarget,
                     private juce::Timer {
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboAttachment  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    Processor& processor;
    StudioTheme theme;
    ModuleBrowser browser{theme};
    std::array<std::unique_ptr<ModulePanel>, 4> modulePanels;
    ExciterPanel exciterPanel;
    AnalogColorPanel analogPanel;
    BassArchitectPanel bassPanel;
    TransientSculptorPanel transientPanel;
    FinalTruePeakPanel truePeakPanel;
    ParallelPanel parallelPanel;

    juce::TextButton dynamicView{"Dynamic EQ"}, dynamicsView{"Dynamics"}, stereoView{"Stereo"}, stabilizerView{"Stabilizer"}, modulesButton{"+ Modules"};
    int moduleView = -1, chainDragKind = -1, chainHover = -1, chainMouseHover = -1, bandStripHover = -1;
    bool rstHover = false, powerHover = false;
    float peakHoldDb = -100.f;
    double peakHoldTime = 0.0;
    bool chainDragging = false, showingParallel = false, showingExciter = false, showingAnalog = false, showingBass = false, showingTransient = false, showingTruePeak = false;
    juce::ComboBox routingChoice;
    std::unique_ptr<ComboAttachment> routingAttachment;

    // Layout geometry helpers (responsive from 750x550 up to 2000x1400)
    static constexpr int headerH = 46;
    static constexpr int navY    = 50;
    static constexpr int navH    = 34;
    static constexpr int bodyY   = 92;
    static constexpr int footerH = 24;

    int margin() const { return getWidth() < 900 ? 10 : 14; }
    int chainWidth() const { return juce::jlimit(134, 174, static_cast<int>(getWidth() * 0.145f)); }
    int meterWidth() const { return juce::jlimit(176, 214, static_cast<int>(getWidth() * 0.178f)); }
    int dockHeight() const { return juce::jlimit(156, 224, static_cast<int>(getHeight() * 0.275f)); }
    int footerY() const { return getHeight() - footerH - 6; }
    int dockTop() const { return footerY() - 8 - dockHeight(); }

    juce::Rectangle<float> chainBayRect() const {
        const float m = static_cast<float>(margin());
        return { m, static_cast<float>(bodyY), static_cast<float>(chainWidth()), static_cast<float>(dockTop() - 8 - bodyY) };
    }
    juce::Rectangle<float> meterBayRect() const {
        const float m = static_cast<float>(margin());
        const float w = static_cast<float>(meterWidth());
        return { static_cast<float>(getWidth()) - m - w, static_cast<float>(bodyY), w, static_cast<float>(footerY() - 8 - bodyY) };
    }
    juce::Rectangle<float> centerBayRect() const {
        const auto left = chainBayRect();
        const auto right = meterBayRect();
        const float gap = 8.f;
        return { left.getRight() + gap, static_cast<float>(bodyY), std::max(220.f, right.getX() - left.getRight() - gap * 2.f), left.getHeight() };
    }
    juce::Rectangle<float> dockRect() const {
        const float m = static_cast<float>(margin());
        const auto right = meterBayRect();
        return { m, static_cast<float>(dockTop()), std::max(300.f, right.getX() - m - 8.f), static_cast<float>(dockHeight()) };
    }
    juce::Rectangle<float> footerRect() const {
        const float m = static_cast<float>(margin());
        return { m, static_cast<float>(footerY()), static_cast<float>(getWidth()) - m * 2.f, static_cast<float>(footerH) };
    }
    float bandStripLabelWidth() const { return centerBayRect().getWidth()<610.f ? 0.f : 46.f; }
    juce::Rectangle<float> bandStripRect() const {
        const auto c = centerBayRect();
        return { c.getX() + 10.f, c.getBottom() - 28.f, c.getWidth() - 20.f, 20.f };
    }
    juce::Rectangle<float> meterResetRect() const {
        const auto bay = meterBayRect();
        const float maxR = std::min((bay.getWidth() - 52.f) * 0.5f, bay.getHeight() * 0.122f);
        const float radius = std::max(26.f, maxR);
        const float cy = bay.getY() + 32.f + radius;
        const float corrY = cy + radius + 12.f;
        const float corrBot = corrY + 17.f + 7.f;
        const float readY = corrBot + 15.f;
        const float lufsBot = readY + 13.f + 28.f;
        return { bay.getRight() - 48.f, lufsBot + 4.f, 34.f, 16.f };
    }
    juce::Rectangle<float> masterPowerRect() const {
        const float px = static_cast<float>(getWidth() - 28), py = 23.f;
        return { px - 15.f, py - 15.f, 30.f, 30.f };
    }

    bool headerPowerAvailable() const { return showingEqWorkspace() || showingLimiterWorkspace(); }
    bool headerPowerOn() const {
        if (!headerPowerAvailable()) return false;
        const bool lim=showingLimiterWorkspace();
        return processor.state.getRawParameterValue(lim?"lim":"eq")->load()>.5f && processor.state.getRawParameterValue(lim?"limPresent":"eqPresent")->load()>.5f;
    }
    bool showingEqWorkspace() const {
        return moduleView < 0 && !showingParallel && !showingExciter && !showingAnalog
            && !showingBass && !showingTransient && !showingTruePeak
            && !showingBrain && !showingInspector && !showingLimiter;
    }
    bool showingLimiterWorkspace() const {
        return moduleView < 0 && !showingParallel && !showingExciter && !showingAnalog
            && !showingBass && !showingTransient && !showingTruePeak
            && !showingBrain && !showingInspector && showingLimiter;
    }

    std::vector<int> chainModules() const {
        std::vector<int> result;
        const auto order = masterlab::decodeOrder(static_cast<int>(processor.state.getRawParameterValue("chainOrder")->load()),
                                                  processor.state.getRawParameterValue("order")->load() > .5f);
        for (int kind : order)
            if (processor.state.getRawParameterValue(std::array<const char*, 6>{
                "dynamicEqPresent", "dynamicsPresent", "stereoPresent", "eqPresent", "limPresent", "stabilizerPresent"}[kind])->load() > .5f)
                result.push_back(kind);
        return result;
    }

    juce::Rectangle<float> chainCardRect(size_t index, size_t count) const {
        const auto bay = chainBayRect();
        const float top = bay.getY() + 28.f;
        const float avail = std::max(40.f, bay.getHeight() - 62.f);
        const float gap = 6.f;
        const float maxH = 38.f;
        const float h = std::min(maxH, std::max(22.f, (avail - gap * static_cast<float>(std::max<size_t>(1, count) - 1)) / static_cast<float>(std::max<size_t>(1, count))));
        return { bay.getX() + 8.f, top + static_cast<float>(index) * (h + gap), bay.getWidth() - 16.f, h };
    }

    int chainAtPoint(juce::Point<float> pt) const {
        if (!showingEqWorkspace() && !showingLimiterWorkspace()) return -1;
        const auto list = chainModules();
        for (size_t i = 0; i < list.size(); ++i)
            if (chainCardRect(i, list.size()).contains(pt))
                return list[i];
        return -1;
    }

    void hideModules() {
        browser.dismiss();
        showingTruePeak = false; truePeakPanel.setVisible(false);
        showingTransient = false; transientPanel.setVisible(false);
        showingBass = false; bassPanel.setVisible(false);
        showingAnalog = false; analogPanel.setVisible(false);
        showingExciter = false; exciterPanel.setVisible(false);
        moduleView = -1;
        for (auto& modulePanel : modulePanels) if (modulePanel) modulePanel->setVisible(false);
        dynamicView.setToggleState(false, juce::dontSendNotification);
        dynamicsView.setToggleState(false, juce::dontSendNotification);
        stereoView.setToggleState(false, juce::dontSendNotification);
        stabilizerView.setToggleState(false, juce::dontSendNotification);
    }

    void showModule(int kind) {
        showInspector();
        resetMetersButton.setVisible(false);
        showingInspector = false;
        inspectorView.setToggleState(false, juce::dontSendNotification);
        moduleView = kind;
        modulePanels[static_cast<size_t>(kind)]->setVisible(true);
        std::array<juce::TextButton*, 4>{&dynamicView, &dynamicsView, &stereoView, &stabilizerView}[static_cast<size_t>(kind)]->setToggleState(true, juce::dontSendNotification);
        repaint();
    }

    void toggleParameter(const char* id) {
        auto* parameter = processor.state.getParameter(id);
        processor.beginUiTransaction("Module chain");
        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost(parameter->getValue() > .5f ? 0.f : 1.f);
        parameter->endChangeGesture();
        processor.finishUiTransaction();
        repaint();
    }

    juce::TooltipWindow tooltips{this, 600};
    juce::ComboBox bandChoice, fftChoice, typeChoice;
    juce::ToggleButton bandEnabled{"BAND"};
    std::unique_ptr<ComboAttachment> typeAttachment;
    std::unique_ptr<ButtonAttachment> bandEnabledAttachment;
    juce::TextButton resetMetersButton{"RESET METERS"};
    juce::TextButton undoButton{"UNDO"}, redoButton{"REDO"}, presetButton{"PRESETS"}, auditionButton{"A/B: OFF"}, learnButton{"LEARN"};
    std::unique_ptr<juce::FileChooser> presetChooser;
    juce::String lastPresetName;
    juce::File lastPresetDirectory;
    bool presetDialogOpen=false;
    juce::TextButton eqView{"EQ"}, limiterView{"LIMITER"}, inspectorView{"INSPECTOR"}, brainView{"BRAIN"};
    bool showingLimiter = false, showingInspector = false, showingBrain = false;
    juce::ComboBox brainGenre, brainStyle, brainDuration;
    juce::Slider brainTarget, brainCeiling, brainIntensity, brainRefAmount;
    std::array<juce::Label, 6> brainLabels;
    juce::ToggleButton brainEq{"EQ"}, brainLimiter{"Limiter"};
    juce::TextButton brainModulesButton{"Processors..."};
    bool brainUseStabilizer = true, brainAutomatic = true, brainUseStereo = true, brainUseDynamics = true, brainUseDynamicEq = true;
    juce::TextButton brainAnalyse{"Analyse audio"}, brainApply{"Apply changes"}, brainRefCapture{"CAPTURE REF"}, brainRefMatch{"MATCH REF"}, brainRefFile{"IMPORT REF"}, brainCharacter{"EQ ONLY"}, brainSaveProfile{"SAVE PROFILE"}, brainExportAB{"EXPORT A/B"};
    juce::TextEditor brainReport;
    double brainProgress = 0;
    juce::String brainProgressText;
    juce::String previousBrainReport;
    masterlab::BrainSnapshot brainSnapshot;
    bool brainControlsUpdating = false;
    std::array<masterlab::LimiterFrame, 1000> limiterHistory{};
    size_t historyHead = 0, historyCount = 0;
    double lastLimiterUpdate = 0;

    void showLimiter(bool enabled) {
        hideModules(); endDrag(); setBrainVisible(false);
        parallelPanel.setVisible(false); showingParallel = false;
        resetMetersButton.setVisible(false); showingInspector = false;
        showingLimiter = enabled;
        inspectorView.setToggleState(false, juce::dontSendNotification);
        for (auto* component : std::array<juce::Component*, 11>{
            &bandChoice, &fftChoice, &frequency, &gain, &quality, &frequencyLabel, &gainLabel, &qualityLabel, &eqEnabled, &ceiling, &ceilingLabel})
            component->setVisible(!enabled);
        typeChoice.setVisible(!enabled);
        bandEnabled.setVisible(!enabled);
        ceiling.setVisible(true); ceilingLabel.setVisible(true);
        limiterEnabled.setVisible(enabled);
        drive.setVisible(enabled); driveLabel.setVisible(enabled);
        release.setVisible(enabled); releaseLabel.setVisible(enabled);
        eqView.setToggleState(!enabled, juce::dontSendNotification);
        limiterView.setToggleState(enabled, juce::dontSendNotification);
        repaint();
    }

    void showInspector() {
        hideModules(); endDrag(); setBrainVisible(false);
        parallelPanel.setVisible(false); showingParallel = false;
        resetMetersButton.setVisible(true);
        showingInspector = true; showingLimiter = false;
        for (auto* component : std::initializer_list<juce::Component*>{
            &frequency, &gain, &quality, &ceiling, &drive, &release,
            &frequencyLabel, &gainLabel, &qualityLabel, &ceilingLabel, &driveLabel, &releaseLabel,
            &bandChoice, &fftChoice, &typeChoice, &bandEnabled, &eqEnabled, &limiterEnabled})
            component->setVisible(false);
        eqView.setToggleState(false, juce::dontSendNotification);
        limiterView.setToggleState(false, juce::dontSendNotification);
        inspectorView.setToggleState(true, juce::dontSendNotification);
        repaint();
    }

    void showFinalTruePeak() { showInspector(); resetMetersButton.setVisible(false); showingInspector = false; inspectorView.setToggleState(false, juce::dontSendNotification); showingTruePeak = true; truePeakPanel.setVisible(true); repaint(); }
    void showTransient()     { showInspector(); resetMetersButton.setVisible(false); showingInspector = false; inspectorView.setToggleState(false, juce::dontSendNotification); showingTransient = true; transientPanel.setVisible(true); repaint(); }
    void showBass()          { showInspector(); resetMetersButton.setVisible(false); showingInspector = false; inspectorView.setToggleState(false, juce::dontSendNotification); showingBass = true; bassPanel.setVisible(true); repaint(); }
    void showAnalog()        { showInspector(); resetMetersButton.setVisible(false); showingInspector = false; inspectorView.setToggleState(false, juce::dontSendNotification); showingAnalog = true; analogPanel.setVisible(true); repaint(); }
    void showExciter()       { showInspector(); resetMetersButton.setVisible(false); showingInspector = false; inspectorView.setToggleState(false, juce::dontSendNotification); showingExciter = true; exciterPanel.setVisible(true); repaint(); }
    void showParallel()      { showInspector(); resetMetersButton.setVisible(false); showingInspector = false; inspectorView.setToggleState(false, juce::dontSendNotification); showingParallel = true; parallelPanel.setVisible(true); repaint(); }

    void setBrainVisible(bool visible) {
        showingBrain = visible;
        brainView.setToggleState(visible, juce::dontSendNotification);
        for (auto* component : std::initializer_list<juce::Component*>{
            &brainGenre, &brainStyle, &brainDuration, &brainTarget, &brainCeiling, &brainIntensity,
            &brainModulesButton, &brainAnalyse, &brainApply, &brainReport, &brainRefCapture, &brainRefMatch, &brainRefFile, &brainRefAmount, &brainCharacter, &brainSaveProfile, &brainExportAB})
            component->setVisible(visible);
        for (auto& label : brainLabels) label.setVisible(visible);
    }

    void showBrain() {
        showInspector(); resetMetersButton.setVisible(false);
        showingInspector = false; inspectorView.setToggleState(false, juce::dontSendNotification);
        setBrainVisible(true); refreshBrain(); repaint();
    }

    masterlab::BrainConfig brainConfig() {
        masterlab::BrainConfig config;
        config.genre = brainGenre.getSelectedId() - 1;
        config.style = brainStyle.getSelectedId() - 1;
        config.seconds = brainDuration.getSelectedId();
        config.targetLufs = static_cast<float>(brainTarget.getValue());
        config.ceiling = static_cast<float>(brainCeiling.getValue());
        config.intensity = static_cast<float>(brainIntensity.getValue());
        config.useEq = brainEq.getToggleState();
        config.useLimiter = brainLimiter.getToggleState();
        config.useStabilizer = brainUseStabilizer;
        config.automaticModules = brainAutomatic;
        config.useStereo = brainUseStereo;
        config.useDynamics = brainUseDynamics;
        config.useDynamicEq = brainUseDynamicEq;
        config.referenceMatch=brainRefMatch.getToggleState();config.referenceCharacter=config.referenceMatch&&brainCharacter.getToggleState();config.referenceAmount=static_cast<float>(brainRefAmount.getValue()/100.);
        if(config.referenceMatch){config.reference=processor.brain.readUI().reference;config.useEq=true;config.useLimiter=config.useStereo=config.useDynamics=config.useDynamicEq=config.useStabilizer=false;config.automaticModules=false;}
        return config;
    }

    static bool learnActive(masterlab::BrainPhase phase) {return phase==masterlab::BrainPhase::Pending||phase==masterlab::BrainPhase::Analysing||phase==masterlab::BrainPhase::Validating;}
    void refreshLearnHeader(masterlab::BrainPhase phase) {
        const bool active=learnActive(phase);
        const juce::String label=active?"LEARNING":phase==masterlab::BrainPhase::Ready?"REVIEW":"LEARN";
        if(learnButton.getButtonText()!=label)learnButton.setButtonText(label);
        learnButton.setToggleState(active||phase==masterlab::BrainPhase::Ready,juce::dontSendNotification);
    }
    void refreshBrain() {
        brainSnapshot = processor.brain.readUI();
        const auto& snapshot = brainSnapshot;
        refreshLearnHeader(snapshot.phase==masterlab::BrainPhase::Ready&&!snapshot.proposal.previewVerified?masterlab::BrainPhase::Idle:snapshot.phase);
        const bool active = snapshot.phase == masterlab::BrainPhase::Pending
                         || snapshot.phase == masterlab::BrainPhase::Analysing
                         || snapshot.phase == masterlab::BrainPhase::Validating;
        brainProgress = active ? snapshot.progress
                               : ((snapshot.phase == masterlab::BrainPhase::Ready || snapshot.phase == masterlab::BrainPhase::Applied) ? 1.0 : 0.0);
        brainProgressText = snapshot.phase==masterlab::BrainPhase::Failed?"ANALYSIS FAILED":snapshot.phase==masterlab::BrainPhase::Cancelled?"CANCELLED":snapshot.phase==masterlab::BrainPhase::Applied?"APPLIED":snapshot.phase == masterlab::BrainPhase::Validating ? (snapshot.config.captureReference?"READING LOCAL REFERENCE":"VERIFYING ACTUAL DSP")
                          : active ? juce::String(snapshot.progress * 100, 0) + "% AUDIO CAPTURED"
                                   : (brainProgress == 1.0 ? "ANALYSIS COMPLETE" : "READY TO ANALYSE");
        brainModulesButton.setButtonText(juce::String(
            static_cast<int>(snapshot.config.useStabilizer) + static_cast<int>(snapshot.config.useEq)
            + static_cast<int>(snapshot.config.useLimiter) + static_cast<int>(snapshot.config.useStereo)
            + static_cast<int>(snapshot.config.useDynamics) + static_cast<int>(snapshot.config.useDynamicEq)) + " allowed");
        const bool refMode=brainRefMatch.getToggleState();
        const bool audioUnavailable=!processor.audioPrepared.load();
        const bool qualityPending=processor.qualityChanging.load()||processor.requestedExciterQuality.load()!=processor.activeExciterQuality.load();
        brainAnalyse.setButtonText(active ? "CANCEL" : audioUnavailable?"AUDIO STOPPED":qualityPending?"QUALITY PENDING":refMode?"LEARN / MATCH":"LEARN MIX");
        brainAnalyse.setEnabled(active||(!audioUnavailable&&!qualityPending));
        brainRefCapture.setEnabled(!active&&!audioUnavailable&&!qualityPending);brainRefFile.setEnabled(!active);brainSaveProfile.setVisible(showingBrain);brainSaveProfile.setEnabled(!active&&masterlab::validMasterCharacter(snapshot.reference.character));brainRefMatch.setEnabled(!active&&snapshot.reference.valid);
        brainRefMatch.setButtonText(refMode?"MATCH: ON":"MATCH REF");
        if(!masterlab::validMasterCharacter(snapshot.reference.character))brainCharacter.setToggleState(false,juce::dontSendNotification);brainCharacter.setVisible(showingBrain&&refMode);brainCharacter.setEnabled(!active&&masterlab::validMasterCharacter(snapshot.reference.character));brainCharacter.setButtonText(brainCharacter.getToggleState()?"EQ + CHARACTER":"EQ ONLY");
        brainTarget.setVisible(showingBrain&&!refMode);brainLabels[2].setText(refMode?"Match scope":"Target loudness",juce::dontSendNotification);
        for (auto* component : std::initializer_list<juce::Component*>{
            &brainGenre, &brainStyle, &brainDuration, &brainTarget, &brainCeiling, &brainIntensity, &brainModulesButton})
            component->setEnabled(!active);
        if(refMode)for(auto* component:std::initializer_list<juce::Component*>{&brainGenre,&brainTarget,&brainCeiling,&brainModulesButton})component->setEnabled(false);
        brainCeiling.setVisible(showingBrain&&!refMode);brainRefAmount.setVisible(showingBrain&&refMode);brainRefAmount.setEnabled(!active);
        brainLabels[3].setText(refMode?"Reference correction limit":"Output ceiling",juce::dontSendNotification);
        if(refMode)brainModulesButton.setButtonText(brainCharacter.getToggleState()?"EQ / COMP / STEREO":"EQ only");
        const bool stale = processor.brainStaleUI();
        brainExportAB.setVisible(showingBrain);brainExportAB.setEnabled(snapshot.auditionAvailable&&!stale);
        brainApply.setEnabled(snapshot.phase == masterlab::BrainPhase::Ready && snapshot.proposal.valid && snapshot.proposal.previewVerified && !stale);

        juce::String report = juce::String(snapshot.message) + "\n";
        if(processor.qualityChanging.load()||processor.requestedExciterQuality.load()!=processor.activeExciterQuality.load())report += "\nQUALITY PENDING: finish the exciter quality change before LEARN or Apply.\n";
        if(snapshot.reference.valid)report += "\nSTORED REFERENCE: "+juce::String(snapshot.reference.seconds,1)+" s | "+lufsText(snapshot.reference.integrated)+" LUFS-I | five-band energy. Save Profile to keep it.\n";
        if(snapshot.reference.character.valid){const auto& c=snapshot.reference.character;report += "CHARACTER TARGET: "+juce::String(c.crestDb,1)+" dB crest | "+juce::String(c.sidePercent,1)+"% side energy | "+juce::String(c.spreadDb,1)+" dB short-window spread.\n";}
        if(refMode)report += (brainCharacter.getToggleState()?"SCOPE: EQ + compression + stereo (experimental). Limiter, routing and color unchanged.\n":"SCOPE: EQ only. Other processors unchanged.\n") + juce::String("EQ cap +/- ")+juce::String(3*brainRefAmount.getValue()/100.,2)+" dB per band. Amount limits correction; not wet/dry.\n";
        if (active && !(snapshot.config.captureReference&&snapshot.phase==masterlab::BrainPhase::Validating))
            report += "Audio captured: " + juce::String(snapshot.progress * snapshot.config.seconds, 1) + " / " + juce::String(snapshot.config.seconds) + " s. If playback stops, analysis waits.\n";
        if (snapshot.phase == masterlab::BrainPhase::Ready || snapshot.phase == masterlab::BrainPhase::Applied) {
            const auto& f = snapshot.features; const auto& p = snapshot.proposal;
            report += "\nINPUT: " + lufsText(f.integrated) + " LUFS-I   |   peak " + dbText(f.peak) + " dBFS   |   correlation " + juce::String(f.correlation, 3) + "\n";
            report += "Captured " + juce::String(f.seconds, 1) + " s.";
            if(!snapshot.config.referenceMatch&&!snapshot.config.captureReference)report += " Target " + juce::String(snapshot.config.targetLufs, 1) + " LUFS.";
            report += "\n";
            if(p.referenceCandidates)report += "\nTRAINING SEARCH: "+juce::String(p.referenceCandidates)+" candidates | "+juce::String(p.referenceTrainingBefore,2)+" -> "+juce::String(p.referenceTrainingAfter,2)+" dB RMS | selected scale "+juce::String(p.referenceScale,2)+"x. Holdout not used for selection.\n";
            if(snapshot.auditionAvailable)report += "\nA/B READY: export the baseline then proposed master, with measured attenuation-only loudness matching. No host parameters changed.\n";
            if(p.characterCandidates)report += "\nCHARACTER SEARCH: "+juce::String(p.characterCandidates)+" candidates | holdout "+juce::String(p.characterBefore,3)+" -> "+juce::String(p.characterAfter,3)+" (lower is better).\n";
            if(p.referencePreviewMeasured)report += "\nHELD-OUT OUTPUT TONAL ERROR: "+juce::String(p.referenceErrorBefore,2)+" -> "+juce::String(p.referenceErrorAfter,2)+" dB RMS.\n";
            if(p.referenceBefore.valid&&p.referenceAfter.valid&&snapshot.reference.character.valid){
                const auto& a=p.referenceBefore;const auto& b=p.referenceAfter;const auto& t=snapshot.reference.character;
                report += "\nCHARACTER (holdout: before / after / target):\n";
                auto metric=[&](const juce::String& label,float x,float y,float z){report += label+": "+juce::String(x,1)+" / "+juce::String(y,1)+" / "+juce::String(z,1)+"\n";};
                metric("LUFS-I",a.lufs,b.lufs,t.lufs);metric("Crest dB",a.crestDb,b.crestDb,t.crestDb);metric("Side energy %",a.sidePercent,b.sidePercent,t.sidePercent);metric("400 ms spread dB",a.spreadDb,b.spreadDb,t.spreadDb);
                report += p.characterMatched?"Character candidate passed the independent holdout.\n":"Descriptive measurements; no character match approved.\n";
            }
            if (p.previewVerified)
                report += "\nDSP PREVIEW: " + juce::String(p.previewLufs, 1) + " LUFS | Peak " + juce::String(20 * std::log10(std::max(1e-9f, p.previewPeak)), 1)
                       + " dBFS | section spread " + juce::String(p.previewSectionSpread, 1) + " dB | limiter GR p95 " + juce::String(p.previewGr95, 1) + " dB\n";
            if (p.valid && !snapshot.config.referenceCharacter) {
                report += "\nPROPOSED EQ (dB): ";
                for (float gVal : p.gains) report += juce::String(gVal, 1) + " dB   ";
                report += (snapshot.config.referenceMatch?"\nExisting limiter drive: ":"\nLimiter drive: ") + juce::String(p.drive, 1) + " dB. Estimated EQ level change: " + juce::String(p.eqEstimate, 1) + " dB.\n";
            }
            if (p.targetShares[0] > 0 && !snapshot.config.referenceCharacter) {
                report += snapshot.config.referenceMatch ? "\nTONAL ENERGY %: input / reference / EQ estimate\n" : "\nTONAL ENERGY %: input / genre target / EQ estimate\n";
                constexpr std::array<const char*, 5> regions{"20-80 Hz", "80-250 Hz", "250 Hz-2 kHz", "2-6 kHz", "6-20 kHz"};
                for (size_t i = 0; i < 5; ++i)
                    report += juce::String(regions[i]) + ": " + juce::String(100 * p.shares[i], 1) + " / "
                           + juce::String(100 * p.targetShares[i], 1) + " / " + juce::String(100 * p.estimatedShares[i], 1) + "\n";
                report += "Static EQ estimate models the proposed filter response; DSP PREVIEW measures the full chain separately. Target may be measured reference or a heuristic; estimate is not a verified sound match.\n";
            }
            if(p.characterMatched){report += "\nVERIFIED CHANGES:\n";for(const auto& c:p.changes)report += juce::String(c.first)+": "+juce::String(c.second,2)+"\n";}
            auto proposed = [&](const std::string& id) { for (const auto& ch : p.changes) if (ch.first == id) return ch.second; return 0.f; };
            if (p.valid && !snapshot.config.referenceMatch) {
                report += "\nPROPOSED CHAIN: "; int number = 0;
                for (auto entry : std::array<std::pair<const char*, const char*>, 6>{{
                    {"stabilizerPresent", "Stabilizer"}, {"dynamicEqPresent", "Dynamic EQ"}, {"dynamicsPresent", "Dynamics"},
                    {"stereoPresent", "Imager"}, {"eqPresent", "EQ"}, {"limPresent", "Limiter"}}})
                    if (proposed(entry.first) > .5f) { if (number++) report += " > "; report += entry.second; }
                if (!number) report += "No additional processing needed";
                report += "\n";
            }
            if (p.valid && !snapshot.config.referenceMatch && snapshot.config.useStereo) {
                report += "\nSTEREO PROPOSAL: widths (low/mid/high/air) ";
                for (const char* id : {"stereoLowWidth", "stereoMidWidth", "stereoHighWidth", "stereoAirWidth"})
                    report += juce::String(proposed(id), 2) + " x  ";
                report += "\nMono bass: " + juce::String(proposed("stereoMonoBass") > .5f ? "on" : "off") + ". Low split: " + juce::String(proposed("stereoLowSplit"), 0) + " Hz.\nMeasured band correlation: ";
                for (float c : f.bandCorrelation) report += juce::String(c, 2) + "  ";
                report += "\n";
            }
            if (p.valid && !snapshot.config.referenceMatch && snapshot.config.useDynamics)
                report += "\nCOMPRESSOR PROPOSAL: " + juce::String(proposed("dynamicsMode") > .5f ? "Analog" : "Digital")
                       + "; threshold " + juce::String(proposed("dynThreshold"), 1) + " dBFS; ratio " + juce::String(proposed("dynRatio"), 2)
                       + ":1; attack " + juce::String(proposed("dynAttack"), 0) + " ms; release " + juce::String(proposed("dynRelease"), 0)
                       + " ms.\nUpward max " + juce::String(proposed("upwardAmount"), 1) + " dB below " + juce::String(proposed("upwardThreshold"), 1)
                       + " dBFS; knee 6 dB; makeup " + juce::String(proposed("dynMakeup"), 1) + " dB; wet 100%.\n";
            if (p.valid && !snapshot.config.referenceMatch && snapshot.config.useDynamicEq) {
                report += "\nDYNAMIC EQ PROPOSAL: adaptive frequency, Q and detector threshold.\n";
                for (int band = 1; band <= 3; ++band) {
                    auto suffix = std::to_string(band);
                    report += juce::String(proposed("deqFreq" + suffix), 0) + " Hz: range " + juce::String(proposed("deqRange" + suffix), 1)
                           + " dB; Q " + juce::String(proposed("deqQ" + suffix), 2) + "; threshold " + juce::String(proposed("deqThreshold" + suffix), 1) + " dBFS.\n";
                }
            }
            for (const auto& line : p.reasons) report += "\n" + juce::String(line) + "\n";
            for (const auto& line : p.warnings) report += "\nNOTE: " + juce::String(line) + "\n";
            if (stale && snapshot.phase == masterlab::BrainPhase::Ready)
                report = "SETTINGS CHANGED: reanalyse before Apply.\n\n" + report;
        }
        if (report != previousBrainReport) { brainReport.setText(report, false); previousBrainReport = report; }
    }

    void paintBrain(juce::Graphics& g) {
        const float m = static_cast<float>(margin());
        const float top = static_cast<float>(bodyY);
        const float w = static_cast<float>(getWidth()) - m * 2.f;

        theme.paintRecessedPanel(g, { m, top, w, 174.f }, 6.f, true);
        g.setColour(StudioTheme::creamTitle);
        g.setFont(theme.boldFont(12.f));
        g.drawText("SKELL LEARN  /  MASTER BRAIN", static_cast<int>(m) + 18, static_cast<int>(top) + 8, static_cast<int>(w) - 527, 18, juce::Justification::left);

        // Progress bar inside dark glass
        const juce::Rectangle<float> progRect(m + 18.f, top + 144.f, w - 36.f, 18.f);
        StudioTheme::paintGlassScreen(g, progRect, 4.f);
        if (brainProgress > 0) {
            g.setColour(StudioTheme::phosphorGreen.withAlpha(0.38f));
            g.fillRoundedRectangle(progRect.withWidth(progRect.getWidth() * static_cast<float>(brainProgress)), 4.f);
        }
        g.setColour(StudioTheme::creamText);
        g.setFont(theme.font(10.5f));
        g.drawFittedText(brainProgressText, progRect.toNearestInt().reduced(6,1), juce::Justification::centred,1);

        const float cardsTop = top + 184.f;
        const float cardsH = std::max(140.f, static_cast<float>(footerY() - 48) - cardsTop);
        const float cardW = std::clamp(w * 0.48f, 260.f, 580.f);
        theme.paintRecessedPanel(g, { m, cardsTop, cardW, cardsH }, 6.f, true);
        theme.paintRecessedPanel(g, { m + cardW + 10.f, cardsTop, w - cardW - 10.f, cardsH }, 6.f, true);

        g.setColour(StudioTheme::creamTitle);
        g.setFont(theme.boldFont(11.f));
        g.drawText("REVIEW  /  MEASURED EVIDENCE",static_cast<int>(m+cardW+22),static_cast<int>(cardsTop)+8,static_cast<int>(w-cardW-34),18,juce::Justification::left);
        const bool characterReview=brainSnapshot.config.referenceCharacter&&brainSnapshot.proposal.referencePreviewMeasured&&masterlab::validMasterCharacter(brainSnapshot.proposal.referenceBefore)&&masterlab::validMasterCharacter(brainSnapshot.proposal.referenceAfter)&&masterlab::validMasterCharacter(brainSnapshot.reference.character);
        const bool refProfile=brainSnapshot.reference.valid && (brainSnapshot.config.captureReference || brainSnapshot.config.referenceCharacter) && (brainSnapshot.phase==masterlab::BrainPhase::Ready||brainSnapshot.phase==masterlab::BrainPhase::Applied);
        g.drawText(characterReview?"CHARACTER  /  DISTANCE FROM REFERENCE":refProfile?"STORED REFERENCE  /  RELATIVE ENERGY %":"TONAL BALANCE  /  dB FROM TARGET", static_cast<int>(m) + 18, static_cast<int>(cardsTop) + 10, static_cast<int>(cardW) - 36, 18, juce::Justification::left);

        const juce::Rectangle<float> graphRect(m + 16.f, cardsTop + 34.f, cardW - 32.f, cardsH - 48.f);
        StudioTheme::paintGlassScreen(g, graphRect, 4.f);

        const bool valid = (brainSnapshot.phase == masterlab::BrainPhase::Ready || brainSnapshot.phase == masterlab::BrainPhase::Applied)
                        && brainSnapshot.proposal.targetShares[0] > 0 && !brainSnapshot.config.referenceCharacter;
        if(characterReview){
            const auto& a=brainSnapshot.proposal.referenceBefore;const auto& b=brainSnapshot.proposal.referenceAfter;const auto& t=brainSnapshot.reference.character;
            const float x=graphRect.getX()+14.f,y=graphRect.getY()+12.f,width=graphRect.getWidth()-28.f,row=(graphRect.getHeight()-32.f)/4.f;
            g.setFont(theme.font(10.5f));g.setColour(StudioTheme::creamText);g.drawText("BASELINE",static_cast<int>(x),static_cast<int>(y),85,16,juce::Justification::left);g.setColour(accent);g.drawText("CANDIDATE",static_cast<int>(x+90),static_cast<int>(y),90,16,juce::Justification::left);
            const std::array<float,4> aa{a.lufs,a.crestDb,a.sidePercent,a.spreadDb},bb{b.lufs,b.crestDb,b.sidePercent,b.spreadDb},tt{t.lufs,t.crestDb,t.sidePercent,t.spreadDb};const std::array<const char*,4> labels{"LUFS-I","CREST dB","SIDE %","SPREAD dB"};
            for(size_t i=0;i<4;++i){float yy=y+18+row*i;float da=std::abs(aa[i]-tt[i]),db=std::abs(bb[i]-tt[i]);float denom=std::max({.001f,da,db});float available=std::max(10.f,width-100.f);g.setColour(muted);g.drawText(labels[i],static_cast<int>(x),static_cast<int>(yy),94,15,juce::Justification::left);
              g.setColour(StudioTheme::creamText.withAlpha(.65f));g.fillRoundedRectangle(x+100,yy+2,available*da/denom,5,2);g.setColour(accent);g.fillRoundedRectangle(x+100,yy+11,available*db/denom,5,2);
              if(row>34){g.setColour(StudioTheme::creamText);g.drawFittedText(juce::String(aa[i],1)+" / "+juce::String(bb[i],1)+" / target "+juce::String(tt[i],1),juce::Rectangle<int>(static_cast<int>(x),static_cast<int>(yy+19),static_cast<int>(width),15),juce::Justification::left,1);}}
        } else if (valid) {
            g.setFont(theme.font(10.5f));
            g.setColour(StudioTheme::creamText); g.drawText("INPUT", static_cast<int>(graphRect.getX()) + 10, static_cast<int>(graphRect.getY()) + 6, 54, 16, juce::Justification::left);
            g.setColour(accent); g.drawText("EQ ESTIMATE", static_cast<int>(graphRect.getX()) + 66, static_cast<int>(graphRect.getY()) + 6, 94, 16, juce::Justification::left);
            const float left = graphRect.getX() + 34.f, right = graphRect.getRight() - 16.f;
            const float gTop = graphRect.getY() + 26.f, gBot = graphRect.getBottom() - 24.f;
            auto yFor = [&](double db) { return juce::jmap(static_cast<float>(std::clamp(db, -18.0, 18.0)), -18.f, 18.f, gBot, gTop); };
            for (int db : {-18, -9, 0, 9, 18}) {
                const float y = yFor(db);
                g.setColour(db == 0 ? accent.withAlpha(0.45f) : muted.withAlpha(0.14f));
                g.drawLine(left, y, right, y);
                g.setColour(muted);
                g.drawText(juce::String(db), static_cast<int>(graphRect.getX()) + 2, static_cast<int>(y) - 7, 28, 14, juce::Justification::right);
            }
            juce::Path measured, estimated;
            constexpr std::array<const char*, 5> names{"SUB", "BASS", "MID", "PRES", "AIR"};
            for (size_t i = 0; i < 5; ++i) {
                const float x = left + (right - left) * static_cast<float>(i) / 4.f;
                const auto& proposal = brainSnapshot.proposal;
                const double target = std::max(1e-20f, proposal.targetShares[i]);
                const float measuredY = yFor(10 * std::log10(std::max(1e-20f, proposal.shares[i]) / target));
                const float estimatedY = yFor(10 * std::log10(std::max(1e-20f, proposal.estimatedShares[i]) / target));
                if (i == 0) { measured.startNewSubPath(x, measuredY); estimated.startNewSubPath(x, estimatedY); }
                else { measured.lineTo(x, measuredY); estimated.lineTo(x, estimatedY); }
                g.setColour(StudioTheme::creamText); g.fillEllipse(x - 3.f, measuredY - 3.f, 6.f, 6.f);
                g.setColour(accent); g.fillEllipse(x - 3.f, estimatedY - 3.f, 6.f, 6.f);
                g.setColour(muted); g.drawText(names[i], static_cast<int>(x) - 21, static_cast<int>(gBot) + 4, 42, 14, juce::Justification::centred);
            }
            g.setColour(StudioTheme::creamText); g.strokePath(measured, juce::PathStrokeType(1.5f));
            g.setColour(accent); g.strokePath(estimated, juce::PathStrokeType(2.0f));
        } else if(refProfile) {
            constexpr std::array<const char*,5> names{"SUB","BASS","MID","PRES","AIR"};
            const float left=graphRect.getX()+30.f,right=graphRect.getRight()-16.f,plotTop=graphRect.getY()+28.f,bottom=graphRect.getBottom()-28.f;
            const float cell=(right-left)/5.f;
            g.setFont(theme.font(10.5f));
            for(int pct:{0,25,50,75,100}){float y=bottom-(bottom-plotTop)*pct/100.f;g.setColour(muted.withAlpha(.16f));g.drawLine(left,y,right,y);g.setColour(muted);g.drawText(juce::String(pct),static_cast<int>(left)-27,static_cast<int>(y)-7,23,14,juce::Justification::right);}
            for(size_t i=0;i<5;++i){const float fraction=static_cast<float>(std::clamp(brainSnapshot.reference.shares[i],0.,1.));const float x=left+cell*i+cell*.23f;const float height=(bottom-plotTop)*fraction;
                g.setColour(accent.withAlpha(.62f));g.fillRoundedRectangle(x,bottom-height,cell*.54f,height,2.f);g.setColour(accent);g.drawHorizontalLine(static_cast<int>(bottom-height),x,x+cell*.54f);
                g.setColour(StudioTheme::creamText);g.drawFittedText(juce::String(fraction*100,1)+"%",juce::Rectangle<int>(static_cast<int>(left+cell*i),static_cast<int>(std::max(plotTop,bottom-height-20.f)),static_cast<int>(cell),18),juce::Justification::centred,1);
                g.setColour(muted);g.drawFittedText(names[i],juce::Rectangle<int>(static_cast<int>(left+cell*i),static_cast<int>(bottom+5),static_cast<int>(cell),16),juce::Justification::centred,1);
            }
        } else {
            g.setColour(muted);
            g.setFont(theme.font(11.5f));
            g.drawFittedText("Play audio and analyse to measure five frequency regions.", graphRect.toNearestInt().reduced(16), juce::Justification::centred, 3);
        }

        g.setColour(muted);
        g.setFont(theme.font(10.5f));
        g.drawFittedText("Review measurements. Apply replaces listed settings; Undo restores them.",
                   juce::Rectangle<int>(static_cast<int>(m) + 6, footerY() - 38, getWidth() - 360, 28), juce::Justification::left,1);
    }

    juce::String dbText(float level) const { return level > 1e-10f ? juce::String(juce::Decibels::gainToDecibels(level), 1) : juce::String("--"); }
    juce::String lufsText(float value) const { return value > -119 ? juce::String(value, 1) : juce::String("--"); }

    void paintInspector(juce::Graphics& g) {
        const float m = static_cast<float>(margin());
        const float top = static_cast<float>(bodyY) + 34.f;
        const float rightW = static_cast<float>(meterWidth()) + 12.f;
        const float leftW = static_cast<float>(getWidth()) - m * 2.f - rightW - 10.f;
        const float topH = std::max(180.f, static_cast<float>(dockTop() - 10) - top);
        const bool compact = topH < 215.f;

        g.setColour(StudioTheme::creamTitle);
        g.setFont(theme.boldFont(12.f));
        g.drawText("MASTER INSPECTOR  /  INPUT & OUTPUT TELEMETRY", static_cast<int>(m) + 4, bodyY + 4, getWidth() - 240, 22, juce::Justification::left);

        for (int i = 0; i < 2; ++i) {
            auto reading = i == 0 ? response.inputReading : response.outputReading;
            auto loudness = i == 0 ? response.inputLufs : response.outputLufs;
            const float cw = (leftW - 10.f) * 0.5f;
            const float x = m + static_cast<float>(i) * (cw + 10.f);
            theme.paintRecessedPanel(g, { x, top, cw, topH }, 6.f, true);
            g.setColour(i == 0 ? StudioTheme::creamTitle : accent);
            g.setFont(theme.boldFont(12.f));
            g.drawText(i == 0 ? "INPUT" : "OUTPUT", static_cast<int>(x) + 18, static_cast<int>(top) + 12, static_cast<int>(cw) - 36, 18, juce::Justification::left);

            const juce::Rectangle<float> peakBox(x + 16.f, top + 36.f, cw - 32.f, compact ? 42.f : 50.f);
            StudioTheme::paintGlassScreen(g, peakBox, 4.f);
            g.setColour(reading.peak > 1.f ? StudioTheme::clipRed : StudioTheme::creamText);
            g.setFont(theme.boldFont(compact ? 24.f : 32.f));
            g.drawText(dbText(reading.peak) + " dBFS", peakBox.toNearestInt().reduced(10, 0), juce::Justification::centredLeft);

            const float barY = peakBox.getBottom() + 10.f;
            const float normal = juce::jlimit(0.f, 1.f, (juce::Decibels::gainToDecibels(reading.peak, -60.f) + 60.f) / 60.f);
            g.setColour(StudioTheme::glassBg);
            g.fillRoundedRectangle(x + 16.f, barY, cw - 32.f, 8.f, 3.f);
            g.setColour(i == 0 ? curve : accent);
            g.fillRoundedRectangle(x + 16.f, barY, (cw - 32.f) * normal, 8.f, 3.f);

            g.setColour(muted);
            g.setFont(theme.font(11.5f));
            g.drawText("RMS (400 ms)   " + dbText(reading.rms) + " dBFS", static_cast<int>(x) + 16, static_cast<int>(barY) + 16, static_cast<int>(cw) - 32, 20, juce::Justification::left);
            if (!compact) {
                g.drawText("MOMENTARY   " + lufsText(loudness.momentary) + " LUFS", static_cast<int>(x) + 16, static_cast<int>(barY) + 38, static_cast<int>(cw) - 32, 20, juce::Justification::left);
                g.drawText("SHORT-TERM   " + lufsText(loudness.shortTerm) + " LUFS", static_cast<int>(x) + 16, static_cast<int>(barY) + 60, static_cast<int>(cw) - 32, 20, juce::Justification::left);
                if (topH > 260.f) {
                    g.setColour(reading.clippedSamples ? StudioTheme::clipRed : muted);
                    g.drawText("CLIP SAMPLES   " + juce::String(reading.clippedSamples), static_cast<int>(x) + 16, static_cast<int>(barY) + 86, static_cast<int>(cw) - 32, 20, juce::Justification::left);
                }
            }
        }

        // Right stereo scope bay
        const float sx = m + leftW + 10.f;
        theme.paintRecessedPanel(g, { sx, top, rightW, topH }, 6.f, true);
        g.setColour(StudioTheme::creamTitle);
        g.setFont(theme.boldFont(11.f));
        g.drawText("STEREO / OUTPUT", static_cast<int>(sx) + 16, static_cast<int>(top) + 12, static_cast<int>(rightW) - 32, 18, juce::Justification::centred);
        const float radius = std::min(54.f, (topH - 120.f) * 0.48f);
        const float cx = sx + rightW * 0.5f, cy = top + 38.f + radius;
        paintVectorscope(g, cx, cy, std::max(28.f, radius));
        g.setColour(StudioTheme::creamText);
        g.setFont(theme.boldFont(12.5f));
        g.drawText("CORR  " + juce::String(response.outputReading.correlation, 3), static_cast<int>(sx) + 16, static_cast<int>(cy + std::max(28.f, radius)) + 10, static_cast<int>(rightW) - 32, 20, juce::Justification::centred);
        if (!compact) {
            g.setColour(muted); g.setFont(theme.font(11.f));
            g.drawText("MID  " + dbText(response.outputReading.midRms) + " dBFS", static_cast<int>(sx) + 16, static_cast<int>(cy + std::max(28.f, radius)) + 34, static_cast<int>(rightW) - 32, 18, juce::Justification::left);
            g.drawText("SIDE  " + dbText(response.outputReading.sideRms) + " dBFS", static_cast<int>(sx) + 16, static_cast<int>(cy + std::max(28.f, radius)) + 54, static_cast<int>(rightW) - 32, 18, juce::Justification::left);
        }

        // Bottom 4-bay LUFS / Balance deck
        const juce::Rectangle<float> fullDock(m, static_cast<float>(dockTop()), static_cast<float>(getWidth()) - m * 2.f, static_cast<float>(dockHeight()));
        theme.paintRecessedPanel(g, fullDock, 6.f, true);
        const float cell = fullDock.getWidth() / 4.f;
        for (int i = 0; i < 4; ++i) {
            const float left = fullDock.getX() + static_cast<float>(i) * cell;
            if (i > 0) {
                g.setColour(StudioTheme::bronzeDim.withAlpha(0.7f));
                g.drawVerticalLine(static_cast<int>(left), fullDock.getY() + 14.f, fullDock.getBottom() - 14.f);
            }
            g.setColour(StudioTheme::creamTitle);
            g.setFont(theme.boldFont(10.5f));
            g.drawText(std::array<const char*, 4>{"INPUT LUFS-I", "OUTPUT LUFS-I", "CORRELATION", "ENERGY BALANCE"}[i],
                       static_cast<int>(left) + 16, static_cast<int>(fullDock.getY()) + 16, static_cast<int>(cell) - 32, 18, juce::Justification::centred);
            auto reading = response.outputReading;
            juce::String text = i == 0 ? lufsText(response.inputLufs.integrated)
                              : (i == 1 ? lufsText(response.outputLufs.integrated)
                              : (i == 2 ? juce::String(reading.correlation, 3)
                                        : (std::abs(reading.balance) < .001f ? juce::String("CENTER")
                                           : juce::String(reading.balance < 0 ? "L " : "R ") + juce::String(std::abs(reading.balance) * 100, 1) + "%")));
            const juce::Rectangle<float> valBox(left + 18.f, fullDock.getY() + 42.f, cell - 36.f, 44.f);
            StudioTheme::paintGlassScreen(g, valBox, 4.f);
            g.setColour(i >= 2 ? accent : StudioTheme::creamText);
            g.setFont(theme.boldFont(22.f));
            g.drawText(text, valBox.toNearestInt(), juce::Justification::centred);
            g.setColour(muted);
            g.setFont(theme.font(10.f));
            g.drawText(i < 2 ? "LUFS / gated integrated" : (i == 2 ? "-1 ... +1" : "(R energy - L) / total"),
                       static_cast<int>(left) + 12, static_cast<int>(valBox.getBottom()) + 8, static_cast<int>(cell) - 24, 18, juce::Justification::centred);
        }
    }

    void paintVectorscope(juce::Graphics& g, float cx, float cy, float radius) const {
        // Outer recessed bronze-trimmed CRT bezel
        g.setColour(juce::Colour(0xff060a08));
        g.fillEllipse(cx - radius - 2.f, cy - radius - 2.f, (radius + 2.f) * 2.f, (radius + 2.f) * 2.f);
        g.setColour(StudioTheme::glassBg);
        g.fillEllipse(cx - radius, cy - radius, radius * 2.f, radius * 2.f);

        // Reticle rings & axes
        g.setColour(juce::Colour(0xff1c2b21));
        g.drawEllipse(cx - radius * 0.56f, cy - radius * 0.56f, radius * 1.12f, radius * 1.12f, 0.8f);
        g.drawLine(cx - radius, cy, cx + radius, cy, 0.8f);
        g.drawLine(cx, cy - radius, cx, cy + radius, 0.8f);
        const float diag = radius * 0.7071f;
        g.drawLine(cx - diag, cy - diag, cx + diag, cy + diag, 0.7f);
        g.drawLine(cx - diag, cy + diag, cx + diag, cy - diag, 0.7f);

        // Dual-pass phosphor Lissajous bloom + bright core
        {
            juce::Graphics::ScopedSaveState save(g);
            juce::Path clip;
            clip.addEllipse(cx - radius, cy - radius, radius * 2.f, radius * 2.f);
            g.reduceClipRegion(clip);
            for (size_t i = 0; i < scope.size(); i += 2) {
                const auto pt = scope[i];
                if (std::abs(pt.x)+std::abs(pt.y)<.001f) continue;
                const float px = cx + pt.x * radius;
                const float py = cy - pt.y * radius;
                const float age = 0.25f + 0.75f * (static_cast<float>(i) / static_cast<float>(scope.size()));
                g.setColour(accent.withAlpha(0.14f * age));
                g.fillEllipse(px - 2.6f, py - 2.6f, 5.2f, 5.2f);
                g.setColour(StudioTheme::phosphorBright.withAlpha(0.58f * age));
                g.fillEllipse(px - 1.0f, py - 1.0f, 2.0f, 2.0f);
            }
            // Subtle glass lens top-left specular reflection
            juce::ColourGradient gloss(juce::Colour(0x16ffffff), cx - radius * 0.5f, cy - radius,
                                       juce::Colour(0x00ffffff), cx, cy - radius * 0.1f, false);
            g.setGradientFill(gloss);
            g.fillEllipse(cx - radius * 0.88f, cy - radius * 0.92f, radius * 1.76f, radius * 0.95f);
        }

        // Crisp bronze/emerald bezel rim
        g.setColour(StudioTheme::bronzeBorder.withAlpha(0.75f));
        g.drawEllipse(cx - radius - 1.f, cy - radius - 1.f, (radius + 1.f) * 2.f, (radius + 1.f) * 2.f, 1.1f);
        g.setColour(juce::Colour(0xff2c4536));
        g.drawEllipse(cx - radius, cy - radius, radius * 2.f, radius * 2.f, 0.9f);

        // Non-overlapping outer reticle labels
        g.setFont(theme.font(7.8f));
        g.setColour(muted.withAlpha(0.84f));
        g.drawText("L", static_cast<int>(cx - radius - 15.f), static_cast<int>(cy - 6.f), 12, 12, juce::Justification::centred);
        g.drawText("R", static_cast<int>(cx + radius + 3.f), static_cast<int>(cy - 6.f), 12, 12, juce::Justification::centred);
        const float lblR = radius + 7.f;
        const float dLbl = lblR * 0.7071f;
        g.drawText("+45", static_cast<int>(cx - dLbl - 14.f), static_cast<int>(cy - dLbl - 7.f), 20, 11, juce::Justification::right);
        g.drawText("-45", static_cast<int>(cx + dLbl - 6.f),  static_cast<int>(cy - dLbl - 7.f), 20, 11, juce::Justification::left);
        g.drawText("-45", static_cast<int>(cx - dLbl - 14.f), static_cast<int>(cy + dLbl - 4.f), 20, 11, juce::Justification::right);
        g.drawText("+45", static_cast<int>(cx + dLbl - 6.f),  static_cast<int>(cy + dLbl - 4.f), 20, 11, juce::Justification::left);
    }

    void paintLeftChainSidebar(juce::Graphics& g) const {
        const auto bay = chainBayRect();
        theme.paintRecessedPanel(g, bay, 6.f, true);

        g.setColour(StudioTheme::creamTitle);
        g.setFont(theme.boldFont(10.5f));
        g.drawText("MODULE CHAIN", static_cast<int>(bay.getX()) + 16, static_cast<int>(bay.getY()) + 7,
                   static_cast<int>(bay.getWidth()) - 32, 16, juce::Justification::centred);

        const auto modules = chainModules();
        if (modules.empty()) {
            g.setColour(muted);
            g.setFont(theme.font(10.5f));
            g.drawFittedText("Empty chain\nUse + Modules", bay.toNearestInt().reduced(12, 34), juce::Justification::centred, 2);
        } else {
            static constexpr std::array<const char*, 6> shortNames{"DYNAMIC EQ", "DYNAMICS", "STEREO", "EQ", "LIMITER", "STABILIZER"};
            static constexpr std::array<const char*, 6> onIds{"dynamicEqOn", "dynamicsOn", "stereoOn", "eq", "lim", "stabilizerOn"};
            for (size_t i = 0; i < modules.size(); ++i) {
                const int kind = modules[i];
                const auto card = chainCardRect(i, modules.size());
                const bool active = (kind < 3 || kind == 5) ? moduleView == (kind == 5 ? 3 : kind)
                                                            : (showingEqWorkspace() && kind == 3) || (showingLimiterWorkspace() && kind == 4);
                const bool on = processor.state.getRawParameterValue(onIds[kind])->load() > .5f;

                // Subtle vertical signal-flow tick between consecutive chain cards
                if (i > 0) {
                    const auto prev = chainCardRect(i - 1, modules.size());
                    g.setColour(StudioTheme::bronzeDim.withAlpha(0.85f));
                    g.drawVerticalLine(static_cast<int>(card.getCentreX()), prev.getBottom(), card.getY());
                }

                const bool hovered = (!chainDragging && chainMouseHover == kind);
                const bool dropTarget = (chainDragging && chainHover == kind && chainDragKind != kind);
                if (active) {
                    juce::ColourGradient grad(juce::Colour(0xff254a35), card.getX(), card.getY(),
                                              juce::Colour(0xff14281d), card.getX(), card.getBottom(), false);
                    g.setGradientFill(grad);
                } else {
                    g.setColour(hovered ? juce::Colour(0xff222620) : juce::Colour(0xff171a16));
                }
                g.fillRoundedRectangle(card, 4.f);
                g.setColour(dropTarget ? StudioTheme::phosphorBright
                           : (active ? accent : (hovered ? StudioTheme::bronzeBright : StudioTheme::bronzeBorder.withAlpha(0.7f))));
                g.drawRoundedRectangle(card, 4.f, dropTarget ? 1.8f : 1.0f);
                if (dropTarget) {
                    g.setColour(StudioTheme::phosphorBright);
                    g.fillRoundedRectangle(card.getX() + 4.f, card.getY() - 3.5f, card.getWidth() - 8.f, 2.2f, 1.f);
                }

                // Circular power icon on left
                const float px = card.getX() + 14.f, py = card.getCentreY();
                const auto pCol = on ? accent : muted.withAlpha(0.35f);
                juce::Path arc;
                arc.addCentredArc(px, py, 5.f, 5.f, 0.f, 0.55f, juce::MathConstants<float>::twoPi - 0.55f, true);
                g.setColour(pCol);
                g.strokePath(arc, juce::PathStrokeType(1.35f));
                g.drawLine(px, py - 6.f, px, py - 1.2f, 1.35f);

                // Module label
                g.setColour(active ? StudioTheme::creamTitle : (on ? StudioTheme::creamText : muted.withAlpha(0.55f)));
                g.setFont(theme.boldFont(10.5f));
                g.drawText(shortNames[kind], static_cast<int>(card.getX()) + 26, static_cast<int>(card.getY()),
                           static_cast<int>(card.getWidth()) - 42, static_cast<int>(card.getHeight()), juce::Justification::centredLeft, true);

                if (!on) { g.setColour(StudioTheme::amberGold.withAlpha(.8f)); g.fillRect(card.getX()+3.f,card.getY()+7.f,2.f,card.getHeight()-14.f); }
                // 6-dot vertical drag handle on right
                const float gx = card.getRight() - 12.f;
                g.setColour(active ? accent.withAlpha(0.8f) : muted.withAlpha(0.42f));
                for (int r = -1; r <= 1; ++r) {
                    g.fillEllipse(gx - 2.f, py + r * 4.2f - 1.f, 2.f, 2.f);
                    g.fillEllipse(gx + 2.f, py + r * 4.2f - 1.f, 2.f, 2.f);
                }
            }
        }

        // Use spare sidebar space for actual routing information.
        if (!modules.empty()) {
            const auto last=chainCardRect(modules.size()-1,modules.size());
            const float freeTop=last.getBottom()+17.f;
            if(bay.getBottom()-freeTop>130.f) {
                const juce::Rectangle<float> status(bay.getX()+10.f,freeTop,bay.getWidth()-20.f,86.f);
                StudioTheme::paintGlassScreen(g,status,4.f);
                g.setFont(theme.boldFont(10.f,.07f));g.setColour(StudioTheme::bronzeBright);
                g.drawFittedText("SIGNAL PATH",status.toNearestInt().withHeight(23),juce::Justification::centred,1);
                g.setFont(theme.boldFont(16.f));g.setColour(StudioTheme::creamTitle);
                const bool parallel=processor.state.getRawParameterValue("routingMode")->load()>.5f;
                g.drawFittedText(parallel?"PARALLEL":"SERIAL",status.toNearestInt().withTrimmedTop(24).withHeight(26),juce::Justification::centred,1);
                g.setFont(theme.font(10.f));g.setColour(muted);
                g.drawFittedText(juce::String(static_cast<int>(std::count_if(modules.begin(),modules.end(),[&](int k){return processor.state.getRawParameterValue(std::array<const char*,6>{"dynamicEqOn","dynamicsOn","stereoOn","eq","lim","stabilizerOn"}[k])->load()>.5f;})))+" / "+juce::String(static_cast<int>(modules.size()))+" active",status.toNearestInt().withTrimmedTop(51).withHeight(24),juce::Justification::centred,1);
                // Show selected-module context only when the full card fits.
                const float detailTop=status.getBottom()+12.f;
                if(bay.getBottom()-detailTop>=137.f){
                    const bool extra=bay.getBottom()-detailTop>=159.f;
                    const juce::Rectangle<float> detail(status.getX(),detailTop,status.getWidth(),extra?120.f:98.f);
                    StudioTheme::paintGlassScreen(g,detail,4.f);
                    const auto box=detail.toNearestInt().reduced(7,0);
                    g.setColour(StudioTheme::bronzeBright);g.setFont(theme.boldFont(9.5f,.06f));
                    g.drawFittedText(showingEqWorkspace()?"SELECTED BAND":"LIMITER",box.withHeight(23),juce::Justification::centred,1);
                    g.setColour(StudioTheme::creamTitle);g.setFont(theme.boldFont(13.f));
                    g.drawFittedText(showingEqWorkspace()?juce::String("BAND ")+juce::String(selectedBand+1)+" / 16":juce::String("SAMPLE PEAK"),box.withTrimmedTop(24).withHeight(23),juce::Justification::centred,1);
                    const bool active=showingEqWorkspace()?processor.state.getRawParameterValue("bandEnabled"+juce::String(selectedBand+1))->load()>.5f:headerPowerOn();
                    g.setFont(theme.font(10.f));g.setColour(active?accent:StudioTheme::amberGold);
                    g.drawFittedText(active?"ENABLED":"BYPASSED",box.withTrimmedTop(49).withHeight(19),juce::Justification::centred,1);
                    g.setColour(muted);g.setFont(theme.font(9.5f));
                    g.drawFittedText(showingEqWorkspace()?juce::String(value("frequency",selectedBand),0)+" Hz":juce::String("5 ms lookahead"),box.withTrimmedTop(70).withHeight(20),juce::Justification::centred,1);
                    if(extra){g.setColour(StudioTheme::creamText);g.drawFittedText(showingEqWorkspace()?((gainApplies(selectedBand)?juce::String(value("gain",selectedBand),1)+" dB / ":juce::String{})+"Q "+juce::String(value("q",selectedBand),2)):"TARGET "+juce::String(processor.state.getRawParameterValue("ceiling")->load(),1)+" dBFS",box.withTrimmedTop(90).withHeight(20),juce::Justification::centred,1);}
                }
            }
        }
        // Bottom recessed ceiling readout inside chain sidebar
        const juce::Rectangle<float> outBox(bay.getX() + 10.f, bay.getBottom() - 28.f, bay.getWidth() - 20.f, 20.f);
        StudioTheme::paintGlassScreen(g, outBox, 3.5f);
        const float ceilDb = processor.state.getRawParameterValue("ceiling")->load();
        g.setFont(theme.font(9.5f));
        g.setColour(muted);
        g.drawText("LIM", static_cast<int>(outBox.getX()) + 6, static_cast<int>(outBox.getY()), 34, 20, juce::Justification::centredLeft);
        g.setColour(StudioTheme::creamTitle);
        g.drawText(juce::String(ceilDb, 1) + " dBFS", static_cast<int>(outBox.getX()) + 38, static_cast<int>(outBox.getY()),
                   static_cast<int>(outBox.getWidth()) - 44, 20, juce::Justification::centredRight);
    }

    void paintRightMasteringMeters(juce::Graphics& g) const {
        const auto bay = meterBayRect();
        theme.paintRecessedPanel(g, bay, 6.f, true);

        g.setColour(StudioTheme::creamTitle);
        g.setFont(theme.boldFont(10.5f));
        g.drawText(lastAnalysis<=0 ? "METERS / WAITING" : juce::Time::getMillisecondCounterHiRes()-lastAnalysis>750. ? "METERS / LAST AUDIO" : "MASTERING METERS", static_cast<int>(bay.getX()) + 14, static_cast<int>(bay.getY()) + 7,
                   static_cast<int>(bay.getWidth()) - 28, 16, juce::Justification::centred);

        // Stereo vectorscope
        const float maxR = std::min((bay.getWidth() - 52.f) * 0.5f, bay.getHeight() * 0.122f);
        const float radius = std::max(26.f, maxR);
        const float cx = bay.getCentreX();
        const float cy = bay.getY() + 32.f + radius;
        paintVectorscope(g, cx, cy, radius);

        // Phase correlation bar (-1 ... 0 ... +1)
        const float corrY = cy + radius + 12.f;
        const float corr = juce::jlimit(-1.f, 1.f, processor.correlation.load());
        g.setFont(theme.boldFont(10.f, 0.05f));
        const int corrMid = static_cast<int>(bay.getCentreX());
        g.setColour(muted);
        g.drawText("CORR", corrMid - 48, static_cast<int>(corrY), 44, 15, juce::Justification::right);
        g.setColour(corr < 0.f ? StudioTheme::clipRed : accent);
        g.drawText((corr >= 0.f ? "+" : "") + juce::String(corr, 2), corrMid + 2, static_cast<int>(corrY), 52, 15, juce::Justification::left);

        const juce::Rectangle<float> corrBar(bay.getX() + 14.f, corrY + 17.f, bay.getWidth() - 28.f, 7.f);
        g.setColour(StudioTheme::glassBg);
        g.fillRoundedRectangle(corrBar, 3.f);
        g.setColour(StudioTheme::bronzeDim);
        g.drawRoundedRectangle(corrBar, 3.f, 0.7f);
        const float midX = corrBar.getCentreX();
        const float corrX = midX + corr * (corrBar.getWidth() * 0.5f);
        g.setColour(corr < 0.f ? StudioTheme::clipRed : accent);
        g.fillRoundedRectangle(std::min(midX, corrX), corrBar.getY() + 1.f, std::max(2.f, std::abs(corrX - midX)), corrBar.getHeight() - 2.f, 2.f);

        g.setFont(theme.font(8.f));
        g.setColour(muted.withAlpha(0.75f));
        g.drawText("-1", static_cast<int>(corrBar.getX()), static_cast<int>(corrBar.getBottom()) + 1, 18, 12, juce::Justification::left);
        g.drawText("0", static_cast<int>(midX) - 8, static_cast<int>(corrBar.getBottom()) + 1, 16, 12, juce::Justification::centred);
        g.drawText("+1", static_cast<int>(corrBar.getRight()) - 18, static_cast<int>(corrBar.getBottom()) + 1, 18, 12, juce::Justification::right);

        // Side-by-side LUFS (INT) and OUTPUT PEAK digital readouts
        const float readY = corrBar.getBottom() + 15.f;
        const float boxGap = 6.f;
        const float boxW = (bay.getWidth() - 28.f - boxGap) * 0.5f;
        const juce::Rectangle<float> lufsBox(bay.getX() + 14.f, readY + 13.f, boxW, 28.f);
        const juce::Rectangle<float> peakBox(lufsBox.getRight() + boxGap, readY + 13.f, boxW, 28.f);

        g.setFont(theme.font(8.5f));
        g.setColour(muted);
        g.drawText("LUFS (INT)", static_cast<int>(lufsBox.getX()), static_cast<int>(readY), static_cast<int>(boxW), 12, juce::Justification::centred);
        g.drawText("PEAK dBFS", static_cast<int>(peakBox.getX()), static_cast<int>(readY), static_cast<int>(boxW), 12, juce::Justification::centred);

        StudioTheme::paintGlassScreen(g, lufsBox, 3.5f);
        StudioTheme::paintGlassScreen(g, peakBox, 3.5f);

        const float peakDb = juce::Decibels::gainToDecibels(processor.peak.load(), -100.f);
        const float rmsDb  = juce::Decibels::gainToDecibels(processor.rms.load(), -100.f);
        g.setFont(theme.boldFont(13.5f));
        g.setColour(accent);
        g.drawText(lufsText(response.outputLufs.integrated), lufsBox.toNearestInt(), juce::Justification::centred);
        g.setColour(peakDb > -0.1f ? StudioTheme::clipRed : StudioTheme::creamTitle);
        g.drawText(peakDb > -99.f ? juce::String(peakDb, 1) : "--", peakBox.toNearestInt(), juce::Justification::centred);

        // Non-overlapping RMS readout (left) + tactile RST pill (right)
        const auto rstPill = meterResetRect();
        g.setFont(theme.font(8.8f));
        g.setColour(muted);
        g.drawText("RMS " + (rmsDb > -99.f ? juce::String(rmsDb, 1) + " dBFS" : "--"),
                   static_cast<int>(bay.getX()) + 14, static_cast<int>(rstPill.getY()),
                   static_cast<int>(rstPill.getX() - bay.getX() - 18.f), static_cast<int>(rstPill.getHeight()),
                   juce::Justification::centredLeft);

        g.setColour(rstHover ? juce::Colour(0xff254a35) : StudioTheme::panelDark);
        g.fillRoundedRectangle(rstPill, 3.f);
        g.setColour(rstHover ? accent : StudioTheme::bronzeBorder.withAlpha(0.88f));
        g.drawRoundedRectangle(rstPill, 3.f, 0.9f);
        g.setFont(theme.boldFont(7.8f));
        g.setColour(rstHover ? StudioTheme::phosphorBright : StudioTheme::creamTitle);
        g.drawText("RST", rstPill.toNearestInt(), juce::Justification::centred);

        // Aggregate output telemetry: no independent L/R levels are published.
        const float meterTop=rstPill.getBottom()+24.f, meterBot=bay.getBottom()-24.f;
        if (meterBot-meterTop>60.f) {
            const float scaleW=38.f, wellW=std::min(52.f,(bay.getWidth()-42.f-scaleW)*.5f);
            const float left=bay.getCentreX()-scaleW*.5f-wellW,right=bay.getCentreX()+scaleW*.5f;
            g.setFont(theme.boldFont(9.5f));g.setColour(StudioTheme::creamTitle);
            g.drawText("PEAK",(int)left,(int)meterTop-19,(int)wellW,16,juce::Justification::centred);
            g.drawText("RMS",(int)right,(int)meterTop-19,(int)wellW,16,juce::Justification::centred);
            const int segments=juce::jlimit(10,42,(int)((meterBot-meterTop)/9.f));
            StudioTheme::paintSegmentedBar(g,{left,meterTop,wellW,meterBot-meterTop},peakDb,segments,false,peakHoldDb);
            StudioTheme::paintSegmentedBar(g,{right,meterTop,wellW,meterBot-meterTop},rmsDb,segments,true,-100.f);
            g.setFont(theme.font(9.f));g.setColour(muted);
            float previous=-100.f;
            for(int db:{0,-3,-6,-9,-12,-18,-24,-30,-36,-42,-48,-60}){
                const float y=meterBot-3.f-(db+60.f)/60.f*(meterBot-meterTop-6.f);
                if(y-previous<13.f && db!=-60)continue;
                g.drawText(juce::String(db),(int)(bay.getCentreX()-17.f),(int)y-6,34,12,juce::Justification::centred);previous=y;
            }
            g.setFont(theme.boldFont(8.5f,.04f));g.setColour(StudioTheme::creamTitle);
            g.drawText("OUTPUT / 400 ms",(int)bay.getX()+12,(int)meterBot+5,(int)bay.getWidth()-24,14,juce::Justification::centred);
        }
    }

    void paintLimiter(juce::Graphics& g) {
        const auto cBay = centerBayRect();
        theme.paintRecessedPanel(g, cBay, 6.f, false);
        const auto area = plot();
        const float split = area.getY() + area.getHeight() * .65f;
        const float grHeight = split - area.getY() - 20.f;

        StudioTheme::paintGlassScreen(g, area.expanded(2.f), 4.f);
        g.setFont(theme.font(10.f));
        for (int seconds = 0; seconds <= 10; seconds += 2) {
            float x = area.getX() + area.getWidth() * seconds / 10.f;
            g.setColour(juce::Colour(0xff1e2a21));
            g.drawVerticalLine(static_cast<int>(x), area.getY(), area.getBottom());
            g.setColour(muted);
            g.drawText(seconds == 10 ? "NOW" : juce::String(seconds - 10) + "s", static_cast<int>(x) - 18, static_cast<int>(area.getBottom()) + 3, 36, 15, juce::Justification::centred);
        }
        for (int db : {0, 6, 12, 18, 24}) {
            float y = area.getY() + grHeight * db / 24.f;
            g.setColour(juce::Colour(0xff1e2a21));
            g.drawHorizontalLine(static_cast<int>(y), area.getX(), area.getRight());
            g.setColour(muted);
            g.drawText(juce::String(db), static_cast<int>(area.getX()) - 30, static_cast<int>(y) - 7, 26, 14, juce::Justification::right);
        }

        g.setColour(curve);
        g.setFont(theme.boldFont(11.f));
        g.drawText("GAIN REDUCTION", static_cast<int>(cBay.getX()) + 14, static_cast<int>(cBay.getY()) + 11, 160, 18, juce::Justification::left);
        g.setColour(muted);
        g.setFont(theme.font(10.f));
        g.drawText("10 s  /  AUDIO CLOCK", static_cast<int>(cBay.getRight()) - 250, static_cast<int>(cBay.getY()) + 11, 140, 18, juce::Justification::right);

        g.setColour(accent);
        g.setFont(theme.font(9.5f));
        g.drawText("OUTPUT PEAK   -60 ... 0 dBFS", static_cast<int>(area.getX()) + 8, static_cast<int>(split) - 16, 220, 15, juce::Justification::left);
        g.setColour(StudioTheme::bronzeDim);
        g.drawHorizontalLine(static_cast<int>(split), area.getX(), area.getRight());

        float maximumReduction = 0, maximumPeak = 0;
        if (historyCount) {
            const auto latest = limiterHistory[(historyHead + 999) % 1000].endSample;
            const double duration = sampleRate() * 10.0;
            juce::Path reduction, output, fill;
            bool started = false; std::uint64_t previous = 0; float lastX = 0;
            for (size_t i = 0; i < historyCount; ++i) {
                const auto& frame = limiterHistory[(historyHead + 1000 - historyCount + i) % 1000];
                double age = static_cast<double>(latest - frame.endSample);
                if (age > duration) continue;
                float x = area.getRight() - static_cast<float>(age / duration) * area.getWidth();
                float gr = -juce::Decibels::gainToDecibels(frame.minimumGain, -120.f);
                float y = area.getY() + grHeight * juce::jlimit(0.f, 1.f, gr / 24.f);
                float peakDb = juce::Decibels::gainToDecibels(frame.outputPeak, -100.f);
                float py = area.getBottom() - (area.getBottom() - split - 6.f) * juce::jlimit(0.f, 1.f, (peakDb + 60.f) / 60.f);
                const bool gap = started && frame.endSample - previous > std::ceil(sampleRate() * .01) + 1;
                if (!started || gap) {
                    if (started) { fill.lineTo(lastX, area.getY()); fill.closeSubPath(); }
                    reduction.startNewSubPath(x, y); output.startNewSubPath(x, py);
                    fill.startNewSubPath(x, area.getY()); fill.lineTo(x, y);
                } else {
                    reduction.lineTo(x, y); output.lineTo(x, py); fill.lineTo(x, y);
                }
                started = true; previous = frame.endSample; lastX = x;
                maximumReduction = std::max(maximumReduction, gr);
                maximumPeak = std::max(maximumPeak, frame.outputPeak);
            }
            if (started) { fill.lineTo(lastX, area.getY()); fill.closeSubPath(); }
            juce::Graphics::ScopedSaveState save(g);
            g.reduceClipRegion(area.toNearestInt());
            g.setGradientFill(juce::ColourGradient(curve.withAlpha(.26f), 0, area.getY(), curve.withAlpha(.04f), 0, split, false));
            g.fillPath(fill);
            g.setColour(accent.withAlpha(.14f)); g.strokePath(output, juce::PathStrokeType(4.5f));
            g.setColour(accent); g.strokePath(output, juce::PathStrokeType(1.6f));
            g.setColour(curve.withAlpha(.15f)); g.strokePath(reduction, juce::PathStrokeType(6.f));
            g.setColour(curve); g.strokePath(reduction, juce::PathStrokeType(2.f));
        }

        // Lookahead / Max GR hardware telemetry card inside 3rd dock bay
        const auto d = dockRect();
        const float cell = d.getWidth() / 4.f;
        const float lx = d.getX() + cell * 2.f;
        g.setColour(StudioTheme::creamTitle);
        g.setFont(theme.boldFont(10.5f));
        g.drawText("LOOKAHEAD / GR", static_cast<int>(lx) + 10, static_cast<int>(d.getY()) + 12, static_cast<int>(cell) - 20, 18, juce::Justification::centred);
        const juce::Rectangle<float> grBox(lx + 16.f, d.getY() + 38.f, cell - 32.f, 40.f);
        StudioTheme::paintGlassScreen(g, grBox, 4.f);
        g.setColour(curve);
        g.setFont(theme.boldFont(18.f));
        g.drawText("-" + juce::String(maximumReduction, 1) + " dB", grBox.toNearestInt(), juce::Justification::centred);
        g.setColour(muted);
        g.setFont(theme.font(10.f));
        g.drawText("LOOKAHEAD 5.0 ms", static_cast<int>(lx) + 10, static_cast<int>(grBox.getBottom()) + 10, static_cast<int>(cell) - 20, 16, juce::Justification::centred);
        g.drawText("PDC " + juce::String(processor.getLatencySamples()) + " samples", static_cast<int>(lx) + 10, static_cast<int>(grBox.getBottom()) + 28, static_cast<int>(cell) - 20, 16, juce::Justification::centred);

        if (!historyCount || juce::Time::getMillisecondCounterHiRes() - lastLimiterUpdate > 500) {
            g.setColour(muted.withAlpha(0.75f));
            g.setFont(theme.font(11.f));
            g.drawText(historyCount ? "HISTORY PAUSED" : "WAITING FOR AUDIO", area.toNearestInt().reduced(10), juce::Justification::centred);
        }
    }

    juce::Slider frequency, gain, quality, ceiling, drive, release;
    juce::Label frequencyLabel, gainLabel, qualityLabel, ceilingLabel, driveLabel, releaseLabel;
    juce::ToggleButton eqEnabled{"EQ"}, limiterEnabled{"LIMITER"};
    std::unique_ptr<SliderAttachment> frequencyAttachment, gainAttachment, qualityAttachment, ceilingAttachment, driveAttachment, releaseAttachment;
    
    Processor::ResponseFrame response;
    bool haveResponse = false, draggingNode = false;
    int selectedBand = 0;
    int fftOrder = 13;
    std::unique_ptr<juce::dsp::FFT> fft = std::make_unique<juce::dsp::FFT>(fftOrder);
    std::array<float, 65536> fftLeft{}, fftRight{};
    std::array<float, 16385> spectrum{};
    std::array<std::array<float, 32768>, 2> samples{};
    double lastAnalysis = 0;
    std::array<juce::Point<float>, 1024> scope{};
    int head = 0;

    const juce::Colour background{StudioTheme::chassisBase};
    const juce::Colour panel{StudioTheme::panelBg};
    const juce::Colour muted{StudioTheme::mutedText};
    const juce::Colour accent{StudioTheme::phosphorGreen};
    const juce::Colour curve{StudioTheme::amberGold};

    juce::String parameterId(const char* base, int band) const {
        return juce::String(base) + (band == 0 ? juce::String{} : juce::String(band + 1));
    }
    float value(const char* base, int band) const {
        return masterlab::clean(processor.state.getRawParameterValue(parameterId(base, band))->load());
    }
    double sampleRate() const { return processor.displayRate.load(); }

    juce::Rectangle<float> plot() const {
        const auto c = centerBayRect();
        const float bottomPad = showingLimiter ? 24.f : 63.f;
        return { c.getX() + 36.f, c.getY() + 40.f, std::max(160.f, c.getWidth() - (showingLimiter ? 48.f : 76.f)), std::max(90.f, c.getHeight() - 40.f - bottomPad) };
    }

    float xForFrequency(double hz) const {
        auto area = plot();
        return area.getX() + area.getWidth() * static_cast<float>(std::log(std::max(20.0, hz) / 20.0) / std::log(sampleRate() * .5 / 20.0));
    }
    int bandType(int band) const { return static_cast<int>(processor.state.getRawParameterValue("bandType" + juce::String(band + 1))->load()); }
    bool gainApplies(int band) const { return bandType(band) <= 2; }
    float yForGain(float db) const { auto area = plot(); return area.getCentreY() - db * area.getHeight() / 36.f; }
    juce::Colour bandColour(int band) const {
        constexpr std::array<juce::uint32, 16> colours{
            0xff8fd4a4, 0xffefb96f, 0xffb6a0ff, 0xfff48ea1, 0xff73c9f4, 0xffc6df77, 0xffdf9ded, 0xffffa77d,
            0xff83aef4, 0xff74dc9b, 0xffe7d278, 0xffa7b9d1, 0xffd884b8, 0xff9fd0b7, 0xffbcaa7f, 0xffb5cbe7
        };
        return juce::Colour(colours[static_cast<size_t>(band)]);
    }
    juce::Point<float> node(int band) const {
        return { xForFrequency(std::min<double>(value("frequency", band), sampleRate() * .45)),
                 yForGain(gainApplies(band) ? value("gain", band) : 0.f) };
    }

    void selectBand(int band) {
        endDrag();
        selectedBand = juce::jlimit(0, 15, band);
        frequencyAttachment.reset(); gainAttachment.reset(); qualityAttachment.reset();
        typeAttachment.reset(); bandEnabledAttachment.reset();
        frequencyAttachment = std::make_unique<SliderAttachment>(processor.state, parameterId("frequency", selectedBand), frequency);
        gainAttachment      = std::make_unique<SliderAttachment>(processor.state, parameterId("gain", selectedBand), gain);
        qualityAttachment   = std::make_unique<SliderAttachment>(processor.state, parameterId("q", selectedBand), quality);
        typeAttachment      = std::make_unique<ComboAttachment>(processor.state, "bandType" + juce::String(selectedBand + 1), typeChoice);
        bandEnabledAttachment = std::make_unique<ButtonAttachment>(processor.state, "bandEnabled" + juce::String(selectedBand + 1), bandEnabled);
        for (auto* label : {&frequencyLabel, &gainLabel, &qualityLabel})
            label->setColour(juce::Label::textColourId, StudioTheme::creamTitle);
        bandChoice.setColour(juce::ComboBox::textColourId, bandColour(selectedBand));
        bandChoice.setTitle("Spectral EQ band "+juce::String(selectedBand+1)+" of 16");
        bandChoice.setSelectedId(selectedBand + 1, juce::dontSendNotification);
        repaint();
    }

    void setParameter(const char* base, float number, bool completeGesture = false) {
        auto* parameter = processor.state.getParameter(parameterId(base, selectedBand));
        if (completeGesture) { processor.beginUiTransaction("EQ Q"); parameter->beginChangeGesture(); }
        parameter->setValueNotifyingHost(parameter->convertTo0to1(number));
        if (completeGesture) { parameter->endChangeGesture(); processor.finishUiTransaction(); }
    }

    void endDrag() {
        if (!draggingNode) return;
        processor.state.getParameter(parameterId("frequency", selectedBand))->endChangeGesture();
        processor.state.getParameter(parameterId("gain", selectedBand))->endChangeGesture();
        draggingNode = false;
        processor.finishUiTransaction();
    }

    void timerCallback() override {
        eqEnabled.setToggleState(processor.state.getRawParameterValue("eq")->load() > .5f && processor.state.getRawParameterValue("eqPresent")->load() > .5f, juce::dontSendNotification);
        limiterEnabled.setToggleState(processor.state.getRawParameterValue("lim")->load() > .5f && processor.state.getRawParameterValue("limPresent")->load() > .5f, juce::dontSendNotification);
        if (showingBrain) refreshBrain();
        else if(auto phase=processor.brain.headerPhaseUI())refreshLearnHeader(*phase);
        {
            const int mode = processor.auditionMode.load();
            auditionButton.setButtonText(mode == 0 ? "A/B: OFF"
                                       : mode == 1 ? (processor.auditionReady.load() ? "A: ORIG" : "A: ...")
                                                   : (processor.auditionReady.load() ? "B: MASTER" : "B: ..."));
            auditionButton.setToggleState(mode != 0, juce::dontSendNotification);
        }
        undoButton.setEnabled(processor.undoManager.canUndo());
        redoButton.setEnabled(processor.undoManager.canRedo());
        gain.setEnabled(gainApplies(selectedBand));
        gainLabel.setText(gainApplies(selectedBand) ? "GAIN" : "GAIN (N/A)", juce::dontSendNotification);

        int start, count, start2, count2;
        processor.limiterFifo.prepareToRead(processor.limiterFifo.getNumReady(), start, count, start2, count2);
        auto takeFrames = [&](int first, int size) {
            for (int i = 0; i < size; ++i) {
                auto frame = processor.limiterFrames[first + i];
                if (historyCount && (frame.generation != limiterHistory[(historyHead + 999) % 1000].generation
                                  || frame.endSample <= limiterHistory[(historyHead + 999) % 1000].endSample)) {
                    historyCount = 0; historyHead = 0;
                }
                limiterHistory[historyHead] = frame;
                historyHead = (historyHead + 1) % 1000;
                historyCount = std::min<size_t>(1000, historyCount + 1);
            }
        };
        takeFrames(start, count); takeFrames(start2, count2);
        processor.limiterFifo.finishedRead(count + count2);
        if (count + count2) lastLimiterUpdate = juce::Time::getMillisecondCounterHiRes();

        processor.responseFifo.prepareToRead(processor.responseFifo.getNumReady(), start, count, start2, count2);
        for (int i = 0; i < count; ++i) { response = processor.responses[start + i]; haveResponse = true; }
        for (int i = 0; i < count2; ++i) { response = processor.responses[start2 + i]; haveResponse = true; }
        processor.responseFifo.finishedRead(count + count2);
        if (count + count2) {
            for (auto& p : modulePanels) if (p) p->update(response);
            parallelPanel.update(response); exciterPanel.update(response); analogPanel.update(response);
            bassPanel.update(response); transientPanel.update(response); truePeakPanel.update(response);
        }

        processor.fifo.prepareToRead(processor.fifo.getNumReady(), start, count, start2, count2);
        auto consume = [&](int first, int size) {
            for (int i = 0; i < size; ++i) {
                float l = processor.traceL[first + i], r = processor.traceR[first + i];
                samples[0][head] = l; samples[1][head] = r;
                scope[head % 1024] = { r - l, r + l };
                head = (head + 1) % 32768;
            }
        };
        consume(start, count); consume(start2, count2);
        processor.fifo.finishedRead(count + count2);
        if (count + count2 && modulePanels[2]) modulePanels[2]->updateScope(scope);

        if (count + count2 > 0) {
            const int size = 1 << fftOrder;
            for (int i = 0; i < size; ++i) {
                float window = .5f - .5f * std::cos(juce::MathConstants<float>::twoPi * i / (size - 1));
                int index = (head + 32768 - size + i) % 32768;
                fftLeft[i] = samples[0][index] * window;
                fftRight[i] = samples[1][index] * window;
            }
            std::fill(fftLeft.begin() + size, fftLeft.begin() + size * 2, 0.f);
            std::fill(fftRight.begin() + size, fftRight.begin() + size * 2, 0.f);
            fft->performFrequencyOnlyForwardTransform(fftLeft.data());
            fft->performFrequencyOnlyForwardTransform(fftRight.data());
            double now = juce::Time::getMillisecondCounterHiRes();
            float releaseCoeff = lastAnalysis > 0 ? static_cast<float>(std::exp(-(now - lastAnalysis) / 150.0)) : 0.f;
            lastAnalysis = now;
            for (int i = 0; i <= size / 2; ++i) {
                float level = masterlab::stereoSpectrumAmplitude(fftLeft[i], fftRight[i], size);
                spectrum[i] = level > spectrum[i] ? level : releaseCoeff * spectrum[i] + (1.f - releaseCoeff) * level;
            }
            if (modulePanels[2]) {
                std::array<float, 512> bins{};
                for (size_t i = 0; i < bins.size(); ++i) {
                    float hz = 20.f * std::pow(static_cast<float>(sampleRate() * .5) / 20.f, static_cast<float>(i) / 511.f);
                    float position = std::clamp(hz * size / static_cast<float>(sampleRate()), 0.f, static_cast<float>(size / 2 - 1));
                    int bin = static_cast<int>(position);
                    bins[i] = spectrum[bin] + (position - bin) * (spectrum[bin + 1] - spectrum[bin]);
                }
                modulePanels[2]->updateSpectrum(bins);
            }
        }
        {
            const float curPeakDb = juce::Decibels::gainToDecibels(processor.peak.load(), -100.f);
            const double nowMs = juce::Time::getMillisecondCounterHiRes();
            if (curPeakDb >= peakHoldDb) {
                peakHoldDb = curPeakDb;
                peakHoldTime = nowMs;
            } else if (nowMs - peakHoldTime > 1200.0) {
                peakHoldDb = std::max(curPeakDb, peakHoldDb - 0.85f);
            }
        }
        if(lastAnalysis>0 && juce::Time::getMillisecondCounterHiRes()-lastAnalysis>750.){
            for(auto& v:spectrum)v*=.78f;for(auto& point:scope)point*=.78f;
            if(modulePanels[2]){modulePanels[2]->updateScope(scope);modulePanels[2]->fadeSpectrum();}
        }
        repaint();
    }

    void configureSlider(juce::Slider& slider, juce::Label& label, const char* name, const char* id) {
        addAndMakeVisible(slider); addAndMakeVisible(label);
        label.setText(name, juce::dontSendNotification);
        label.setJustificationType(juce::Justification::centred);
        label.setColour(juce::Label::textColourId, StudioTheme::creamTitle);
        slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 124, 24);
        slider.setComponentID(id);
        slider.setTitle(name);
        slider.setDescription("Editable value. Drag or type in the readout.");
        slider.setWantsKeyboardFocus(true);
        slider.setColour(juce::Slider::rotarySliderFillColourId, accent);
    }

public:
    explicit Editor(Processor& p)
        : AudioProcessorEditor(p), processor(p),
          exciterPanel(processor, theme), analogPanel(processor, theme),
          bassPanel(processor, theme), transientPanel(processor, theme),
          truePeakPanel(processor, theme), parallelPanel(processor, theme) {
        theme.setColour(juce::ResizableWindow::backgroundColourId, background);
        setLookAndFeel(&theme);

        for (int i = 0; i < 4; ++i) {
            modulePanels[i] = std::make_unique<ModulePanel>(processor, theme, i);
            modulePanels[i]->setComponentID("module-panel-" + juce::String(i));
            addChildComponent(*modulePanels[i]);
        }
        addChildComponent(parallelPanel);
        addChildComponent(exciterPanel);
        addChildComponent(analogPanel);
        addChildComponent(bassPanel);
        addChildComponent(transientPanel);
        addChildComponent(truePeakPanel);

        for (auto* button : {&dynamicView, &dynamicsView, &stereoView, &stabilizerView, &modulesButton})
            addAndMakeVisible(button);
        dynamicView.setButtonText("DYN EQ");
        dynamicsView.setButtonText("DYNAMICS");
        stereoView.setButtonText("STEREO");
        stabilizerView.setButtonText("STABILIZER");
        modulesButton.setButtonText("+ MODULES");
        dynamicView.setComponentID("view-dynamic-eq");
        dynamicsView.setComponentID("view-dynamics");
        stereoView.setComponentID("view-stereo");
        stabilizerView.setComponentID("view-stabilizer");
        modulesButton.setComponentID("module-menu");
        dynamicView.onClick = [this] { showModule(0); };
        dynamicsView.onClick = [this] { showModule(1); };
        stereoView.onClick = [this] { showModule(2); };
        stabilizerView.onClick = [this] { showModule(3); };

        addAndMakeVisible(routingChoice);
        routingChoice.setComponentID("chain-routing");
        routingChoice.setTitle("Signal routing");
        routingChoice.addItem("Serial", 1);
        routingChoice.addItem("Parallel", 2);
        routingAttachment = std::make_unique<ComboAttachment>(processor.state, "routingMode", routingChoice);
        routingChoice.setTooltip("Serial: modules process in chain order. Parallel: each present module receives aligned input and uses explicit trim/wet controls. A limiter branch does not limit the whole sum.");
        routingChoice.onChange = [this] { if (routingChoice.getSelectedId() == 2) showParallel(); else showLimiter(false); };

        modulesButton.onClick = [this] {
            if(browser.isVisible() && browser.getTitle()=="MODULE LIBRARY"){browser.dismiss();return;}
            browser.begin(true,"MODULE LIBRARY","Open a processor without changing audio. Add/remove and bypass are independent.",&modulesButton,[this](int id){
                if(id>=40&&id<46){const int k=id-40;if(k<3||k==5)showModule(k==5?3:k);else showLimiter(k==4);return;}
                if(id==30){showExciter();return;} if(id==31){showAnalog();return;} if(id==32){showBass();return;} if(id==33){showTransient();return;} if(id==34){showFinalTruePeak();return;}
                if(id>=10&&id<16){const int k=id-10;const auto* pid=std::array<const char*,6>{"dynamicEqPresent","dynamicsPresent","stereoPresent","eqPresent","limPresent","stabilizerPresent"}[k];processor.setModulePresentUI(k,processor.state.getRawParameterValue(pid)->load()<.5f);}
                if(id>=20&&id<26)toggleParameter(std::array<const char*,6>{"dynamicEqOn","dynamicsOn","stereoOn","eq","lim","stabilizerOn"}[id-20]);repaint();
            });
            const std::array<const char*,6> names{"Dynamic EQ","Smart Dynamics","Stereo Architect","Spectral EQ","Limiter","Stabilizer"},ids{"dynamicEqPresent","dynamicsPresent","stereoPresent","eqPresent","limPresent","stabilizerPresent"},ons{"dynamicEqOn","dynamicsOn","stereoOn","eq","lim","stabilizerOn"};
            for(int i=0;i<6;++i){bool p=processor.state.getRawParameterValue(ids[i])->load()>.5f,a=processor.state.getRawParameterValue(ons[i])->load()>.5f;browser.append(names[i],!p?"NOT IN CHAIN":a?"ACTIVE":"BYPASSED",40+i,10+i,p,20+i,a);}
            const std::array<const char*,5> postNames{"Harmonic Exciter","Analog Color","Bass Architect","Transient Sculptor","Final True-Peak"},postIds{"exciterPresent","analogPresent","bassPresent","transientPresent","truePeakPresent"};
            for(int i=0;i<5;++i)browser.append(postNames[i],processor.state.getRawParameterValue(postIds[i])->load()>.5f?"POST CHAIN / IN":"POST CHAIN / OUT",30+i);
            browser.reveal();
        };

        configureSlider(frequency, frequencyLabel, "FREQUENCY", "eq-frequency"); frequency.setTextValueSuffix(" Hz");
        configureSlider(gain, gainLabel, "GAIN", "eq-gain"); gain.setTextValueSuffix(" dB");
        configureSlider(quality, qualityLabel, "BANDWIDTH / Q", "eq-q");
        auto activateEditedBand = [this] {
            auto* param = processor.state.getParameter("bandEnabled" + juce::String(selectedBand + 1));
            if (param->getValue() < .5f) param->setValueNotifyingHost(1.f);
        };
        frequency.onDragStart = activateEditedBand;
        gain.onDragStart      = activateEditedBand;
        quality.onDragStart   = activateEditedBand;

        configureSlider(ceiling, ceilingLabel, "LIMITER CEILING", "limiter-ceiling"); ceiling.setTextValueSuffix(" dBFS");
        configureSlider(drive, driveLabel, "DRIVE", "limiter-drive"); drive.setTextValueSuffix(" dB");
        configureSlider(release, releaseLabel, "RELEASE", "limiter-release"); release.setTextValueSuffix(" ms");
        drive.setTooltip("Gain into limiting, 0 to 24 dB. Included only in the wet limiter signal. Smoothed over 20 ms.");
        release.setTooltip("Limiter envelope recovery, 10 to 1000 ms. Short settings can distort low frequencies. The coefficient is smoothed over 20 ms.");
        driveAttachment   = std::make_unique<SliderAttachment>(processor.state, "limiterDrive", drive);
        releaseAttachment = std::make_unique<SliderAttachment>(processor.state, "limiterRelease", release);
        frequency.setTooltip("Selected bell frequency. Drag its graph node horizontally to change it.");
        gain.setTooltip("Selected band gain. Drag its graph node vertically to change it.");
        quality.setTooltip("Band width. Higher Q is narrower. Use the mouse wheel over the graph node.");
        ceiling.setTooltip("Sample-peak ceiling at the limiter output. This is not a True Peak limiter. EQ after the limiter can exceed this ceiling.");

        addAndMakeVisible(typeChoice); typeChoice.setComponentID("eq-type");
        typeChoice.addItemList(juce::StringArray{"Bell", "Low Shelf", "High Shelf", "High Pass (12)", "Low Pass (12)", "Notch"}, 1);
        typeChoice.setTooltip("Minimum-phase filters. High/low pass: fixed 12 dB/oct. Shelf Q controls resonance. Gain is unused for high/low pass and notch.");
        addAndMakeVisible(bandEnabled); bandEnabled.setComponentID("eq-band-active");
        bandEnabled.setTooltip("Enable this band with a smoothed transition; the filter remains warm.");
        addAndMakeVisible(bandChoice); bandChoice.setComponentID("eq-band");
        addAndMakeVisible(fftChoice);  fftChoice.setComponentID("fft-size");
        for (int order = 12; order <= 15; ++order) fftChoice.addItem("FFT " + juce::String(1 << order), order);
        fftChoice.setSelectedId(fftOrder, juce::dontSendNotification);
        fftChoice.setTooltip("Spectrum resolution only. FFT runs outside the audio callback and does not alter audio latency. L/R energy preserves opposite-phase signals.");
        fftChoice.onChange = [this] {
            fftOrder = juce::jlimit(12, 15, fftChoice.getSelectedId());
            fftChoice.setSelectedId(fftOrder, juce::dontSendNotification);
            fft = std::make_unique<juce::dsp::FFT>(fftOrder);
            spectrum.fill(0.f); lastAnalysis = 0;
            if(modulePanels[2])modulePanels[2]->updateSpectrum({});
        };
        for (int i = 1; i <= 16; ++i) bandChoice.addItem("Band " + juce::String(i), i);
        bandChoice.onChange = [this] { endDrag(); selectBand(bandChoice.getSelectedId() - 1); };

        addAndMakeVisible(eqEnabled); addAndMakeVisible(limiterEnabled);
        eqEnabled.setComponentID("eq-active"); limiterEnabled.setComponentID("limiter-active");
        // These two toggles represent presence AND enable. A direct ButtonAttachment
        // sends synchronous click notifications on parameter updates, which re-entered
        // setModulePresentUI and nested host gestures. Use explicit user-only clicks
        // plus the existing timer's non-notifying state refresh instead.
        eqEnabled.setClickingTogglesState(true); limiterEnabled.setClickingTogglesState(true);
        eqEnabled.onClick = [this] {
            if(eqEnabled.getToggleState() && processor.state.getRawParameterValue("eqPresent")->load()<.5f) processor.setModulePresentUI(3,true);
            if(eqEnabled.getToggleState() != (processor.state.getRawParameterValue("eq")->load()>.5f)) toggleParameter("eq");
        };
        limiterEnabled.onClick = [this] {
            if(limiterEnabled.getToggleState() && processor.state.getRawParameterValue("limPresent")->load()<.5f) processor.setModulePresentUI(4,true);
            if(limiterEnabled.getToggleState() != (processor.state.getRawParameterValue("lim")->load()>.5f)) toggleParameter("lim");
        };
        eqEnabled.setToggleState(processor.state.getRawParameterValue("eq")->load()>.5f && processor.state.getRawParameterValue("eqPresent")->load()>.5f,juce::dontSendNotification);
        limiterEnabled.setToggleState(processor.state.getRawParameterValue("lim")->load()>.5f && processor.state.getRawParameterValue("limPresent")->load()>.5f,juce::dontSendNotification);
        ceilingAttachment = std::make_unique<SliderAttachment>(processor.state, "ceiling", ceiling);

        addAndMakeVisible(eqView); addAndMakeVisible(limiterView); addAndMakeVisible(inspectorView);
        inspectorView.setComponentID("view-inspector"); inspectorView.onClick = [this] { showInspector(); };
        eqView.setComponentID("view-eq"); limiterView.setComponentID("view-limiter");
        eqView.onClick = [this] { showLimiter(false); }; limiterView.onClick = [this] { showLimiter(true); };
        eqView.setClickingTogglesState(false); limiterView.setClickingTogglesState(false);

        addAndMakeVisible(resetMetersButton); resetMetersButton.setComponentID("reset-meters");
        resetMetersButton.onClick = [this] { peakHoldDb=-100.f;processor.resetMeterRequest.store(true);repaint(); };
        resetMetersButton.setTooltip("Reset RMS, sample peaks and LUFS at the next audio callback. Audio settings and processing are preserved.");
        resetMetersButton.setVisible(false);

        addAndMakeVisible(auditionButton);
        auditionButton.setComponentID("header-audition");
        auditionButton.onClick = [this] { processor.auditionMode.store((processor.auditionMode.load() + 1) % 3); };
        auditionButton.setTooltip("Audition original / mastered / off. Wait for aligned loudness measurement. Audition is not saved; turn off before realtime recording or export.");

        addAndMakeVisible(learnButton);learnButton.setComponentID("header-learn");learnButton.setTitle("Learn mastering settings");
        learnButton.setTooltip("Start analysis of incoming mix, or open the running analysis/review. No audio settings change until Apply.");
        learnButton.onClick=[this]{showBrain();auto current=processor.brain.readUI();if(!learnActive(current.phase)&&!(current.phase==masterlab::BrainPhase::Ready&&current.proposal.valid&&!processor.brainStaleUI()))processor.startBrainUI(brainConfig());refreshBrain();};
        addAndMakeVisible(undoButton); addAndMakeVisible(redoButton); addAndMakeVisible(presetButton);
        undoButton.setComponentID("undo"); redoButton.setComponentID("redo"); undoButton.setTitle("Undo"); redoButton.setTitle("Redo"); presetButton.setComponentID("preset");
        undoButton.onClick = [this] { endDrag(); processor.undo(); };
        redoButton.onClick = [this] { endDrag(); processor.redo(); };
        undoButton.setTooltip("Undo the last parameter transaction. Host automation may also be recorded while it runs.");
        redoButton.setTooltip("Redo an undone transaction.");
        presetButton.onClick = [this] {
            if(browser.isVisible() && browser.getTitle()=="PRESET LIBRARY"){browser.dismiss();return;}
            browser.begin(false,"PRESET LIBRARY",lastPresetName.isEmpty()?"Load or save a Master 2 .jmlx preset.":"Last file: "+lastPresetName,&presetButton,[this](int sel){choosePreset(sel==2);});
            browser.append("LOAD PRESET...","",1);browser.append("SAVE PRESET...","",2);browser.reveal();
        };

        addAndMakeVisible(brainView); brainView.setComponentID("view-brain"); brainView.onClick = [this] { showBrain(); };
        for (size_t i = 0; i < masterlab::brainGenres.size(); ++i) brainGenre.addItem(masterlab::brainGenres[i], static_cast<int>(i) + 1);
        for (size_t i = 0; i < masterlab::brainStyles.size(); ++i) brainStyle.addItem(masterlab::brainStyles[i], static_cast<int>(i) + 1);
        for (int seconds : {8, 16, 30, 60}) brainDuration.addItem(juce::String(seconds) + " seconds", seconds);
        auto config = processor.brain.readUI().config;
        brainGenre.setSelectedId(config.genre + 1, juce::dontSendNotification);
        brainStyle.setSelectedId(config.style + 1, juce::dontSendNotification);
        brainDuration.setSelectedId(config.seconds, juce::dontSendNotification);
        brainTarget.setRange(-24, -8, .1); brainTarget.setValue(config.targetLufs, juce::dontSendNotification); brainTarget.setTextValueSuffix(" LUFS");
        brainCeiling.setRange(-6, -.1, .1); brainCeiling.setValue(config.ceiling, juce::dontSendNotification); brainCeiling.setTextValueSuffix(" dBFS");
        brainRefAmount.setRange(0,100,1);brainRefAmount.setValue(config.referenceAmount*100,juce::dontSendNotification);brainRefAmount.setTextValueSuffix(" %");brainRefAmount.setComponentID("brain-reference-amount");brainRefAmount.setTitle("Reference correction limit");brainRefAmount.setTooltip("Limits the maximum EQ correction per band: 100% = +/-3 dB, 0% = no proposal. Does not blend or modify audio directly.");
        brainIntensity.setRange(.25, 1.5, .05); brainIntensity.setValue(config.intensity, juce::dontSendNotification); brainIntensity.setTextValueSuffix(" x");
        brainUseStabilizer = config.useStabilizer; brainAutomatic = config.automaticModules;
        brainUseStereo = config.useStereo; brainUseDynamics = config.useDynamics; brainUseDynamicEq = config.useDynamicEq;
        brainEq.setToggleState(config.useEq, juce::dontSendNotification);
        brainLimiter.setToggleState(config.useLimiter, juce::dontSendNotification);
        for (auto* component : std::initializer_list<juce::Component*>{
            &brainGenre, &brainStyle, &brainDuration, &brainTarget, &brainCeiling, &brainIntensity,
            &brainModulesButton, &brainAnalyse, &brainApply, &brainReport, &brainRefCapture, &brainRefMatch, &brainRefFile, &brainRefAmount, &brainCharacter, &brainSaveProfile, &brainExportAB})
            addAndMakeVisible(component);
        for (auto* slider : {&brainTarget, &brainCeiling, &brainIntensity, &brainRefAmount}) {
            slider->setSliderStyle(juce::Slider::LinearHorizontal);
            slider->setTextBoxStyle(juce::Slider::TextBoxRight, false, 72, 24);
        }
        for (size_t i = 0; i < brainLabels.size(); ++i) {
            auto& label = brainLabels[i]; addAndMakeVisible(label);
            label.setText(std::array<const char*, 6>{"Genre profile", "Style", "Target loudness", "Output ceiling", "Analysis length", "Tonal intensity"}[i], juce::dontSendNotification);
            label.setColour(juce::Label::textColourId, muted);
        }
        brainReport.setTitle("Master Brain recommendation report");
        brainReport.setMultiLine(true, true); brainReport.setReadOnly(true); brainReport.setScrollbarsShown(true);
        brainReport.setFont(theme.font(13.f));brainReport.setIndents(8,6);
        brainReport.setColour(juce::TextEditor::backgroundColourId, StudioTheme::glassBg);
        brainReport.setColour(juce::TextEditor::textColourId, StudioTheme::creamText);
        brainReport.setColour(juce::TextEditor::outlineColourId, StudioTheme::bronzeDim);
        brainModulesButton.setComponentID("brain-processors");
        brainModulesButton.setTooltip("Review permitted processing modules before analysis.");
        brainModulesButton.onClick = [this] {
            juce::PopupMenu menu;
            menu.addItem(7, "Stabilizer", true, brainUseStabilizer);
            menu.addItem(6, "Automatically select needed modules", true, brainAutomatic);
            menu.addSeparator();
            menu.addItem(1, "Spectral EQ", true, brainEq.getToggleState());
            menu.addItem(2, "Limiter", true, brainLimiter.getToggleState());
            menu.addItem(3, "Stereo Architect", true, brainUseStereo);
            menu.addItem(4, "Smart Dynamics", true, brainUseDynamics);
            menu.addItem(5, "Dynamic EQ", true, brainUseDynamicEq);
            auto safe = juce::Component::SafePointer<Editor>(this);
            menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(brainModulesButton), [safe](int id) {
                if (!safe || !id) return;
                if (id == 7) safe->brainUseStabilizer = !safe->brainUseStabilizer;
                if (id == 6) safe->brainAutomatic = !safe->brainAutomatic;
                if (id == 1) safe->brainEq.setToggleState(!safe->brainEq.getToggleState(), juce::dontSendNotification);
                if (id == 2) safe->brainLimiter.setToggleState(!safe->brainLimiter.getToggleState(), juce::dontSendNotification);
                if (id == 3) safe->brainUseStereo = !safe->brainUseStereo;
                if (id == 4) safe->brainUseDynamics = !safe->brainUseDynamics;
                if (id == 5) safe->brainUseDynamicEq = !safe->brainUseDynamicEq;
                safe->processor.brain.reviseUI(safe->brainConfig());
                safe->refreshBrain();
            });
        };
        auto revise = [this] { if (!brainControlsUpdating) { processor.brain.reviseUI(brainConfig()); refreshBrain(); } };
        brainRefFile.setComponentID("brain-reference-file");brainRefFile.setTooltip("Import a local WAV/FLAC reference or saved SKMP profile. Audio analysis is worker-side and local.");brainRefFile.onClick=[this]{chooseReferenceFile();};
        brainRefCapture.setComponentID("brain-reference-capture");brainRefMatch.setComponentID("brain-reference-match");
        brainRefCapture.setTooltip("Play the mastered reference through this plugin input. Capture analysis only; no parameters are changed.");
        brainRefMatch.setTooltip("Enable tonal reference matching. Switch the plugin input back to your unmastered mix, then Learn. Existing non-EQ settings are preserved.");
        brainRefMatch.setClickingTogglesState(true);brainRefMatch.setToggleState(config.referenceMatch&&processor.brain.readUI().reference.valid,juce::dontSendNotification);
        brainRefCapture.onClick=[this]{if(learnActive(processor.brain.phaseUI()))return;auto cfg=brainConfig();cfg.captureReference=true;cfg.referenceMatch=false;processor.startBrainUI(cfg);refreshBrain();};
        brainSaveProfile.setComponentID("brain-save-profile");brainSaveProfile.setTitle("Save reference profile");brainSaveProfile.setTooltip("Save only measured descriptors to a local SKMP file, without audio.");brainSaveProfile.onClick=[this]{chooseReferenceProfile();};
        brainRefMatch.onClick=[this]{processor.brain.reviseUI(brainConfig());refreshBrain();};
        brainCharacter.setComponentID("brain-character");brainCharacter.setTitle("Reference matching scope");brainCharacter.setClickingTogglesState(true);brainCharacter.setToggleState(config.referenceCharacter,juce::dontSendNotification);brainCharacter.setTooltip("Opt in to experimental EQ, compression and stereo matching. Default is EQ-only. No changes until Apply.");brainCharacter.onClick=revise;
        brainGenre.onChange = revise; brainStyle.onChange = revise; brainDuration.onChange = revise;
        brainTarget.onValueChange = revise; brainCeiling.onValueChange = revise; brainIntensity.onValueChange = revise; brainRefAmount.onValueChange = revise;
        brainEq.onClick = revise; brainLimiter.onClick = revise;

        brainAnalyse.setComponentID("brain-analyse"); brainApply.setComponentID("brain-apply");
        brainDuration.setTitle("Analysis duration");brainCeiling.setTitle("Analysis ceiling");brainIntensity.setTitle("Tonal intensity");
        brainReport.setComponentID("brain-report"); brainGenre.setComponentID("brain-genre");
        brainStyle.setComponentID("brain-style"); brainTarget.setComponentID("brain-target");
        brainAnalyse.onClick = [this] {
            auto current = processor.brain.readUI();
            if (brainAnalyse.getButtonText() == "Cancel analysis" || current.phase == masterlab::BrainPhase::Pending
             || current.phase == masterlab::BrainPhase::Analysing || current.phase == masterlab::BrainPhase::Validating)
                processor.brain.cancelUI();
            else
                processor.startBrainUI(brainConfig());
            refreshBrain();
        };
        brainExportAB.setComponentID("brain-export-ab");brainExportAB.setTitle("Export matched candidate comparison");brainExportAB.setTooltip("Export a local WAV: 4 seconds baseline, 250 ms silence, 4 seconds candidate, level matched. No audio is saved until you choose a new file.");brainExportAB.onClick=[this]{chooseAuditionExport();};
        brainApply.onClick = [this] { processor.applyBrainUI(); refreshBrain(); };
        brainApply.setTooltip("Apply only the reviewed proposal, then re-measure the full song. Disabled if audio settings changed since capture. Undo restores the previous state.");
        brainEq.setTooltip("Include EQ: replaces all 16 bands on Apply. Untick to preserve the current EQ.");
        brainLimiter.setTooltip("Include sample-peak limiter and move it after EQ. No true-peak guarantee.");

        addChildComponent(browser);
        selectBand(0);
        showLimiter(false);
        if (routingChoice.getSelectedId() == 2) showParallel();
        setResizable(true, true);
        setResizeLimits(1000, 700, 2000, 1400);
        setSize(1200, 800);
        startTimerHz(30);
    }

    void chooseReferenceFile() {
        if(presetDialogOpen||learnActive(processor.brain.phaseUI()))return;
        presetDialogOpen=true;
        presetChooser=std::make_unique<juce::FileChooser>("Import mastered reference",juce::File::getSpecialLocation(juce::File::userMusicDirectory),"*.wav;*.flac;*.skmp");
        auto safe=juce::Component::SafePointer<Editor>(this);
        presetChooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles,[safe](const juce::FileChooser& chooser){
            if(!safe)return;safe->presetDialogOpen=false;auto file=chooser.getResult();if(file==juce::File{})return;
            if(!(file.hasFileExtension("skmp")?safe->processor.brain.loadReferenceProfileUI(file):safe->processor.brain.importReferenceUI(file,safe->brainDuration.getSelectedId())))safe->brainRefFile.setTooltip("Import could not start. Check file and current analysis state.");
            safe->refreshBrain();
        });
    }

    void chooseAuditionExport() {
        if(presetDialogOpen||processor.brainStaleUI())return;
        presetDialogOpen=true;auto initial=juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getNonexistentChildFile("Master2_AB",".wav");
        presetChooser=std::make_unique<juce::FileChooser>("Export baseline then candidate WAV (new file)",initial,"*.wav");auto safe=juce::Component::SafePointer<Editor>(this);
        presetChooser->launchAsync(juce::FileBrowserComponent::saveMode|juce::FileBrowserComponent::canSelectFiles,[safe](const juce::FileChooser& chooser){if(!safe)return;safe->presetDialogOpen=false;auto file=chooser.getResult();if(file==juce::File{})return;bool ok=!safe->processor.brainStaleUI()&&safe->processor.brain.exportAuditionUI(file.withFileExtension("wav"));safe->brainExportAB.setTooltip(ok?"Comparison exported: A, silence, B.":"Export failed; choose a new WAV path and ensure the proposal is current.");});
    }

    void chooseReferenceProfile() {
        if(presetDialogOpen||learnActive(processor.brain.phaseUI()))return;
        presetDialogOpen=true;auto initial=juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("MasterReference.skmp");
        presetChooser=std::make_unique<juce::FileChooser>("Save mastering reference profile",initial,"*.skmp");auto safe=juce::Component::SafePointer<Editor>(this);
        presetChooser->launchAsync(juce::FileBrowserComponent::saveMode|juce::FileBrowserComponent::canSelectFiles|juce::FileBrowserComponent::warnAboutOverwriting,[safe](const juce::FileChooser& chooser){if(!safe)return;safe->presetDialogOpen=false;auto file=chooser.getResult();if(file==juce::File{})return;bool ok=safe->processor.brain.saveReferenceProfileUI(file.withFileExtension("skmp"));safe->brainSaveProfile.setTooltip(ok?"Saved measured reference profile.":"Profile save failed. No audio settings changed.");safe->refreshBrain();});
    }

    void choosePreset(bool save) {
        if(presetDialogOpen)return;
        auto dir=lastPresetDirectory.isDirectory()?lastPresetDirectory:juce::File::getSpecialLocation(juce::File::userDocumentsDirectory);
        auto initial = dir.getChildFile("SkellyMaster2.jmlx");
        presetDialogOpen=true;
        presetChooser = std::make_unique<juce::FileChooser>(save ? "Save Skelly Master 2 preset" : "Load Skelly Master 2 preset", initial, "*.jmlx");
        auto safe = juce::Component::SafePointer<Editor>(this);
        int chooserFlags = save ? (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting)
                         : (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles);
        presetChooser->launchAsync(chooserFlags, [safe, save](const juce::FileChooser& chooser) {
            if (!safe) return;
            safe->presetDialogOpen=false;
            auto file = chooser.getResult();
            if (file == juce::File{}) return;
            bool ok = save ? safe->processor.savePreset(file) : safe->processor.loadPreset(file);
            if(ok){safe->lastPresetName=file.getFileName();safe->lastPresetDirectory=file.getParentDirectory();}
            safe->presetButton.setButtonText(ok ? "PRESETS" : "PRESET ERROR");
            safe->presetButton.setTooltip(ok ? file.getFileName() : "Preset could not be read or written. Invalid data leaves parameters unchanged.");
        });
    }

    ~Editor() override { processor.auditionMode.store(0); stopTimer(); endDrag(); setLookAndFeel(nullptr); }

    void resized() override {
        const int m = margin();
        const int w = getWidth();

        // R11: a full-width engraved faceplate, with compact command groups.
        // Preserve the navigation strip and all existing actions/attachments.
        const bool tight = w < 1120;
        const int hGap = 5;
        const int pW = tight ? 88 : 106, uW = tight ? 34 : 40;
        const int abW = tight ? 90 : 104, rW = tight ? 105 : 115, mW = tight ? 92 : 114;
        const int learnW=tight?70:76;
        const int commandW = pW + 2*uW + abW + learnW + rW + mW + 5*hGap + 13;
        const int rightReserve = tight ? 145 : 170;
        const int leftReserve = tight ? 250 : 270;
        const int free = std::max(0, w - leftReserve - rightReserve - commandW);
        int hx = leftReserve + free/2;
        presetButton.setBounds(hx, 8, pW, 30); hx += pW + hGap;
        undoButton.setBounds(hx, 8, uW, 30);   hx += uW + hGap;
        redoButton.setBounds(hx, 8, uW, 30);   hx += uW + 13;
        auditionButton.setBounds(hx, 8, abW, 30); hx += abW + hGap;
        learnButton.setBounds(hx, 8, learnW, 30); hx += learnW+hGap;
        routingChoice.setBounds(hx, 8, rW, 30);   hx += rW + hGap;
        modulesButton.setBounds(hx, 8, mW, 30);

        // Module navigation tab bar (8 hardware tabs)
        const int navGap = 6;
        const int navTotalW = w - m * 2;
        const int navW = (navTotalW - navGap * 7) / 8;
        int navIdx = 0;
        for (auto* button : {&eqView, &dynamicView, &dynamicsView, &stereoView, &stabilizerView, &limiterView, &inspectorView, &brainView}) {
            button->setBounds(m + navIdx * (navW + navGap), navY, navW, navH);
            ++navIdx;
        }

        // Inspector reset button
        resetMetersButton.setBounds(w - m - 156, bodyY + 2, 156, 26);

        // Master Brain layout
        const int brainW = w - m * 2 - 36;
        const int brainCell = brainW / 4;
        const int bx0 = m + 18;
        for (int i = 0; i < 4; ++i)
            brainLabels[static_cast<size_t>(i)].setBounds(bx0 + i * brainCell, bodyY + 30, brainCell - 12, 18);
        brainSaveProfile.setBounds(w-m-498,bodyY+4,116,24);brainRefFile.setBounds(w-m-376,bodyY+4,116,24);
        brainRefCapture.setBounds(w-m-254,bodyY+4,116,24);
        brainRefMatch.setBounds(w-m-132,bodyY+4,116,24);
        brainGenre.setBounds(bx0, bodyY + 50, brainCell - 12, 26);
        brainStyle.setBounds(bx0 + brainCell, bodyY + 50, brainCell - 12, 26);
        brainTarget.setBounds(bx0 + 2 * brainCell, bodyY + 50, brainCell - 12, 26);brainCharacter.setBounds(brainTarget.getBounds());
        brainCeiling.setBounds(bx0 + 3 * brainCell, bodyY + 50, brainCell - 12, 26);brainRefAmount.setBounds(brainCeiling.getBounds());
        brainLabels[4].setBounds(bx0, bodyY + 84, brainCell - 12, 18);
        brainLabels[5].setBounds(bx0 + brainCell, bodyY + 84, brainCell - 12, 18);
        brainDuration.setBounds(bx0, bodyY + 104, brainCell - 12, 26);
        brainIntensity.setBounds(bx0 + brainCell, bodyY + 104, brainCell - 12, 26);
        brainModulesButton.setBounds(bx0 + 2 * brainCell, bodyY + 104, brainCell - 12, 26);
        brainAnalyse.setBounds(bx0 + 3 * brainCell, bodyY + 100, brainCell - 12, 32);

        const int cardsTop = bodyY + 184;
        const int cardsH = std::max(140, (footerY() - 48) - cardsTop);
        const int cardW = std::clamp(static_cast<int>((w - m * 2) * 0.48f), 260, 580);
        brainReport.setBounds(m + cardW + 22, cardsTop + 30, (w - m * 2) - cardW - 34, cardsH - 44);
        brainApply.setBounds(w - m - 186, footerY() - 40, 186, 32);brainExportAB.setBounds(w-m-322,footerY()-40,128,32);

        // Center EQ toolbar inside center bay (proportionally clamped so controls never overflow)
        const auto cBay = centerBayRect().toNearestInt();
        const int ty = cBay.getY() + 8;
        int tx = cBay.getX() + 10;
        const int cw = cBay.getWidth() - 20;
        const bool cTight = cw < 560;
        const int gap = cTight ? 5 : 8;
        const int bandW = cTight ? 78 : 96;
        const int typeW = cTight ? 102 : 132;
        const int fftW  = cTight ? 86 : 106;
        const int togW  = cTight ? 72 : 80;
        const int eqW   = cTight ? 58 : 64;
        bandChoice.setBounds(tx, ty, bandW, 24); tx += bandW + gap;
        typeChoice.setBounds(tx, ty, typeW, 24); tx += typeW + gap;
        fftChoice.setBounds(tx, ty, fftW, 24);   tx += fftW + gap + 2;
        bandEnabled.setBounds(tx, ty, togW, 24); tx += togW + gap;
        eqEnabled.setBounds(tx, ty, std::min(eqW, std::max(44, cBay.getRight() - 10 - tx)), 24);
        limiterEnabled.setBounds(cBay.getRight() - 96, ty, 86, 24);

        // Lower hardware control deck (4 prominent physical rotary bays)
        const auto d = dockRect().toNearestInt();
        const int cell = d.getWidth() / 4;
        const int labelY = d.getY() + 10;
        const int knobY = labelY + 19;
        const int knobH = std::max(118, d.getHeight() - 34);
        const int boxW = std::min(138, cell - 24);
        for (int i = 0; i < 4; ++i) {
            auto* label  = std::array<juce::Label*, 4>{&frequencyLabel, &gainLabel, &qualityLabel, &ceilingLabel}[i];
            auto* slider = std::array<juce::Slider*, 4>{&frequency, &gain, &quality, &ceiling}[i];
            const int x = d.getX() + i * cell + 8;
            const int knobCellWidth = cell - 16;
            label->setBounds(x, labelY, knobCellWidth, 18);
            slider->setBounds(x, knobY, knobCellWidth, knobH);
            slider->setTextBoxStyle(juce::Slider::TextBoxBelow, false, boxW, 27);
        }
        driveLabel.setBounds(d.getX() + 8, labelY, cell - 16, 18);
        drive.setBounds(d.getX() + 8, knobY, cell - 16, knobH);
        drive.setTextBoxStyle(juce::Slider::TextBoxBelow, false, boxW, 27);
        releaseLabel.setBounds(d.getX() + cell + 8, labelY, cell - 16, 18);
        release.setBounds(d.getX() + cell + 8, knobY, cell - 16, knobH);
        release.setTextBoxStyle(juce::Slider::TextBoxBelow, false, boxW, 27);

        // Secondary module panels fit cleanly between nav bar and forest-green footer
        const juce::Rectangle<int> panelBounds(m, bodyY, w - m * 2, std::max(200, footerY() - 8 - bodyY));
        for (auto& p : modulePanels) p->setBounds(panelBounds);
        parallelPanel.setBounds(panelBounds);
        exciterPanel.setBounds(panelBounds);
        analogPanel.setBounds(panelBounds);
        bassPanel.setBounds(panelBounds);
        transientPanel.setBounds(panelBounds);
        truePeakPanel.setBounds(panelBounds);
        browser.setBounds(panelBounds);
    }

    bool isInterestedInDragSource(const SourceDetails& details) override {
        return details.description.toString().startsWith("module:");
    }

    void itemDropped(const SourceDetails& details) override {
        const int destination = chainAtPoint(details.localPosition.toFloat());
        const int source = details.description.toString().fromFirstOccurrenceOf(":", false, false).getIntValue();
        if (source < 0 || source >= 6 || destination < 0 || source == destination) return;
        const bool legacy = processor.state.getRawParameterValue("order")->load() > .5f;
        auto order = masterlab::decodeOrder(static_cast<int>(processor.state.getRawParameterValue("chainOrder")->load()), legacy);
        auto from = std::find(order.begin(), order.end(), source);
        auto to   = std::find(order.begin(), order.end(), destination);
        if (from == order.end() || to == order.end()) return;
        if (from < to) std::rotate(from, from + 1, to + 1);
        else std::rotate(to, from, from + 1);
        auto* parameter = processor.state.getParameter("chainOrder");
        processor.beginUiTransaction("Move module");
        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost(parameter->convertTo0to1(static_cast<float>(masterlab::encodeOrder(order, legacy))));
        parameter->endChangeGesture();
        processor.finishUiTransaction();
        repaint();
    }

    void mouseMove(const juce::MouseEvent& event) override {
        const bool newPower = headerPowerAvailable() && masterPowerRect().contains(event.position);
        bool newRst = false;
        int newChain = -1, newBand = -1;
        if (showingEqWorkspace() || showingLimiterWorkspace()) {
            newChain = chainAtPoint(event.position);
            newRst = meterResetRect().expanded(3.f).contains(event.position);
        }
        if (showingEqWorkspace()) {
            const auto strip = bandStripRect();
            if (strip.contains(event.position) && event.position.x >= strip.getX() + bandStripLabelWidth()) {
                const float bw = (strip.getWidth() - bandStripLabelWidth()) / 16.f;
                newBand = juce::jlimit(0, 15, static_cast<int>((event.position.x - (strip.getX() + bandStripLabelWidth())) / bw));
            }
        }
        if (newPower != powerHover || newRst != rstHover || newChain != chainMouseHover || newBand != bandStripHover) {
            powerHover = newPower; rstHover = newRst; chainMouseHover = newChain; bandStripHover = newBand;
            setMouseCursor((powerHover || rstHover || chainMouseHover >= 0 || bandStripHover >= 0)
                           ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
            repaint();
        }
    }

    void mouseExit(const juce::MouseEvent&) override {
        if (powerHover || rstHover || chainMouseHover >= 0 || bandStripHover >= 0) {
            powerHover = false; rstHover = false; chainMouseHover = -1; bandStripHover = -1;
            setMouseCursor(juce::MouseCursor::NormalCursor);
            repaint();
        }
    }

    void mouseDown(const juce::MouseEvent& event) override {
        chainDragKind = -1; chainDragging = false; chainHover = -1;
        if (event.mods.isPopupMenu()) return;
        if (masterPowerRect().contains(event.position)) {
            if (headerPowerAvailable()) {
                const bool lim=showingLimiterWorkspace();
                if (processor.state.getRawParameterValue(lim?"limPresent":"eqPresent")->load()<.5f) {
                    processor.setModulePresentUI(lim?4:3,true);
                    if(processor.state.getRawParameterValue(lim?"lim":"eq")->load()<.5f) toggleParameter(lim?"lim":"eq");
                } else toggleParameter(lim?"lim":"eq");
            }
            return;
        }
        if (showingEqWorkspace() || showingLimiterWorkspace()) {
            const int hitChain = chainAtPoint(event.position);
            if (hitChain >= 0) { chainDragKind = hitChain; return; }
            if (meterResetRect().expanded(3.f).contains(event.position)) {
                processor.resetMeterRequest.store(true);
                peakHoldDb = -100.f;
                repaint();
                return;
            }
        }
        if (showingEqWorkspace()) {
            const auto strip = bandStripRect();
            const float labelOffset = bandStripLabelWidth();
            if (strip.contains(event.position) && event.position.x >= strip.getX() + labelOffset) {
                const float bw = (strip.getWidth() - labelOffset) / 16.f;
                const int idx = juce::jlimit(0, 15, static_cast<int>((event.position.x - (strip.getX() + labelOffset)) / bw));
                endDrag(); selectBand(idx);
                return;
            }
        }
        if (event.mods.isPopupMenu() || !showingEqWorkspace() || !plot().expanded(12.f).contains(event.position)) return;
        int nearest = selectedBand;
        float distance = event.position.getDistanceFrom(node(nearest));
        for (int i = 0; i < 16; ++i) {
            if (i != selectedBand && bandType(i) == 0 && std::abs(value("gain", i)) < .01f) continue;
            float d = event.position.getDistanceFrom(node(i));
            if (d < distance) { distance = d; nearest = i; }
        }
        if (distance > 16.f) return;
        selectBand(nearest);
        draggingNode = true;
        processor.beginUiTransaction("EQ node");
        processor.state.getParameter(parameterId("frequency", selectedBand))->beginChangeGesture();
        processor.state.getParameter(parameterId("gain", selectedBand))->beginChangeGesture();
    }

    void mouseDrag(const juce::MouseEvent& event) override {
        if (draggingNode) {
            auto* active=processor.state.getParameter("bandEnabled"+juce::String(selectedBand+1));
            if(active->getValue()<.5f){active->beginChangeGesture();active->setValueNotifyingHost(1.f);active->endChangeGesture();}
            auto area = plot();
            float normal = juce::jlimit(0.f, 1.f, (event.position.x - area.getX()) / area.getWidth());
            setParameter("frequency", static_cast<float>(20.0 * std::pow(sampleRate() * .5 / 20.0, normal)));
            if (gainApplies(selectedBand))
                setParameter("gain", juce::jlimit(-18.f, 18.f, (area.getCentreY() - event.position.y) * 36.f / area.getHeight()));
            repaint();
            return;
        }
        if (chainDragKind < 0) return;
        chainDragging = chainDragging || event.getDistanceFromDragStart() > 4;
        chainHover = chainAtPoint(event.position);
        repaint();
    }

    void mouseUp(const juce::MouseEvent& event) override {
        const bool moved = event.mouseWasDraggedSinceMouseDown();
        endDrag();
        if (chainDragging && chainDragKind >= 0) {
            itemDropped(SourceDetails("module:" + juce::String(chainDragKind), this, event.position.toInt()));
            chainDragKind = -1; chainDragging = false; chainHover = -1;
            repaint();
            return;
        }
        chainDragKind = -1; chainHover = -1;
        if (event.mods.isPopupMenu() && (showingEqWorkspace() || showingLimiterWorkspace())) {
            const int kind = chainAtPoint(event.position);
            if (kind < 0) return;
            auto list = chainModules();
            auto position = std::find(list.begin(), list.end(), kind);
            int index = static_cast<int>(position - list.begin());
            browser.begin(false,"MODULE ORDER","Change the selected module position, or remove it while retaining settings.",nullptr,[this,kind,list,index](int action){
                if(action==3)processor.setModulePresentUI(kind,false);
                if(action==1||action==2){int target=index+(action==1?-1:1);if(target<0||target>=(int)list.size())return;auto rect=chainCardRect((size_t)target,list.size());itemDropped(SourceDetails("module:"+juce::String(kind),this,rect.getCentre().toInt()));}repaint();
            });
            if(index>0)browser.append("MOVE EARLIER","",1);if(index+1<(int)list.size())browser.append("MOVE LATER","",2);browser.append("REMOVE FROM CHAIN","",3);browser.reveal();
            return;
        }
        if (!moved && (showingEqWorkspace() || showingLimiterWorkspace())) {
            const int kind = chainAtPoint(event.position);
            if (kind < 0) return;
            const auto list = chainModules();
            auto it = std::find(list.begin(), list.end(), kind);
            if (it == list.end()) return;
            const auto card = chainCardRect(static_cast<size_t>(it - list.begin()), list.size());
            if (event.position.x - card.getX() < 28.f) {
                toggleParameter(std::array<const char*, 6>{"dynamicEqOn", "dynamicsOn", "stereoOn", "eq", "lim", "stabilizerOn"}[kind]);
                return;
            }
            if (kind < 3 || kind == 5) showModule(kind == 5 ? 3 : kind);
            else showLimiter(kind == 4);
        }
    }

    void mouseWheelMove(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel) override {
        if (showingEqWorkspace() && plot().contains(event.position) && event.position.getDistanceFrom(node(selectedBand)) < 26.f) {
            auto* active = processor.state.getParameter("bandEnabled" + juce::String(selectedBand + 1));
            if (active->getValue() < .5f) active->setValueNotifyingHost(1.f);
            setParameter("q", juce::jlimit(.1f, 10.f, value("q", selectedBand) * std::exp(wheel.deltaY * 2.f)), true);
            repaint();
        } else {
            AudioProcessorEditor::mouseWheelMove(event, wheel);
        }
    }

    void paint(juce::Graphics& g) override {
        theme.paintHardware(g, getLocalBounds());

        // Outer hardware chassis rim
        g.setColour(StudioTheme::bronzeBorder.withAlpha(0.75f));
        g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(1.5f), 6.f, 1.2f);

        // R11: one continuous OG machined faceplate; no nested title capsule.
        theme.paintHeaderFaceplate(g, {5.f, 3.f, static_cast<float>(getWidth()-10), 40.f});
        const bool compactHeader = getWidth() < 1120;
        const int brandRight = presetButton.getX() - 13;
        skelly::ui::drawMachinedSkull(g, {15.f, 6.f, 40.f, 33.f});
        const int titleW = std::max(1, brandRight - 62);
        StudioTheme::paintEngravedText(g, "SKELLY MASTER 2", {62, 4, titleW, 24},
                                       theme.boldFont(compactHeader ? 17.f : 20.f, 0.035f),
                                       StudioTheme::creamTitle, juce::Justification::left);
        g.setColour(StudioTheme::mutedText);
        g.setFont(theme.font(8.5f, 0.14f));
        g.drawFittedText("M-02   /   MASTERING SYSTEM", {63, 27, titleW-1, 12}, juce::Justification::left, 1, 0.9f);
        // Engraved divider marks separate branding, edit and signal controls.
        const auto divider = [&](int x) {
            g.setColour(juce::Colours::black.withAlpha(0.65f));
            g.drawVerticalLine(x, 11.f, 35.f);
            g.setColour(StudioTheme::bronzeBright.withAlpha(0.28f));
            g.drawVerticalLine(x+1, 11.f, 35.f);
        };
        divider(presetButton.getX()-9);
        divider((redoButton.getRight()+auditionButton.getX())/2);
        // Dedicated glass host-status readout instead of floating text.
        const int statusRight = getWidth() - 52;
        const int statusLeft = std::max(modulesButton.getRight()+9, statusRight-(compactHeader?104:126));
        const auto status = juce::Rectangle<int>(statusLeft, 8, std::max(1,statusRight-statusLeft), 30);
        if (status.getWidth() >= 74) {
            StudioTheme::paintGlassScreen(g,status.toFloat(),3.f);
            g.setColour(StudioTheme::phosphorBright);
            g.setFont(theme.boldFont(10.3f,0.02f));
            g.drawFittedText(juce::String(sampleRate()/1000.0,1)+" kHz",status.withHeight(17),juce::Justification::centred,1);
            g.setColour(StudioTheme::mutedText);
            g.setFont(theme.font(8.f,0.09f));
            g.drawFittedText(processor.getTotalNumOutputChannels()==1 ? "MONO" : "STEREO",status.withTrimmedTop(16),juce::Justification::centred,1);
        }
        {
            const auto pr = masterPowerRect();
            const float px = pr.getCentreX(), py = pr.getCentreY();
            const bool anyActive = headerPowerOn();
            const auto lamp = !headerPowerAvailable() ? muted.withAlpha(.35f) : (powerHover ? StudioTheme::phosphorBright : (anyActive ? accent : StudioTheme::mutedText));
            juce::ColourGradient rim(StudioTheme::bronzeSpecular, px-10.f,py-12.f,
                                     StudioTheme::bronzeShadow,px+12.f,py+12.f,false);
            g.setGradientFill(rim); g.fillEllipse(px-15.f,py-15.f,30.f,30.f);
            g.setColour(juce::Colour(0xff080b08)); g.fillEllipse(px-12.5f,py-12.5f,25.f,25.f);
            g.setColour(lamp.withAlpha(anyActive?0.95f:0.6f));
            g.drawEllipse(px-10.8f,py-10.8f,21.6f,21.6f,1.f);
            juce::Path pArc;
            pArc.addCentredArc(px,py,5.6f,5.6f,0.f,0.55f,juce::MathConstants<float>::twoPi-0.55f,true);
            g.strokePath(pArc,juce::PathStrokeType(1.5f));
            g.drawLine(px,py-7.f,px,py-1.5f,1.5f);
        }

        // Bottom M-01 forest-green enameled status strip
        const auto foot = footerRect();
        theme.paintFooterBar(g, foot);

        const auto modules = chainModules();
        const auto limIt=std::find(modules.begin(),modules.end(),4);
        const bool postProcessing=([&]{for(const auto& ids:std::array<std::pair<const char*,const char*>,4>{{{"exciterPresent","exciterOn"},{"analogPresent","analogOn"},{"bassPresent","bassOn"},{"transientPresent","transientOn"}}})if(processor.state.getRawParameterValue(ids.first)->load()>.5f&&processor.state.getRawParameterValue(ids.second)->load()>.5f)return true;return false;})();
        const bool limiterBeforeEq=limIt!=modules.end() && (std::next(limIt)!=modules.end()||postProcessing);
        const double pdcMs = sampleRate() > 0.0 ? static_cast<double>(processor.getLatencySamples()) * 1000.0 / sampleRate() : 0.0;
        const float ceilDb = processor.state.getRawParameterValue("ceiling")->load();

        juce::String leftHint = "Drag EQ nodes to shape tone   /   Mouse wheel: adjust Q   /   Drag chain cards to reorder";
        juce::Colour hintCol = StudioTheme::creamText.withAlpha(0.88f);
        if (showingBrain) {
            leftHint = "Explicit DSP rules   /   No trained AI model   /   Sample-peak limiter";
        } else if (showingInspector) {
            leftHint = "LUFS: K-weighted   /   M 400 ms   /   S 3 s   /   I since reset";
        } else if (showingLimiterWorkspace()) {
            if (processor.state.getRawParameterValue("routingMode")->load() > .5f) {
                leftHint = "PARALLEL: limiter ceiling applies to its branch, not the full sum";
                hintCol = curve;
            } else if (limiterBeforeEq) {
                leftHint = "Processors after limiter may exceed its ceiling";
                hintCol = curve;
            } else {
                leftHint = "SAMPLE PEAK LIMITER   /   5.0 ms lookahead";
            }
        } else if (showingEqWorkspace() && processor.state.getRawParameterValue("routingMode")->load()>.5f) {
            leftHint="PARALLEL: branch ceiling is not a full-sum ceiling";hintCol=curve;
        } else if (limiterBeforeEq && showingEqWorkspace()) {
            leftHint = "Processors after limiter may exceed its ceiling";
            hintCol = curve;
        }

        if(moduleView>=0)leftHint=std::array<const char*,4>{"DYNAMIC EQ / Band controls and adaptive response","DYNAMICS / Transfer and gain history","STEREO / Drag crossover markers to adjust","STABILIZER / Adaptive tonal response"}[static_cast<size_t>(moduleView)];
        else if(showingParallel)leftHint="PARALLEL ROUTING / Branch controls";
        else if(showingExciter||showingAnalog||showingBass||showingTransient||showingTruePeak)leftHint="POST CHAIN / Module controls";
        // Countersunk warm brass corner screw on left of forest-green footer plate
        StudioTheme::paintScrew(g, foot.getX() + 13.f, foot.getCentreY(), 4.2f);

        const float badgeW = 42.f;
        const float rightDivX = foot.getRight() - badgeW - 8.f;
        const float midDivX = rightDivX - 210.f;
        g.setColour(StudioTheme::bronzeBorder.withAlpha(0.55f));
        g.drawVerticalLine(static_cast<int>(midDivX), foot.getY() + 4.f, foot.getBottom() - 4.f);
        g.drawVerticalLine(static_cast<int>(rightDivX), foot.getY() + 4.f, foot.getBottom() - 4.f);

        g.setFont(theme.font(9.8f));
        g.setColour(hintCol);
        g.drawText(leftHint, static_cast<int>(foot.getX()) + 28, static_cast<int>(foot.getY()),
                   static_cast<int>(midDivX - foot.getX() - 36.f), static_cast<int>(foot.getHeight()), juce::Justification::centredLeft, true);
        g.setColour(StudioTheme::creamTitle);
        g.drawText("LIM: " + juce::String(ceilDb, 1) + " dBFS   |   PDC: " + juce::String(pdcMs, 1) + " ms",
                   static_cast<int>(midDivX) + 8, static_cast<int>(foot.getY()),
                   static_cast<int>(rightDivX - midDivX - 16.f), static_cast<int>(foot.getHeight()), juce::Justification::centredRight);
        g.setFont(theme.boldFont(9.8f, 0.08f));
        g.setColour(StudioTheme::creamTitle);
        g.drawText("M-02", static_cast<int>(rightDivX) + 4, static_cast<int>(foot.getY()),
                   static_cast<int>(badgeW), static_cast<int>(foot.getHeight()), juce::Justification::centred);

        // Route secondary full-workspace views
        if (moduleView >= 0 || showingParallel || showingExciter || showingAnalog || showingBass || showingTransient || showingTruePeak)
            return;
        if (showingBrain) { paintBrain(g); return; }
        if (showingInspector) { paintInspector(g); return; }

        // Shared EQ / Limiter hardware bays: Left Chain + Right Mastering Meters + Bottom Control Deck
        paintLeftChainSidebar(g);
        paintRightMasteringMeters(g);

        const auto d = dockRect();
        theme.paintRecessedPanel(g, d, 6.f, true);
        const float cell = d.getWidth() / 4.f;
        for (int i = 1; i < 4; ++i) {
            g.setColour(StudioTheme::bronzeDim.withAlpha(0.75f));
            g.drawVerticalLine(static_cast<int>(d.getX() + static_cast<float>(i) * cell), d.getY() + 14.f, d.getBottom() - 14.f);
        }

        if (showingLimiterWorkspace()) {
            paintLimiter(g);
            return;
        }

        // Central EQ Analyzer Bay
        const auto cBay = centerBayRect();
        theme.paintRecessedPanel(g, cBay, 6.f, false);
        const auto area = plot();
        StudioTheme::paintGlassScreen(g, area.expanded(2.f), 4.f);
        const bool live=lastAnalysis>0 && juce::Time::getMillisecondCounterHiRes()-lastAnalysis<=750.;
        const auto statusArea=juce::Rectangle<int>(eqEnabled.getRight()+8,(int)cBay.getY()+8,(int)cBay.getRight()-eqEnabled.getRight()-18,24);
        if(statusArea.getWidth()>=92){g.setColour(live?accent:muted);g.fillEllipse((float)statusArea.getX(),(float)statusArea.getCentreY()-2.5f,5.f,5.f);g.setFont(theme.font(9.5f));g.drawFittedText(live?"LIVE RESPONSE":haveResponse?"HELD RESPONSE":"AWAITING AUDIO",statusArea.withTrimmedLeft(9),juce::Justification::left,1);}

        g.setFont(theme.font(9.5f));
        for (float db : {-18.f, -12.f, -6.f, 0.f, 6.f, 12.f, 18.f}) {
            float y = yForGain(db);
            g.setColour(db == 0.f ? accent.withAlpha(0.42f) : juce::Colour(0xff1c2820));
            g.drawHorizontalLine(static_cast<int>(y), area.getX(), area.getRight());
            g.setColour(muted);
            g.drawText(db > 0.f ? ("+" + juce::String(db, 0)) : juce::String(db, 0),
                       static_cast<int>(area.getX()) - 32, static_cast<int>(y) - 7, 28, 14, juce::Justification::right);
        }
        g.setFont(theme.font(8.8f));g.setColour(StudioTheme::phosphorGreen.withAlpha(.9f));
        for(int db:{0,-20,-40,-60,-80,-100}){
            const float y=area.getBottom()-area.getHeight()*(db+100.f)/100.f;
            g.drawText(juce::String(db),(int)area.getRight()+5,(int)y-7,29,14,juce::Justification::left);
        }
        g.setColour(muted);
        for (float hz : {20.f, 50.f, 100.f, 200.f, 500.f, 1000.f, 2000.f, 5000.f, 10000.f, 20000.f}) {
            if (hz > sampleRate() * .5) continue;
            float x = xForFrequency(hz);
            g.setColour(juce::Colour(0xff1c2820));
            g.drawVerticalLine(static_cast<int>(x), area.getY(), area.getBottom());
            g.setColour(muted);
            g.drawText(juce::String(hz >= 1000.f ? hz / 1000.f : hz, 0) + (hz >= 1000.f ? "k" : ""),
                       static_cast<int>(x) - 18, static_cast<int>(area.getBottom()) + 3, 36, 14, juce::Justification::centred);
        }

        {
            juce::Graphics::ScopedSaveState save(g);
            g.reduceClipRegion(area.toNearestInt());
            juce::Path spectral, total;
            for (int i = 0; i < 512; ++i) {
                double hz = 20.0 * std::pow(sampleRate() * .5 / 20.0, i / 511.0);
                float x = area.getX() + area.getWidth() * i / 511.f;
                float binPosition = juce::jlimit(0.f, static_cast<float>((1 << fftOrder) / 2 - 1), static_cast<float>(hz * (1 << fftOrder) / sampleRate()));
                int bin = static_cast<int>(binPosition);
                float level = spectrum[bin] + (binPosition - bin) * (spectrum[bin + 1] - spectrum[bin]);
                float db = juce::Decibels::gainToDecibels(level, -100.f);
                float sy = area.getBottom() - area.getHeight() * juce::jlimit(0.f, 1.f, (db + 100.f) / 100.f);
                if (i == 0) spectral.startNewSubPath(x, sy); else spectral.lineTo(x, sy);

                if (haveResponse) {
                    std::complex<double> transfer{1.0, 0.0};
                    for (size_t k = 0; k < 16; ++k)
                        transfer *= (1.0 - response.blends[k]) + static_cast<double>(response.blends[k]) * response.bands[k].response(response.rate, hz);
                    transfer = (1.0 - response.eqMix) + static_cast<double>(response.eqMix) * transfer;
                    float y = yForGain(static_cast<float>(20.0 * std::log10(std::max(1e-12, std::abs(transfer)))));
                    if (i == 0) total.startNewSubPath(x, y); else total.lineTo(x, y);
                }
            }
            auto spectralFill = spectral;
            spectralFill.lineTo(area.getRight(), area.getBottom());
            spectralFill.lineTo(area.getX(), area.getBottom());
            spectralFill.closeSubPath();
            g.setGradientFill(juce::ColourGradient(accent.withAlpha(.24f), 0.f, area.getY(), accent.withAlpha(.01f), 0.f, area.getBottom(), false));
            g.fillPath(spectralFill);
            g.setColour(accent.withAlpha(.82f));
            g.strokePath(spectral, juce::PathStrokeType(1.4f));

            if (haveResponse) {
                for (int band = 0; band < 16; ++band) {
                    if (response.blends[band] < .001f || (band != selectedBand && bandType(band) == 0 && std::abs(value("gain", band)) < .01f))
                        continue;
                    juce::Path individual;
                    for (int i = 0; i < 512; ++i) {
                        double hz = 20.0 * std::pow(sampleRate() * .5 / 20.0, i / 511.0);
                        float x = area.getX() + area.getWidth() * i / 511.f;
                        float y = yForGain(static_cast<float>(20.0 * std::log10(std::max(1e-12, std::abs((1.0 - response.blends[band]) + static_cast<double>(response.blends[band]) * response.bands[band].response(response.rate, hz))))));
                        if (i == 0) individual.startNewSubPath(x, y); else individual.lineTo(x, y);
                    }
                    if (band == selectedBand) {
                        g.setColour(bandColour(band).withAlpha(0.24f));
                        g.strokePath(individual, juce::PathStrokeType(5.5f));
                    }
                    g.setColour(bandColour(band).withAlpha(band == selectedBand ? .98f : .62f));
                    g.strokePath(individual, juce::PathStrokeType(band == selectedBand ? 2.1f : 1.2f));
                }
                g.setColour(StudioTheme::creamText.withAlpha(.18f));
                g.strokePath(total, juce::PathStrokeType(4.5f));
                g.setColour(StudioTheme::creamText.withAlpha(.78f));
                g.strokePath(total, juce::PathStrokeType(1.5f));
            }
            // Crosshair guides for active EQ node
            const auto activePos = node(selectedBand);
            const float dashLengths[2] = { 3.f, 3.f };
            g.setColour(accent.withAlpha(0.20f));
            g.drawDashedLine({ area.getX(), activePos.y, area.getRight(), activePos.y }, dashLengths, 2, 1.0f);
            g.drawDashedLine({ activePos.x, area.getY(), activePos.x, area.getBottom() }, dashLengths, 2, 1.0f);

            for (int i = 0; i < 16; ++i) {
                if (i != selectedBand && bandType(i) == 0 && std::abs(value("gain", i)) < .01f) continue;
                auto position = node(i);
                const bool on = processor.state.getRawParameterValue("bandEnabled" + juce::String(i + 1))->load() > .5f;
                const auto col = on ? bandColour(i) : juce::Colour(0xff596575);
                if (i == selectedBand) {
                    g.setColour(col.withAlpha(0.22f));
                    g.fillEllipse(position.x - 11.f, position.y - 11.f, 22.f, 22.f);
                    g.setColour(col);
                    g.drawEllipse(position.x - 8.5f, position.y - 8.5f, 17.f, 17.f, 1.5f);
                }
                g.setColour(StudioTheme::glassBg);
                g.fillEllipse(position.x - 5.f, position.y - 5.f, 10.f, 10.f);
                g.setColour(col);
                g.fillEllipse(position.x - 3.8f, position.y - 3.8f, 7.6f, 7.6f);
                if (i == selectedBand) {
                    g.setFont(theme.boldFont(10.5f));
                    g.drawText(juce::String(i + 1), static_cast<int>(position.x) + (position.x>area.getRight()-36.f ? -33 : 11), static_cast<int>(juce::jlimit(area.getY(),area.getBottom()-18.f,position.y-11.f)), 24, 18, juce::Justification::left);
                }
            }
        }

        g.setFont(theme.font(8.5f));g.setColour(StudioTheme::creamText);
        g.drawText("EQ dB",(int)cBay.getX()+4,(int)area.getBottom()+17,40,12,juce::Justification::left);
        g.setColour(accent);
        g.drawText("FFT dBFS",(int)area.getRight()-36,(int)area.getBottom()+17,70,12,juce::Justification::right);
        // Compact 16-band quick strip integrated cleanly below the EQ plot
        const auto strip = bandStripRect();
        const float labelW = bandStripLabelWidth();
        g.setColour(muted);
        g.setFont(theme.boldFont(8.5f));
        if(labelW>0)g.drawText("BANDS", static_cast<int>(strip.getX()), static_cast<int>(strip.getY()), static_cast<int>(labelW) - 4, static_cast<int>(strip.getHeight()), juce::Justification::centredLeft);
        const float bw = (strip.getWidth() - labelW) / 16.f;
        for (int i = 0; i < 16; ++i) {
            const float bx = strip.getX() + labelW + static_cast<float>(i) * bw;
            const bool selected = i == selectedBand;
            const bool hovered  = i == bandStripHover;
            const bool enabled = processor.state.getRawParameterValue("bandEnabled" + juce::String(i + 1))->load() > .5f;
            const juce::Rectangle<float> cellR(bx, strip.getY(), bw - 3.f, strip.getHeight());
            g.setColour(selected ? StudioTheme::phosphorDeep : (hovered ? juce::Colour(0xff232721) : StudioTheme::panelDark));
            g.fillRoundedRectangle(cellR, 3.f);
            g.setColour(selected ? bandColour(i) : (hovered ? StudioTheme::bronzeBright : StudioTheme::bronzeDim));
            g.drawRoundedRectangle(cellR, 3.f, 0.9f);
            g.setColour(enabled ? bandColour(i) : muted.withAlpha(0.35f));
            g.fillEllipse(cellR.getX() + 3.5f, cellR.getCentreY() - 2.f, 4.f, 4.f);
            g.setColour(selected || enabled ? StudioTheme::creamTitle : muted);
            g.setFont(theme.font(9.f));
            g.drawText(juce::String(i + 1), static_cast<int>(cellR.getX() + 7.f), static_cast<int>(cellR.getY()),
                       static_cast<int>(cellR.getWidth() - 8.f), static_cast<int>(cellR.getHeight()), juce::Justification::centred);
        }
    }
};
