// The cape's lights: two lapels of 2 x 48 LEDs, a string of 50 small lights
// after each lapel, the collar strip, and two shoulders of 2 x 12 LEDs.
//
// Wiring:
//     GPIO 4   output 1: lapel one (96 LEDs), then its string (50 lights)
//     GPIO 5   output 2: lapel two (96 LEDs), then its string (50 lights)
//     GPIO 6   output 3: the collar strip (on the bench, the whole 2 m)
//     GPIO 7   output 4: shoulder one (24 LEDs), then shoulder two (24 LEDs)
// The LED on the ESP32 board itself is not driven; the chip's four LED
// outputs are kept for the cape.
//
// Each lapel is one chain of 96: strip one runs up from the plug at the hem to
// the collar (LEDs 0-47), a U-turn, then strip two runs back down (48-95).
// So a "row" (0 at the hem, 47 at the collar) is two LEDs: `row` and `95 - row`.
#pragma once

#include <stddef.h>
#include <stdint.h>

// Brightness ceiling for everything this firmware shows, 0-255.
// The cape is for a dark stage: less is more. Raise it only on purpose.
// Button three can dim the cape below this, and bring it back up to it,
// never above (see capeBrighter).
const uint8_t MAX_BRIGHTNESS = 32;

// The same electrical limit WLED was given: the whole cape may draw this much.
const uint16_t MAX_MILLIAMPS = 1500;

// The keys that map onto the lapel, hem to collar. 21-108 is an 88-key piano
// (A0 to C8). Notes outside the range light the nearest end.
const uint8_t LOWEST_NOTE = 21;
const uint8_t HIGHEST_NOTE = 108;

// Which colours the notes get.
//     Warm       every note the same warm white (the first look, 17 Nov)
//     NoteNames  each note name has its own colour, the same in every octave:
//                C red, then round the colour wheel a step per semitone
//                (D orange-yellow, E yellow-green, F green, G blue, A purple, B pink)
// Neither look changes the brightness ceiling above.
enum class Look { Warm, NoteNames };
const Look LOOK = Look::NoteNames;

