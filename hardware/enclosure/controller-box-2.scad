// Synth Mage controller box two: for the printed shifter board ("SYNTH MAGE
// SHIFTER v1") and its ESP32, the second controller. A tray and a screw-down
// lid, built the same way as controller-box.scad (posts with pegs, a cradle
// for the ESP32, lid posts that hold both down, slots closed by lid tongues).
//
// UNTESTED: nothing here has been printed. Print "fitplate" first to check
// that the board and the ESP32 sit where the model says.
//
// To use: change a number, press F5 to preview, F6 to render, then
// File > Export > STL for PrusaSlicer.
//
// All sizes are millimetres. The origin is the inside corner of the tray
// floor; X runs along the length, Y across the width, Z up.
//
// Seen from above with the output cables leaving to the right (+X):
//   - the ESP32 lies at the left, its length across the box, antenna at the
//     far (+Y) end, away from the capacitor
//   - the shifter board lies to its right, the way its printing reads: title
//     at the far (+Y) edge, pin header next to the ESP32, the four output
//     terminals at the right, the USB terminal at the near (-Y) edge
//   - cables leave straight out from their terminals: outputs 1 to 4 through
//     the +X end wall, the power cable and the button wires through the near
//     (-Y) side wall

// ---------------------------------------------------------------- what to draw
// "all"      tray and lid as they go on the printer
// "tray"     the tray alone, for export
// "lid"      the lid alone, upside down as printed, for export
// "assembly" lid in place on the tray, to look at
// "clash"    anything where lid and tray overlap (should be empty)
// "fitplate" the thin test plate for board positions
part = "all";

// ---------------------------------------------------------------- the boards
// Shifter board, from hardware/shifter-board/shifter-board.kicad_pcb. In the
// board file X runs right and Y runs down from the corner at (100, 100);
// "bf" below means a position in those board-file millimetres, less 100.
pb_sx      = 52;       // size along the box's X
pb_sy      = 56;       // size along the box's Y
pb_hole_in = 3.5;      // mounting holes: this far in from each edge
pb_hole_d  = 3.2;
pb_t       = 1.6;      // board thickness

out_bf_y = [12.54, 22.70, 32.86, 43.02];  // middle screw of OUT1 to OUT4, down from the title edge
usb_bf_x = 24.27;                         // middle of the USB terminal, in from the header edge

// ESP32: the circuit board itself, and how far the antenna end of the
// module hangs past one end of it. No mounting holes. It lies plugs-up.
esp_l   = 57.65;       // measured 12 Nov 2026 (the same kind of board as in box one)
esp_w   = 28.24;
esp_ant = 6.5;         // antenna overhang

// Clear height inside, floor to underside of lid. Tallest things: a jumper
// plugged onto the pin header (post 4 + board 1.6 + header and plug 16.5 =
// 22.1, leaving 8 for the wire to bend) and the ESP32 with its plugs (as in
// box one: 4 + 20 + about 6).
inner_h = 30;

// ---------------------------------------------------------------- choices
wall       = 2;        // side walls
floor_t    = 2;        // tray floor
lid_t      = 2;        // lid plate
corner_r   = 3;        // rounding of the outside corners
gap        = 3;        // space between a board and a wall or another board
out_room   = 12;       // between the output terminals and the +X end wall
side_room  = 10;       // between the USB terminal and the -Y side wall

post_h   = 4;          // board sits this far above the floor (room for solder joints)
post_d   = 6;          // post diameter, tray and lid
peg_h    = 2.5;        // peg that goes up through the board's mounting hole
peg_fit  = 0.3;        // peg is this much thinner than the hole

esp_post_h = 4;        // ESP32 sits this far above the floor
esp_fit    = 0.4;      // slack around the ESP32 outline

// Posts under the lid that stop the boards lifting off their supports.
pb_clamp_gap  = 0.2;   // air between a lid post and the top of the shifter board
esp_clamp_gap = 1.0;   // same for the ESP32, which rests a little high on its solder joints
esp_post_d    = 4.5;

boss_d        = 7;     // corner pillars the lid screws into
screw_pilot_d = 2.8;   // pilot hole for an M3 screw cutting its own thread (tested on box one)
screw_clear_d = 3.4;   // hole in the lid that an M3 screw drops through

slot_depth  = 10;      // slots are cut this far down from the top edge of the wall
tongue_fit  = 0.6;     // a lid tongue is this much narrower than its slot
label_size  = 5;
label_depth = 0.6;     // how deep the labels are cut

$fn = 32;              // smoothness of round parts

