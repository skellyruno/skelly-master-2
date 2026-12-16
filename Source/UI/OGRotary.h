#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <algorithm>
#include <cmath>
namespace skelly::hardware {
inline void drawOGRotary(juce::Graphics& g, int x, int y, int width, int height, float position, float start, float end, juce::Slider& slider) {
    constexpr float pi = juce::MathConstants<float>::pi;
    if (width < 16 || height < 16) return;
    const float cx=x+width*0.5f, cy=y+height*0.5f;
    const float r=std::min(static_cast<float>(width),
                           static_cast<float>(height))*0.431f;
    const float a0=start+0.04f, a1=end-0.04f;
    float p=std::isfinite(position)?juce::jlimit(0.0f,1.0f,position):0.5f;
    // Master 2 uses its own existing slider normalization.
    (void)slider;
    const float angle=a0+p*(a1-a0);
    // Reference: nearly black radial-brushed face, a thin warm brass rim
    // and a slim ivory marker. The static metal never rotates with automation.
    const auto metalAccent=juce::Colour(0xffaa946d);
    const auto rotaryBronze=juce::Colour(0xff171411);  // black with bronze undertone
    const auto bright=juce::Colour(0xffb49b72); // narrow brass-lit rim like reference
    const auto pointerIvory=juce::Colour(0xfff0e2b9);
    const auto shadow=juce::Colour(0xff080908);
    const float frame=r*0.90f;
    const float grip=r*0.835f;
    const float face=r*0.755f; // larger black disc; slimmer bronze edge, as reference

    // Fixed engraved degree scale, with dark cut grooves and light catches.
    // Unlike a flattened photograph, neither the ring nor its lighting rotates.
    for(int tick=0;tick<=32;++tick) {
        const float a=a0+(a1-a0)*static_cast<float>(tick)/32.0f;
        const float sn=std::sin(a),cs=-std::cos(a);
        const bool major=(tick%4)==0;
        const float inner=r*(major?0.936f:0.992f);
        const float outer=r*(major?1.15f:1.087f);
        g.setColour(shadow.withAlpha(0.78f));
        g.drawLine(cx+sn*inner+0.7f,cy+cs*inner+0.9f,
                   cx+sn*outer+0.7f,cy+cs*outer+0.9f,major?2.0f:1.25f);
        g.setColour(metalAccent.withAlpha(major?0.87f:0.46f));
        g.drawLine(cx+sn*inner,cy+cs*inner,cx+sn*outer,cy+cs*outer,
                   major?1.27f:0.76f);
    }

    // Real stacked physical layers: recessed chassis socket, machined brass
    // retaining collar, protruding cylindrical sidewall and a raised top.
    // All centres and light sources are fixed; the pointer alone rotates.
    const float lift=juce::jmax(1.3f,r*0.12f);
    g.setColour(shadow.withAlpha(0.50f));
    g.fillEllipse(cx-frame-4.4f,cy-frame+5.2f,2*(frame+4.4f),2*(frame+4.4f));
    g.setColour(juce::Colour(0xff020302));
    g.fillEllipse(cx-frame-2.3f,cy-frame-2.3f,2*(frame+2.3f),2*(frame+2.3f));

    // Stationary concave retaining ring: lit from top left, dark underneath.
    juce::ColourGradient machinedRim(bright.darker(0.14f),
                                     cx-frame*0.82f,cy-frame*0.95f,
                                     juce::Colour(0xff070707),
                                     cx+frame*0.85f,cy+frame*0.95f,false);
    machinedRim.addColour(0.22,rotaryBronze.interpolatedWith(juce::Colour(0xff252525),0.58f));
    machinedRim.addColour(0.57,rotaryBronze.darker(0.75f));
    g.setGradientFill(machinedRim);
    g.fillEllipse(cx-frame,cy-frame,2*frame,2*frame);
    g.setColour(juce::Colour(0xff0a0a08));
    g.fillEllipse(cx-frame+2.6f,cy-frame+2.6f,
                  2*(frame-2.6f),2*(frame-2.6f));
    g.setColour(bright.withAlpha(0.23f));
    g.drawEllipse(cx-frame+0.9f,cy-frame+0.9f,
                  2*(frame-0.9f),2*(frame-0.9f),0.85f);

    // Offset lower silhouette is the visible thickness of the grip barrel,
    // not a rotating texture or an independent off-axis knob centre.
    g.setColour(shadow.withAlpha(0.92f));
    g.fillEllipse(cx-grip-1.8f,cy-grip+lift+1.0f,
                  2*(grip+1.8f),2*(grip+1.8f));
    juce::ColourGradient sidewall(bright.darker(0.20f),
                                  cx-grip*0.85f,cy-grip*0.8f,
                                  juce::Colour(0xff060606),
                                  cx+grip,cy+grip,false);
    sidewall.addColour(0.29,rotaryBronze.darker(0.53f));
    sidewall.addColour(0.70,rotaryBronze.darker(0.88f));
    g.setGradientFill(sidewall);
    g.fillEllipse(cx-grip,cy-grip,2*grip,2*grip);
    g.setColour(bright.withAlpha(0.17f));
    g.drawEllipse(cx-grip+0.8f,cy-grip+0.8f,
                  2*(grip-0.8f),2*(grip-0.8f),0.85f);

    // Machining ridges have shadowed grooves and tiny illuminated flanks.
    // Their count scales with circumference to prevent a fuzzy gear effect.
    const int ridges=juce::jlimit(52,78,juce::roundToInt(2.0f*pi*grip/3.3f));
    for(int tooth=0;tooth<ridges;++tooth) {
        const float a=2.0f*pi*static_cast<float>(tooth)/static_cast<float>(ridges);
        const float sn=std::sin(a),cs=std::cos(a);
        const float d0=grip*0.845f,d1=grip*0.982f;
        const float exposure=juce::jmax(0.0f,-0.64f*sn-0.77f*cs);
        g.setColour(juce::Colour(0xff050605).withAlpha(0.73f));
        g.drawLine(cx+sn*d0,cy+cs*d0,cx+sn*d1,cy+cs*d1,1.20f);
        const float next=a+0.019f;
        g.setColour(juce::Colour(0xff777777).withAlpha(0.09f+0.20f*exposure));
        g.drawLine(cx+std::sin(next)*d0,cy+std::cos(next)*d0,
                   cx+std::sin(next)*d1,cy+std::cos(next)*d1,0.72f);
    }

    // Deep contact shadow and a stepped metal land separate cap from grip.
    g.setColour(shadow.withAlpha(0.90f));
    g.fillEllipse(cx-face-2.4f,cy-face-1.8f,
                  2*(face+2.4f),2*(face+2.4f));
    juce::ColourGradient capBezel(juce::Colour(0xffbb9c66),
                                  cx-face*0.95f,cy-face*0.95f,
                                  juce::Colour(0xff211a11),
                                  cx+face*0.82f,cy+face*0.92f,false);
    capBezel.addColour(0.29,juce::Colour(0xff705d3e));
    capBezel.addColour(0.72,juce::Colour(0xff342a1e));
    g.setGradientFill(capBezel);
    g.fillEllipse(cx-face-0.7f,cy-face-0.7f,
                  2*(face+0.7f),2*(face+0.7f));

    // The face is a stationary charcoal satin disc like the supplied
    // knob photo: a dark center, stronger graphite top/bottom radial grain.
    juce::ColourGradient crown(juce::Colour(0xff2c2b29),
                                cx-face*0.67f,cy-face*0.89f,
                                juce::Colour(0xff060606),
                                cx+face*0.70f,cy+face*0.89f,false);
    crown.addColour(0.19,juce::Colour(0xff202020));
    crown.addColour(0.48,juce::Colour(0xff0b0c0c));
    crown.addColour(0.78,juce::Colour(0xff171717));
    g.setGradientFill(crown);
    g.fillEllipse(cx-face+1.0f,cy-face+1.0f,
                  2*(face-1.0f),2*(face-1.0f));
    // Two feathered radial sheens based on the user's photo. The center
    // stays dark; thin adjacent rays build the brushed-metal reflection.
    for(int endIndex=0;endIndex<2;++endIndex) {
        const float direction=endIndex==0 ? 0.0f : pi;
        for(int ray=-15;ray<=15;++ray) {
            const float t=static_cast<float>(ray)/15.0f;
            const float a=direction+t*0.61f;
            const float alpha=(endIndex==0?0.19f:0.155f)
                              *std::pow(1.0f-std::abs(t),1.90f);
            juce::Path sheen;
            sheen.startNewSubPath(cx,cy);
            sheen.addCentredArc(cx,cy,face-2.0f,face-2.0f,0.0f,
                                a-0.021f,a+0.021f,false);
            sheen.closeSubPath();
            juce::ColourGradient radial(
                juce::Colour(0xffa3a09a).withAlpha(0.0f),cx,cy,
                juce::Colour(0xffa3a09a).withAlpha(alpha),
                cx,cy-face*0.92f,true);
            g.setGradientFill(radial);
            g.fillPath(sheen);
        }
    }
    juce::ColourGradient capLustre(
        juce::Colours::white.withAlpha(0.024f),
        cx+face*0.57f,cy-face*0.18f,
        juce::Colours::white.withAlpha(0.0f),
        cx-face*0.76f,cy+face*0.44f,false);
    g.setGradientFill(capLustre);
    g.fillEllipse(cx-face+2.0f,cy-face+2.0f,
                  2*(face-2.0f),2*(face-2.0f));
    for(int ring=0;ring<2;++ring) {
        const float rr=face*(0.47f+ring*0.29f);
        g.setColour((ring%2==0?juce::Colours::black:juce::Colours::white)
                    .withAlpha(ring%2==0?0.052f:0.010f));
        g.drawEllipse(cx-rr,cy-rr,rr*2,rr*2,0.48f);
    }
    // Small continuous machined arcs read as directional light, not decals.
    const auto arcAt=[&](float radius,float begin,float finish,
                         float lineWidth,juce::Colour colour) {
        juce::Path arc;
        arc.addCentredArc(cx,cy,radius,radius,0.0f,begin,finish,true);
        g.setColour(colour);
        g.strokePath(arc,juce::PathStrokeType(lineWidth));
    };
    arcAt(face-1.55f,-1.45f,-0.22f,1.15f,
          juce::Colour(0xff867b6a).withAlpha(0.29f));
    arcAt(face-2.2f,0.67f,2.54f,1.3f,
          juce::Colours::black.withAlpha(0.43f));
    arcAt(grip-0.9f,-1.47f,-0.17f,0.70f,
          juce::Colour(0xff746b60).withAlpha(0.21f));

    // The reference uses a slender ivory *line*, not the thick arrow tip.
    // Its angle is still exactly bound to the existing host-automated value.
    const float sn=std::sin(angle), cs=-std::cos(angle);
    const float d0=face*0.22f, d1=face*0.94f;
    const auto marker=juce::Line<float>(cx+sn*d0,cy+cs*d0,
                                       cx+sn*d1,cy+cs*d1);
    g.setColour(shadow.withAlpha(0.74f));
    g.drawLine(cx+sn*d0+0.7f,cy+cs*d0+1.0f,
               cx+sn*d1+0.7f,cy+cs*d1+1.0f,3.35f);
    g.setColour(juce::Colour(0xff9b8255));
    g.drawLine(marker,2.85f);
    g.setColour(pointerIvory);
    g.drawLine(marker,1.85f);
    // Two thin gold concentric edge catches match the supplied hardware
    // knob. This is the *knob only*: the graduation ticks are left intact.
    g.setColour(juce::Colour(0xffb9a17a).withAlpha(0.86f));
    g.drawEllipse(cx-face+0.2f,cy-face+0.2f,
                  2*(face-0.2f),2*(face-0.2f),1.08f);
    g.setColour(juce::Colour(0xff7d6745).withAlpha(0.78f));
    g.drawEllipse(cx-face+2.05f,cy-face+2.05f,
                  2*(face-2.05f),2*(face-2.05f),0.67f);

}
}
