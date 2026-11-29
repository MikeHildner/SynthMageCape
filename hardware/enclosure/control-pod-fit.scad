// Test piece for the control pod, second round. Print it flat as drawn, text
// side up. No supports.
//
// First round, 28 Nov 2026: the button's thread fits a printed 12.0 mm hole.
// The rocker (round, 19.5 mm body, 23 mm across the rim) started into a
// 20.2 mm hole but its two spring wings would not follow. The buttons are
// wired into one harness, so they cannot go through closed holes at all.
//
// Front two rows: rocker holes of three diameters, in a 1.5 mm panel and in a
// 3 mm panel. Each hole has a notch, on the side facing its number, for the
// small tab under the switch's rim.
// Back row: three slots open to the edge, so a wired button slides in
// sideways. They are spaced as the pod would space them.
//
// All sizes are millimetres.

rocker_holes   = [20.5, 20.9, 21.3];  // diameters to try
rocker_panels  = [1.5, 3];            // panel thicknesses to try, one per row
notch_w        = 2.6;                 // notch for the tab under the rim
notch_out      = 1.6;                 // how far the notch goes beyond the hole

button_slots   = [12.0, 12.2, 12.4];  // slot widths to try
button_pitch   = 24;                  // centre to centre, as planned for the pod
button_panel   = 3;
slot_in        = 10;                  // slot centre, in from the open edge

cell_w   = 30;     // one rocker hole, along X
row_d    = 34;     // one rocker row: 10 for the number, the rest for the hole
hole_y   = 21.5;   // hole centre within its row
side_w   = 16;     // strip at the right for the thickness numbers
back_d   = 26;     // button row depth
label_size  = 5;
label_depth = 0.6;

$fn = 96;
rocker_x = cell_w * len(rocker_holes);
len_x    = rocker_x + side_w;
back_y   = row_d * len(rocker_panels);
slot_x0  = (len_x - button_pitch * (len(button_slots) - 1)) / 2;

module label(t, size = label_size) {
    linear_extrude(label_depth + 1)
        text(t, size = size, halign = "center", valign = "center",
             font = "Liberation Sans:style=Bold");
}

// One decimal place always, so 12 reads "12.0".
function mm(v) = (v == floor(v)) ? str(v, ".0") : str(v);

difference() {
    union() {
        for (r = [0 : len(rocker_panels) - 1])
            translate([0, r*row_d, 0]) cube([len_x, row_d, rocker_panels[r]]);
        translate([0, back_y, 0]) cube([len_x, back_d, button_panel]);
    }

    for (r = [0 : len(rocker_panels) - 1]) {
        top = rocker_panels[r];
        for (i = [0 : len(rocker_holes) - 1]) {
            cx = (i + 0.5)*cell_w;
            cy = r*row_d + hole_y;
            translate([cx, cy, -1]) cylinder(d = rocker_holes[i], h = 20);
            translate([cx - notch_w/2, cy - rocker_holes[i]/2 - notch_out, -1])
                cube([notch_w, notch_out + 2, 20]);
            translate([cx, r*row_d + 5, top - label_depth]) label(mm(rocker_holes[i]));
        }
        translate([rocker_x + side_w/2, r*row_d + row_d/2, top - label_depth])
            label(str(rocker_panels[r]));
    }

    for (i = [0 : len(button_slots) - 1]) {
        x = slot_x0 + i*button_pitch;
        w = button_slots[i];
        y = back_y + back_d - slot_in;
        translate([x, y, -1]) cylinder(d = w, h = 20);
        translate([x - w/2, y, -1]) cube([w, slot_in + 1, 20]);
        translate([x, back_y + 5, button_panel - label_depth]) label(mm(w), 4.5);
    }
}
