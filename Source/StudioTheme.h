#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <BinaryData.h>
#include <algorithm>
#include <cmath>
#include <vector>
#include "UI/OGHardwareFinish.h"
#include "UI/OGRotary.h"

class StudioTheme final : public juce::LookAndFeel_V4 {
#if defined(SKELL_MASTER2_HAS_MANROPE)
    juce::Typeface::Ptr face = juce::Typeface::createSystemTypefaceFor(BinaryData::Manrope_ttf, BinaryData::Manrope_ttfSize);
#else
    juce::Typeface::Ptr face;
#endif
    // Bounded per-editor cache for the original static artwork.
    struct CachedPlate { int w,h; float radius,wear; bool green,graphite; uint32_t seed; juce::Image image; };
    mutable std::vector<CachedPlate> plates;
    void paintOGPlate(juce::Graphics& g, juce::Rectangle<float> r, bool green, uint32_t seed,
                      float radius, float wear, bool graphite) const {
        const int w=juce::roundToInt(r.getWidth()), h=juce::roundToInt(r.getHeight());
        if(w<24 || h<18) return;
        const int margin=5;
        auto it=std::find_if(plates.begin(),plates.end(),[&](const CachedPlate& p){
            return p.w==w && p.h==h && p.radius==radius && p.wear==wear && p.green==green && p.graphite==graphite && p.seed==seed;
        });
        if(it==plates.end()) {
            if(plates.size()>=16) plates.erase(plates.begin());
            juce::Image image(juce::Image::ARGB,w+2*margin,h+2*margin,true);
            juce::Graphics artwork(image);
            skelly::hardware::plate(artwork,{float(margin),float(margin),float(w),float(h)},green,seed,radius,wear,graphite);
            plates.push_back({w,h,radius,wear,green,graphite,seed,image});it=std::prev(plates.end());
        }
        g.drawImageAt(it->image,juce::roundToInt(r.getX())-margin,juce::roundToInt(r.getY())-margin);
    }

public:
    // Luxury R8 hardware mastering console palette:
    // Forged charcoal iron + anisotropic antique bronze + cool phosphor mint-emerald + M-01 forest-green enamel
    static inline const juce::Colour chassisBase     { 0xff181714 };
    static inline const juce::Colour panelBg         { 0xff23221e };
    static inline const juce::Colour panelDark       { 0xff111310 };
    static inline const juce::Colour glassBg         { 0xff070c09 };
    static inline const juce::Colour forestEnamel    { 0xff122d20 };
    static inline const juce::Colour bronzeShadow    { 0xff30281c };
    static inline const juce::Colour bronzeDim       { 0xff4e4332 };
    static inline const juce::Colour bronzeBorder    { 0xff987d52 };
    static inline const juce::Colour bronzeBright    { 0xffc9a878 };
    static inline const juce::Colour bronzeSpecular  { 0xffeedaa9 };
    static inline const juce::Colour creamTitle      { 0xfff2d49b };
    static inline const juce::Colour creamText       { 0xffefdcad };
    static inline const juce::Colour mutedText       { 0xffbda776 };
    static inline const juce::Colour phosphorGreen   { 0xff70df9e };
    static inline const juce::Colour phosphorBright  { 0xffa8f5c7 };
    static inline const juce::Colour phosphorDeep    { 0xff1a3e2b };
    static inline const juce::Colour amberGold       { 0xffe5a849 };
    static inline const juce::Colour clipRed         { 0xffe8483c };

