// Control pod: a closed housing for the three preset buttons and the rocker
// switch, with a flange for stitching it behind the pouch flap.
//
// Three printed pieces:
//   main plate   - the front, with the rocker hole and half of each button hole
//   button strip - the rest of the front, with the other half of each button hole
//   shell        - the back and the four walls, with the wire exits
//
// The front is split along the middle of the buttons because the buttons are
// wired into one harness and cannot be threaded through closed holes. The
// buttons' own nuts clamp the two front pieces together.
//
// Button order: button one (orange wire, GPIO 9) sits nearest the rocker,
// then button two (purple, GPIO 10, steps the preset), then button three
// (grey, GPIO 11) at the far end.
//
// Print the two front pieces flat, front face up (as the test piece was), and
// the shell open side up. No supports. Five M3 x 10 screws hold the front on.
//
// Sizes proven on the test piece (control-pod-fit.scad), 28 Nov 2026:
// button hole 12.0, rocker hole 20.9 with a notch, in a 3 mm panel,
// buttons 24 mm apart. The front was printed and fitted on 29 Nov.
//
// The wires leave straight out of the back, because the rocker's leads are
// too stiff to turn inside the pod. Measured 29 Nov: the rocker with its
// connectors on is 40 mm from the underside of its rim, a button 35 mm from
// the underside of its lip to the end of the stiff heat-shrink.
//   Button wires: a hole in the back joined to a slit that runs up the far
//   long wall to the rim, so the shell goes on sideways over wires whose far
//   ends stay connected.
//   Rocker leads: a plain hole in the back. Their connectors pull off the
//   rocker and are fed through one at a time. (The fuse holder and the joints
//   on those leads would not pass a slit.)
// The shell was printed and the pod assembled on 29 Nov 2026: buttons and
// rocker in, front screwed down, and the cape works through it.
//
// The front pieces have no feature that tells their two faces apart. The face
// that was up on the printer is the front. Put the parts in from the other
// face and the front is a mirror image of what the shell expects.
//
// All sizes are millimetres. X runs along the pod, Y across it; Y = 0 is the
// outer face of the long wall nearest the buttons. Z = 0 is the back.

part = "assembly";   // "front" | "shell" | "assembly"

// --- the parts that go in it ---
rocker_hole  = 20.9;
rocker_rim   = 23;
notch_w      = 2.6;    // notch for the tab under the rocker's rim
notch_out    = 1.6;
button_hole  = 12.0;
button_head  = 13.9;
button_pitch = 24;

// --- the pod ---
plate_t  = 3;      // front thickness: what the rocker grips
wall     = 2.4;
floor_t  = 2;
inner_d  = 38;     // clear depth behind the front: the rocker needs 37
in_l     = 109;    // inside length
in_w     = 27;     // inside width
corner_r = 3;

flange_w     = 7;      // stitching flange around the front
stitch_d     = 2.2;
stitch_in    = 3.5;    // stitch holes, in from the flange edge
stitch_pitch = 8;      // roughly; evened out along each side

boss_d      = 7;
pilot_d     = 2.8;     // M3 screw cuts its own thread
pilot_depth = 9;
screw_d     = 3.4;     // clearance hole in the front

rocker_exit_d = 16;    // hole in the back behind the rocker, for its two leads
button_exit_d = 9;     // hole in the back behind button two, for the six button wires
button_exit_y = 13;
button_slit   = 4;     // slit from that hole out through the far long wall

seam_gap = 0.3;        // between the two front pieces

$fn = 72;

ext_l = in_l + 2*wall;
ext_w = in_w + 2*wall;
shell_h = floor_t + inner_d;

rocker_x  = wall + 15;
rocker_y  = ext_w/2;
button_x0 = wall + 46;
button_y  = 11;
seam_x    = rocker_x + rocker_rim/2 + 2.6;

function button_x(i) = button_x0 + i*button_pitch;

bc = wall + boss_d/2;
main_bosses  = [[bc, bc], [bc, ext_w - bc], [ext_l - bc, ext_w - bc]];
strip_bosses = [[ext_l - bc, bc], [seam_x + 4.5, bc]];
bosses = concat(main_bosses, strip_bosses);

// ---------- the front, in 2D ----------

module rrect(x0, y0, x1, y1, r) {
    hull() for (x = [x0 + r, x1 - r], y = [y0 + r, y1 - r])
        translate([x, y]) circle(r);
}

module front_outline() {
    rrect(-flange_w, -flange_w, ext_l + flange_w, ext_w + flange_w, corner_r + 1);
}

// The area the button strip covers; grown or shrunk by d.
module strip_area(d) {
    translate([seam_x - d, -flange_w - 5])
        square([ext_l + flange_w + 5 - seam_x + d, flange_w + 5 + button_y + d]);
}

