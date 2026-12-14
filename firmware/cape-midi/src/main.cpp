// Step 4 of the MIDI firmware: the lapels.
//
// The board scans for a Bluetooth MIDI device (the CME WIDI Master in the
// Kronos MIDI OUT), connects, and turns what is played into light on the
// cape's lapels and collar (see Cape.h). It also prints every message to the serial
// port (the COM socket, 115200 baud) and keeps the latest for the log page.
//
// At home it also joins Wi-Fi, for updates and the log (see Net.h).
//
// It also offers a small Bluetooth service of its own, so a phone can see and
// change the preset, the brightness and whether the lights are on (see Remote.h).
//
// What the lights mean:
//     hem row blinking blue     searching for the WIDI Master (the collar
//                               bottoms blink with it)
//     hem row steady blue       connecting
//     one green sweep upward    connected (up the lapels, then round the collar)
//     ripple from a row         a key was struck: the row is the pitch, the
//                               brightness is how hard it was struck, and the
//                               colour is the note name (see LOOK in Cape.h)
//     low glow on a row         that key is being held, or was released with
//                               the sustain pedal down (deeper pedal, brighter);
//                               not in the Default preset
//     soft wash on both lapels  an organ key is held (Roll With The Changes only; see Cape.h)
//     dot running along a       a low note's ripple ran off the bottom of the
//     string                    lapel; the lower the note, the brighter the dot
//     wavefront crossing the    a high note's ripple ran off the top of the
//     shoulders                 lapel; the higher the note, the brighter
//     collar glowing            notes are sounding: each has its own band of
//                               the collar, in its colour and at its level
//     colours swinging          joystick up (controller 1, vibrato): the
//                               further up, the wider the swing
//     collar dark, then glowing in the Default preset: dark while you play,
//                               one solid colour, random each time, while
//                               held keys are pressed down harder
//                               (aftertouch, Channel Pressure)
//     sparkle everywhere but    in the Default preset: joystick up; more
//     the collar                the further it is pushed
//     shoulders fully lit       in the Default preset: four or more keys
//                               are held down
//     purple drops falling      the Purple Rain preset, which is retired:
//                               it shows rain and nothing else (see Cape.h)
//     everything lit, streaming the Finale preset (see Cape.h)
//     and swirling
//     white bars on the lapels  button two just chose a preset: as many
//                               bars as its number, for a second
//     amber bars on the lapels  button three just set the brightness: as
//                               many bars as the level, for a second
//     everything dark           button one switched the lights off; press
//                               it again and they are back
//     turquoise block breathing the pairing window is open: buttons one and
//     near the top of the lapels three were held together, and for a minute
//                               a phone may pair with the cape (Remote.h)
//     two green bars            a paired phone has just connected
#include <Arduino.h>
#include <NimBLEDevice.h>

#include "BleMidiParser.h"
#include "BuildStamp.h"
#include "Cape.h"
#include "Net.h"
#include "ParserSelfTest.h"
#include "Remote.h"

// The one service and one characteristic that make up Bluetooth MIDI.
const NimBLEUUID MIDI_SERVICE("03B80E5A-EDE8-4B33-A751-6CE34EC4C700");
const NimBLEUUID MIDI_CHARACTERISTIC("7772E5DB-3868-4112-A1A9-F2669D106BF3");

const uint32_t SCAN_TIME_MS = 5000;

volatile LinkState linkState = LinkState::Scanning;

// Bluetooth callbacks run on the Bluetooth task, not in loop(). They do as
// little as possible: set a flag, or put a message on this queue for loop().
QueueHandle_t midiQueue;
const NimBLEAdvertisedDevice* foundDevice = nullptr;
volatile bool connectRequested = false;
volatile bool searchPaused = false;    // see forgetPhones
volatile uint32_t clockTicks = 0;      // MIDI clock, 24 per quarter note
volatile uint32_t droppedMessages = 0; // queue was full
volatile uint32_t sysexMessages = 0;   // System Exclusive: counted, never queued (see onMidiMessage)

