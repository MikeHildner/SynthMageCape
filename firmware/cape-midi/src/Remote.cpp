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
const int REFUSED = 256;  // a write from a phone that is not paired
std::atomic<int> askedPreset{NOTHING};
std::atomic<int> askedLevel{NOTHING};
std::atomic<int> askedLights{NOTHING};
std::atomic<int> phones{0};
std::atomic<int> remembered{0};  // how many phones the cape has a pairing stored for
std::atomic<int> forgottenForRoom{0};  // times the library forgot a phone to make room, since power-on
std::atomic<bool> pairedPhoneArrived{false};  // a paired phone's connection has just become secure
std::atomic<bool> unpairedTurnedAway{false};  // a phone paired while the window was shut, and was disconnected
NimBLEServer* phoneServer = nullptr;

// The pairing window (see Remote.h). Only loop() touches these two.
const uint32_t PAIRING_WINDOW_MS = 60000;
bool pairingOpen = false;
uint32_t pairingOpenedMs = 0;

// Only a phone that has been paired with the cape may write: its connection
// is encrypted and rests on a remembered pairing (a bond).
bool mayWrite(const NimBLEConnInfo& info) { return info.isEncrypted() && info.isBonded(); }

// One of these per value a phone can write.
//
// A write is taken only from a paired phone (mayWrite). There is one case
// that needs care. While a phone is pairing, its connection is encrypted a
// moment before the pairing is finished and remembered, and the phone sends
// the write that set the pairing off again as soon as the encryption is up.
// That write arrives in the gap (found 5 Dec: the pairing worked, and the
// preset it was for was refused). So a write on a connection that is
// encrypted but not yet remembered is kept back, and decided when that
// connection's pairing finishes: taken if the cape remembered the phone,
// refused if not.
//
// Everything here runs on the Bluetooth task except asked_, which loop() reads.
class NoteTheWrite : public NimBLECharacteristicCallbacks {
 public:
  explicit NoteTheWrite(std::atomic<int>& asked) : asked_(asked) {}

  void onWrite(NimBLECharacteristic* characteristic, NimBLEConnInfo& info) override {
    const NimBLEAttValue written = characteristic->getValue();
    // An empty write asks for nothing sensible; 255 is not a valid number
    // for any of the three, so remoteLoop() will put the true value back.
    const int value = written.size() >= 1 ? written.data()[0] : 255;
    if (mayWrite(info)) {
      asked_ = value;
    } else if (info.isEncrypted()) {
      keptBack_ = value;
      keptBackFrom_ = info.getConnHandle();
    } else {
      asked_ = REFUSED;  // remoteLoop() says so and puts the true value back
    }
  }

  // The pairing on this connection has finished, one way or the other.
  void pairingFinished(uint16_t connection, bool remembered) {
    if (keptBack_ == NOTHING || keptBackFrom_ != connection) return;
    asked_ = remembered ? keptBack_ : REFUSED;
    keptBack_ = NOTHING;
  }

  // The connection has gone; so has anything kept back from it.
  void connectionGone(uint16_t connection) {
    if (keptBackFrom_ == connection) keptBack_ = NOTHING;
  }

 private:
  std::atomic<int>& asked_;
  int keptBack_ = NOTHING;
  uint16_t keptBackFrom_ = 0;
};
NoteTheWrite presetWritten(askedPreset);
NoteTheWrite levelWritten(askedLevel);
NoteTheWrite lightsWritten(askedLights);
NoteTheWrite* const WRITTEN[] = {&presetWritten, &levelWritten, &lightsWritten};

// Counts the remembered phones again, and says so if there are fewer than
// before. The library forgets a phone by itself in two cases, and reports
// neither: to make room (StoreCallbacks below), and when a phone it remembers
// asks to pair from the beginning, as a phone does after "Forget this device"
// (it drops the old pairing first, even if the new one is then refused
// because the window is shut).
void countRemembered() {
  const int now = NimBLEDevice::getNumBonds();
  const int before = remembered.exchange(now);
  if (now < before) say("The cape has forgotten a phone: it remembers %d now, it was %d.\n", now, before);
}