// ---------------------------------------------------------------- layout
left  = boss_d + 1;                                  // boards start past the pillars
esp_x = left;                esp_y = side_room;      // ESP32 board corner
pb_x  = esp_x + esp_w + gap; pb_y  = side_room;      // shifter board corner
in_l  = pb_x + pb_sx + out_room;                     // inside length
in_w  = side_room + max(pb_sy, esp_l + esp_ant) + gap;   // inside width

// A board-file position as a box position.
function bx(bf) = pb_x + bf;
function by(bf) = pb_y + pb_sy - bf;

// Cable slots: [wall, place along the wall, width, height left for the
// cable under its tongue, label]. Wall "x" is the +X end wall and the place
// is a Y; wall "y" is the -Y side wall and the place is an X.
// Each cable drops in from above; a tongue on the lid closes the slot over it.
slots = [
    ["x", by(out_bf_y[0]), 6, 2.5, "1"],
    ["x", by(out_bf_y[1]), 6, 2.5, "2"],
    ["x", by(out_bf_y[2]), 6, 2.5, "3"],
    ["x", by(out_bf_y[3]), 6, 2.5, "4"],
    ["y", bx(usb_bf_x),    6, 4.5, "USB"],
    ["y", esp_x + esp_w/2, 9, 4.5, "BTN"],   // three button pairs
];

// Centres of the shifter board's four mounting holes.
function hole_xy() = [for (i = [0, 1], j = [0, 1])
    [pb_x + (i ? pb_sx - pb_hole_in : pb_hole_in),
     pb_y + (j ? pb_sy - pb_hole_in : pb_hole_in)]];

// Centres of the four lid screws.
function screw_xy() = [for (i = [0, 1], j = [0, 1])
    [i ? in_l - boss_d/2 : boss_d/2, j ? in_w - boss_d/2 : boss_d/2]];

echo(str("Inside: ", in_l, " x ", in_w, " x ", inner_h, " mm"));
echo(str("Outside: ", in_l + 2*wall, " x ", in_w + 2*wall, " x ",
         inner_h + floor_t + lid_t, " mm"));

// ---------------------------------------------------------------- shapes
// A box with rounded vertical corners, sitting on Z = 0.
module rbox(l, w, h, r) {
    hull() for (x = [r, l - r], y = [r, w - r])
        translate([x, y, 0]) cylinder(r = r, h = h);
}

// Posts for the shifter board and a corner cradle for the ESP32.
module internals() {
    for (p = hole_xy()) translate([p[0], p[1], 0]) {
        cylinder(d = post_d, h = post_h);
        cylinder(d = pb_hole_d - peg_fit, h = post_h + peg_h);
    }
    difference() {
        for (i = [0, 1], j = [0, 1])
            translate([esp_x + i*esp_w - 2, esp_y + j*esp_l - 2, 0])
                cube([4, 4, esp_post_h + 2]);
        translate([esp_x - esp_fit/2, esp_y - esp_fit/2, esp_post_h])
            cube([esp_w + esp_fit, esp_l + esp_fit, 10]);
    }
}

// One lid pillar in the corner at the origin, without its screw hole.
module boss_solid() {
    translate([boss_d/2, boss_d/2, 0]) cylinder(d = boss_d, h = inner_h);
    translate([-0.5, -0.5, 0]) cube([boss_d/2 + 0.5, boss_d/2 + 0.5, inner_h]);
}

module bosses() {
    difference() {
        for (i = [0, 1], j = [0, 1])
            translate([i ? in_l : 0, j ? in_w : 0, 0])
                mirror([i, 0, 0]) mirror([0, j, 0]) boss_solid();
        for (p = screw_xy())
            translate([p[0], p[1], inner_h - 12])
                cylinder(d = screw_pilot_d, h = 13);
    }
}

module cable_slots() {
    for (s = slots) {
        if (s[0] == "x")
            translate([in_l - 1, s[1] - s[2]/2, inner_h - slot_depth])
                cube([wall + 2, s[2], slot_depth + 1]);
        else
            translate([s[1] - s[2]/2, -wall - 1, inner_h - slot_depth])
                cube([s[2], wall + 2, slot_depth + 1]);
    }
}

module label(t) {
    linear_extrude(label_depth + 1)
        text(t, size = label_size, halign = "center", valign = "center",
             font = "Liberation Sans:style=Bold");
}

// Labels cut into the outside of the walls, under each slot.
module wall_labels() {
    for (s = slots) {
        if (s[0] == "x")
            translate([in_l + wall - label_depth, s[1], inner_h - slot_depth - 6])
                rotate([90, 0, 90]) label(s[4]);
        else
            translate([s[1], -wall + label_depth, inner_h - slot_depth - 6])
                rotate([90, 0, 0]) label(s[4]);
    }
}