    void paintOGNameplate(juce::Graphics& g, juce::Rectangle<float> r) const {
        paintOGPlate(g,r,true,0x001ab3u,9.f,1.19f,false);
    }
    // R11 header only: the original OG iron renderer with restrained wear.
    void paintHeaderFaceplate(juce::Graphics& g, juce::Rectangle<float> r) const {
        paintOGPlate(g,r,false,0x451a11u,5.f,0.68f,true);
        g.setColour(juce::Colour(0x4810100e));
        g.fillRoundedRectangle(r.reduced(2.f),4.f);
        g.setColour(bronzeBright.withAlpha(0.35f));
        g.drawHorizontalLine(juce::roundToInt(r.getBottom()-2.f),r.getX()+7.f,r.getRight()-7.f);
    }
    static bool isHeaderButton(const juce::String& id) {
        return id == "preset" || id == "undo" || id == "redo" || id == "header-audition" || id == "header-learn" || id == "module-menu";
    }
    static void paintHeaderKey(juce::Graphics& g,juce::Rectangle<float> r,bool lit,bool hover,bool down,float alpha) {
        // Machined bevel with a thin bronze edge, not the generic nav key.
        g.setColour(juce::Colours::black.withAlpha(0.7f*alpha));
        g.fillRoundedRectangle(r.translated(0.f,1.f),3.5f);
        const auto top=lit ? juce::Colour(0xff2b4937) : (hover?juce::Colour(0xff414039):juce::Colour(0xff30302b));
        const auto bottom=lit ? juce::Colour(0xff0c2116) : juce::Colour(0xff111411);
        juce::ColourGradient gradient((down?bottom:top).withAlpha(alpha),r.getX(),r.getY(),
                                     (down?top:bottom).withAlpha(alpha),r.getX(),r.getBottom(),false);
        g.setGradientFill(gradient);g.fillRoundedRectangle(r,3.5f);
        g.setColour((lit?phosphorGreen:bronzeBright).withAlpha((hover?0.9f:0.46f)*alpha));
        g.drawRoundedRectangle(r,3.5f,0.9f);
        g.setColour(juce::Colours::white.withAlpha(0.09f*alpha));
        g.drawHorizontalLine(juce::roundToInt(r.getY()+1.f),r.getX()+4.f,r.getRight()-4.f);
        g.setColour(juce::Colours::black.withAlpha(0.62f*alpha));
        g.drawHorizontalLine(juce::roundToInt(r.getBottom()-1.f),r.getX()+4.f,r.getRight()-4.f);
    }
    void paintHardware(juce::Graphics& g, juce::Rectangle<int> r) const {
        g.setColour(juce::Colour(0xff030503)); g.fillRect(r);
        paintOGPlate(g,r.toFloat().reduced(3.f),false,0x310570u,14.f,1.62f,true);
    }

    static void paintScrew(juce::Graphics& g, float cx, float cy, float radius = 4.4f) {
        skelly::hardware::screw(g,cx,cy,radius/4.4f);
    }

    void paintRecessedPanel(juce::Graphics& g, juce::Rectangle<float> r, float corner = 6.f, bool screws = true) const {
        paintOGPlate(g,r,false,0x8b113au,corner,1.22f,true);
        if(screws && r.getWidth()>=110.f && r.getHeight()>=70.f) {
            for(float x : {r.getX()+11.f,r.getRight()-11.f})
                for(float y : {r.getY()+11.f,r.getBottom()-11.f}) paintScrew(g,x,y,4.1f);
        }
    }

    static void paintGlassScreen(juce::Graphics& g, juce::Rectangle<float> r, float corner = 4.5f) {
        skelly::hardware::glassWindow(g,r,corner);
    }

    void paintFooterBar(juce::Graphics& g, juce::Rectangle<float> r) const {
        paintOGPlate(g,r,true,0x731ac4u,5.f,1.0f,false);
    }

    static void paintSegmentedBar(juce::Graphics& g, juce::Rectangle<float> r, float db,
                                  int segments = 26, bool isRms = false, float peakHoldDb = -100.f) {
        g.setColour(juce::Colour(0xff060907));
        g.fillRoundedRectangle(r, 2.5f);
        g.setColour(bronzeDim.withAlpha(0.88f));
        g.drawRoundedRectangle(r, 2.5f, 0.9f);

        const float norm = juce::jlimit(0.f, 1.f, (db + 60.f) / 60.f);
        const int lit = static_cast<int>(std::round(norm * static_cast<float>(segments)));
        const int holdIdx = peakHoldDb > -59.5f
            ? juce::jlimit(0, segments - 1, static_cast<int>(std::round(juce::jlimit(0.f, 1.f, (peakHoldDb + 60.f) / 60.f) * static_cast<float>(segments))) - 1)
            : -1;
        const auto inner = r.reduced(2.5f, 3.f);
        const float gap = std::min(1.5f,inner.getHeight()/(segments*3.f));
        const float segH = std::max(0.f, (inner.getHeight() - gap * static_cast<float>(segments - 1)) / static_cast<float>(segments));

        for (int i = 0; i < segments; ++i) {
            const float segFrac = static_cast<float>(i + 1) / static_cast<float>(segments);
            const float segDb = -60.f + segFrac * 60.f;
            const float y = inner.getBottom() - static_cast<float>(i + 1) * segH - static_cast<float>(i) * gap;
            const bool active = i < lit;
            const bool isHold = (!isRms && i == holdIdx && holdIdx >= lit);

            juce::Colour col = isRms ? phosphorGreen.withMultipliedBrightness(0.86f) : phosphorGreen;
            if (segDb >= -1.2f)      col = clipRed;
            else if (segDb >= -6.5f) col = amberGold;

            if (active || isHold) {
                g.setColour(col.withAlpha(isHold ? 0.42f : (isRms ? 0.16f : 0.28f)));
                g.fillRoundedRectangle(inner.getX() - 1.0f, y - 0.5f, inner.getWidth() + 2.0f, segH + 1.0f, 1.2f);
                g.setColour(isHold ? col.brighter(0.25f) : col);
            } else {
                g.setColour(col.withAlpha(0.11f));
            }
            g.fillRoundedRectangle(inner.getX(), y, inner.getWidth(), segH, 1.f);
        }
    }

