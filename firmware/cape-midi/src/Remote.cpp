#include "Remote.h"

#include <Arduino.h>
#include <NimBLEDevice.h>
#include <atomic>

#include "BuildStamp.h"
#include "Net.h"

namespace {

// One identifier for the service and one for each value. Made up at random
// (3 Dec 2026); only the fourth digit pair from the left differs.
const NimBLEUUID REMOTE_SERVICE("6d930000-2d0d-411a-b9f1-bced82b582b5");
const NimBLEUUID PRESET_VALUE("6d930001-2d0d-411a-b9f1-bced82b582b5");
const NimBLEUUID PRESET_NAMES_VALUE("6d930002-2d0d-411a-b9f1-bced82b582b5");
const NimBLEUUID BRIGHTNESS_VALUE("6d930003-2d0d-411a-b9f1-bced82b582b5");
const NimBLEUUID LIGHTS_VALUE("6d930004-2d0d-411a-b9f1-bced82b582b5");
const NimBLEUUID STATUS_VALUE("6d930005-2d0d-411a-b9f1-bced82b582b5");

const char* const ANNOUNCED_NAME = "Synth Mage Cape";
const uint8_t LIST_VERSION = 1;  // raise it when the list of values in Remote.h changes

// How often the cape announces itself, in steps of 0.625 ms: every 250 to
// 300 ms. A phone finds it within a second or two, and the radio keeps most
// of its time for the keyboard.
const uint16_t ANNOUNCE_MIN = 400;
const uint16_t ANNOUNCE_MAX = 480;

NimBLECharacteristic* presetValue = nullptr;
NimBLECharacteristic* presetNamesValue = nullptr;
NimBLECharacteristic* brightnessValue = nullptr;
NimBLECharacteristic* lightsValue = nullptr;
NimBLECharacteristic* statusValue = nullptr;

// A phone's write arrives on the Bluetooth task, not in loop(). The cape's
// lights belong to loop(), so the write only leaves a note here, and
// remoteLoop() acts on it.
const int NOTHING = -1;
std::atomic<int> askedPreset{NOTHING};
std::atomic<int> askedLevel{NOTHING};
std::atomic<int> askedLights{NOTHING};
std::atomic<int> phones{0};

class NoteTheWrite : public NimBLECharacteristicCallbacks {
 public:
  explicit NoteTheWrite(std::atomic<int>& asked) : asked_(asked) {}

  void onWrite(NimBLECharacteristic* characteristic, NimBLEConnInfo&) override {
    const NimBLEAttValue written = characteristic->getValue();
    // An empty write asks for nothing sensible; 255 is not a valid number
    // for any of the three, so remoteLoop() will put the true value back.
    asked_ = written.size() >= 1 ? written.data()[0] : 255;
  }

 private:
  std::atomic<int>& asked_;
};
NoteTheWrite presetWritten(askedPreset);
NoteTheWrite levelWritten(askedLevel);
NoteTheWrite lightsWritten(askedLights);

class PhoneCallbacks : public NimBLEServerCallbacks {
  void onConnect(NimBLEServer*, NimBLEConnInfo& info) override {
    phones = phones + 1;
    say("A phone connected to the cape's own service. Connection interval %.2f ms.\n", info.getConnInterval() * 1.25);
  }

  void onDisconnect(NimBLEServer*, NimBLEConnInfo&, int reason) override {
    if (phones > 0) phones = phones - 1;
    say("The phone disconnected (reason %d).\n", reason);
  }
} phoneCallbacks;

// ---- putting the true values where a phone reads them

void publishPreset() {
  const uint8_t number = capePresetNumber();
  presetValue->setValue(&number, 1);
  presetValue->notify();
}

void publishBrightness() {
  const uint8_t bytes[2] = {capeBrightnessLevel(), capeBrightnessLevelCount()};
  brightnessValue->setValue(bytes, sizeof(bytes));
  brightnessValue->notify();
}

void publishLights() {
  const uint8_t on = capeLightsOn() ? 1 : 0;
  lightsValue->setValue(&on, 1);
  lightsValue->notify();
}

void publishStatus(LinkState keyboardLink, bool tellPhones) {
  uint8_t bytes[4 + sizeof(BUILD_STAMP)];
  const uint16_t frames = capeFramesPerSecond();
  bytes[0] = LIST_VERSION;
  bytes[1] = keyboardLink == LinkState::Connected ? 2 : keyboardLink == LinkState::Connecting ? 1 : 0;
  bytes[2] = frames & 0xFF;
  bytes[3] = frames >> 8;
  memcpy(bytes + 4, BUILD_STAMP, sizeof(BUILD_STAMP) - 1);  // without the closing zero
  statusValue->setValue(bytes, 4 + sizeof(BUILD_STAMP) - 1);
  if (tellPhones) statusValue->notify();
}

void publishPresetNames() {
  String names;
  for (uint8_t number = 1; number <= capePresetCount(); number++) {
    if (number > 1) names += '\n';
    names += capePresetNameOf(number);
  }
  presetNamesValue->setValue(names.c_str());
}

}  // namespace