// The library keeps two short lists in flash. One is the pairings: room for
// three. The other holds, for each paired phone, which values it has asked to
// be told about when they change ("subscriptions"; a phone running the app
// makes four or five). When something new has to go into a full list, the
// library asks here what to do, and what it does by itself is forget the
// oldest paired phone and carry on, in silence.
//
// Found 9 Dec 2026: the second list had the library's own room for 8, the
// phone and the iPad filled it between them, and the phone, paired first,
// was forgotten; after that it was asked to pair at every tap and turned away
// because the window was shut. The list now has room for 24 (platformio.ini),
// which three phones cannot fill. What the library does is left as it is, so
// a fourth phone still pushes out the oldest; but the cape now says so.
class StoreCallbacks : public NimBLEDeviceCallbacks {
  int onStoreStatus(struct ble_store_status_event* event, void* arg) override {
    if (event->event_code == BLE_STORE_EVENT_OVERFLOW) {
      forgottenForRoom = forgottenForRoom + 1;
      say("The cape's list of %s is full: the oldest paired phone is forgotten to make room.\n",
          event->overflow.obj_type == BLE_STORE_OBJ_TYPE_CCCD ? "what paired phones want to be told about"
                                                              : "paired phones");
    }
    return NimBLEDeviceCallbacks::onStoreStatus(event, arg);
  }
} storeCallbacks;

class PhoneCallbacks : public NimBLEServerCallbacks {
  void onConnect(NimBLEServer*, NimBLEConnInfo& info) override {
    phones = phones + 1;
    countRemembered();
    // A phone hides its address behind a changing one. If the cape has paired
    // with it before, the chip works out who it is; if not, it stays a stranger.
    say("A phone connected to the cape's own service: %s (the cape remembers %d). Connection interval %.2f ms.\n",
        NimBLEDevice::isBonded(info.getIdAddress()) ? "one the cape remembers" : "not one the cape remembers",
        (int)remembered, info.getConnInterval() * 1.25);
  }

  void onDisconnect(NimBLEServer*, NimBLEConnInfo& info, int reason) override {
    if (phones > 0) phones = phones - 1;
    for (NoteTheWrite* written : WRITTEN) written->connectionGone(info.getConnHandle());
    say("The phone disconnected (reason %d).\n", reason);
    countRemembered();
  }