BleMidiParser parser;

// ---------------------------------------------------------------- MIDI in

// Called by the parser for each message in a packet (on the Bluetooth task).
void onMidiMessage(const MidiMessage& message, void*) {
  if (message.status == 0xF8) {  // clock: far too frequent to queue, just count
    clockTicks = clockTicks + 1;
    return;
  }
  if (message.status == 0xFE) return;  // active sensing: a keep-alive, nothing to show
  if (message.status == 0xF0) {
    // System Exclusive: the cape has no use for it, and a keyboard can send
    // it in bursts (the Kronos does while its settings are being changed).
    // Queued, a burst could fill the queue and push out a key's release, and
    // a line each filled the log. So it is only counted (reportSysex).
    sysexMessages = sysexMessages + 1;
    return;
  }
  if (xQueueSend(midiQueue, &message, 0) != pdTRUE) {
    droppedMessages = droppedMessages + 1;
  }
}

// Called by the Bluetooth stack for each notification from the WIDI Master.
void onMidiPacket(NimBLERemoteCharacteristic*, uint8_t* data, size_t length, bool) {
  const uint8_t problems = parser.parse(data, length, onMidiMessage, nullptr);
  if (problems > 0) {
    say("  ? packet problem: %s. Bytes:", parser.lastProblem());
    for (size_t i = 0; i < length; i++) say(" %02X", data[i]);
    say("\n");
  }
}

// ---------------------------------------------------------------- Bluetooth

void startScan() {
  linkState = LinkState::Scanning;
  NimBLEDevice::getScan()->start(SCAN_TIME_MS, false, true);
}

class ScanCallbacks : public NimBLEScanCallbacks {
  void onResult(const NimBLEAdvertisedDevice* device) override {
    if (!device->isAdvertisingService(MIDI_SERVICE)) return;
    say("Found a Bluetooth MIDI device: \"%s\"  address %s  signal %d dBm\n",
                  device->getName().c_str(), device->getAddress().toString().c_str(), device->getRSSI());
    NimBLEDevice::getScan()->stop();
    foundDevice = device;
    connectRequested = true;
  }

  void onScanEnd(const NimBLEScanResults&, int) override {
    // Nothing found this round (or the scan was stopped to connect).
    if (linkState == LinkState::Scanning && !connectRequested && !searchPaused) startScan();
  }
} scanCallbacks;

class ClientCallbacks : public NimBLEClientCallbacks {
  void onDisconnect(NimBLEClient*, int reason) override {
    say("Disconnected (reason %d). Scanning again.\n", reason);
    parser.reset();
    startScan();
  }
} clientCallbacks;

// Connects to foundDevice and subscribes to its MIDI. Runs in loop().
bool connectToMidiDevice() {
  NimBLEClient* client = NimBLEDevice::getDisconnectedClient();
  if (client == nullptr) client = NimBLEDevice::createClient();
  if (client == nullptr) {
    say("Could not create a Bluetooth client.\n");
    return false;
  }
  client->setClientCallbacks(&clientCallbacks, false);
  // Connection interval 15 ms (12 x 1.25 ms): the short interval Bluetooth MIDI
  // asks for, so a note arrives quickly. Supervision timeout 1.5 s.
  client->setConnectionParams(12, 12, 0, 150);
  client->setConnectTimeout(5000);

  if (!client->connect(foundDevice)) {
    say("Connect failed.\n");
    return false;
  }

  NimBLERemoteService* service = client->getService(MIDI_SERVICE);
  NimBLERemoteCharacteristic* midi = service ? service->getCharacteristic(MIDI_CHARACTERISTIC) : nullptr;
  if (midi == nullptr) {
    say("Connected, but the MIDI service or characteristic is missing.\n");
    client->disconnect();
    return false;
  }

  // Bluetooth MIDI asks the listener to read the characteristic once first.
  if (midi->canRead()) midi->readValue();

  if (!midi->canNotify() || !midi->subscribe(true, onMidiPacket)) {
    say("Connected, but could not subscribe to MIDI notifications.\n");
    client->disconnect();
    return false;
  }

  say("Connected and listening. Connection interval %.2f ms.\n", client->getConnInfo().getConnInterval() * 1.25);
  return true;
}