function steps(len) = round(len / stitch_pitch);
function near_seam(x, y) =
    (y < button_y && abs(x - seam_x) < 2.4) || (x > seam_x && abs(y - button_y) < 2.4);

module stitch_holes() {
    x0 = -stitch_in;  x1 = ext_l + stitch_in;
    y0 = -stitch_in;  y1 = ext_w + stitch_in;
    nx = steps(x1 - x0);
    ny = steps(y1 - y0);
    for (i = [0 : nx], y = [y0, y1]) {
        x = x0 + i*(x1 - x0)/nx;
        if (!near_seam(x, y)) translate([x, y]) circle(d = stitch_d);
    }
    for (j = [1 : ny - 1], x = [x0, x1]) {
        y = y0 + j*(y1 - y0)/ny;
        if (!near_seam(x, y)) translate([x, y]) circle(d = stitch_d);
    }
}

module front_holes() {
    translate([rocker_x, rocker_y]) {
        circle(d = rocker_hole);
        translate([-notch_w/2, -rocker_hole/2 - notch_out])
            square([notch_w, notch_out + 2]);
    }
    for (i = [0 : 2]) translate([button_x(i), button_y]) circle(d = button_hole);
    for (b = bosses) translate(b) circle(d = screw_d);
    stitch_holes();
}

module main_plate() {
    linear_extrude(plate_t) difference() {
        front_outline();
        strip_area(seam_gap/2);
        front_holes();
    }
}

module button_strip() {
    linear_extrude(plate_t) difference() {
        intersection() { front_outline(); strip_area(-seam_gap/2); }
        front_holes();
    }
}

// ---------- the shell ----------

module shell() {
    difference() {
        union() {
            difference() {
                linear_extrude(shell_h) rrect(0, 0, ext_l, ext_w, corner_r);
                translate([0, 0, floor_t]) linear_extrude(shell_h)
                    rrect(wall, wall, ext_l - wall, ext_w - wall, max(corner_r - wall, 0.5));
            }
            // screw bosses, each tied back into the nearest wall
            intersection() {
                linear_extrude(shell_h) rrect(0, 0, ext_l, ext_w, corner_r);
                for (b = bosses) {
                    translate([b[0], b[1], 0]) cylinder(d = boss_d, h = shell_h);
                    ty = (b[1] < ext_w/2) ? 0 : b[1];
                    translate([b[0] - boss_d/2, ty, 0])
                        cube([boss_d, (b[1] < ext_w/2) ? b[1] : ext_w - b[1], shell_h]);
                    if (b[0] < boss_d + wall || b[0] > ext_l - boss_d - wall) {
                        tx = (b[0] < ext_l/2) ? 0 : b[0];
                        translate([tx, b[1] - boss_d/2, 0])
                            cube([(b[0] < ext_l/2) ? b[0] : ext_l - b[0], boss_d, shell_h]);
                    }
                }
            }
        }
        for (b = bosses)
            translate([b[0], b[1], shell_h - pilot_depth]) cylinder(d = pilot_d, h = pilot_depth + 1);
        // rocker leads: a hole in the back
        translate([rocker_x, rocker_y, -1]) cylinder(d = rocker_exit_d, h = floor_t + 2);
        // button wires: hole in the back, slit out through the far long wall
        translate([button_x(1), button_exit_y, -1]) cylinder(d = button_exit_d, h = floor_t + 2);
        translate([button_x(1) - button_slit/2, button_exit_y, -1])
            cube([button_slit, ext_w - button_exit_y + 1, shell_h + 2]);
    }
}

// ---------- stand-ins for the parts, for the assembly picture only ----------

module ghosts() {
    z = shell_h + plate_t;
    color("dimgray") translate([rocker_x, rocker_y, 0]) {
        translate([0, 0, z]) cylinder(d = rocker_rim, h = 2);
        translate([0, 0, z - 16]) cylinder(d = 19.5, h = 16);
        for (dy = [-4.5, 4.5]) translate([-3.5, dy - 2.5, z - 40]) cube([7, 5, 27]);
    }
    color("silver") for (i = [0 : 2]) translate([button_x(i), button_y, 0]) {
        translate([0, 0, z]) cylinder(d = button_head, h = 2);
        translate([0, 0, z - 14.3]) cylinder(d = 11.7, h = 14.3);
        translate([0, 0, z - 35]) cylinder(d = 6, h = 21);
        translate([0, 0, shell_h - 3]) cylinder(d = 16.2, h = 3, $fn = 6);
    }
}

// ---------- what to make ----------

if (part == "front") {
    main_plate();
    translate([5, -5, 0]) button_strip();
} else if (part == "shell") {
    shell();
} else {
    color("gold") shell();
    lift = 14;
    translate([0, 0, shell_h + lift]) {
        color("orange") main_plate();
        color("tomato") button_strip();
    }
    translate([0, 0, lift]) ghosts();
}