// Presets. A preset is one complete look: what every light does when you
// play. Button two steps to the next one, and the cape remembers which one
// was in use when it was switched off. The list is in Cape.cpp (PRESETS).
//
//     1  "Default"
//            Mike's own preset, and the one the cape starts in when new.
//            Every key ripples on the lapels, in the colour of its note
//            name. Once the ripple has gone a held key shows nothing
//            there, and neither does a note the sustain pedal holds
//            (since 10 Dec 2026: the low glow looked static). The
//            other presets keep that glow. On the strings every key sends a dot and every dot
//            makes the full trip: it starts as bright as the key was
//            struck and is still lit when it runs off the top of the
//            outer line. Mike plays standing behind the keyboard, which
//            hides his middle: the lapels show above it and the strings
//            below it, so every key should show in both places.
//            The collar is dark, except while a held key is pressed
//            down harder (aftertouch; see capeChannelPressure): then
//            the whole collar is one solid colour, picked at random
//            each time (since 10 Dec 2026; before that, one band for
//            each note sounding).
//            The shoulders come alive once four or more keys have been
//            held for half a second, and stay so while they are held:
//            every light on, in one colour picked at random each time.
//            With fewer they fade out and show the wavefronts of high
//            notes, as in Roll With The Changes.
//            Joystick up (vibrato) makes the lapels, the strings and
//            the shoulders sparkle, more the further it is pushed. Not
//            the collar.
//
//     2  "Roll With The Changes"
//            The look built up to 21 Nov 2026 (until 10 Dec it was the
//            first preset and had "- Test" on its name). Named after
//            the Kronos program it was made for: there, keys from C7 up
//            play an organ (piano below), and on the cape those keys do
//            not ripple. While one is held, the lapels carry a soft
//            travelling wash of its colour. A ripple that runs off
//            the bottom of the lapel sends a dot along the strings,
//            brighter the lower the note; one that runs off the top
//            sends a wavefront across the shoulders, brighter the
//            higher the note. The collar glows with the notes sounding.
//
//     3  "Finale"
//            More is more. Everything Default does, with the low glow
//            of held keys on the lapels as well, and on top of it
//            the whole cape is lit and moving: bands of colour stream
//            through the strings, lapels and shoulders towards the
//            collar, and the collar swirls. Playing drives it up:
//            brighter, faster, with sparkle. Inside the same
//            brightness ceiling. See "the Finale preset" in Cape.cpp.
//
//     4  "The Patriot"
//            Red, white and blue, and no other colour. What the cape
//            does in Default, in those three: each key struck takes
//            the next of them in turn, for its ripple, its dot on the
//            strings and its wavefront on the shoulders. Four or more
//            keys held make each shoulder a tricolour (red at the
//            neck, white, blue at the edge). Aftertouch opens the
//            collar as a tricolour on each side (red at the collar
//            bottom, white, blue at the back of the neck). Chords and
//            joystick up sparkle in the three colours. Pitch bend and
//            vibrato do not turn the colours. See "The Patriot
//            preset" in Cape.cpp.
//
//     5  "Demo"
//            For showing the cape with no keyboard there (made for a
//            meeting with a costume designer, 21 Dec 2026). The cape
//            plays itself: eight scenes of 18 seconds each, round and
//            round. First each part lights in turn (strings, lapels,
//            shoulders, collar); then Default is played three ways
//            (single notes; chords and aftertouch; bend and vibrato);
//            then Roll With The Changes, Purple Rain, The Patriot and
//            Finale. The
//            notes go in as a keyboard's would, so it shows what the
//            cape really does. It needs no keyboard connected, and
//            does not blink blue for the lack of one. It is in button
//            two's round like any preset: take its line out of
//            PRESETS to keep it off a stage. See "the Demo preset" in
//            Cape.cpp.
//
// Retired: a preset taken off the list but kept in the code, so that it can
// be had again by adding it to PRESETS (Cape.cpp). The Demo preset still
// shows it.
//
//        "Purple Rain" (retired 10 Dec 2026: the band does not play the song)
//            Rain, in purples, and nothing else. Drops fall down the
//            four columns of the lapels and on down the strings; the
//            shoulders flash where drops land; the collar is the
//            cloud, a deep violet that gathers while notes sound.
//            A faint drizzle with nothing played, steady rain while
//            notes sound, a drop for every key struck, a downpour
//            with the joystick up. See "the Purple Rain preset" in
//            Cape.cpp.
//
// No preset sets the brightness.
uint8_t capePresetCount();
uint8_t capePresetNumber();  // 1 for the first
const char* capePresetName();

// Steps to the next preset, round to the first after the last. For a second
// the lapels show as many white bars as the new preset's number.
void capeNextPreset();

// Button one: every light off, or back on as it was. Off is dark, not
// unpowered: the cape stays connected and goes on following what is played,
// so the lights come back in step. Going off also forgets every key and
// pedal the cape took as held at that moment (capeAllNotesOff), so off and
// on again clears a key whose release never arrived. The rocker is still
// the real off switch.
// The cape always starts with its lights on.
void capeLightsToggle();
bool capeLightsOn();

// Button three: how bright. There are a few levels, the top one being the
// ceiling above (the list is in Cape.cpp, BRIGHTNESS_LEVELS). Each call moves
// one level and stops at the end of the list; it never wraps round. For a
// second the lapels show as many amber bars as the level's number, also when
// the level was already at the end. The level is remembered when the cape is
// switched off, and no preset changes it.
void capeBrighter();
void capeDimmer();
uint8_t capeBrightnessLevel();       // 1 for the dimmest
uint8_t capeBrightnessLevelCount();
uint8_t capeBrightness();            // what the level comes to, of 255

