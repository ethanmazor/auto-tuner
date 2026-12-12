// Assembly preview: motor handle + Pololu gearmotor #5200 + hub #1996 + peg coupler.
// For looking at only (F5 preview); print motor_handle.stl and the coupler separately.
//
// Meshes:
//   motor_handle.stl, preview/motor_handle_half.stl   rendered from motor_handle.scad (re-export after changes)
//   preview/pololu_5200_motor.stl   Pololu STEP "mmgm-cb-enc-back-con" (micro metal gearmotor, HPCB, back connector)
//   preview/pololu_1996_hub.stl     Pololu STEP for hub #1996
//   peg_coupler_hub_M3.stl          the printed peg coupler
// The Pololu meshes are in metres with the shaft along +x (gearbox face at x = 9 mm); they are scaled and
// turned here so the shaft points out of the handle's front face (−z), connector up (+y).

view = 0;             // 0 = assembled, 1 = cutaway (handle cut in half), 2 = exploded
explode = 16;         // extra gap between parts in the exploded view, mm

// Keep in step with motor_handle.scad.
face_z = 2.4 + 1.2;                    // front_wall + pad_h: where the gearbox face sits
stop_z = face_z + 32.5 + 0.2 + 1.5;    // M3 stop screw centre line
stop_y = -2;
grip_flat = 32;
stop_screw_length = 12;
stop_seat_x = min(grip_flat / 2, 4 + stop_screw_length);

hub_gap = 1.5;                         // gap between the handle's front face and the hub
hub_t = 5;
coupler_pocket = 1;                    // the coupler's back face has a 1 mm recess the hub sits in

e = view == 2 ? explode : 0;

module motor() {      // gearbox face at z = face_z, shaft toward −z
    color("Silver")
        translate([0, 0, face_z + 9]) rotate([0, 90, 0]) scale(1000) import("preview/pololu_5200_motor.stl");
}

module hub() {        // 17.5 x 5 mm; turned 45° so two M3 holes line up with the coupler's screws (along x)
    color("LightSteelBlue")
        translate([0, 0, -hub_gap - hub_t / 2 - e]) rotate([0, 0, 45]) scale(1000) import("preview/pololu_1996_hub.stl");
}

module coupler() {    // the STL's z = 22 face (hub side) goes against the hub; the peg cup opens toward −z
    color("DarkOrange")
        translate([0, 0, -hub_gap - hub_t + coupler_pocket - 22 - 2 * e]) import("peg_coupler_hub_M3.stl");
}

module stop_screws() {  // M3 from each side flat
    color("DimGray")
        for (s = [-1, 1])
            translate([s * (stop_seat_x - stop_screw_length / 2 + (view == 2 ? 12 : 0)), stop_y, stop_z]) rotate([0, 90, 0]) {
                cylinder(d = 3, h = stop_screw_length, center = true, $fn = 24);
                translate([0, 0, s * (stop_screw_length / 2 + 0.75)]) cylinder(d = 5.5, h = 1.5, center = true, $fn = 24);  // head
            }
}

module cable() {      // JST-SH plug and cable leaving the back of the handle
    color("Black") translate([0, 6.2, face_z + 32.5]) cylinder(d = 3, h = 75 + e, $fn = 16);
}

module handle_body() {
    if (view == 1)
        color("SteelBlue") import("preview/motor_handle_half.stl");
    else
        color("SteelBlue", view == 2 ? 0.35 : 1) translate([0, 0, e]) import("motor_handle.stl");
}

motor();
hub();
coupler();
stop_screws();
cable();
handle_body();
