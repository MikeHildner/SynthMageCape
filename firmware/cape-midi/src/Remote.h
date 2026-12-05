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
//     status         4, then text: the version of      (cannot be written)
//                    this list (1); the keyboard link
//                    (0 searching, 1 connecting,
//                    2 connected); frames a second,
//                    low byte then high byte; then
//                    the firmware's build time
//
// A write does what the matching button on the pod does, and no more: the
// brightness cannot go above the ceiling (Cape.h). The one thing a phone can
// do that the pod cannot is go straight to a preset by number. A number that
// makes no sense is ignored, and the value goes back to what is true.
//
// The identifiers (UUIDs) are in Remote.cpp. They were made up at random for
// this project; an app needs the same ones.
//
// NOT YET DONE: pairing. For now any phone in range can connect and write.
// That is for the bench only. The plan: a new phone is accepted only during a
// short window opened on the cape itself, and writing needs a paired,
// encrypted connection.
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