// The same three choices made directly, for a phone (see Remote.h). Each
// shows the same bars on the lapels as its button does. A number outside the
// list is ignored.
void capeChoosePreset(uint8_t number);          // 1 for the first
const char* capePresetNameOf(uint8_t number);   // "" if there is no such preset
void capeChooseBrightnessLevel(uint8_t level);  // 1 for the dimmest; the top one is the ceiling
void capeSetLights(bool on);

// The pairing window for phones (Remote.h) is open or shut. While it is
// open, a short block near the top of the lapels breathes turquoise, on top
// of whatever else they show.
void capePairingSignal(bool open);

// A paired phone has just connected: two green bars on the lapels, for a second.
void capeShowPaired();

// The cape has just forgotten its paired phones (Remote.h): two red bars on
// the lapels, for a second.
void capeShowForgotten();

enum class LinkState { Scanning, Connecting, Connected };

void capeBegin();

// A key was struck: a ripple spreads from the row for that pitch, as bright as
// the key was struck, and the row keeps a low glow while the key is held
// (not in the Default preset).
// (An organ key starts a wash instead; see the presets above.)
void capeNoteOn(uint8_t note, uint8_t velocity);
void capeNoteOff(uint8_t note);

// Every key the cape takes as held is let go, as if each had been released:
// the sustain pedal, if down, keeps them as it would. For the MIDI message
// All Notes Off. Returns how many keys there were.
uint8_t capeReleaseAllKeys();

// Everything being played is forgotten at once: keys, pedal, bend, vibrato,
// aftertouch, and whatever was still moving on the lights.
void capeAllNotesOff();

// The sustain pedal moved (controller 64, 0-127). While it is down, released
// keys keep their glow; pressing further brightens them; lifting lets them go.
// In the Default preset, which has no glow, the pedal only keeps those notes
// counted as sounding (for the chord sparkle and the collar).
void capePedal(uint8_t value);

// Pitch bend moved (-8192 to 8191, 0 at rest). It turns the colour of
// everything that is lit, by up to three eighths of a turn either way.
void capeBend(int bend);

// The mod wheel moved (controller 1, 0-127; joystick up on the Kronos, which
// adds vibrato). The colour of everything that is lit swings to and fro,
// six times a second, wider the further the joystick is pushed. Values
// below 8 count as at rest: a sprung joystick does not always return to 0. In the
// Default preset it also makes everything but the collar sparkle.
void capeModulation(uint8_t value);

// Aftertouch: how hard the held keys are being pressed down after they were
// struck (Channel Pressure, 0-127, 0 when the pressure is let go; one value
// for the whole keyboard). In a preset whose collar waits for it, the collar
// is dark until the pressure reaches COLLAR_PRESSURE_ON, then comes up
// quickly in one solid colour, picked at random each time; when the
// pressure is back at 0 it falls away, more slowly. Other presets take no
// notice.
void capeChannelPressure(uint8_t value);

// Draws one frame and sends it to the LEDs. Call often; it paces itself.
void capeShow(LinkState state);

// All lights out, now.
void capeBlank();

// True while the Demo preset is in use: the cape is playing itself.
bool capeDemoRunning();

// Where the Demo preset has got to, as one line of text for the status page.
void capeDemoText(char* text, size_t size);

// What the cape believes is being played right now, as one line of text for
// the status page: the keys it takes to be held (with the first few note
// numbers; 60 is C4), the notes the sustain pedal is holding, the pedal, the
// joystick (controller 1) and whether aftertouch has the collar open. If
// lights move with nobody playing, this says what the cape thinks is going
// on: a key whose release never arrived shows here as still held.
void capePlayingText(char* text, size_t size);

// How many frames went out to the LEDs in the last full second. For the
// status page: the collar's smooth fade needs this near 200.
uint16_t capeFramesPerSecond();

// The longest time between two frames, in milliseconds, since this was last
// asked. A frame normally takes about 10; a much larger number means
// something held the lights up. For the status page.
uint16_t capeLongestGapMs();