// ---------------------------------------------------------------- printing

const char* const PITCH_CLASSES[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};

// Same convention as the Android monitor: note 60 is C4.
void noteName(uint8_t note, char* out, size_t size) {
  snprintf(out, size, "%s%d", PITCH_CLASSES[note % 12], note / 12 - 1);
}

const char* controllerName(uint8_t controller) {
  switch (controller) {
    case 1: return " (mod, joystick up)";
    case 7: return " (volume)";
    case 16: return " (ribbon)";
    case 64: return " (sustain pedal)";
    case 67: return " (soft pedal: the foot switch for the lights)";
    case 120: return " (All Sound Off)";
    case 123: return " (All Notes Off)";
    default: return "";
  }
}

void printMessage(const MidiMessage& m) {
  char name[6];
  switch (m.type()) {
    case 0x90:
      if (m.data2 > 0) {
        noteName(m.data1, name, sizeof(name));
        say("Note On   %-4s (%3u)  velocity %3u  ch %u\n", name, m.data1, m.data2, m.channel() + 1);
        break;
      }
      // Note On with velocity 0 means Note Off.
      [[fallthrough]];
    case 0x80:
      noteName(m.data1, name, sizeof(name));
      say("Note Off  %-4s (%3u)\n", name, m.data1);
      break;
    case 0xA0:
      say("Key pressure   note %u  value %u\n", m.data1, m.data2);
      break;
    case 0xB0:
      say("Control %3u%s  value %3u\n", m.data1, controllerName(m.data1), m.data2);
      break;
    case 0xC0:
      say("Program change %u\n", m.data1);
      break;
    case 0xD0:
      say("Channel pressure %u\n", m.data1);
      break;
    case 0xE0:
      // 14 bits, least significant first, centred on zero.
      say("Pitch bend %+d\n", ((m.data2 << 7) | m.data1) - 8192);
      break;
    case 0xF0:
      say("System Exclusive (contents skipped)\n");
      break;
    case 0xFA:
      say("Start\n");
      break;
    case 0xFB:
      say("Continue\n");
      break;
    case 0xFC:
      say("Stop\n");
      break;
    default:
      say("Other message: status %02X  data %u %u\n", m.status, m.data1, m.data2);
      break;
  }
}

// The Kronos sends MIDI clock all the time, 24 ticks per quarter note.
// Count ticks over a few seconds and print the tempo when it changes.
// Bluetooth delivers ticks in small bursts, so a reading wobbles by a beat or
// so; only a change of 3 BPM or more is reported.
void reportTempo() {
  static uint32_t windowStart = 0;
  static uint32_t ticksAtStart = 0;
  static int lastBpm = -1;
  static bool firstWindow = true;
  const uint32_t WINDOW_MS = 8000;

  const uint32_t now = millis();
  const uint32_t ticks = clockTicks;

  // While not connected, keep restarting the window, so the first reading
  // after connecting covers a full window and not part of one.
  if (linkState != LinkState::Connected) {
    windowStart = now;
    ticksAtStart = ticks;
    lastBpm = -1;
    firstWindow = true;
    return;
  }
  if (now - windowStart < WINDOW_MS) return;

  const uint32_t counted = ticks - ticksAtStart;
  const int bpm = (int)((counted * 60000.0f) / (24.0f * (now - windowStart)) + 0.5f);
  windowStart = now;
  ticksAtStart = ticks;

  // The clock takes a moment to start flowing after connecting, so the first
  // window reads low. Skip it.
  if (firstWindow) {
    firstWindow = false;
    return;
  }
  if (abs(bpm - lastBpm) >= 3) {
    if (bpm == 0) say("No MIDI clock arriving.\n");
    else say("MIDI clock: about %d BPM\n", bpm);
    lastBpm = bpm;
  }
}

// ---------------------------------------------------------------- main

