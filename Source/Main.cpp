#include <JuceHeader.h>
using namespace juce;
constexpr int NP = 24, NV = 8;
static const char* names[NP] = {"MORPH","BEND","FM","UNISON","SPREAD","SUB",
 "CUTOFF","RESO","ENV AMT","GROWL","DRIVE","NOISE",
 "ATTACK","DECAY","SUSTAIN","RELEASE","P.DROP","P.TIME",
 "LFO RATE","LFO>CUT","LFO>MORPH","ECHO","SPACE","OUTPUT"};
struct Family { const char* name; int v[NP-1]; };
static const Family fam[16] = {
{"Rolling Root",{50,50,0,0,0,60, 25,25,55,0,30,0, 0,30,0,8,20,15, 50,0,0,0,0}},
{"Forest Squelch",{70,65,20,0,0,20, 30,80,60,30,50,0, 0,35,20,15,15,20, 65,50,30,25,15}},
{"Hi-Tech Zap",{30,70,60,0,0,0, 60,50,30,0,40,0, 0,25,0,10,90,25, 90,40,60,30,10}},
{"Alien Talk",{60,40,25,15,20,0, 55,40,20,95,35,0, 5,60,70,25,0,0, 65,30,70,30,25}},
{"Swamp Frog",{20,80,45,0,0,10, 40,75,50,75,40,0, 2,28,0,12,35,35, 75,20,30,40,30}},
{"Insect Swarm",{85,85,70,40,60,0, 75,60,10,30,20,15, 10,50,50,30,0,0, 100,45,50,30,35}},
{"Acid Vine",{55,50,0,0,0,0, 22,90,75,0,65,0, 0,40,10,10,0,0, 50,25,0,40,15}},
{"Neuro Root",{65,30,55,35,30,40, 40,55,20,60,80,0, 0,50,80,15,0,0, 65,60,50,10,10}},
{"Laser Lead",{40,60,30,50,50,0, 70,30,30,0,30,0, 1,50,60,25,50,30, 50,10,20,45,25}},
{"Spore Pad",{35,40,10,85,90,20, 50,15,10,20,10,5, 70,70,80,75,0,0, 15,25,40,35,75}},
{"Crystal Pluck",{10,50,45,15,40,0, 60,25,55,0,5,0, 0,30,0,35,0,0, 50,0,10,55,50}},
{"Night Drone",{50,30,20,70,70,50, 30,50,0,50,30,20, 80,60,90,85,0,0, 5,45,50,40,80}},
{"Psy Kick",{0,50,0,0,0,50, 80,0,20,0,35,0, 0,40,0,5,100,28, 0,0,0,0,0}},
{"Hat Dust",{50,50,0,0,0,0, 92,30,0,0,10,100, 0,14,0,8,0,0, 50,0,0,10,10}},
{"Portal Riser",{60,70,50,60,80,0, 15,60,90,20,30,40, 90,80,100,60,0,0, 70,20,40,30,60}},
{"Glitch Fauna",{90,90,90,20,50,0, 65,70,40,55,60,10, 0,20,30,10,60,40, 100,80,90,35,20}}};
static const char* sfx[32] = {"Origin","Moss","Venom","Quartz","Shaman","Vortex","Lichen","Plasma","Toad","Nebula","Fang","Resin","Cipher","Mantis","Ember","Fractal",
 "Hollow","Neon","Spirit","Circuit","Thorn","Pulse","Mirage","Beetle","Ritual","Ion","Canopy","Warp","Ooze","Prism","Howl","Zenith"};