// The same labels cut into the top of the lid, each readable from its own wall.
module lid_labels() {
    for (s = slots) {
        if (s[0] == "x")
            translate([in_l - 6, s[1], inner_h + lid_t - label_depth])
                rotate([0, 0, 90]) label(s[4]);
        else
            translate([s[1], 6, inner_h + lid_t - label_depth]) label(s[4]);
    }
}

module tray() {
    difference() {
        translate([-wall, -wall, -floor_t])
            rbox(in_l + 2*wall, in_w + 2*wall, inner_h + floor_t, corner_r);
        cube([in_l, in_w, inner_h + 1]);
        cable_slots();
        wall_labels();
    }
    bosses();
    internals();
}

// The lid, drawn in place on top of the tray.
module lid() {
    difference() {
        translate([-wall, -wall, inner_h])
            rbox(in_l + 2*wall, in_w + 2*wall, lid_t, corner_r);
        for (p = screw_xy())
            translate([p[0], p[1], inner_h - 1])
                cylinder(d = screw_clear_d, h = lid_t + 2);
        lid_labels();
    }

    bite = 0.5;   // posts and tongues run this far up into the lid plate, so they print as one piece

    // posts that sit over the pegs and hold the shifter board down
    pb_top = post_h + pb_t + pb_clamp_gap;
    for (p = hole_xy()) translate([p[0], p[1], pb_top]) difference() {
        cylinder(d = post_d, h = inner_h - pb_top + bite);
        translate([0, 0, -1]) cylinder(d = pb_hole_d + 0.4, h = peg_h + 1);
    }

    // two posts that hold the ESP32 down along its centre line
    esp_top = esp_post_h + pb_t + esp_clamp_gap;
    for (f = [0.3, 0.7])
        translate([esp_x + esp_w/2, esp_y + f*esp_l, esp_top])
            cylinder(d = esp_post_d, h = inner_h - esp_top + bite);

    // tongues that close each cable slot down to the cable
    for (s = slots) {
        tw = s[2] - tongue_fit;
        tz = inner_h - slot_depth + s[3];
        th = slot_depth - s[3] + bite;
        if (s[0] == "x") translate([in_l, s[1] - tw/2, tz]) cube([wall, tw, th]);
        else             translate([s[1] - tw/2, -wall, tz]) cube([tw, wall, th]);
    }
}

// The lid turned over, top face on the bed, as it is printed.
module lid_printed() {
    translate([0, in_w, inner_h + lid_t]) rotate([180, 0, 0]) lid();
}

// A thin plate carrying only the posts and cradle: a quick print to check
// that the boards sit where the model says before printing the full tray.
module fitplate() {
    translate([left - 4, side_room - 4, -1.2])
        cube([pb_x + pb_sx + 4 - (left - 4), max(pb_sy, esp_l) + 8, 1.2]);
    internals();
}

// Ghost outlines of the boards and the tall parts on the shifter board.
// Shown in preview only, never exported.
module ghosts() {
    z = post_h + pb_t;
    %translate([pb_x, pb_y, post_h]) cube([pb_sx, pb_sy, pb_t]);
    for (o = out_bf_y)                                           // output terminals
        %translate([bx(43.5), by(o) - 4.2, z]) cube([7.5, 8.4, 8.5]);
    %translate([bx(usb_bf_x) - 3, by(53.5), z]) cube([6, 7.5, 8.5]);    // USB terminal
    %translate([bx(3.7), by(27.5), z]) cube([2.6, 15.3, 16.5]);        // pin header with plugs on
    %translate([bx(13), by(40.5), z]) cylinder(d = 10, h = 20);        // capacitor
    %translate([bx(18), by(28), z]) cube([9.6, 17.8, 7]);              // chip in its socket
    %translate([esp_x, esp_y, esp_post_h]) cube([esp_w, esp_l, pb_t]);
    %translate([esp_x + esp_w/2 - 9, esp_y + esp_l - 19, esp_post_h - 1])
        cube([18, esp_ant + 19, 1]);                                   // the module and its antenna
}

// ---------------------------------------------------------------- output
if (part == "tray")     { tray(); ghosts(); }
if (part == "lid")      lid_printed();
if (part == "fitplate") { fitplate(); ghosts(); }
if (part == "assembly") { tray(); ghosts(); lid(); }
if (part == "clash")    intersection() { tray(); lid(); }
if (part == "all") {
    tray(); ghosts();
    translate([0, in_w + 2*wall + 8, -floor_t]) lid_printed();
}