    static void paintEngravedText(juce::Graphics& g, const juce::String& text, juce::Rectangle<int> bounds,
                                  const juce::Font& f, juce::Colour col, juce::Justification just) {
        g.setFont(f);
        g.setColour(juce::Colour(0xe0040504));
        g.drawFittedText(text, bounds.translated(0, 1), just, 1, 0.9f);
        g.setColour(col);
        g.drawFittedText(text, bounds, just, 1, 0.9f);
    }

    // Crisp vector icon for each navigation tab
    static void paintTabIcon(juce::Graphics& g, const juce::String& id, juce::Rectangle<float> r, juce::Colour col) {
        g.setColour(col);
        const float cx = r.getCentreX(), cy = r.getCentreY();
        if (id == "view-eq") {
            juce::Path p;
            p.startNewSubPath(r.getX(), cy + 3.f);
            p.cubicTo(r.getX() + 4.f, cy + 3.f, cx - 3.f, cy - 5.f, cx, cy - 5.f);
            p.cubicTo(cx + 3.f, cy - 5.f, r.getRight() - 4.f, cy + 3.f, r.getRight(), cy + 3.f);
            g.strokePath(p, juce::PathStrokeType(1.5f));
        } else if (id == "view-dynamic-eq") {
            juce::Path p;
            p.startNewSubPath(r.getX(), cy + 2.f);
            p.cubicTo(cx - 3.f, cy + 2.f, cx - 2.f, cy - 5.f, cx, cy - 5.f);
            p.cubicTo(cx + 2.f, cy - 5.f, cx + 3.f, cy + 2.f, r.getRight(), cy + 2.f);
            g.strokePath(p, juce::PathStrokeType(1.4f));
            g.drawLine(cx, cy - 1.f, cx, cy + 4.5f, 1.3f);
        } else if (id == "view-dynamics") {
            const float w = 2.2f;
            g.fillRect(cx - 5.5f, cy - 1.f, w, 6.f);
            g.fillRect(cx - 1.5f, cy - 5.f, w, 10.f);
            g.fillRect(cx + 2.5f, cy - 3.f, w, 8.f);
        } else if (id == "view-stereo") {
            g.drawEllipse(cx - 6.5f, cy - 4.2f, 8.4f, 8.4f, 1.3f);
            g.drawEllipse(cx - 1.9f, cy - 4.2f, 8.4f, 8.4f, 1.3f);
        } else if (id == "view-stabilizer") {
            juce::Path p;
            p.startNewSubPath(r.getX(), cy);
            p.quadraticTo(cx - 3.5f, cy - 5.f, cx, cy);
            p.quadraticTo(cx + 3.5f, cy + 5.f, r.getRight(), cy);
            g.strokePath(p, juce::PathStrokeType(1.4f));
        } else if (id == "view-limiter") {
            g.drawLine(r.getX(), cy - 3.5f, r.getRight(), cy - 3.5f, 1.1f);
            juce::Path p;
            p.startNewSubPath(r.getX(), cy + 4.f);
            p.lineTo(cx - 1.f, cy - 3.5f);
            p.lineTo(r.getRight(), cy - 3.5f);
            g.strokePath(p, juce::PathStrokeType(1.5f));
        } else if (id == "view-inspector") {
            g.drawEllipse(cx - 4.8f, cy - 4.8f, 9.6f, 9.6f, 1.25f);
            g.drawLine(cx - 7.f, cy, cx + 7.f, cy, 1.0f);
            g.drawLine(cx, cy - 7.f, cx, cy + 7.f, 1.0f);
        } else if (id == "view-brain") {
            g.drawEllipse(cx - 5.5f, cy - 4.5f, 5.8f, 9.f, 1.25f);
            g.drawEllipse(cx - 0.3f, cy - 4.5f, 5.8f, 9.f, 1.25f);
        }
    }

