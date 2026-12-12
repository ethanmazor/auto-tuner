// Stage 1 motor handle for the automatic guitar tuner.
//
// Holds a Pololu micro metal gearmotor (#5200: 380:1 HPCB 6 V, 12 CPR encoder, back connector) so the
// motor body cannot turn while the coupler turns a tuning peg.
//   - Turning:  the gearbox and can (both 12 x 10 mm) sit in a snug rectangular channel.
//   - Pushing onto the peg (motor pushed backward): two M3 screws from the side flats stop the encoder.
//     Any M3 length from 8 to 16 mm works: set stop_screw_length and the head counterbore adjusts.
//   - Pulling off the peg (motor pulled forward): the front wall stops the gearbox face.
//   - Optional: two M1.6 screws through the front wall into the gearbox face's threaded holes.
//
// Print standing on its front face (z = 0, as modelled): no supports needed. PLA or PETG, 3 walls, 25 % infill.
// Insert the motor from the back, gearbox first, cable plugged in; then fit the two M3 stop screws.
//
// Dimensions: Pololu "Micro Metal Gearmotors with 12 CPR Encoder, Back Connector" drawing (3 Apr 2024)
// and hub #1996 drawing. Measure your motor before printing if anything looks off; every size is a parameter.

/* [What to print] */
fit_test = false;         // true = print only the front 20 mm, to check the motor fit quickly
cutaway = false;          // preview only: cut along the axis to see the inside
show_motor = false;       // preview only: ghost of the motor, hub and coupler outline in place

/* [Grip] */
grip_d = 36;              // handle diameter
grip_flat = 32;           // width across the two side flats (anti-roll, and where the stop screws go in)
length = 90;              // front face to the cable exit
edge_chamfer = 1.5;

/* [Fit] */
clearance = 0.2;          // per side around the motor; raise to 0.3 if the motor will not slide in

/* [Motor (Pololu micro metal gearmotor, back-connector encoder)] */
gearbox_w = 12.0;         // gearbox and can cross-section
gearbox_h = 10.0;
gearbox_len = 9;          // "L" for every ratio except 1000:1 (12.5)
can_len = 15;
motor_ol = 32.5;          // gearbox face to the back of the encoder cover (OL max)
encoder_w = 13.6;         // encoder cover width
encoder_below = 0.25;     // encoder extends this far past the gearbox on the side opposite the connector
encoder_up = 3.0;         // ... and this far on the connector side (back connector)
shaft_offset_y = 0;       // shaft is centred on the gearbox face; adjust if yours measures otherwise

/* [Front wall] */
front_wall = 2.4;         // shaft passes through this; the 3 mm shaft sticks out ~10 mm past the gearbox face
pad_h = 1.2;              // gearbox face rests on two pads, clear of its 0.7 mm shaft boss and screw heads
pad_d = 2.8;
shaft_hole_d = 5.0;       // clears the 4 mm boss and the 3 mm shaft
m16_spacing = 9.0;        // 2 x M1.6 threaded holes in the gearbox face, 4.5 mm each side of the shaft
m16_hole_d = 1.9;
m16_head_d = 3.8;         // counterbore so the screw heads sit below the spinning hub
m16_head_depth = 1.0;

/* [Rear stop screws] */
stop_screw_length = 12;   // M3 screw length you have, 8…16 mm (under the head)
stop_pilot_d = 2.6;       // M3 machine screws cut their own thread in this in PLA/PETG
stop_head_d = 6.2;        // counterbore for the screw head when the screw is shorter than 12 mm
stop_tip_x = 4;           // where the screw tips end: 3 mm inside the bore, behind the encoder cover
stop_y = -2;              // below the connector and its plug
stop_gap = 0.2;           // gap between the screws and the back of the encoder cover

$fn = 64;

c = clearance;
face_z = front_wall + pad_h;                 // where the gearbox face plate sits
encoder_z = face_z + gearbox_len + can_len;  // front of the encoder (rear of the can)
encoder_end_z = face_z + motor_ol;           // back of the encoder cover
stop_z = encoder_end_z + stop_gap + 1.5;     // M3 screw centre line
stop_seat_x = min(grip_flat / 2, stop_tip_x + stop_screw_length);  // where the screw head sits

