#pragma once
// In-editor browser, no separate native window. Only invokes existing UI actions.
class ModuleBrowser final : public juce::Component {
    StudioTheme& theme; juce::TextButton close{"CLOSE"};
    struct Entry { juce::String title, status; std::unique_ptr<juce::TextButton> open, include, power; };
    std::vector<Entry> entries; juce::String heading, subtitle;
    std::function<void(int)> action; juce::Component::SafePointer<juce::Component> returnFocus;
    bool modules=false;
public:
    explicit ModuleBrowser(StudioTheme& t):theme(t){setComponentID("embedded-browser");setLookAndFeel(&theme);setWantsKeyboardFocus(true);addAndMakeVisible(close);close.setComponentID("browser-close");close.onClick=[this]{dismiss();};setVisible(false);}
    ~ModuleBrowser() override {setLookAndFeel(nullptr);}
    void dismiss(){if(!isVisible())return;setVisible(false);if(returnFocus && returnFocus->isShowing() && returnFocus->getPeer())returnFocus->grabKeyboardFocus();}
    bool keyPressed(const juce::KeyPress& k) override {if(k==juce::KeyPress::escapeKey){dismiss();return true;}return false;}
    void begin(bool m,juce::String title,juce::String sub,juce::Component* anchor,std::function<void(int)> cb){entries.clear();modules=m;heading=title;subtitle=sub;returnFocus=anchor;action=std::move(cb);setTitle(title);}
    void append(juce::String title,juce::String status,int openId,int includeId=0,bool present=false,int powerId=0,bool active=false){
        Entry e; e.title=title;e.status=status;
        auto add=[&](juce::String text,int id,bool enabled){auto b=std::make_unique<juce::TextButton>(text);b->setComponentID("browser-action-"+juce::String(id));b->setTitle(title+" "+text);b->setEnabled(enabled);b->onClick=[this,id]{auto cb=action;dismiss();if(cb)cb(id);};addAndMakeVisible(*b);return b;};
        e.open=add(modules?"OPEN":title,openId,true);
        if(includeId)e.include=add(present?"REMOVE":"ADD",includeId,true);
        if(powerId){e.power=add(!present?"--":active?"BYPASS":"ENABLE",powerId,present);e.power->setToggleState(present&&active,juce::dontSendNotification);}
        entries.push_back(std::move(e));
    }
    void reveal(){resized();setVisible(true);toFront(getPeer()!=nullptr);if(close.isShowing()&&close.getPeer())close.grabKeyboardFocus();repaint();}
    juce::Rectangle<int> card()const {int w=std::min(getWidth()-24,modules?820:480);int h=modules?std::min(getHeight()-16,520):std::max(220,88+(int)entries.size()*49);return { (getWidth()-w)/2, 8,w,h};}
    void resized() override {auto r=card();close.setBounds(r.getRight()-96,r.getY()+14,80,28);int y=r.getY()+76;int row=modules?std::min(37,(r.getHeight()-86)/std::max(1,(int)entries.size())):49;for(auto& e:entries){if(modules){e.open->setBounds(e.include?r.getRight()-252:r.getRight()-174,y+2,e.include?74:156,row-4);if(e.include)e.include->setBounds(r.getRight()-174,y+2,74,row-4);if(e.power)e.power->setBounds(r.getRight()-96,y+2,78,row-4);}else e.open->setBounds(r.getX()+20,y,r.getWidth()-40,row-8);y+=row;}}
    void paint(juce::Graphics& g) override {g.fillAll(juce::Colours::black.withAlpha(.72f));auto r=card();theme.paintRecessedPanel(g,r.toFloat(),7.f,true);StudioTheme::paintEngravedText(g,heading,r.withTrimmedLeft(20).withTrimmedRight(110).withHeight(42),theme.boldFont(18.f,.05f),StudioTheme::creamTitle,juce::Justification::left);g.setFont(theme.font(11.f));g.setColour(StudioTheme::mutedText);g.drawFittedText(subtitle,r.withTrimmedLeft(20).withTrimmedRight(20).withTrimmedTop(44).withHeight(24),juce::Justification::left,1);if(!modules)return;int y=r.getY()+76;int row=std::min(37,(r.getHeight()-86)/std::max(1,(int)entries.size()));for(size_t i=0;i<entries.size();++i){auto& e=entries[i];auto rr=juce::Rectangle<int>(r.getX()+14,y,r.getWidth()-28,row-1);g.setColour(i%2?StudioTheme::panelDark:StudioTheme::glassBg);g.fillRoundedRectangle(rr.toFloat(),3.f);g.setColour(StudioTheme::creamTitle);g.setFont(theme.boldFont(11.5f));g.drawFittedText(e.title,rr.withTrimmedLeft(10).withWidth(185),juce::Justification::left,1);g.setColour(e.status=="ACTIVE"?StudioTheme::phosphorGreen:e.status=="BYPASSED"?StudioTheme::amberGold:StudioTheme::mutedText);g.setFont(theme.font(10.f));g.drawFittedText(e.status,rr.withTrimmedLeft(195).withTrimmedRight(245),juce::Justification::left,1);y+=row;}}
    void mouseDown(const juce::MouseEvent& e) override {if(!card().contains(e.getPosition()))dismiss();}
};
