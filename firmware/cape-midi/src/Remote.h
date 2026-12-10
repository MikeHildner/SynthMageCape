// The cape's own Bluetooth service, for a phone.
//
// Towards the keyboard the cape is the one that calls: it looks for the WIDI
// Master and connects to it (main.cpp). Towards a phone it is the one that
// answers: it announces itself as "Synth Mage Cape", and a phone finds it and
// connects. The chip holds both connections at once.
//
// The service is a handful of values. A phone can read each one, write some,
// and ask to be told when one changes (a notification), so an app's screen
// follows the pod's buttons too.
//
//     value          bytes when read                   bytes to write
//     preset         1: the preset's number, from 1    1: the number wanted
//     preset names   text: the names in order, one     (cannot be written)
//                    per line
//     brightness     2: the level, from 1 for the      1: the level wanted
//                    dimmest; then how many levels
//     lights         1: 1 for on, 0 for off            1: 1 for on, 0 for off
//     status         5, then text: the version of      (cannot be written)
//                    this list (1); the keyboard link
//                    (0 searching, 1 connecting,
//                    2 connected); frames a second,
//                    low byte then high byte; 1 if
//                    the pairing window is open, else
//                    0; then the firmware's build time
//
// A write does what the matching button on the pod does, and no more: the
// brightness cannot go above the ceiling (Cape.h). The one thing a phone can
// do that the pod cannot is go straight to a preset by number. A number that
// makes no sense is ignored, and the value goes back to what is true.
//
// The identifiers (UUIDs) are in Remote.cpp. They were made up at random for
// this project; an app needs the same ones.
//
// Who may write. Any phone in range can connect and read. Writing needs a
// phone that has been paired with this cape, and the cape pairs only during a
// one-minute window that is opened on the cape itself: hold buttons one and
// three together for three seconds (main.cpp). While the window is open the
// lapels show it (Cape.h). There is no passcode. A paired phone is remembered
// through power-off and may write whenever it connects, with no gesture.
//
// How that works underneath. Bluetooth calls a remembered pairing a "bond".
// The cape agrees to bond only while the window is open. Outside it a phone
// can still set up an encrypted connection, but without a bond, and the cape
// refuses a write from a connection that has no bond. It also hangs up on
// such a connection at once: a phone does not pair twice on one connection,
// so it has to connect afresh to pair properly once the window is open.
// The cape remembers three phones; a fourth pushes out the one paired
// longest ago.
//
// Forgetting. The cape forgets every paired phone at once, and only from the
// cape itself: keep holding buttons one and three, past the three seconds
// that open the pairing window, for ten seconds in all (main.cpp). The lapels
// show two red bars. A phone that was connected is hung up on. The pairing
// window is then open for a fresh minute, to pair again the phones still in
// use; each of them has to forget the cape first, in its own Bluetooth
// settings, because it still holds its half of the old pairing. No phone can
// ask for this: it is for a phone that is lost or replaced, and a phone that
// could do it could shut the others out.
#pragma once

#include <stdint.h>

#include "Cape.h"

// Sets the service up and starts announcing it. Call once, after
// NimBLEDevice::init().
void remoteBegin();

// Does what a phone has asked for, and tells phones what has changed. Call
// from loop().
void remoteLoop(LinkState keyboardLink);

// How many phones are connected now. For the status page.
uint8_t remotePhoneCount();

// How many paired phones the cape remembers. For the status page.
uint8_t remoteRememberedCount();

// The library's list of what paired phones have asked to be told about: how
// many entries it holds, how many it has room for, and how many times since
// power-on a phone was forgotten to make room in it or in the list of
// pairings (see StoreCallbacks in Remote.cpp). For the status page.
uint8_t remoteStoredSubscriptions();
uint8_t remoteSubscriptionRoom();
uint8_t remoteForgottenForRoom();

// Opens the pairing window for a minute. Call from loop().
void remoteOpenPairing();
bool remotePairingOpen();

// Forgets every paired phone, and opens the pairing window. Call from loop(),
// and not while the cape is searching for the keyboard: the library will not
// forget a phone during a search (main.cpp pauses the search round this).
void remoteForgetPhones();