  // The connection's security has changed: a new pairing has finished, or a
  // phone paired earlier has had its encryption restored.
  void onAuthenticationComplete(NimBLEConnInfo& info) override {
    const bool paired = mayWrite(info);
    countRemembered();
    for (NoteTheWrite* written : WRITTEN) written->pairingFinished(info.getConnHandle(), paired);
    if (paired) {
      pairedPhoneArrived = true;
    } else if (!info.isEncrypted()) {
      // This is also called when the attempt fails, and then nothing else
      // says so (found 5 Dec: a pairing that came to nothing left no trace).
      say("A phone tried to make its connection secure and it did not work (the cape remembers %d).\n",
          (int)remembered);
    } else {
      // Encrypted but with no remembered pairing: a phone paired while the
      // window was shut. The cape will not take its writes, and a phone does
      // not pair twice on one connection, so leaving it connected would shut
      // it out even after the window opens (found 5 Dec). Hang up: when it
      // connects again it starts clean, and pairs properly if the window is
      // open by then.
      unpairedTurnedAway = true;
      if (phoneServer != nullptr) phoneServer->disconnect(info);
    }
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
  uint8_t bytes[5 + sizeof(BUILD_STAMP)];
  const uint16_t frames = capeFramesPerSecond();
  bytes[0] = LIST_VERSION;
  bytes[1] = keyboardLink == LinkState::Connected ? 2 : keyboardLink == LinkState::Connecting ? 1 : 0;
  bytes[2] = frames & 0xFF;
  bytes[3] = frames >> 8;
  bytes[4] = pairingOpen ? 1 : 0;
  memcpy(bytes + 5, BUILD_STAMP, sizeof(BUILD_STAMP) - 1);  // without the closing zero
  statusValue->setValue(bytes, 5 + sizeof(BUILD_STAMP) - 1);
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
  phoneServer = server;
  server->setCallbacks(&phoneCallbacks, false);
  server->advertiseOnDisconnect(true);  // a phone left: announce again, for the next one
  NimBLEDevice::setDeviceCallbacks(&storeCallbacks);

  const uint32_t readOnly = NIMBLE_PROPERTY::READ;
  const uint32_t readAndTold = NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY;
  // WRITE_ENC: the cape turns away a write on a connection that is not
  // encrypted, which is what makes a phone offer to pair.
  const uint32_t readWriteTold =
      NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_ENC | NIMBLE_PROPERTY::NOTIFY;

  // Pairing: no passcode (the cape has no screen or keypad), the newer and
  // stronger kind of key exchange ("secure connections"), and no bonding
  // until the pairing window is opened.
  NimBLEDevice::setSecurityIOCap(BLE_HS_IO_NO_INPUT_OUTPUT);
  NimBLEDevice::setSecurityAuth(false, false, true);

  remembered = NimBLEDevice::getNumBonds();
  say("The cape remembers %d paired phone(s).\n", (int)remembered);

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

  // The pairing window shuts by itself.
  const uint32_t now = millis();
  if (pairingOpen && now - pairingOpenedMs >= PAIRING_WINDOW_MS) {
    pairingOpen = false;
    NimBLEDevice::setSecurityAuth(false, false, true);
    capePairingSignal(false);
    say("The pairing window has shut.\n");
  }
  if (unpairedTurnedAway.exchange(false)) {
    say("A phone tried to pair while the pairing window was shut: disconnected it.\n");
  }
  if (pairedPhoneArrived.exchange(false)) {
    capeShowPaired();
    say("A paired phone is connected securely; it may change things.\n");
  }

  int asked = askedPreset.exchange(NOTHING);
  if (asked != NOTHING) {
    presetAsked = true;
    if (asked == REFUSED) {
      say("A phone that is not paired tried to change the preset: refused\n");
    } else if (asked >= 1 && asked <= capePresetCount()) {
      capeChoosePreset((uint8_t)asked);
      say("Phone: preset %u of %u, %s\n", capePresetNumber(), capePresetCount(), capePresetName());
    } else {
      say("Phone asked for preset %d: there is no such preset\n", asked);
    }
  }

  asked = askedLevel.exchange(NOTHING);
  if (asked != NOTHING) {
    levelAsked = true;
    if (asked == REFUSED) {
      say("A phone that is not paired tried to change the brightness: refused\n");
    } else if (asked >= 1 && asked <= capeBrightnessLevelCount()) {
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
    if (asked == REFUSED) {
      say("A phone that is not paired tried to switch the lights: refused\n");
    } else if (asked == 0 || asked == 1) {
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
  static int toldPairing = -1;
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

  // The status: phones are told when the keyboard link changes, or the
  // pairing window opens or shuts. The frame rate is only kept fresh for the
  // next read; it wavers by one or two all the time and is not worth a
  // message a second.
  const bool changed = (int)keyboardLink != toldLink || (int)pairingOpen != toldPairing;
  if (changed || now - statusMs >= 1000) {
    toldLink = (int)keyboardLink;
    toldPairing = pairingOpen;
    statusMs = now;
    publishStatus(keyboardLink, changed);
  }
}

void remoteOpenPairing() {
  pairingOpen = true;
  pairingOpenedMs = millis();
  NimBLEDevice::setSecurityAuth(true, false, true);
  capePairingSignal(true);
  say("The pairing window is open for %lu s: a phone may pair with the cape now.\n",
      (unsigned long)(PAIRING_WINDOW_MS / 1000));
}

bool remotePairingOpen() { return pairingOpen; }

void remoteForgetPhones() {
  const int before = NimBLEDevice::getNumBonds();
  // The library refuses to forget a phone while the cape is announcing itself
  // or searching (found 10 Dec 2026: the first try came back "busy", because
  // with no phone connected the cape is always announcing). So announcing
  // stops for the moment this takes, and is not started again by a phone
  // being hung up on half way through. The caller stops any search.
  NimBLEAdvertising* announcing = NimBLEDevice::getAdvertising();
  if (phoneServer != nullptr) phoneServer->advertiseOnDisconnect(false);
  announcing->stop();
  // For each phone the library hangs up if it is connected, then removes its
  // pairing and its entries in the list of what it wanted to be told about.
  const bool done = NimBLEDevice::deleteAllBonds();
  if (phoneServer != nullptr) phoneServer->advertiseOnDisconnect(true);
  announcing->start();
  remembered = NimBLEDevice::getNumBonds();  // set here, so countRemembered() does not report it again
  capeShowForgotten();
  if (done) {
    say("The cape has forgotten its paired phones: %d before, %d now.\n", before, (int)remembered);
  } else {
    say("The cape tried to forget its paired phones and could not: %d before, %d now.\n", before, (int)remembered);
  }
  remoteOpenPairing();
}

uint8_t remoteRememberedCount() {
  const int count = remembered;
  return count < 0 ? 0 : (uint8_t)count;
}

uint8_t remoteStoredSubscriptions() {
  int count = 0;
  if (ble_store_util_count(BLE_STORE_OBJ_TYPE_CCCD, &count) != 0 || count < 0) return 0;
  return count > 255 ? 255 : (uint8_t)count;
}

uint8_t remoteSubscriptionRoom() { return MYNEWT_VAL(BLE_STORE_MAX_CCCDS); }

uint8_t remoteForgottenForRoom() {
  const int count = forgottenForRoom;
  return count > 255 ? 255 : (uint8_t)count;
}

uint8_t remotePhoneCount() {
  const int count = phones;
  return count < 0 ? 0 : (uint8_t)count;
}