    juce::Font font(float size, float kerning = 0.0f) const {
        auto opts = face ? juce::FontOptions(face).withHeight(size * 1.26f)
                         : juce::FontOptions(size * 1.26f);
        auto f = juce::Font(opts);
        return kerning != 0.0f ? f.withExtraKerningFactor(kerning) : f;
    }

    juce::Font boldFont(float size, float kerning = 0.03f) const {
        auto opts = face ? juce::FontOptions(face).withHeight(size * 1.26f)
                         : juce::FontOptions(size * 1.26f, juce::Font::bold);
        auto f = face ? juce::Font(opts).boldened() : juce::Font(opts);
        return kerning != 0.0f ? f.withExtraKerningFactor(kerning) : f;
    }

    juce::Typeface::Ptr getTypefaceForFont(const juce::Font& f) override {
        return face ? face : juce::LookAndFeel_V4::getTypefaceForFont(f);
    }

    StudioTheme() {

        setColour(juce::Slider::textBoxTextColourId, creamText);
        setColour(juce::Slider::textBoxOutlineColourId, bronzeBorder);
        setColour(juce::Slider::textBoxBackgroundColourId, glassBg);
        setColour(juce::Slider::trackColourId, phosphorGreen);
        setColour(juce::Slider::backgroundColourId, glassBg);
        setColour(juce::Slider::thumbColourId, bronzeBright);
        setColour(juce::ComboBox::backgroundColourId, panelDark);
        setColour(juce::ComboBox::outlineColourId, bronzeBorder);
        setColour(juce::ComboBox::textColourId, creamText);
        setColour(juce::ComboBox::arrowColourId, mutedText);
        setColour(juce::PopupMenu::backgroundColourId, juce::Colour(0xff171a16));
        setColour(juce::PopupMenu::textColourId, creamText);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, phosphorDeep);
        setColour(juce::PopupMenu::highlightedTextColourId, creamTitle);
        setColour(juce::ToggleButton::textColourId, creamText);
        setColour(juce::ToggleButton::tickColourId, phosphorGreen);
        setColour(juce::TextButton::textColourOffId, creamText);
        setColour(juce::TextButton::textColourOnId, creamTitle);
    }

    juce::Font getLabelFont(juce::Label& label) override {
        auto* slider = dynamic_cast<juce::Slider*>(label.getParentComponent());
        return slider ? (slider->getSliderStyle() == juce::Slider::RotaryHorizontalVerticalDrag ? boldFont(14.5f, 0.02f) : font(12.f))
                      : boldFont(11.f, 0.06f);
    }
    juce::Font getPopupMenuFont() override { return font(13.f); }
    void drawPopupMenuBackground(juce::Graphics& g,int width,int height) override {
        g.fillAll(chassisBase);
        paintRecessedPanel(g,{2.f,2.f,static_cast<float>(width)-4.f,static_cast<float>(height)-4.f},4.f,false);
    }
    void getIdealPopupMenuItemSize(const juce::String& text,bool separator,int standardHeight,int& width,int& height) override {
        juce::LookAndFeel_V4::getIdealPopupMenuItemSize(text,separator,standardHeight,width,height);
        if(!separator){width=std::max(width+14,190);height=std::max(height,30);}
    }
    juce::Font getTextButtonFont(juce::TextButton& b, int) override {
        return b.getComponentID().startsWith("view-") ? boldFont(11.f, 0.05f) : boldFont(10.5f, 0.04f);
    }
    juce::Font getComboBoxFont(juce::ComboBox&) override { return font(11.8f); }

    void drawScrollbar(juce::Graphics& g, juce::ScrollBar&, int x, int y, int width, int height,
                       bool isVertical, int thumbStart, int thumbSize, bool isMouseOver, bool isMouseDown) override {
        const auto track = juce::Rectangle<float>(static_cast<float>(x), static_cast<float>(y),
                                                  static_cast<float>(width), static_cast<float>(height)).reduced(2.f);
        g.setColour(glassBg.withAlpha(0.88f));
        g.fillRoundedRectangle(track, 3.f);
        g.setColour(bronzeDim.withAlpha(0.65f));
        g.drawRoundedRectangle(track, 3.f, 0.7f);

        juce::Rectangle<float> thumb = isVertical
            ? juce::Rectangle<float>(track.getX() + 1.5f, static_cast<float>(thumbStart) + 1.f,
                                     std::max(3.f, track.getWidth() - 3.f), std::max(14.f, static_cast<float>(thumbSize) - 2.f))
            : juce::Rectangle<float>(static_cast<float>(thumbStart) + 1.f, track.getY() + 1.5f,
                                     std::max(14.f, static_cast<float>(thumbSize) - 2.f), std::max(3.f, track.getHeight() - 3.f));
        g.setColour((isMouseDown ? phosphorGreen : (isMouseOver ? bronzeBright : bronzeBorder)).withAlpha(0.9f));
        g.fillRoundedRectangle(thumb, 3.f);
    }

    void drawLabel(juce::Graphics& g, juce::Label& label) override {
        if(auto* combo=dynamic_cast<juce::ComboBox*>(label.getParentComponent());combo&&combo->getComponentID()=="chain-routing") {
            auto r=label.getLocalBounds().reduced(2,1);g.setColour(mutedText);g.setFont(font(7.8f,.12f));g.drawFittedText("ROUTING",r.removeFromTop(10),juce::Justification::centred,1);g.setColour(creamTitle);g.setFont(boldFont(10.5f,.04f));g.drawFittedText(label.getText().toUpperCase(),r,juce::Justification::centred,1);return;
        }
        auto* slider = dynamic_cast<juce::Slider*>(label.getParentComponent());
        if (slider && slider->getSliderStyle() == juce::Slider::RotaryHorizontalVerticalDrag) {
            auto r = label.getLocalBounds().toFloat().reduced(1.f, 0.5f);
            paintGlassScreen(g, r, 4.f);
            if (label.hasKeyboardFocus(true) || slider->isMouseOverOrDragging()) {
                g.setColour(label.hasKeyboardFocus(true) ? phosphorGreen : bronzeBright.withAlpha(0.9f));
                g.drawRoundedRectangle(r.reduced(0.5f), 4.f, 1.15f);
            }
            if (!label.isBeingEdited()) {
                g.setFont(getLabelFont(label));
                g.setColour(label.findColour(juce::Label::textColourId).withAlpha(label.isEnabled() ? 1.f : 0.4f));
                g.drawFittedText(label.getText(), label.getLocalBounds().reduced(6, 1),
                                 juce::Justification::centred, 1);
            }
            return;
        }
        juce::LookAndFeel_V4::drawLabel(g, label);
    }

    void drawComboBox(juce::Graphics& g, int w, int h, bool isDown, int, int, int, int, juce::ComboBox& box) override {
        auto r = juce::Rectangle<float>(0.5f, 0.5f, static_cast<float>(w) - 1.f, static_cast<float>(h) - 1.f);
        const bool lit = isDown || box.isPopupActive() || box.isMouseOver(true) || box.hasKeyboardFocus(true);

        if (box.getComponentID()=="chain-routing") paintHeaderKey(g,r,false,lit,isDown,box.isEnabled()?1.f:0.4f);
        else {
        juce::ColourGradient bg(juce::Colour(lit ? 0xff282a24 : 0xff1b1e19), 0.f, 0.f,
                                juce::Colour(0xff10120f), 0.f, static_cast<float>(h), false);
        g.setGradientFill(bg);
        g.fillRoundedRectangle(r, 4.f);
        g.setColour(box.hasKeyboardFocus(true) ? phosphorGreen : (lit ? bronzeBright : bronzeBorder));
        g.drawRoundedRectangle(r, 4.f, 1.05f);
        }

        const float cx = static_cast<float>(w) - 13.f;
        const float cy = static_cast<float>(h) * 0.5f;
        juce::Path chevron;
        chevron.startNewSubPath(cx - 3.8f, cy - 1.8f);
        chevron.lineTo(cx, cy + 2.3f);
        chevron.lineTo(cx + 3.8f, cy - 1.8f);
        g.setColour((lit ? creamTitle : mutedText).withAlpha(box.isEnabled() ? 1.f : 0.35f));
        g.strokePath(chevron, juce::PathStrokeType(1.5f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
    }

    void drawToggleButton(juce::Graphics& g, juce::ToggleButton& b, bool hover, bool) override {
        const float y = static_cast<float>(b.getHeight()) * 0.5f;
        const bool on = b.getToggleState();
        // Compact glowing hardware LED indicator matching luxury mastering console
        const float rLed = 5.2f;
        const float cx = 8.f;
        g.setColour(juce::Colour(0xff080a08));
        g.fillEllipse(cx - rLed - 1.5f, y - rLed - 1.5f, (rLed + 1.5f) * 2.f, (rLed + 1.5f) * 2.f);
        if (on) {
            g.setColour(phosphorGreen.withAlpha(0.32f));
            g.fillEllipse(cx - rLed - 3.2f, y - rLed - 3.2f, (rLed + 3.2f) * 2.f, (rLed + 3.2f) * 2.f);
            juce::ColourGradient led(phosphorBright, cx - 1.5f, y - 1.5f, phosphorGreen, cx + 3.f, y + 3.f, true);
            g.setGradientFill(led);
            g.fillEllipse(cx - rLed, y - rLed, rLed * 2.f, rLed * 2.f);
        } else {
            g.setColour(juce::Colour(0xff1c201c));
            g.fillEllipse(cx - rLed, y - rLed, rLed * 2.f, rLed * 2.f);
        }
        g.setColour(on ? phosphorBright.withAlpha(0.9f) : (hover ? bronzeBright : bronzeBorder));
        g.drawEllipse(cx - rLed, y - rLed, rLed * 2.f, rLed * 2.f, 1.0f);

        g.setFont(boldFont(10.5f, 0.05f));
        g.setColour((hover || on ? creamTitle : mutedText).withAlpha(b.isEnabled() ? 1.f : 0.4f));
        g.drawFittedText(b.getButtonText(), 20, 0, std::max(0,b.getWidth() - 20), b.getHeight(), juce::Justification::left, 1);
    }

    void drawButtonBackground(juce::Graphics& g, juce::Button& button, const juce::Colour&, bool hover, bool down) override {
        auto r = button.getLocalBounds().toFloat().reduced(0.5f);
        const auto id = button.getComponentID();
        const bool active = button.getToggleState();
        const bool isTab = id.startsWith("view-");
        const bool primary = (id == "brain-apply" || id == "brain-analyse");
        const float alpha = button.isEnabled() ? 1.f : 0.38f;
        const float corner = isTab ? 5.f : 4.f;
        if (isHeaderButton(id)) {
            paintHeaderKey(g,r,active,hover,down,alpha);
            if(button.hasKeyboardFocus(true)){g.setColour(phosphorGreen);g.drawRoundedRectangle(r.reduced(1.f),3.f,1.2f);}
            return;
        }

        if (active) {
            juce::ColourGradient fill(juce::Colour(0xff1c3828).withAlpha(alpha), r.getX(), r.getY(),
                                      juce::Colour(0xff0c1b12).withAlpha(alpha), r.getX(), r.getBottom(), false);
            g.setGradientFill(fill);
            g.fillRoundedRectangle(r, corner);
            if (isTab) {
                juce::ColourGradient glow(phosphorGreen.withAlpha(0.28f), r.getX(), r.getBottom(),
                                          phosphorGreen.withAlpha(0.0f), r.getX(), r.getY() + 3.f, false);
                g.setGradientFill(glow);
                g.fillRoundedRectangle(r.reduced(1.f), corner - 1.f);
            }
            g.setColour(phosphorGreen.withAlpha(0.96f * alpha));
            g.drawRoundedRectangle(r, corner, 1.3f);
        } else {
            juce::Colour topCol = primary ? juce::Colour(0xff274231) : (hover || down ? juce::Colour(0xff3a3327) : juce::Colour(0xff29251e));
            juce::Colour botCol = primary ? juce::Colour(0xff15261b) : juce::Colour(0xff111310);
            juce::ColourGradient fill(topCol.withAlpha(alpha), r.getX(), r.getY(),
                                      botCol.withAlpha(alpha), r.getX(), r.getBottom(), false);
            g.setGradientFill(fill);
            g.fillRoundedRectangle(r, corner);
            g.setColour(juce::Colour(0x26f5e4be).withMultipliedAlpha(alpha));
            g.drawHorizontalLine(static_cast<int>(r.getY() + 1.f), r.getX() + 4.f, r.getRight() - 4.f);
            g.setColour((hover ? bronzeBright : bronzeBorder).withAlpha(0.92f * alpha));
            g.drawRoundedRectangle(r, corner, 1.05f);
        }

        if (button.hasKeyboardFocus(true)) {
            g.setColour(phosphorGreen);
            g.drawRoundedRectangle(r.reduced(0.5f), corner, 1.2f);
        }
    }

    void drawButtonText(juce::Graphics& g, juce::TextButton& button, bool hover, bool) override {
        const auto id = button.getComponentID();
        const bool isTab = id.startsWith("view-");
        const bool active = button.getToggleState();
        const float alpha = button.isEnabled() ? 1.f : 0.4f;
        const auto textCol = (active ? creamTitle : (hover ? creamTitle : creamText)).withAlpha(alpha);
        auto f = getTextButtonFont(button, button.getHeight());
        g.setFont(f);
        if (isHeaderButton(id)) {
            auto bounds=button.getLocalBounds().reduced(5,1);
            g.setColour(textCol);
            if(id=="preset") {
                const float x=static_cast<float>(bounds.getRight()-5),y=static_cast<float>(bounds.getCentreY());
                juce::Path arrow;arrow.startNewSubPath(x-3.5f,y-1.5f);arrow.lineTo(x,y+2.f);arrow.lineTo(x+3.5f,y-1.5f);
                g.strokePath(arrow,juce::PathStrokeType(1.2f));bounds.removeFromRight(12);
            }
            // Dedicated centered curved-arrow keys; accessible names and tooltips remain.
            if (id=="undo" || id=="redo") {
                const float x=static_cast<float>(bounds.getCentreX()),y=static_cast<float>(bounds.getCentreY());
                const float d=id=="undo"?1.f:-1.f;
                juce::Path p;p.startNewSubPath(x-7*d,y-2);p.cubicTo(x+2*d,y-9,x+10*d,y-5,x+7*d,y+3);p.cubicTo(x+6*d,y+6,x+2*d,y+7,x-1*d,y+6);
                p.startNewSubPath(x-7*d,y-8);p.lineTo(x-7*d,y-2);p.lineTo(x-1*d,y-2);
                g.setColour((hover?creamTitle:bronzeBright).withAlpha(alpha));g.strokePath(p,juce::PathStrokeType(1.8f,juce::PathStrokeType::curved,juce::PathStrokeType::rounded));return;
            }
            g.drawFittedText(button.getButtonText(),bounds,juce::Justification::centred,1,0.84f);
            return;
        }

        if (isTab && button.getWidth() >= 86) {
            const float iconW = 14.f;
            const float gap = 6.f;
            const float textW = std::min(static_cast<float>(button.getWidth()) - 26.f, juce::GlyphArrangement::getStringWidth(f,button.getButtonText()));
            const float startX = (static_cast<float>(button.getWidth()) - (iconW + gap + textW)) * 0.5f;
            paintTabIcon(g, id, { startX, static_cast<float>(button.getHeight()) * 0.5f - 6.f, iconW, 12.f },
                         (active ? phosphorBright : bronzeBright).withAlpha(alpha));
            g.setColour(textCol);
            g.drawFittedText(button.getButtonText(),
                             static_cast<int>(startX + iconW + gap), 0,
                             static_cast<int>(textW + 6.f), button.getHeight(),
                             juce::Justification::centredLeft, 1);
            return;
        }
        g.setColour(textCol);
        g.drawFittedText(button.getButtonText(), button.getLocalBounds().reduced(6, 1), juce::Justification::centred, 1);
    }

    void drawLinearSlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPos, float, float, const juce::Slider::SliderStyle style,
                          juce::Slider& slider) override {
        const auto fillCol = slider.findColour(juce::Slider::trackColourId);
        const bool lit = slider.isMouseOverOrDragging() || slider.hasKeyboardFocus(true);
        if (style == juce::Slider::LinearHorizontal) {
            const float cy = static_cast<float>(y) + static_cast<float>(height) * 0.5f;
            const juce::Rectangle<float> track(static_cast<float>(x) + 3.f, cy - 3.2f, static_cast<float>(width) - 6.f, 6.4f);
            g.setColour(glassBg);
            g.fillRoundedRectangle(track, 3.2f);
            g.setColour(lit ? bronzeBorder : bronzeDim);
            g.drawRoundedRectangle(track, 3.2f, 0.85f);

            const float fillW = juce::jlimit(0.f, track.getWidth(), sliderPos - track.getX());
            if (fillW > 1.f) {
                g.setColour(fillCol.withAlpha(slider.isEnabled() ? 0.26f : 0.08f));
                g.fillRoundedRectangle(track.getX(), track.getY() - 1.f, fillW, track.getHeight() + 2.f, 3.5f);
                g.setColour(fillCol.withAlpha(slider.isEnabled() ? 0.92f : 0.35f));
                g.fillRoundedRectangle(track.getX(), track.getY(), fillW, track.getHeight(), 3.2f);
            }

            const float thumbR = 7.2f;
            const float tx = juce::jlimit(track.getX() + thumbR, track.getRight() - thumbR, sliderPos);
            g.setColour(juce::Colour(0xaa020302));
            g.fillEllipse(tx - thumbR, cy - thumbR + 1.5f, thumbR * 2.f, thumbR * 2.f);
            juce::ColourGradient cap(juce::Colour(0xff6b593c), tx - thumbR * 0.5f, cy - thumbR * 0.6f,
                                     juce::Colour(0xff1e1810), tx + thumbR * 0.6f, cy + thumbR * 0.7f, false);
            g.setGradientFill(cap);
            g.fillEllipse(tx - thumbR, cy - thumbR, thumbR * 2.f, thumbR * 2.f);
            g.setColour(lit ? bronzeSpecular : bronzeBright);
            g.drawEllipse(tx - thumbR, cy - thumbR, thumbR * 2.f, thumbR * 2.f, 1.35f);
            g.setColour(lit ? phosphorBright : creamTitle);
            g.fillEllipse(tx - 2.1f, cy - 2.1f, 4.2f, 4.2f);
            return;
        }
        if (style == juce::Slider::LinearVertical) {
            const float cx = static_cast<float>(x) + static_cast<float>(width) * 0.5f;
            const juce::Rectangle<float> track(cx - 3.5f, static_cast<float>(y) + 4.f, 7.f, static_cast<float>(height) - 8.f);
            g.setColour(glassBg);
            g.fillRoundedRectangle(track, 3.5f);
            g.setColour(lit ? bronzeBorder : bronzeDim);
            g.drawRoundedRectangle(track, 3.5f, 0.85f);

            const float ty = juce::jlimit(track.getY(), track.getBottom(), sliderPos);
            g.setColour(fillCol.withAlpha(slider.isEnabled() ? 0.9f : 0.35f));
            g.fillRoundedRectangle(track.getX(), ty, track.getWidth(), track.getBottom() - ty, 3.5f);

            juce::ColourGradient fader(juce::Colour(0xff5a4a33), cx - 10.f, ty - 5.5f,
                                       juce::Colour(0xff1b1610), cx + 10.f, ty + 5.5f, false);
            g.setGradientFill(fader);
            g.fillRoundedRectangle(cx - 10.f, ty - 5.5f, 20.f, 11.f, 3.f);
            g.setColour(lit ? bronzeSpecular : bronzeBright);
            g.drawRoundedRectangle(cx - 10.f, ty - 5.5f, 20.f, 11.f, 3.f, 1.15f);
            g.setColour(lit ? phosphorBright : creamTitle);
            g.drawHorizontalLine(static_cast<int>(ty), cx - 5.5f, cx + 5.5f);
            return;
        }
        juce::LookAndFeel_V4::drawLinearSlider(g, x, y, width, height, sliderPos, 0.f, 0.f, style, slider);
    }

    // Luxury R8 Anisotropic Brushed-Bronze Hardware Mastering Knob
    // Warm brushed bronze dome cap with fixed conic studio sheen, sculpted bevel rim, fluted dark skirt,
    // glowing phosphor mint-emerald arc, and razor-sharp machined champagne-ivory pointer bar.
    void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                          float position, float start, float end, juce::Slider& slider) override {
        skelly::hardware::drawOGRotary(g,x,y,width,height,position,start,end,slider);
    }
};