uint32_t midiDroppedCount() { return droppedMessages; }

// Says how many System Exclusive messages came, at most once every two
// seconds, so that a burst is one line of the log and not hundreds.
void reportSysex() {
  static uint32_t reported = 0;
  static uint32_t lastSaidMs = 0;
  const uint32_t count = sysexMessages;
  const uint32_t now = millis();
  if (count == reported || now - lastSaidMs < 2000) return;
  say("System Exclusive: %lu messages (contents skipped)\n", (unsigned long)(count - reported));
  reported = count;
  lastSaidMs = now;
}

const char* linkStatusText() {
  switch (linkState) {
    case LinkState::Scanning: return "searching for the WIDI Master";
    case LinkState::Connecting: return "connecting";
    default: return "connected, listening to the Kronos";
  }
}

// ---- the buttons
//
// Three momentary buttons are wired to GPIO 9, 10 and 11. Each connects its
// pin to ground while pressed; the chip's own pull-up holds the pin high
// otherwise.
//     button one    a short press switches every light off, or back on
//     button two    a press chooses the next preset
//     button three  a short press makes the cape one level brighter (never
//                   above the ceiling); holding it dims the cape, one level
//                   every BUTTON_HOLD_MS for as long as it is held
//     one and three held together for PAIRING_HOLD_MS: the cape will pair
//                   with a phone for the next minute (see Remote.h). Press
//                   one first, or both at once; three on its own starts to
//                   dim after BUTTON_HOLD_MS.
//     one and three kept held for FORGET_HOLD_MS in all: the cape forgets
//                   every paired phone (see Remote.h). Letting either button
//                   go, even for a moment, ends the hold.
// While the lights are off, buttons two and three do nothing: there would be
// nothing to show what they had done.
//
// Buttons one and three each do two things, so neither can act the moment it
// goes down: a short press acts when the button comes up again.
const uint8_t LIGHTS_BUTTON_PIN = 9;
const uint8_t PRESET_BUTTON_PIN = 10;
const uint8_t BRIGHTNESS_BUTTON_PIN = 11;
const uint32_t BUTTON_SETTLE_MS = 40;  // a contact bounces for a few ms as it closes; wait that out
const uint32_t BUTTON_HOLD_MS = 600;   // button three: held this long it dims, and again every this long
const uint32_t PAIRING_HOLD_MS = 3000; // buttons one and three: held together this long, the pairing window opens
const uint32_t FORGET_HOLD_MS = 10000; // and kept held this long in all, the cape forgets its paired phones

struct Button {
  uint8_t pin;
  bool seen;           // false until the pin has been read once
  bool down;
  uint32_t changedMs;  // when `down` last changed
};
Button lightsButton = {LIGHTS_BUTTON_PIN, false, false, 0};
Button presetButton = {PRESET_BUTTON_PIN, false, false, 0};
Button brightnessButton = {BRIGHTNESS_BUTTON_PIN, false, false, 0};

enum class ButtonChange { None, Pressed, Released };

ButtonChange readButton(Button& button, uint32_t now) {
  const bool down = digitalRead(button.pin) == LOW;
  if (!button.seen) {
    // The first look. A button that is already down when the cape starts
    // (jammed, as button one was on 29 Nov) is not a press.
    button.seen = true;
    button.down = down;
    button.changedMs = now;
    return ButtonChange::None;
  }
  if (down == button.down || now - button.changedMs < BUTTON_SETTLE_MS) return ButtonChange::None;
  button.down = down;
  button.changedMs = now;
  return down ? ButtonChange::Pressed : ButtonChange::Released;
}

void sayBrightness() {
  say("Button three: brightness level %u of %u (%u of 255)\n", capeBrightnessLevel(), capeBrightnessLevelCount(),
      capeBrightness());
}

// Makes the cape forget its paired phones. The library will not do that
// while the cape is searching for the keyboard, so a search is stopped for
// the moment it takes and started again afterwards.
void forgetPhones() {
  searchPaused = true;
  NimBLEDevice::getScan()->stop();
  remoteForgetPhones();
  searchPaused = false;
  if (linkState == LinkState::Scanning && !connectRequested) startScan();
}