module grip() {
    intersection() {
        hull() {  // cylinder with chamfered ends
            translate([0, 0, edge_chamfer]) cylinder(d = grip_d, h = length - 2 * edge_chamfer);
            cylinder(d = grip_d - 2 * edge_chamfer, h = length);
        }
        translate([-grip_flat / 2, -grip_d, 0]) cube([grip_flat, 2 * grip_d, length]);  // side flats at ±x
    }
}

module motor_cavity() {
    // Gearbox + can: the snug rectangle that keeps the motor from turning.
    translate([-(gearbox_w / 2 + c), shaft_offset_y - (gearbox_h / 2 + c), front_wall])
        cube([gearbox_w + 2 * c, gearbox_h + 2 * c, encoder_z - front_wall + 0.01]);
    // Encoder, plug and cable: a larger bore open to the back (the motor goes in this way),
    // offset toward the connector side (+y).
    translate([-(encoder_w / 2 + c), shaft_offset_y - (gearbox_h / 2 + encoder_below + c), encoder_z])
        cube([encoder_w + 2 * c, gearbox_h + encoder_below + encoder_up + 2 * c, length]);
    // Lead-in chamfer at the back opening.
    translate([0, shaft_offset_y + (encoder_up - encoder_below) / 2, length - 1.5])
        linear_extrude(height = 1.51, scale = 1.25)
            square([encoder_w + 2 * c, gearbox_h + encoder_below + encoder_up + 2 * c], center = true);
}

module handle() {
    difference() {
        union() {
            difference() { grip(); motor_cavity(); }
            for (s = [-1, 1])  // pads the gearbox face rests on
                translate([s * m16_spacing / 2, shaft_offset_y, front_wall - 0.01]) cylinder(d = pad_d, h = pad_h + 0.01);
        }
        // Shaft and boss.
        translate([0, shaft_offset_y, -1]) cylinder(d = shaft_hole_d, h = front_wall + 2);
        // Optional M1.6 screws into the gearbox face (M1.6 x 4: enters the gearbox ~1.4 mm; never longer).
        for (s = [-1, 1]) translate([s * m16_spacing / 2, shaft_offset_y, -1]) {
            cylinder(d = m16_hole_d, h = face_z + 2);
            cylinder(d = m16_head_d, h = 1 + m16_head_depth);
        }
        // Rear stop: one M3 from each side flat; the tips cross the bore behind the encoder.
        for (s = [-1, 1])
            translate([0, shaft_offset_y + stop_y, stop_z]) rotate([0, s * 90, 0]) {
                cylinder(d = stop_pilot_d, h = grip_d);
                if (stop_seat_x < grip_flat / 2 - 0.01)  // head counterbore, only for screws shorter than 12 mm
                    translate([0, 0, stop_seat_x]) cylinder(d = stop_head_d, h = grip_d);
            }
    }
}

// Motor envelope from Pololu's drawing, plus the hub (#1996: 17.5 x 5 mm) on the shaft, for the preview.
module motor_ghost() {
    translate([0, shaft_offset_y, 0]) {
        translate([-gearbox_w / 2, -gearbox_h / 2, face_z]) cube([gearbox_w, gearbox_h, gearbox_len + can_len]);
        translate([-encoder_w / 2, -(gearbox_h / 2 + encoder_below), encoder_z])
            cube([encoder_w, gearbox_h + encoder_below + encoder_up, motor_ol - gearbox_len - can_len]);
        translate([0, 0, face_z - 10]) cylinder(d = 3, h = 10);           // output shaft (10 mm)
        translate([0, 0, -1.5 - 5]) cylinder(d = 17.5, h = 5);           // hub, 1.5 mm in front of the handle
    }
    for (s = [-1, 1])  // M3 stop screws
        translate([s * (stop_seat_x - stop_screw_length / 2), shaft_offset_y + stop_y, stop_z]) rotate([0, 90, 0])
            cylinder(d = 3, h = stop_screw_length, center = true);
}

if (fit_test) {
    intersection() { handle(); translate([-grip_d, -grip_d, 0]) cube([2 * grip_d, 2 * grip_d, 20]); }
} else if (cutaway) {
    difference() { handle(); translate([0, -grip_d, -1]) cube([grip_d, 2 * grip_d, length + 2]); }
    if (show_motor) %motor_ghost();
} else {
    handle();
    if (show_motor) %motor_ghost();
}