void remoteBegin() {
  NimBLEServer* server = NimBLEDevice::createServer();
  server->setCallbacks(&phoneCallbacks, false);
  server->advertiseOnDisconnect(true);  // a phone left: announce again, for the next one

  const uint32_t readOnly = NIMBLE_PROPERTY::READ;
  const uint32_t readAndTold = NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY;
  const uint32_t readWriteTold = NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::NOTIFY;

  NimBLEService* service = server->createService(REMOTE_SERVICE);
  presetValue = service->createCharacteristic(PRESET_VALUE, readWriteTold);
  presetNamesValue = service->createCharacteristic(PRESET_NAMES_VALUE, readOnly);
  brightnessValue = service->createCharacteristic(BRIGHTNESS_VALUE, readWriteTold);
  lightsValue = service->createCharacteristic(LIGHTS_VALUE, readWriteTold);
  statusValue = service->createCharacteristic(STATUS_VALUE, readAndTold);
  presetValue->setCallbacks(&presetWritten);
  brightnessValue->setCallbacks(&levelWritten);
  lightsValue->setCallbacks(&lightsWritten);

  publishPreset();
  publishPresetNames();
  publishBrightness();
  publishLights();
  publishStatus(LinkState::Scanning, false);

  server->start();

  // The announcement holds 31 bytes, and the service's identifier takes 18 of
  // them. The name goes in the second packet, which a phone asks for when it
  // sees the first (the "scan response").
  NimBLEAdvertising* announcing = NimBLEDevice::getAdvertising();
  announcing->enableScanResponse(true);
  announcing->addServiceUUID(REMOTE_SERVICE);
  announcing->setName(ANNOUNCED_NAME);
  announcing->setMinInterval(ANNOUNCE_MIN);
  announcing->setMaxInterval(ANNOUNCE_MAX);
  if (announcing->start()) {
    say("The cape's own Bluetooth service is announced as \"%s\".\n", ANNOUNCED_NAME);
  } else {
    say("Could not start announcing the cape's own Bluetooth service.\n");
  }
}

void remoteLoop(LinkState keyboardLink) {
  // What a phone asked for. After each, the value is published again whether
  // or not anything changed, so a number that was refused does not stay there.
  bool presetAsked = false;
  bool levelAsked = false;
  bool lightsAsked = false;

  int asked = askedPreset.exchange(NOTHING);
  if (asked != NOTHING) {
    presetAsked = true;
    if (asked >= 1 && asked <= capePresetCount()) {
      capeChoosePreset((uint8_t)asked);
      say("Phone: preset %u of %u, %s\n", capePresetNumber(), capePresetCount(), capePresetName());
    } else {
      say("Phone asked for preset %d: there is no such preset\n", asked);
    }
  }

  asked = askedLevel.exchange(NOTHING);
  if (asked != NOTHING) {
    levelAsked = true;
    if (asked >= 1 && asked <= capeBrightnessLevelCount()) {
      capeChooseBrightnessLevel((uint8_t)asked);
      say("Phone: brightness level %u of %u (%u of 255)\n", capeBrightnessLevel(), capeBrightnessLevelCount(),
          capeBrightness());
    } else {
      say("Phone asked for brightness level %d: there is no such level\n", asked);
    }
  }

  asked = askedLights.exchange(NOTHING);
  if (asked != NOTHING) {
    lightsAsked = true;
    if (asked == 0 || asked == 1) {
      capeSetLights(asked == 1);
      say("Phone: lights %s\n", capeLightsOn() ? "on" : "off");
    } else {
      say("Phone wrote %d to the lights: only 0 and 1 mean anything\n", asked);
    }
  }

  // What has changed since phones were last told, whoever changed it.
  static uint8_t toldPreset = 0;
  static uint8_t toldLevel = 0;
  static int toldLights = -1;
  static int toldLink = -1;
  static uint32_t statusMs = 0;

  if (presetAsked || capePresetNumber() != toldPreset) {
    toldPreset = capePresetNumber();
    publishPreset();
  }
  if (levelAsked || capeBrightnessLevel() != toldLevel) {
    toldLevel = capeBrightnessLevel();
    publishBrightness();
  }
  if (lightsAsked || (int)capeLightsOn() != toldLights) {
    toldLights = capeLightsOn();
    publishLights();
  }

  // The status: phones are told when the keyboard link changes. The frame
  // rate is only kept fresh for the next read; it wavers by one or two all
  // the time and is not worth a message a second.
  const uint32_t now = millis();
  const bool linkChanged = (int)keyboardLink != toldLink;
  if (linkChanged || now - statusMs >= 1000) {
    toldLink = (int)keyboardLink;
    statusMs = now;
    publishStatus(keyboardLink, linkChanged);
  }
}

uint8_t remotePhoneCount() {
  const int count = phones;
  return count < 0 ? 0 : (uint8_t)count;
}
