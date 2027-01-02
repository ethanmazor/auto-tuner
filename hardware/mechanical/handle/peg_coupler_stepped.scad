// Stepped peg coupler: fits a range of tuning-peg buttons. Bolts to the Pololu #1996 hub (3 mm shaft).
//
// The opening narrows in three steps. A button slides in until its thickness meets a step that is too narrow,
// so thick buttons stop high and thin ones go deep. The top step is open at both ends for extra-wide buttons;
// the two lower steps are closed pockets that keep ordinary buttons centred on the motor shaft.
//
// Published button sizes used (width x thickness, mm): Grover Deluxe 17.4 x 7.6, Schaller M6 small 18.4 x 7.2,
// Grover Mini Rotomatic 18.5 x 8.0, Gotoh SG301 keystone 19.2 x 6.5-8.7, large Schaller-style 22.7 wide.
//
// Print: hub side on the bed, no supports, PETG or PLA, 4 walls, 40 % infill.

/* [View] */
cutaway = false;            // preview only

/* [Steps: [slot width, depth of this step], top to bottom] */
steps = [[10.4, 5], [9.0, 5], [7.8, 6]];
pocket_w = 20.6;            // length of the two closed pockets: widest ordinary button + clearance
lead_in = 1.0;              // chamfer at the mouth, helps the button find the slot

/* [Body] */
od = 28;                    // stays clear of the neighbouring peg on a 3+3 headstock (check yours)
edge = 1.2;

/* [Hub #1996] */
hub_d = 17.5;
hub_clear = 0.3;
hub_recess = 1.0;
bolt_r = 6.35;              // 12.7 mm bolt circle
floor_t = 2.5;              // plastic under the screw heads; use M3 x 6 screws (3.5 mm into the 5 mm hub)
head_d = 6.2;
head_h = 3.2;

$fn = 96;
base_t = hub_recess + floor_t + head_h;                 // z of the pocket floor
function sum_from(i) = i >= len(steps) ? 0 : steps[i][1] + sum_from(i + 1);
slot_h = sum_from(0);
height = base_t + slot_h;

module body() {
    cylinder(d1 = od - 2 * edge, d2 = od, h = edge);
    translate([0, 0, edge]) cylinder(d = od, h = height - 2 * edge);
    translate([0, 0, height - edge]) cylinder(d1 = od, d2 = od - 2 * edge, h = edge);
}

module step_cut(i) {
    w = steps[i][0]; z = base_t + sum_from(i + 1);
    translate([0, 0, z]) if (i == 0)
        translate([-od, -w / 2, 0]) cube([2 * od, w, slot_h]);          // open at both ends
    else
        intersection() {
            translate([-od, -w / 2, 0]) cube([2 * od, w, slot_h]);
            cylinder(d = pocket_w, h = slot_h);                         // closed, round-ended pocket
        }
}

module mouth() {
    w = steps[0][0];
    translate([0, 0, height]) rotate([90, 0, 90]) translate([0, 0, -od]) linear_extrude(2 * od)
        polygon([[-w / 2 - lead_in, 0.01], [w / 2 + lead_in, 0.01], [w / 2, -lead_in], [-w / 2, -lead_in]]);
}

module coupler() {
    difference() {
        body();
        for (i = [0 : len(steps) - 1]) step_cut(i);
        mouth();
        translate([0, 0, -0.01]) cylinder(d = hub_d + hub_clear, h = hub_recess + 0.01);
        for (s = [-1, 1]) translate([s * bolt_r, 0, 0]) {
            translate([0, 0, -1]) cylinder(d = 3.4, h = base_t + 2);
            translate([0, 0, hub_recess + floor_t]) cylinder(d = head_d, h = head_h + 0.01);
        }
        cylinder(d = 4, h = hub_recess + 1.5);                          // clearance if the shaft end sits proud of the hub
    }
}

if (cutaway) difference() { coupler(); translate([0, -50, -1]) cube([100, 100, 100]); }
else coupler();
echo(height = height, slot_depth = slot_h);
