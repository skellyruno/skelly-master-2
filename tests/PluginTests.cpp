#include <juce_audio_utils/juce_audio_utils.h>
#include <iostream>
#include <memory>
#include <chrono>
extern juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();
#include "GuiSmoke.h"
#include "Processor.h"
static bool preparedQualityTest(){
 auto p=std::make_unique<Processor>();auto restored=std::make_unique<Processor>();juce::MidiBuffer midi;
 for(int q:{0,1,2,4,8}){
  p->setRateAndBufferSizeDetails(48000,257);p->prepareToPlay(48000,257);const int old=p->getLatencySamples();
  if(!p->requestExciterQuality(q)||p->getLatencySamples()!=old||p->requestExciterQuality(3))return false;
  juce::MemoryBlock bytes;p->getStateInformation(bytes);restored->setStateInformation(bytes.getData(),static_cast<int>(bytes.getSize()));
  if(restored->requestedExciterQuality.load()!=q)return false;
  restored->setRateAndBufferSizeDetails(48000,257);restored->prepareToPlay(48000,257);const int latency=368+(q?56:0);
  if(restored->getLatencySamples()!=latency||restored->activeExciterQuality.load()!=q)return false;
  juce::AudioBuffer<float> impulse(2,2048);impulse.clear();impulse.setSample(0,0,.125f);impulse.setSample(1,0,.125f);
  restored->processBlockBypassed(impulse,midi);if(std::abs(impulse.getSample(0,latency)-.125f)>1e-6f)return false;
  for(int i=0;i<latency;++i)if(std::abs(impulse.getSample(0,i))>1e-6f)return false;
  restored->releaseResources();p->releaseResources();
 }
 std::cout<<"PASS: prepared quality state, deferred PDC, host bypass at all five modes\n";return true;
}
// Native processor: prepared modes switch with no host reinitialization.
static bool liveQualityTest(){
 auto p=std::make_unique<Processor>();juce::MidiBuffer midi;
 p->requestExciterQuality(1);p->setRateAndBufferSizeDetails(48000,257);p->prepareToPlay(48000,257);
 const int latency=p->getLatencySamples();if(latency!=424)return false;
 juce::AudioBuffer<float> audio(2,257);int sample=0;
 auto render=[&]{for(int i=0;i<257;++i)for(int c=0;c<2;++c)audio.setSample(c,i,.1f*std::sin((sample+i)*.13f));sample+=257;p->processBlock(audio,midi);for(int i=0;i<257;++i)if(!std::isfinite(audio.getSample(0,i)))return false;return p->getLatencySamples()==latency;};
 // Seed the same state snapshot used by LEARN, without launching a worker.
 p->brainBaselineEpoch=p->qualityEpoch.load();p->brainBaselineQuality=1;
 for(auto* v:p->parameters)p->brainBaseline.push_back(v->load());
 if(p->brainStaleUI())return false;
 for(int q:{2,4,8,1}){
  if(!p->requestExciterQuality(q)||!render()||!p->qualityChanging.load()||!p->brainStaleUI())return false;
  for(int i=0;i<32;++i)if(!render())return false;
  if(p->activeExciterQuality.load()!=q||p->qualityChanging.load())return false;
 }
 if(!p->brainStaleUI())return false; // round-trip quality must not revive old proposal
 if(!p->requestExciterQuality(0))return false;
 for(int i=0;i<32;++i)if(!render())return false;
 if(p->activeExciterQuality.load()!=1||p->qualityChanging.load())return false;
 p->releaseResources();p->prepareToPlay(48000,257);
 if(p->activeExciterQuality.load()!=0||p->getLatencySamples()!=368)return false;
 p->releaseResources();std::cout<<"PASS: native prepared mode transitions, constant PDC, stale proposal epoch, legacy deferral\n";return true;
}
static bool lifecycleQualification(){
 std::array<std::unique_ptr<Processor>,4> p;
 for(auto& instance:p)instance=std::make_unique<Processor>();
 juce::MidiBuffer midi;
 juce::AudioBuffer<float> audio(2,257);
 auto silentWhenStopped=[&](Processor& instance){
  for(bool bypass:{false,true}){audio.setSize(2,257);for(int c=0;c<2;++c)for(int i=0;i<257;++i)audio.setSample(c,i,.25f);
   if(bypass)instance.processBlockBypassed(audio,midi);else instance.processBlock(audio,midi);
   if(audio.getMagnitude(0,257)!=0.f)return false;
  }return instance.brainStaleUI();
 };
 for(auto& instance:p)if(!silentWhenStopped(*instance))return false;
 size_t frames=0;
 for(double rate:{44100.,48000.,96000.,192000.}){
  for(size_t j=0;j<p.size();++j){auto& instance=*p[j];const int q=j<2?0:8;
   if(!instance.requestExciterQuality(q))return false;instance.setRateAndBufferSizeDetails(rate,64);instance.prepareToPlay(rate,64);
   instance.brainBaselineEpoch=instance.qualityEpoch.load();instance.brainBaselineQuality=q;instance.brainBaseline.clear();for(auto* v:instance.parameters)instance.brainBaseline.push_back(v->load());
   if(instance.brainStaleUI()||instance.getLatencySamples()!=static_cast<int>(std::ceil(rate*.005))+masterlab::FinalTruePeak::latencySamples+(q?56:0))return false;
  }
  std::array<juce::AudioBuffer<float>,4> blocks;
  for(int n:{0,1,64,257,4097,128,32,257}){
   for(size_t j=0;j<p.size();++j){auto& b=blocks[j];b.setSize(2,n);for(int i=0;i<n;++i){const float v=.17f*std::sin(static_cast<float>(frames+static_cast<size_t>(i))*.071f);b.setSample(0,i,v);b.setSample(1,i,-v);}
    p[j]->processBlock(b,midi);
    for(int c=0;c<2;++c)for(int i=0;i<n;++i)if(!std::isfinite(b.getSample(c,i))||(j%2!=0&&b.getSample(c,i)!=blocks[j-1].getSample(c,i)))return false;
   }frames+=static_cast<size_t>(n);
  }
  for(auto& instance:p){const int q=instance->requestedExciterQuality.load();instance->releaseResources();instance->releaseResources();if(!silentWhenStopped(*instance)||instance->requestedExciterQuality.load()!=q)return false;}
 }
 std::cout<<"PASS: 4 native instances, 4 sample rates, repeated prepare/release, stopped silence and proposal invalidation; "<<frames*4<<" frames\n";return true;
}
// Offline callback stress; timing is diagnostic, not a physical host deadline certificate.
static bool sustainedPlayback(int seconds,int rate,int block){
 juce::ScopedJuceInitialiser_GUI gui;
 if(rate<44100||rate>192000||block<32||block>4096)return false;
 const int expectedLatency=static_cast<int>(std::ceil(rate*.005))+masterlab::FinalTruePeak::latencySamples+56;using Clock=std::chrono::steady_clock;
 auto p=std::make_unique<Processor>();auto twin=std::make_unique<Processor>();juce::MidiBuffer midi;
 auto set=[](Processor& instance,const char* id,float value){auto* param=instance.state.getParameter(id);if(!param)return false;param->setValueNotifyingHost(param->convertTo0to1(value));return true;};
 for(auto* instance:{p.get(),twin.get()}){
  for(auto id:{"dynamicsPresent","stereoPresent","dynamicEqPresent","stabilizerPresent","exciterPresent","analogPresent","bassPresent","transientPresent","truePeakPresent"})if(!set(*instance,id,1.f))return false;
  for(auto id:{"exciterAmountLow","exciterAmountMid","exciterAmountHigh","exciterAmountAir"})if(!set(*instance,id,.4f))return false;
  if(!set(*instance,"exciterDrive",6.f)||!set(*instance,"analogDrive",6.f)||!set(*instance,"bassHarmonics",.3f)||!set(*instance,"transientAttackMid",.2f)||!set(*instance,"gain",2.f)||!set(*instance,"dynThreshold",-24.f))return false;
  instance->requestExciterQuality(1);instance->setRateAndBufferSizeDetails(rate,block);instance->prepareToPlay(rate,block);
 }
 juce::AudioBuffer<float> a(2,block),b(2,block);std::vector<double> durations;const int count=(seconds*rate)/block;durations.reserve(static_cast<size_t>(count));
 float peak=0;size_t deadlineMisses=0;int switches=0;const double deadline=1000.0*block/rate;
 std::array<std::vector<double>,6> timing;for(auto& group:timing)group.reserve(static_cast<size_t>(count));
 for(int k=0;k<count;++k){
  const int segment=(k*block)/rate;
  if(k==0||segment!=((k-1)*block)/rate){const int q=std::array<int,4>{1,2,4,8}[static_cast<size_t>(segment%4)];for(auto* instance:{p.get(),twin.get()}){instance->requestExciterQuality(q);instance->parameters[161]->store(segment%2?1.f:0.f);instance->parameters[138]->store(segment%2?719.f:0.f);}++switches;}
  const bool bypass=segment%7==6;
  for(int i=0;i<block;++i){const int sample=k*block+i;const double t=static_cast<double>(sample)/rate;const float x=segment%11==10?0.f:static_cast<float>(.19*std::sin(t*6.283185307179586*53)+.13*std::sin(t*6.283185307179586*997)+.06*std::sin(t*6.283185307179586*10003));a.setSample(0,i,x);a.setSample(1,i,x*.83f);}
  b.makeCopyOf(a,true);
  const bool transition=p->qualityChanging.load()||p->requestedExciterQuality.load()!=p->activeExciterQuality.load()||(k*block)%rate<rate*15/100;
  const auto start=Clock::now();if(bypass)p->processBlockBypassed(a,midi);else p->processBlock(a,midi);const double ms=std::chrono::duration<double,std::milli>(Clock::now()-start).count();durations.push_back(ms);if(ms>deadline)++deadlineMisses;
  const int active=p->activeExciterQuality.load();const size_t bucket=bypass?5u:(transition||p->qualityChanging.load())?4u:active==8?3u:active==4?2u:active==2?1u:0u;timing[bucket].push_back(ms);
  if(bypass)twin->processBlockBypassed(b,midi);else twin->processBlock(b,midi);
  if(p->getLatencySamples()!=expectedLatency||twin->getLatencySamples()!=expectedLatency)return false;
  for(int c=0;c<2;++c)for(int i=0;i<block;++i){const float x=a.getSample(c,i);if(!std::isfinite(x)||x!=b.getSample(c,i))return false;peak=std::max(peak,std::abs(x));}
 }
 if(durations.empty())return false;std::sort(durations.begin(),durations.end());
 std::cout<<"Profile "<<rate<<" Hz / "<<block<<" frames\n";
 constexpr std::array<const char*,6> labels{"1x","2x","4x","8x","transition","bypass"};
 for(size_t i=0;i<timing.size();++i){auto& group=timing[i];if(group.empty())continue;std::sort(group.begin(),group.end());const auto misses=std::count_if(group.begin(),group.end(),[&](double ms){return ms>deadline;});std::cout<<labels[i]<<": "<<group.size()<<" callbacks, p99 "<<group[(group.size()-1)*99/100]<<" ms, max "<<group.back()<<" ms, misses "<<misses<<"\n";}
 std::cout<<"PASS sustained native processor: "<<static_cast<double>(count*block)/rate<<" seconds per instance, "<<static_cast<long long>(count)*block*2<<" aggregate frames, "<<switches<<" quality/routing segments, peak "<<peak<<", callback p99 "<<durations[(durations.size()-1)*99/100]<<" ms, max "<<durations.back()<<" ms, deadline "<<deadline<<" ms, misses "<<deadlineMisses<<"/"<<durations.size()<<" (offline diagnostic)\n";
 p->releaseResources();twin->releaseResources();return true;
}
// Offscreen native editor qualification; no X11 desktop peer required.
static juce::Component* findCurrent(juce::Component& root, const juce::String& id) {
 if(root.getComponentID()==id)return &root;
 for(auto* child:root.getChildren())if(auto* found=findCurrent(*child,id))return found;
 return nullptr;
}
static bool offscreenEditorSmoke(juce::AudioProcessor& processor) {
 std::unique_ptr<juce::AudioProcessorEditor> editor(processor.createEditor());
 if(!editor)return false;
 editor->setVisible(true);
 const char* header[]={"preset","undo","redo","header-audition","header-learn","chain-routing","module-menu"};
 const char* nav[]={"view-eq","view-dynamic-eq","view-dynamics","view-stereo","view-stabilizer","view-limiter","view-inspector","view-brain"};
 for(int width:{1000,1040,1119,1120,1200,1600,2000}) {
  editor->setSize(width,800);int previousRight=0;
  for(auto id:header){auto* c=findCurrent(*editor,id);if(!c||!c->isVisible()||c->getX()<previousRight||c->getY()!=8||c->getBottom()>43||c->getRight()>width-52){std::cerr<<"Header bounds: "<<id<<'\n';return false;}previousRight=c->getRight();}
  if(previousRight+9>width-52-74)return false;
  int margin=14,navW=(width-2*margin-6*7)/8,index=0;
  for(auto id:nav){auto* c=findCurrent(*editor,id);if(!c||c->getBounds()!=juce::Rectangle<int>(margin+index*(navW+6),50,navW,34))return false;++index;}
 }
 editor->setSize(1200,800);
 auto capture=[&](const char* label){auto img=editor->createComponentSnapshot(editor->getLocalBounds(),true,1.f);if(!img.isValid()||img.getWidth()!=editor->getWidth()||img.getHeight()!=editor->getHeight())return false;auto dir=juce::File::getCurrentWorkingDirectory().getChildFile("offscreen-captures");if(!dir.createDirectory())return false;auto f=dir.getChildFile(juce::String(label)+".png");if(f.existsAsFile()&&!f.deleteFile())return false;juce::FileOutputStream out(f);return out.openedOk()&&juce::PNGImageFormat{}.writeImageToStream(img,out);};
 for(auto id:nav){auto* b=dynamic_cast<juce::Button*>(findCurrent(*editor,id));if(!b||!b->onClick)return false;b->onClick();if(!capture(id))return false;}
 auto* eq=dynamic_cast<juce::Button*>(findCurrent(*editor,"view-eq"));if(!eq||!eq->onClick)return false;eq->onClick();
 for(auto size:{juce::Point<int>(1000,700),juce::Point<int>(1600,1000)}){editor->setSize(size.x,size.y);if(!capture(size.x==1000?"compact":"large"))return false;}
 auto* modules=dynamic_cast<juce::Button*>(findCurrent(*editor,"module-menu"));if(!modules||!modules->onClick)return false;modules->onClick();
 auto* open=dynamic_cast<juce::Button*>(findCurrent(*editor,"browser-action-30"));if(!open||!open->onClick)return false;open->onClick();
 auto* quality=dynamic_cast<juce::Button*>(findCurrent(*editor,"exciter-quality"));if(!quality||!quality->isVisible()||!quality->getParentComponent()->isVisible()||!quality->onClick){std::cerr<<"Quality control not visible\n";return false;}
 auto* actual=dynamic_cast<Processor*>(&processor);if(!actual)return false;
 const int oldLatency=processor.getLatencySamples();
 for(int q:{1,2,4,8,0}){quality->onClick();if(actual->requestedExciterQuality.load()!=q||processor.getLatencySamples()!=oldLatency){std::cerr<<"Quality control cycle mismatch\n";return false;}}
 quality->onClick();quality->onClick();editor->setSize(1200,800);if(!capture("exciter-quality-pending"))return false;
 editor->setSize(1000,700);if(quality->getWidth()<100||!capture("exciter-quality-compact"))return false;
 actual->requestExciterQuality(0);
 editor.reset();
 std::cout<<"PASS: offscreen native editor, seven header widths, eight workspaces, compact/expanded capture, clean editor destruction\n";
 return true;
}
int main(int argc,char** argv){
 if(argc>1&&juce::String(argv[1])=="--sustain")return sustainedPlayback(argc>2?std::clamp(juce::String(argv[2]).getIntValue(),1,3600):60,argc>3?juce::String(argv[3]).getIntValue():48000,argc>4?juce::String(argv[4]).getIntValue():256)?0:1;
 std::unique_ptr<juce::ScopedJuceInitialiser_GUI> gui;if(argc>1)gui=std::make_unique<juce::ScopedJuceInitialiser_GUI>();
 if(!preparedQualityTest()){std::cerr<<"Prepared quality test failed\n";return 1;}
 if(!liveQualityTest()){std::cerr<<"Live quality test failed\n";return 1;}
 if(!lifecycleQualification()){std::cerr<<"Lifecycle qualification failed\n";return 1;}
 std::unique_ptr<juce::AudioProcessor> a(createPluginFilter()),b(createPluginFilter());
 auto* gain=a->getParameters()[1];gain->setValueNotifyingHost(.72f);
 juce::MemoryBlock state;a->getStateInformation(state);b->setStateInformation(state.getData(),static_cast<int>(state.getSize()));
 if(b->getParameters()[1]->getValue()!=gain->getValue()){std::cerr<<"state restore failed";return 1;}
 a->setRateAndBufferSizeDetails(48000,257);b->setRateAndBufferSizeDetails(48000,257);a->prepareToPlay(48000,257);b->prepareToPlay(48000,257);
 if(a->getLatencySamples()!=368){std::cerr<<"PDC mismatch";return 1;}
 juce::AudioBuffer<float> x(2,257),y(2,257);juce::MidiBuffer midi;
 for(int block=0;block<100;++block){for(int c=0;c<2;++c)for(int i=0;i<257;++i)x.setSample(c,i,.2f*std::sin((block*257+i)*.17f));y.makeCopyOf(x);a->processBlock(x,midi);b->processBlock(y,midi);
 for(int c=0;c<2;++c)for(int i=0;i<257;++i)if(!std::isfinite(x.getSample(c,i))||x.getSample(c,i)!=y.getSample(c,i)){std::cerr<<"restored render mismatch";return 1;}}
 // Host automation and blocks larger than the preparation hint must not change restored renders.
 for(int size:{1,32,257,4097}){
  for(auto* processor:{a.get(),b.get()})processor->getParameters()[6]->setValueNotifyingHost(size%2?1.f:0.f);
  x.setSize(2,size);y.setSize(2,size);
  for(int i=0;i<size;++i)x.setSample(0,i,x.getWritePointer(1)[i]=.2f*std::sin(i*.17f));y.makeCopyOf(x);
  a->processBlock(x,midi);b->processBlock(y,midi);
  for(int c=0;c<2;++c)for(int i=0;i<size;++i)if(x.getSample(c,i)!=y.getSample(c,i)||!std::isfinite(x.getSample(c,i))){std::cerr<<"automated routing render mismatch";return 1;}
  if(a->getLatencySamples()!=368||b->getLatencySamples()!=368){std::cerr<<"routing changed PDC";return 1;}
 }
 std::unique_ptr<juce::AudioProcessor> bypassed(createPluginFilter());bypassed->getParameters()[1]->setValueNotifyingHost(.9f);bypassed->setRateAndBufferSizeDetails(48000,32);bypassed->prepareToPlay(48000,32);
 juce::AudioBuffer<float> dry(2,8193);for(int i=0;i<8193;++i)for(int c=0;c<2;++c)dry.setSample(c,i,.1f*std::sin(i*.07f));auto original=dry;
 bypassed->processBlockBypassed(dry,midi);
 for(int c=0;c<2;++c)for(int i=1500;i<8193;++i)if(std::abs(dry.getSample(c,i)-original.getSample(c,i-368))>1e-6f){std::cerr<<"host bypass lost dry signal or PDC";return 1;}
 bypassed->reset();dry.clear();dry.setSample(0,0,.1f);dry.setSample(1,0,.1f);bypassed->processBlockBypassed(dry,midi);
 if(std::abs(dry.getSample(0,368)-.1f)>1e-6f||dry.getSample(0,0)!=0){std::cerr<<"bypass reset lost latency";return 1;}
 bypassed->releaseResources();
 if(argc>1&&juce::String(argv[1])=="--offscreen-ui"){if(!offscreenEditorSmoke(*a))return 1;}
 else if(argc>1){GuiSmoke smoke(*a);juce::MessageManager::getInstance()->runDispatchLoop();if(!smoke.passed())return 1;std::cout<<"Passed: custom EQ controls, node drag, Q wheel, host gestures, response rendering, Master Brain analysis/approval/Undo, reopen and resize at three sizes\n";}
 a->releaseResources();b->releaseResources();std::cout<<"Passed: parameter state roundtrip, fixed PDC, automated routing, oversized buffers, host bypass, deterministic render without editor\n";
}
