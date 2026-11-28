// Test piece for the control pod: finds the hole size for the 12 mm buttons
// and the panel thickness the 20 mm rocker switch grips, by trying the real
// parts. Print it flat as drawn, stepped side up. No supports.
//
// Front row: four steps of different thickness, each with the same rocker
// hole. The rocker goes in from above; the number is the step's thickness.
// Back row: three button holes of different diameters in a 3 mm panel.
//
// Measured 28 Nov 2026: button thread 11.7, button head 13.9, rocker body 19.5.
// All sizes are millimetres.

rocker_hole  = 20.2;                 // the same in every step
rocker_steps = [1.5, 2.5, 4, 6];     // panel thicknesses to try
button_holes = [12.0, 12.3, 12.6];   // diameters to try
button_panel = 3;                    // thickness of the back row

cell_w  = 30;      // one rocker step, along X
front_d = 36;      // front row depth: 10 for the label, the rest for the hole
back_d  = 24;      // back row depth
label_size  = 5;
label_depth = 0.6;

$fn = 64;
len_x = cell_w * len(rocker_steps);

module label(t) {
    linear_extrude(label_depth + 1)
        text(t, size = label_size, halign = "center", valign = "center",
             font = "Liberation Sans:style=Bold");
}

difference() {
    union() {
        for (i = [0 : len(rocker_steps) - 1])
            translate([i*cell_w, 0, 0]) cube([cell_w, front_d, rocker_steps[i]]);
        translate([0, front_d, 0]) cube([len_x, back_d, button_panel]);
    }
    for (i = [0 : len(rocker_steps) - 1]) {
        translate([(i + 0.5)*cell_w, 22, -1]) cylinder(d = rocker_hole, h = 20);
        translate([(i + 0.5)*cell_w, 5, rocker_steps[i] - label_depth])
            label(str(rocker_steps[i]));
    }
    for (i = [0 : len(button_holes) - 1]) {
        x = 14 + i*40;
        translate([x, front_d + back_d/2, -1]) cylinder(d = button_holes[i], h = 20);
        translate([x + 18, front_d + back_d/2, button_panel - label_depth])
            label(str(button_holes[i]));
    }
}