void readButtons() {
  const uint32_t now = millis();
  const ButtonChange one = readButton(lightsButton, now);
  const ButtonChange two = readButton(presetButton, now);
  const ButtonChange three = readButton(brightnessButton, now);

  // "Fresh": the button was seen going down and that press has not been used
  // for anything yet.
  static bool oneFresh = false;
  static bool threeFresh = false;
  static bool dimmed = false;        // this press of three has been held long enough to dim
  static uint32_t stepMs = 0;        // when three went down, or last dimmed
  static bool together = false;      // one and three have been down at the same time during these presses
  static uint32_t togetherMs = 0;    // since when
  static bool unbroken = false;      // and neither has been let go since
  static bool openedPairing = false; // this hold has opened the pairing window
  static bool forgot = false;        // this hold has made the cape forget its phones

  if (one == ButtonChange::Pressed) oneFresh = true;
  if (three == ButtonChange::Pressed) {
    threeFresh = true;
    dimmed = false;
    stepMs = now;
  }

  // One and three together. From the moment both are down, neither press
  // does its ordinary job, also if they are let go too early.
  if (oneFresh && threeFresh && lightsButton.down && brightnessButton.down && !together) {
    together = true;
    togetherMs = now;
    unbroken = true;
    openedPairing = false;
    forgot = false;
  }
  if (together && unbroken) {
    if (!lightsButton.down || !brightnessButton.down) {
      unbroken = false;
    } else if (!openedPairing && now - togetherMs >= PAIRING_HOLD_MS) {
      openedPairing = true;
      say("Buttons one and three held together.\n");
      remoteOpenPairing();
    } else if (!forgot && now - togetherMs >= FORGET_HOLD_MS) {
      forgot = true;
      say("Buttons one and three held together for %lu s.\n", (unsigned long)(FORGET_HOLD_MS / 1000));
      forgetPhones();
    }
  }

  // Button one alone: lights off or on, when it comes up.
  if (one == ButtonChange::Released) {
    if (oneFresh && !together) {
      capeLightsToggle();
      say("Button one: lights %s\n", capeLightsOn() ? "on" : "off");
    }
    oneFresh = false;
  }

  // Button two: the next preset, the moment it goes down.
  if (two == ButtonChange::Pressed) {
    if (capeLightsOn()) {
      capeNextPreset();
      say("Button two: preset %u of %u, %s\n", capePresetNumber(), capePresetCount(), capePresetName());
    } else {
      say("Button two: nothing done, the lights are off\n");
    }
  }

  // Button three alone: brighter when it comes up after a short press,
  // dimmer step by step while it is held.
  if (three == ButtonChange::Released) {
    if (threeFresh && !together && !dimmed) {
      if (capeLightsOn()) {
        capeBrighter();
        sayBrightness();
      } else {
        say("Button three: nothing done, the lights are off\n");
      }
    }
    threeFresh = false;
  } else if (threeFresh && !together && capeLightsOn() && now - stepMs >= BUTTON_HOLD_MS) {
    dimmed = true;
    stepMs = now;
    capeDimmer();
    sayBrightness();
  }

  if (!lightsButton.down && !brightnessButton.down) together = false;
}

// ---- the foot switch for the lights
//
// A foot switch plugged into the keyboard and set there to send the soft
// pedal (controller 67) does what button one does: each press switches every
// light off, or back on. MIDI's rule for a switch is that 64 and above mean
// down and anything below means up, and the cape acts when the value goes
// from up to down. A switch that rests at 127 and sends 0 while it is pressed
// is the wrong way round for the keyboard (its setting for the switch's
// polarity); the cape would then act when the foot comes up.
const uint8_t LIGHTS_SWITCH_CONTROLLER = 67;

void lightsSwitch(uint8_t value) {
  static bool wasDown = false;
  const bool down = value >= 64;
  if (down && !wasDown) {
    capeLightsToggle();
    say("Foot switch: lights %s\n", capeLightsOn() ? "on" : "off");
  }
  wasDown = down;
}