constexpr int NPRE = 16 * 32;
static String presetName(int i) { return String(fam[i/32].name) + " - " + sfx[i%32]; }
static float presetValue(int i, int p) {
  if (p == NP-1) return 0.7f;
  int f = i/32, var = i%32; float x = fam[f].v[p] / 100.0f;
  if (var == 0) return x;
  Random r((int64) (i*7919 + 13) * 104729);
  for (int k = 0; k < p + 3; ++k) r.nextFloat();
  float amt = 0.22f;
  if (p >= 12 && p <= 17) amt = 0.08f;
  if (p == 0 || p == 1 || p == 2 || p == 9 || p == 20) amt = 0.35f;
  if (f == 0 || f == 12) amt *= 0.35f;
  if (p == 18) return r.nextInt(8) / 7.0f;
  if ((p == 11 && f == 13) || (p == 14 && x == 0.0f)) return x;
  return jlimit(0.0f, 1.0f, x + (r.nextFloat()*2 - 1) * amt);
}
struct SVF {
  float a=0,b=0,lp=0,bp=0;
  void tick(float x,float g,float k) {
    float a1=1/(1+g*(g+k)), a2=g*a1, a3=g*a2, v3=x-b;
    bp=a1*a+a2*v3; lp=b+a2*a+a3*v3; a=2*bp-a; b=2*lp-b;
  }
};
static float blep(float t,float dt) {
  if (t<dt) { t/=dt; return t+t-t*t-1; }
  if (t>1-dt) { t=(t-1)/dt; return t*t+t+t+1; }
  return 0;
}
static float wrap(float x) { return x - std::floor(x); }
struct Voice {
  bool on=false, held=false; int note=0, stage=0; uint32 age=0;
  float vel=0, env=0, t=0, ph[7]={}, sub=0, mod=0, hp=0, freq=0;
  SVF main, f1, f2;
};
class Synth : public AudioProcessor {
public:
  AudioProcessorValueTreeState state;
  std::atomic<float> level{0};
  int current = 0;
  static AudioProcessorValueTreeState::ParameterLayout layout() {
    AudioProcessorValueTreeState::ParameterLayout l;
    for (int i=0;i<NP;++i) l.add(std::make_unique<AudioParameterFloat>(ParameterID{"p"+String(i),1}, names[i], 0.0f, 1.0f, presetValue(0,i)));
    return l;
  }
  Synth() : AudioProcessor(BusesProperties().withOutput("Out", AudioChannelSet::stereo(), true)), state(*this,nullptr,"S",layout()) {
    for (int i=0;i<NP;++i) raw[i]=state.getRawParameterValue("p"+String(i));
  }
  void prepareToPlay(double sr, int block) override {
    rate=sr; maxBlock=jmax(1,block);
    os.initProcessing((size_t)maxBlock); os.reset();
    setLatencySamples(roundToInt(os.getLatencyInSamples()));
    echo.setSize(2,(int)(sr*2)); echo.clear(); wp=0;
    verb.setSampleRate(sr); verb.reset();
    for (auto& v:voices) v={};
    for (int i=0;i<NP;++i) s[i]=*raw[i];
  }
  void releaseResources() override {}
  bool isBusesLayoutSupported(const BusesLayout& l) const override { return l.getMainOutputChannelSet()==AudioChannelSet::stereo(); }
  void processBlock(AudioBuffer<float>& buf, MidiBuffer& midi) override {
    ScopedNoDenormals nd; buf.clear();
    double bpm=145;
    if (auto* h=getPlayHead()) if (auto pos=h->getPosition()) if (auto b=pos->getBpm()) bpm=*b;
    auto it=midi.begin();
    for (int start=0; start<buf.getNumSamples();) {
      while (it!=midi.end() && (*it).samplePosition<=start) { handle((*it).getMessage()); ++it; }
      int n=jmin(32, maxBlock, buf.getNumSamples()-start);
      if (it!=midi.end()) n=jmin(n,(*it).samplePosition-start);
      render(buf,start,n,bpm); start+=n;
    }
    level = buf.getMagnitude(0,buf.getNumSamples());
  }
  void handle(const MidiMessage& m) {
    if (m.isNoteOn()) {
      Voice* v=nullptr;
      for (auto& c:voices) if (!c.on) { v=&c; break; }
      if (!v) { v=&voices[0]; for (auto& c:voices) if (c.age<v->age) v=&c; }
      if (!v->on) { *v={}; for (auto& p:v->ph) p=rng.nextFloat(); v->ph[0]=0; }
      v->on=v->held=true; v->note=m.getNoteNumber(); v->vel=m.getFloatVelocity(); v->stage=0; v->t=0; v->age=++counter;
    } else if (m.isNoteOff()) { for (auto& v:voices) if (v.note==m.getNoteNumber()) { v.held=false; if (!pedal) v.stage=2; } }
    else if (m.isPitchWheel()) bend=(m.getPitchWheelValue()-8192)/8192.0f*2;
    else if (m.isController() && m.getControllerNumber()==1) wheel=m.getControllerValue()/127.0f;
    else if (m.isController() && m.getControllerNumber()==64) { pedal=m.getControllerValue()>63; if (!pedal) for (auto& v:voices) if (!v.held) v.stage=2; }
    else if (m.isAllNotesOff() || m.isAllSoundOff()) for (auto& v:voices) v.on=false;
  }
  void render(AudioBuffer<float>& buf,int start,int n,double bpm) {
    for (int i=0;i<NP;++i) s[i]+=0.15f*(*raw[i]-s[i]);
    auto block=dsp::AudioBlock<float>(buf).getSubBlock((size_t)start,(size_t)n);
    auto up=os.processSamplesUp(block); up.clear();
    float sr=(float)rate*2;
    static const float beats[8]={4,2,1,0.5f,1.0f/3,0.25f,1.0f/6,0.125f};
    float inc=(float)(bpm/60.0)/beats[roundToInt(*raw[18]*7)]/sr;
    int uni=1+roundToInt(s[3]*6);
    float atk=1.0f/(sr*(0.001f+s[12]*s[12]*4));
    float dec=std::exp(-1.0f/(sr*(0.01f+s[13]*s[13]*2)));
    float rel=std::exp(-1.0f/(sr*(0.005f+s[15]*s[15]*1.5f)));
    float pt=0.004f+s[17]*s[17]*0.4f, k=2.0f-1.92f*s[7], gain=1+s[10]*s[10]*14;
    int len=(int)up.getNumSamples();
    for (auto& v:voices) {
      if (!v.on) continue;
      float g=0.1f,g1=0.1f,g2=0.2f,freq=0, lp=lfo, shape=0;
      for (int i=0;i<len;++i) {
        lp=wrap(lp+inc); float wob=std::sin(lp*MathConstants<float>::twoPi);
        if (v.stage==0) { v.env+=atk; if (v.env>=1) { v.env=1; v.stage=1; } }
        else if (v.stage==1) v.env=s[14]+(v.env-s[14])*dec;
        else v.env*=rel;
        if ((i&15)==0) {
          float semi=v.note-69+bend+s[16]*48*std::exp(-v.t/pt);
          freq=jmin(sr*0.2f,440*std::pow(2.0f,semi/12));
          float cut=30*std::pow(2.0f, s[6]*9.2f + s[8]*v.env*5 + wob*s[19]*3 + wheel*2);
          g=std::tan(MathConstants<float>::pi*jlimit(20.0f,sr*0.22f,cut)/sr);
          float vow=0.5f+0.5f*wob*(0.3f+s[19]*0.7f);
          g1=std::tan(MathConstants<float>::pi*(300+500*vow)/sr);
          g2=std::tan(MathConstants<float>::pi*(2300-1400*vow)/sr);
          shape=jlimit(0.0f,1.0f,s[0]+wob*s[20]*0.5f);
        }
        v.t+=1/sr;
        float dt=freq/sr, br=0.5f-(s[1]-0.5f)*0.85f;
        v.mod=wrap(v.mod+dt*2.01f);
        float fm=std::sin(v.mod*MathConstants<float>::twoPi)*s[2]*s[2]*1.5f*(0.3f+v.env);
        float l=0,r=0;
        for (int u=0;u<uni;++u) {
          float off=uni>1 ? (u/(float)(uni-1))*2-1 : 0;
          float d=dt*(1+off*s[4]*0.025f);
          v.ph[u]=wrap(v.ph[u]+d);
          float p=wrap(v.ph[u]+fm);
          float q=p<br ? 0.5f*p/br : 0.5f+0.5f*(p-br)/(1-br);
          float sine=std::sin(q*MathConstants<float>::twoPi);
          float saw=2*q-1-blep(p,d);
          float sq=(q<0.5f?1.0f:-1.0f)+blep(p,d)-blep(wrap(p+1-br),d);
          float o=shape<0.5f ? sine+(saw-sine)*shape*2 : saw+(sq-saw)*(shape*2-1);
          l+=o*(1-off*s[4]*0.7f); r+=o*(1+off*s[4]*0.7f);
        }
        float norm=1/std::sqrt((float)uni), mono=(l+r)*0.5f*norm, side=(l-r)*0.5f*norm;
        v.sub=wrap(v.sub+dt*0.5f);
        float white=rng.nextFloat()*2-1; v.hp+=0.4f*(white-v.hp);
        float x=mono*(1-s[11]) + (white-v.hp)*s[11] + std::sin(v.sub*MathConstants<float>::twoPi)*s[5];
        v.main.tick(std::tanh(x*gain*0.7f),g,k);
        v.f1.tick(v.main.lp,g1,0.15f); v.f2.tick(v.main.lp,g2,0.15f);
        float y=v.main.lp+(( v.f1.bp+v.f2.bp)*0.3f-v.main.lp)*s[9];
        float a=v.env*(0.3f+0.7f*v.vel)*0.3f*jmin(1.0f,v.t*700);
        up.addSample(0,i,(y+side*0.5f*(1-s[9]))*a);
        up.addSample(1,i,(y-side*0.5f*(1-s[9]))*a);
        if (v.stage==2 && v.env<0.0002f) { v.on=false; break; }
      }
    }
    lfo=wrap(lfo+inc*len);
    os.processSamplesDown(block);
    int size=echo.getNumSamples(), d=jlimit(1,size-1,(int)(rate*60.0/bpm*0.75));
    auto* L=buf.getWritePointer(0,start); auto* R=buf.getWritePointer(1,start);
    for (int i=0;i<n;++i) {
      int rp=(wp-d+size)%size;
      float el=echo.getSample(0,rp), er=echo.getSample(1,rp);
      echo.setSample(0,wp,(L[i]+R[i])*0.5f+er*0.45f); echo.setSample(1,wp,el*0.45f);
      L[i]+=el*s[21]*0.6f; R[i]+=er*s[21]*0.6f; wp=(wp+1)%size;
    }
    Reverb::Parameters rp; rp.roomSize=0.5f+s[22]*0.4f; rp.wetLevel=s[22]*0.3f; rp.dryLevel=0.5f; rp.damping=0.4f;
    verb.setParameters(rp); verb.processStereo(L,R,n);
    for (int i=0;i<n;++i) { L[i]=std::tanh(L[i]*s[23]*2.2f)*0.95f; R[i]=std::tanh(R[i]*s[23]*2.2f)*0.95f; }
  }
  void load(int i) {
    current=jlimit(0,NPRE-1,i);
    for (int p=0;p<NP-1;++p) state.getParameter("p"+String(p))->setValueNotifyingHost(presetValue(current,p));
  }
  const String getName() const override { return "Mycelia"; }
  bool acceptsMidi() const override { return true; }
  bool producesMidi() const override { return false; }
  double getTailLengthSeconds() const override { return 4; }
  int getNumPrograms() override { return NPRE; }
  int getCurrentProgram() override { return current; }
  void setCurrentProgram(int i) override { if (i!=current) load(i); }
  const String getProgramName(int i) override { return presetName(i); }
  void changeProgramName(int,const String&) override {}
  bool hasEditor() const override { return true; }
  AudioProcessorEditor* createEditor() override;
  void getStateInformation(MemoryBlock& m) override {
    auto t=state.copyState(); t.setProperty("preset",current,nullptr);
    if (auto x=t.createXml()) copyXmlToBinary(*x,m);
  }
  void setStateInformation(const void* d,int n) override {
    if (auto x=getXmlFromBinary(d,n)) { auto t=ValueTree::fromXml(*x); current=t.getProperty("preset",0); state.replaceState(t); }
  }
private:
  std::atomic<float>* raw[NP]; float s[NP]={}; Voice voices[NV]; Random rng;
  dsp::Oversampling<float> os{2,1,dsp::Oversampling<float>::filterHalfBandPolyphaseIIR,true};
  AudioBuffer<float> echo; Reverb verb; double rate=44100;
  int wp=0, maxBlock=512; uint32 counter=0; float lfo=0, bend=0, wheel=0; bool pedal=false;
};
static const Colour ink(0xff0b0614);
static const Colour accent[4]={Colour(0xffb6ff2e),Colour(0xff19f0d0),Colour(0xffff2e93),Colour(0xffffb02e)};
struct Look : LookAndFeel_V4 {
  Look() {
    setColour(ComboBox::backgroundColourId,Colour(0xff1a0f2b)); setColour(ComboBox::outlineColourId,accent[1]);
    setColour(TextButton::buttonColourId,Colour(0xff1a0f2b)); setColour(PopupMenu::backgroundColourId,ink);
  }
  void drawRotarySlider(Graphics& g,int x,int y,int w,int h,float pos,float a0,float a1,Slider& sl) override {
    auto c=sl.findColour(Slider::rotarySliderFillColourId);
    float cx=x+w*0.5f, cy=y+h*0.5f, R=jmin(w,h)*0.42f, ang=a0+pos*(a1-a0);
    for (int i=0;i<19;++i) {
      float f=i/18.0f, a=a0+f*(a1-a0), d=f<=pos?6.0f:3.0f;
      g.setColour(f<=pos?c:c.withAlpha(0.18f));
      g.fillEllipse(cx+std::sin(a)*R-d/2, cy-std::cos(a)*R-d/2, d, d);
    }
    float r=R*0.68f;
    g.setGradientFill(ColourGradient(c.withAlpha(0.45f),cx,cy-r,ink,cx,cy+r,false));
    g.fillEllipse(cx-r,cy-r,r*2,r*2);
    g.setColour(Colours::white);
    g.drawLine(cx+std::sin(ang)*r*0.3f,cy-std::cos(ang)*r*0.3f,cx+std::sin(ang)*r*0.95f,cy-std::cos(ang)*r*0.95f,3);
  }
};
class Editor : public AudioProcessorEditor, private Timer {
  Synth& p; Look look; Slider k[NP]; std::unique_ptr<AudioProcessorValueTreeState::SliderAttachment> at[NP];
  ComboBox box; TextButton prev{"<"}, next{">"}; float spin=0, glow=0;
public:
  Editor(Synth& s):AudioProcessorEditor(s),p(s) {
    setLookAndFeel(&look);
    for (int i=0;i<NP;++i) {
      k[i].setSliderStyle(Slider::RotaryHorizontalVerticalDrag); k[i].setTextBoxStyle(Slider::NoTextBox,true,0,0);
      k[i].setColour(Slider::rotarySliderFillColourId,accent[i/6]); k[i].setPopupDisplayEnabled(true,false,this);
      addAndMakeVisible(k[i]);
      at[i]=std::make_unique<AudioProcessorValueTreeState::SliderAttachment>(p.state,"p"+String(i),k[i]);
    }
    for (int i=0;i<NPRE;++i) { if (i%32==0) box.addSectionHeading(fam[i/32].name); box.addItem(presetName(i),i+1); }
    box.onChange=[this]{ int i=box.getSelectedId()-1; if (i>=0 && i!=p.current) p.load(i); };
    prev.onClick=[this]{ p.load((p.current+NPRE-1)%NPRE); };
    next.onClick=[this]{ p.load((p.current+1)%NPRE); };
    addAndMakeVisible(box); addAndMakeVisible(prev); addAndMakeVisible(next);
    setSize(1000,620); startTimerHz(30);
  }
  ~Editor() override { setLookAndFeel(nullptr); }
  Rectangle<int> panel(int n) { return { n%2 ? 648 : 12, n/2 ? 342 : 72, 340, 266 }; }
  void resized() override {
    prev.setBounds(300,18,40,34); box.setBounds(348,18,360,34); next.setBounds(716,18,40,34);
    for (int i=0;i<NP;++i) { auto r=panel(i/6); int j=i%6; k[i].setBounds(r.getX()+8+(j%3)*108, r.getY()+36+(j/3)*112, 100, 90); }
  }
  void timerCallback() override {
    spin+=0.02f+glow*0.12f; glow=jmax(p.level.load(),glow*0.85f);
    box.setSelectedId(p.current+1,dontSendNotification); repaint();
  }
  void paint(Graphics& g) override {
    g.setGradientFill(ColourGradient(Colour(0xff25103f),500,330,ink,0,0,true)); g.fillAll();
    g.setColour(accent[0]); g.setFont(30.0f); g.drawText("MYCELIA",20,16,240,38,Justification::left);
    const char* t[4]={"SPORE OSC","MEMBRANE FILTER","PULSE SHAPE","LIFE + SPACE"};
    for (int n=0;n<4;++n) {
      auto r=panel(n).toFloat();
      g.setColour(accent[n].withAlpha(0.07f)); g.fillRoundedRectangle(r,28);
      g.setColour(accent[n].withAlpha(0.6f)); g.drawRoundedRectangle(r,28,1.5f);
      g.setFont(16.0f); g.drawText(t[n],panel(n).removeFromTop(32),Justification::centred);
      g.setColour(Colours::white.withAlpha(0.75f)); g.setFont(12.0f);
      for (int j=0;j<6;++j) { auto b=k[n*6+j].getBounds(); g.drawText(names[n*6+j],b.getX(),b.getBottom(),100,16,Justification::centred); }
    }
    for (int ring=0;ring<4;++ring) {
      Path path; float base=38+ring*31.0f, amp=4+glow*22+(float)k[ring*6].getValue()*14;
      for (int i=0;i<=180;++i) {
        float a=i*MathConstants<float>::twoPi/180;
        float r=base+std::sin(a*(3+ring*2)+spin*(ring%2?-3:3))*amp*(0.4f+(float)k[ring*6+1].getValue());
        float x=500+std::cos(a)*r, y=340+std::sin(a)*r;
        if (i==0) path.startNewSubPath(x,y); else path.lineTo(x,y);
      }
      g.setColour(accent[ring].withAlpha(0.8f)); g.strokePath(path,PathStrokeType(1.5f+glow*3));
    }
  }
};
AudioProcessorEditor* Synth::createEditor() { return new Editor(*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Synth(); }
