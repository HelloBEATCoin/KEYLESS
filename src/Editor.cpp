#include "Processor.hpp"
using namespace juce;
namespace {
const Colour ink{0xff101417}, panel{0xff191f23}, rail{0xff303a40},
    mint{0xff71efc3}, white{0xfff0f4f5}, dim{0xffa1b0ba}, amber{0xffffb876};
Font font(float size, bool bold = false) {
  return Font(FontOptions(size, bold ? Font::bold : Font::plain));
}
struct Skin final : LookAndFeel_V4 {
  Skin() {
    setColour(ComboBox::backgroundColourId, rail);
    setColour(ComboBox::textColourId, white);
    setColour(ComboBox::outlineColourId, rail);
    setColour(ComboBox::arrowColourId, mint);
    setColour(Slider::thumbColourId, mint);
    setColour(Slider::trackColourId, mint);
    setColour(Slider::backgroundColourId, rail);
    setColour(PopupMenu::backgroundColourId, panel);
    setColour(PopupMenu::highlightedBackgroundColourId, rail);
  }
  void drawButtonBackground(Graphics &g, Button &b, const Colour &, bool over,
                            bool down) override {
    auto bg =
        b.getToggleState() ? (b.getName() == "Bypass" ? amber : mint) : rail;
    if(!b.isEnabled())bg=rail.darker(.42f);
    g.setColour(down ? bg.darker(.12f) : over ? bg.brighter(.09f) : bg);
    g.fillRoundedRectangle(b.getLocalBounds().toFloat(), 7.f);
  }
  void drawButtonText(Graphics &g, TextButton &b, bool, bool) override {
    g.setFont(font(15, true));
    g.setColour(!b.isEnabled()?dim.darker(.28f):b.getToggleState()?ink:white);
    g.drawText(b.getButtonText(), b.getLocalBounds(), Justification::centred);
  }
  void drawRotarySlider(Graphics &g, int x, int y, int w, int h, float v,
                        float a, float b, Slider &s) override {
    auto cx = x + w * .5f, cy = y + h * .5f, r = std::min(w, h) * .5f - 12;
    auto arc = [&](float end, Colour c) {
      Path p;
      p.addCentredArc(cx, cy, r, r, 0, a, end, true);
      g.setColour(c);
      g.strokePath(p, PathStrokeType(10, PathStrokeType::curved,
                                     PathStrokeType::rounded));
    };
    arc(b, rail);
    arc(a + v * (b - a), mint);
    g.setColour(ink);
    g.fillEllipse(cx - r + 13, cy - r + 13, 2 * r - 26, 2 * r - 26);
    g.setColour(white);
    g.setFont(font(40, true));
    g.drawText(String(int(s.getValue())) + "%", x, y + h / 2 - 28, w, 46,
               Justification::centred);
    g.setColour(dim);
    g.setFont(font(13, true));
    g.drawText("REDUCTION", x, y + h / 2 + 16, w, 19, Justification::centred);
  }
};
class Editor final : public AudioProcessorEditor, private Timer {
  Keyless &p;
  Skin skin;
  TextButton ultra{"Ultra Low"}, balanced{"Balanced"}, low{"Classic"}, high{"Quality"}, bypass{"Bypass"},
      delta{"Listen removed"}, test{"Test hit"};
  TextButton link{"Connect"}, calibrate{"Calibrate"};
  TextButton train{"Learn"},enable{"Use profile"},forget{"Forget"};
  ComboBox source;
  Slider amount, threshold;
  using S = Keyless::Params::SliderAttachment;
  using B = Keyless::Params::ButtonAttachment;
  std::unique_ptr<S> a, t;
  std::unique_ptr<B> b, d;
  std::unique_ptr<Keyless::Params::ComboBoxAttachment> c;
  int prev = 0, flash = 0;
  void select(float v, float path=0) {
    auto *param = p.state.getParameter("mode");
    if(path==0){
    param->beginChangeGesture();
    param->setValueNotifyingHost(v);
    param->endChangeGesture();
    }
    auto *speed = p.state.getParameter("speed");
    speed->beginChangeGesture();
    speed->setValueNotifyingHost(path);
    speed->endChangeGesture();
    refresh();
  }
  void refresh() {
    bool q = p.state.getRawParameterValue("mode")->load() > .5;
    const int path=int(p.state.getRawParameterValue("speed")->load());
    ultra.setToggleState(path==1,dontSendNotification);
    balanced.setToggleState(path==2,dontSendNotification);
    low.setToggleState(path==0&&!q, dontSendNotification);
    high.setToggleState(path==0&&q, dontSendNotification);
    auto& l=p.learner;
    const bool processing=p.supported && p.reported.load()>0;
    test.setEnabled(processing);

    train.setButtonText(l.running()?"Cancel":l.has?"Relearn":"Learn");
    train.setEnabled(processing&&p.sync.result!=timing::Sync::Listening);
    train.setToggleState(l.running(),dontSendNotification);
    enable.setEnabled(l.has&&!l.running());forget.setEnabled(l.has&&!l.running());
    enable.setToggleState(l.enabled,dontSendNotification);
    enable.setButtonText(l.enabled?"Profile on":"Profile off");
    bool connected=p.keys.status.load()==timing::Monitor::Ready;
    delta.setEnabled(processing&&!connected);
    delta.setButtonText(connected?"Monitor locked": "Listen removed");
    link.setButtonText(connected?"Disconnect":"Connect");
    link.setToggleState(connected,dontSendNotification);
    calibrate.setEnabled(!l.running()&&connected&&processing&&p.sync.result!=timing::Sync::Listening);
    source.setVisible(!connected);
    threshold.setEnabled(!connected&&source.getSelectedId()==1);
    if (prev != p.events.load()) {
      flash = 5;
      prev = p.events.load();
    } else if (flash)
      --flash;
    if(!processing)flash=0;
    repaint();
  }
  void timerCallback() override { refresh(); }

public:
  explicit Editor(Keyless &processor)
      : AudioProcessorEditor(processor), p(processor) {
    setLookAndFeel(&skin);
    for (auto *btn : {&ultra, &balanced, &low, &high, &bypass, &test, &delta})
      addAndMakeVisible(*btn);
    for (auto *s : {&amount, &threshold}) {
      addAndMakeVisible(*s);
      s->setTextBoxStyle(Slider::NoTextBox, false, 0, 0);
    }
    amount.setName("Reduction");
    threshold.setName("Threshold");
    source.setName("Trigger");
    amount.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
    amount.setRotaryParameters(3.86f, 8.706f, true);
    threshold.setSliderStyle(Slider::LinearHorizontal);
    addAndMakeVisible(source);
    source.addItemList({"Auto", "Manual", "Always"}, 1);
    ultra.onClick=[this]{select(0,.5f);};
    balanced.onClick=[this]{select(0,1);};
    low.onClick = [this] { select(0); };
    high.onClick = [this] { select(1); };
    bypass.setClickingTogglesState(true);
    delta.setClickingTogglesState(true);
    test.onClick = [this] { p.fire = true; };
    a = std::make_unique<S>(p.state, "amount", amount);
    t = std::make_unique<S>(p.state, "threshold", threshold);
    b = std::make_unique<B>(p.state, "bypass", bypass);
    d = std::make_unique<B>(p.state, "delta", delta);
    c = std::make_unique<Keyless::Params::ComboBoxAttachment>(p.state, "source",
                                                              source);
    addAndMakeVisible(link);addAndMakeVisible(calibrate);
    link.onClick=[this]{
      if(p.keys.status==timing::Monitor::Ready){p.keys.disconnect();p.relink=true;}
      else{
        auto *monitor=p.state.getParameter("delta");
        monitor->beginChangeGesture();
        monitor->setValueNotifyingHost(0);
        monitor->endChangeGesture();
        p.relink=true;p.keys.connect();
      }
      refresh();
    };
    calibrate.onClick=[this]{p.sync.request=true;};
    for(auto* button:{&train,&enable,&forget})addAndMakeVisible(*button);
    train.onClick=[this]{p.learner.command=p.learner.running()?learn::Learner::Cancel:learn::Learner::Start;};
    enable.onClick=[this]{p.learner.command=learn::Learner::Toggle;};
    forget.onClick=[this]{p.learner.command=learn::Learner::Forget;};
    setSize(688, 646);
    refresh();
    startTimerHz(25);
  }
  ~Editor() override {
    if(p.learner.running()||p.learner.command==learn::Learner::Start)p.learner.command=learn::Learner::Cancel;
    stopTimer();p.keys.disconnect();p.relink=true;
    setLookAndFeel(nullptr);
  }
  void resized() override {
    train.setBounds(350,509,92,36);
    enable.setBounds(452,509,104,36);
    forget.setBounds(566,509,78,36);
    link.setBounds(416,410,110,36);
    calibrate.setBounds(536,410,106,36);
    ultra.setBounds(185,21,90,34);
    balanced.setBounds(280,21,93,34);
    low.setBounds(378,21,81,34);
    high.setBounds(464,21,82,34);
    bypass.setBounds(563, 21, 101, 34);
    amount.setBounds(53, 94, 202, 202);
    delta.setBounds(57, 292, 194, 36);
    source.setBounds(405, 268, 116, 34);
    test.setBounds(535, 268, 107, 34);
    threshold.setBounds(400, 320, 162, 28);
  }
  void paint(Graphics &g) override {
    g.fillAll(ink);
    auto label = [&](String txt, int x, int y, int w, float sz, Colour col,
                     bool strong = false,
                     int just = Justification::centredLeft) {
      g.setFont(font(sz, strong));
      g.setColour(col);
      g.drawText(txt, x, y, w, 24, just);
    };
    int heights[] = {12, 24, 33, 18, 10};
    g.setColour(mint);
    for (int j = 0; j < 5; j++)
      g.fillRoundedRectangle(25.f + j * 7, 38.f - heights[j] / 2.f, 4.f,
                             float(heights[j]), 2);
    label("KEYLESS", 72, 14, 108, 23, white, true);
    label("v" JucePlugin_VersionString, 73, 36, 107, 14, mint, true);
    g.setColour(panel);
    g.fillRoundedRectangle(24, 77, 260, 294, 14);
    g.fillRoundedRectangle(300, 77, 364, 294, 14);
    label("0", 78, 260, 26, 14, dim);
    label("100", 205, 260, 41, 14, dim);
    label("SIGNAL", 322, 94, 100, 14, dim, true);
    label("dBFS", 573, 94, 69, 14, dim, false, Justification::centredRight);
    for (int row = 0; row < 3; row++) {
      const int y = 130 + row * 35;
      float db = Decibels::gainToDecibels(p.meters[row].load(), -60.f);
      label(StringArray{"Input", "Output", "Removed"}[row], 322, y, 88, 15,
            white);
      for (int j = 0; j < 32; j++) {
        g.setColour(j < (db + 60) * 32 / 60 ? (j > 29     ? amber
                                               : row == 2 ? Colour(0xffb3a5ff)
                                                          : mint)
                                            : rail);
        g.fillRoundedRectangle(407.f + j * 5.7f, float(y + 6), 4.f, 12.f, 1.f);
      }
      label(db <= -60 ? String("-inf") : String(db, 1), 590, y, 52, 14, dim,
            false, Justification::centredRight);
    }
    g.setColour(rail);
    g.fillRect(322, 245, 320, 1);
    label("Trigger", 322, 273, 74, 15, white);
    label("Threshold", 322, 322, 80, 15, dim);
    label(threshold.isEnabled() ? String(int(threshold.getValue())) + " dB"
                                : "Off",
          563, 322, 79, 15, dim, true, Justification::centredRight);
    using namespace timing;
    int status=p.keys.status.load();
    bool connected=status==Monitor::Ready;
    if(connected)label("Keyboard",405,273,114,15,mint,true);
    g.setColour(panel);g.fillRoundedRectangle(24,387,640,84,14);
    label("KEYBOARD SYNC",46,402,151,14,white,true);
    String badge=connected?"CONNECTED":status==Monitor::Starting?"STARTING":"OFF";
    label(badge,201,402,170,14,connected?mint:dim,true);
    String msg="System-wide timing only. No key content.";
    if(status==Monitor::Unavailable)msg="Requires macOS or Windows";
    if(status==Monitor::Conflict)msg="Keyboard already registered by another client";
    if(status==Monitor::Failed)msg="Cannot connect. Check input permissions.";
    if(connected){
      int state=p.sync.result.load();
      msg="Key + sound required. Calibrate in quiet.";
      if(state==Sync::Listening)msg="Tap slowly and separately   "+String(p.sync.progress.load())+" / 9";
      if(state==Sync::Locked)msg="Synced   "+String(p.sync.offsetSamples.load()/48.,2)+" ms   /   Timing only";
      if(state==Sync::Timeout||state==Sync::Unstable)msg="Retry calibration in a quiet room.";
    }
    label(msg,46,431,357,15,dim);
    auto& l=p.learner;
    g.setColour(panel);g.fillRoundedRectangle(24,487,640,84,14);
    label("GRU SEPARATION",46,501,174,14,white,true);
    label(l.running()?String(l.progress.load()/48000.f,1)+" / 25 s":l.has?String(l.levels.load())+(l.levels.load()==1?" LEVEL":" LEVELS"):"25 SEC",216,501,124,14,mint,true);
    String note=l.running()?"Soft, normal, hard. No speech.":l.status==learn::Learner::Retry?"Too few clean hits. Retry.":l.has?"Personal profile. Memory only.":"Learn soft, normal and hard taps.";
    label(note,46,529,302,15,dim);
    if(l.running()){
      g.setColour(rail);g.fillRoundedRectangle(46,555,592,4,2);
      g.setColour(mint);g.fillRoundedRectangle(46,555,592.f*l.progress.load()/learn::Learner::duration,4,2);
    }
    g.setColour(flash ? mint : rail);
    g.fillEllipse(26, 606, 9, 9);
    label(flash ? "Event detected" : "Event monitor", 45, 599, 161, 15, dim);
    const int n = p.reported.load();
    label(!p.supported ? "48 kHz required  /  Dry pass"
                       : n==0 ? "DIRECT    /    0 samples    /    0.00 ms"
                       : String("48 kHz    /    ") + String(n) +
                             " samples    /    " + String(n / 48., 2) + " ms",
          220, 599, 442, 15, p.supported ? mint : amber, true,
          Justification::centredRight);
  }
};
} // namespace
AudioProcessorEditor *Keyless::createEditor() { return new Editor(*this); }