void setup() {
  // Room for a burst of lines, so say() seldom has to skip one (see Net.cpp).
  Serial.setTxBufferSize(2048);
  Serial.begin(115200);
  delay(300);
  say("\n");
  say("Synth Mage cape, MIDI firmware. Built %s\n", BUILD_STAMP);

  capeBegin();
  pinMode(LIGHTS_BUTTON_PIN, INPUT_PULLUP);
  pinMode(PRESET_BUTTON_PIN, INPUT_PULLUP);
  pinMode(BRIGHTNESS_BUTTON_PIN, INPUT_PULLUP);
  say("Preset %u of %u: %s\n", capePresetNumber(), capePresetCount(), capePresetName());
  runParserSelfTest();
  netBegin();

  midiQueue = xQueueCreate(64, sizeof(MidiMessage));

  NimBLEDevice::init("Synth Mage Cape");
  remoteBegin();  // the cape's own service, for a phone (see Remote.h)
  NimBLEScan* scan = NimBLEDevice::getScan();
  scan->setScanCallbacks(&scanCallbacks, false);
  scan->setInterval(100);
  scan->setWindow(100);
  scan->setActiveScan(true);

  say("Scanning for a Bluetooth MIDI device...\n");
  startScan();
}

void loop() {
  if (connectRequested) {
    connectRequested = false;
    linkState = LinkState::Connecting;
    capeShow(linkState);
    if (connectToMidiDevice()) {
      linkState = LinkState::Connected;
    } else {
      startScan();
    }
  }

  MidiMessage message;
  while (xQueueReceive(midiQueue, &message, 0) == pdTRUE) {
    // Light first, so printing never delays it.
    if (message.type() == 0x90 && message.data2 > 0) {
      capeNoteOn(message.data1, message.data2);
    } else if (message.type() == 0x80 || message.type() == 0x90) {  // Note Off, or Note On with velocity 0
      capeNoteOff(message.data1);
    } else if (message.type() == 0xB0 && message.data1 == 64) {  // sustain pedal
      capePedal(message.data2);
    } else if (message.type() == 0xB0 && message.data1 == LIGHTS_SWITCH_CONTROLLER) {
      lightsSwitch(message.data2);
    } else if (message.type() == 0xB0 && message.data1 == 120) {  // All Sound Off: forget everything
      capeAllNotesOff();
    } else if (message.type() == 0xB0 && message.data1 >= 123) {
      // All Notes Off (123), and the four mode messages after it, which mean
      // the same for held keys. A keyboard's panic sends it, and some send it
      // when they change mode. Keys the pedal is holding stay.
      const uint8_t released = capeReleaseAllKeys();
      if (released > 0) say("All Notes Off: the cape let go of %u keys\n", released);
    } else if (message.type() == 0xB0 && message.data1 == 1) {  // mod wheel: joystick up, vibrato
      capeModulation(message.data2);
    } else if (message.type() == 0xD0) {  // channel pressure: aftertouch
      capeChannelPressure(message.data1);
    } else if (message.type() == 0xE0) {  // pitch bend: 14 bits, centred on 8192
      capeBend(((message.data2 << 7) | message.data1) - 8192);
    }
    printMessage(message);
  }
  // A dropped connection can swallow Note Offs; do not leave keys stuck down.
  // (Not in the Demo preset: the keys held there are the demo's own, and it
  // runs with no keyboard connected.)
  if (linkState != LinkState::Connected && !capeDemoRunning()) capeAllNotesOff();

  static uint32_t reportedDrops = 0;
  if (droppedMessages != reportedDrops) {
    reportedDrops = droppedMessages;
    say("  ! %lu messages dropped so far (queue full)\n", (unsigned long)reportedDrops);
  }

  reportTempo();
  reportSysex();
  readButtons();
  remoteLoop(linkState);
  capeShow(linkState);
  netLoop();
  delay(1);
}
