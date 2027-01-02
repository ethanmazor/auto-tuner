// Handheld tuner enclosure, first version (v0.1). All sizes in mm.
//
// Axes: x = 0 is the front outside face, +x goes to the back (USB-C end). z = 0 is the motor shaft axis,
// +z is the screen side. y = 0 is the centre line.
//
// Parts: bottom shell (holds everything), lid (screen side), clamp (holds the motor and the piezo), 3 button caps.
//
// Source of each size:
//   [D] datasheet or published drawing    [C] from the existing CAD in this repository
//   [X] design choice, change it freely   [G] GUESS: measure or confirm before you print or order
//
// The board outline and all board positions are calculated from this file. "part" = "board_2d" exports the DXF.

/* [View] */
part = "assembly";   // assembly, exploded, cutaway, bottom, lid, clamp, cap, board_2d, check_*
handle_dir = "../handle/";   // folder with peg_coupler_stepped.stl and preview/pololu_*.stl

/* [Shell] */
body_w = 34;         // [X] set by the battery width (29) + clearance + walls
body_h = 27;         // [X]
wall = 2;            // [X]
corner_r = 5;        // [X]
gap = 0.5;           // [X] board edge to shell

/* [Motor: Pololu #5200, connector side down] */
motor_w = 12;        // [D]
motor_h = 10;        // [D]
gearbox_can_len = 24;// [D] gearbox 9 + can 15
motor_len = 32.5;    // [D] gearbox face to the back of the encoder
enc_w = 13.6;        // [D]
enc_top = 0.25;      // [D] encoder above the gearbox, side opposite the connector
enc_conn = 3.0;      // [D] encoder below the gearbox, connector side
fit = 0.2;           // [C] clearance per side, same as motor_handle.scad
front_wall = 2.4;    // [C]
pad_h = 1.2;         // [C] the gearbox face rests on two pads
shaft_hole = 5;      // [C]
crush = 0.1;         // [X] the clamp squeezes the motor by this much

/* [Hub and coupler, for the preview] */
hub_gap = 1.5;       // [C]
hub_t = 5;           // [D] Pololu #1996
coupler_recess = 1;  // [C] peg_coupler_stepped.scad

/* [Rear stop behind the motor] */
stop_gap = 0.2;      // [C]
stop_t = 2.5;        // [X]
stop_low = -3.5;     // [G] the motor plug and cable must pass below this height
plug_room = 8;       // [G] length for the motor plug and the cable bend

/* [Piezo] */
piezo_d = 27;        // [D]
piezo_t = 0.6;       // [G]
clamp_t = 2;         // [X]
clamp_screw_y = 12.3;// [X]
clamp_x = [6.5, 32.5]; // [X] front pair also holds the lid

/* [Board] */
board_l = 58;        // [X]
board_w = 29;        // [X]
board_t = 1.6;       // [X]
board_r = 2;         // [X]
hole_in = [3.5, 3];  // [X] mounting hole centre from the board end and the board side
hole_d = 2.7;        // [X] M2.5 clearance
hole_keepout = 5.5;  // [X] no copper or parts, both faces

/* [Screen: bare 1.14 inch, 135 x 240] */
lcd = [31, 17.6, 1.6];  // [D] ER-TFT1.14-2 / DM-TFT114-397 panel outline
lcd_active = [24.91, 14.86]; // [D]
lcd_x = 6.5;         // [X] board front end to the glass
lcd_active_shift = -1.445; // [D] 1.60 mm border at the front end; active area centre to glass centre; the flex is at the back end
lcd_tape = 1.3;      // [X] foam frame below the glass; the folded flex and its 1.0 mm connector go in this space
lcd_top_gap = 0.3;   // [X] glass to the lid
flex_tip = 21;       // [D] +/-0.5: the folded flex ends this far from the back end of the glass
window_extra = 0.3;  // [D] maker's advice: window larger than the active area, per side

/* [Buttons] */
btn_x = 47;          // [X] board front end to the button centres
btn_pitch = 8.5;     // [X]
sw_h = 1.9;          // [G] C&K KMR2 class; a 4.3 mm high switch does not fit under a cap. Height of the tactile switch, pressed face to board
sw_body = [4.2, 2.8];// [G]
cap_d = 6.5;         // [X]
cap_flange = 8;      // [X]
cap_proud = 0.8;     // [X]

/* [USB-C, underside, back end, on the centre line] */
usb = [9.0, 3.46];   // [G] width, height of the receptacle (GCT USB4085)
usb_len = 9.17;      // [G]
usb_over = 1.0;      // [G] how far it extends past the board edge
usb_plug = [12.5, 7];// [G] space for the cable's plastic plug body

/* [Slide switch, underside, +y side] */
slide_x = 33;        // [X] board front end to the switch centre
slide_body = [9, 3.5, 3.5]; // [G] along x, into the board, height
slide_knob = [2, 3, 1.5];   // [G] along x, out of the body, height
slide_travel = 2;    // [G]

/* [Processor module, underside] */
mod = [18, 25.5, 3.1];    // [D] ESP32-S3-WROOM-1, turned so the antenna points to the -y side
mod_x = 8;           // [X] board front end to the module

/* [Battery, on the floor] */
batt = [36, 29, 4.75];    // [D] Adafruit #1578 (500 mAh); other 503035 cells can be 30 wide
batt_lift = 1.5;      // [X] support ribs: they keep the cell clear of the rounded floor corners
batt_swell = 0.5;    // [X] free height above the cell

/* [Screws] */
pilot = 2.1;         // [X] M2.5 cuts its own thread in PETG
head_d = 5.0;        // [G] M2.5 pan head + clearance
head_depth = 1.8;    // [X]
post_d = 5.5;        // [X]

$fn = 64;
eps = 0.01;

// ---- Calculated positions ----
half_w = body_w / 2;  half_h = body_h / 2;
in_y = half_w - wall; in_z = half_h - wall;          // inside half sizes
face_x = front_wall + pad_h;                          // gearbox face
motor_end = face_x + motor_len;
stop_x = motor_end + stop_gap;
board_x = stop_x + stop_t + 0.7;                      // front end of the board
body_l = board_x + board_l + gap + wall;
board_top = in_z - lcd_top_gap - lcd[2] - lcd_tape;   // z of the board's screen side
board_bot = board_top - board_t;
split = board_bot - usb[1] / 2;                       // shells meet at the USB-C centre
block_top = motor_h / 2 - crush;                      // the clamp sits on this
clamp_top = block_top + clamp_t;
hole_x = [hole_in[0], board_l - hole_in[0]];
hole_y = board_w / 2 - hole_in[1];
batt_x = board_x + (board_l - batt[0]) / 2;
clamp_l = [front_wall + 0.6, clamp_x[1] + 3.5];
piezo_x = (clamp_x[0] + clamp_x[1]) / 2;
win_x = board_x + lcd_x + lcd[0] / 2 + lcd_active_shift;

module rrect(l, w, r) { translate([r, -w / 2 + r]) offset(r) square([l - 2 * r, w - 2 * r]); }

module tube(x0, x1, w, h, r) {   // rounded bar along x
    translate([x0, 0, 0]) rotate([90, 0, 90]) linear_extrude(x1 - x0)
        offset(r) square([w - 2 * r, h - 2 * r], center = true);
}
module outer() {
    hull() { tube(0, body_l, body_w - 2, body_h - 2, corner_r - 1); tube(1, body_l - 1, body_w, body_h, corner_r); }
}
module inner() { tube(front_wall, body_l - wall, body_w - 2 * wall, body_h - 2 * wall, corner_r - wall); }
module above(z) { translate([-50, -50, z]) cube([body_l + 100, 100, 100]); }
module below(z) { translate([-50, -50, z - 100]) cube([body_l + 100, 100, 100]); }

module motor_space() {
    // Gearbox and can: close fit, this stops the motor body from turning. Open at the top.
    translate([front_wall, -(motor_w / 2 + fit), -(motor_h / 2 + fit)])
        cube([gearbox_can_len + pad_h + eps, motor_w + 2 * fit, 50]);
    translate([face_x + gearbox_can_len, -(enc_w / 2 + fit), -(motor_h / 2 + enc_conn + fit)])
        cube([motor_len - gearbox_can_len + stop_gap, enc_w + 2 * fit, 50]);
}
module usb_cut() {
    translate([body_l - wall - 2, -(usb[0] + 0.6) / 2, split - (usb[1] + 0.6) / 2]) cube([10, usb[0] + 0.6, usb[1] + 0.6]);
    translate([body_l - wall + 0.8, -usb_plug[0] / 2, split - usb_plug[1] / 2]) cube([10, usb_plug[0], usb_plug[1]]);
}
module slide_cut() {
    l = slide_knob[0] + slide_travel + 1;  zc = board_bot - slide_body[2] / 2;
    translate([board_x + slide_x - l / 2, in_y - 1, zc - (slide_knob[2] + 0.8) / 2]) cube([l, 10, slide_knob[2] + 0.8]);
    hull() for (e = [0, 1.2]) translate([board_x + slide_x - l / 2 - 2 - e, half_w - 0.8 + e, zc - 2.2 - e]) cube([l + 4 + 2 * e, 1, 4.4 + 2 * e]);
}

module bottom() {
    difference() {
        union() {
            difference() { intersection() { outer(); below(split); } inner(); }
            // Solid block around the motor and the rear stop.
            intersection() { inner(); translate([front_wall - eps, -50, -50]) cube([stop_x + stop_t - front_wall, 100, 50 + block_top]); }
            // Board posts.
            intersection() {
                outer();
                for (x = hole_x, s = [-1, 1]) translate([board_x + x, s * hole_y, -half_h + 1]) cylinder(d = post_d, h = half_h - 1 + board_bot);
            }
            // Low ribs that locate the battery.
            for (x = [batt_x - 1.7, batt_x + batt[0] + 0.5]) translate([x, -6, -in_z - eps]) cube([1.2, 12, 4.5]);
            for (k = [0.15, 0.5, 0.85]) translate([batt_x + k * batt[0] - 1, -11, -in_z - eps]) cube([2, 22, batt_lift]);
        }
        difference() { motor_space(); for (s = [-1, 1]) translate([front_wall - eps, s * 4.5, 0]) rotate([0, 90, 0]) cylinder(d = 2.8, h = pad_h); }
        // Motor plug and cable: an opening below the rear stop.
        translate([stop_x - eps, -(enc_w / 2 + fit), -(motor_h / 2 + enc_conn + fit)])
            cube([stop_t + 1, enc_w + 2 * fit, stop_low + motor_h / 2 + enc_conn + fit]);
        // The shaft drops in from the top.
        rotate([0, 90, 0]) translate([0, 0, -1]) cylinder(d = shaft_hole, h = front_wall + 2);
        translate([-1, -shaft_hole / 2, 0]) cube([front_wall + 1 + eps, shaft_hole, 50]);
        for (x = clamp_x, s = [-1, 1]) translate([x, s * clamp_screw_y, block_top - 9]) cylinder(d = pilot, h = 20);
        for (x = hole_x, s = [-1, 1]) translate([board_x + x, s * hole_y, board_bot - 10]) cylinder(d = pilot, h = 20);
        usb_cut();
        slide_cut();
    }
}

module lid() {
    difference() {
        union() {
            difference() { intersection() { outer(); above(split); } inner(); }
            // Bosses: the front pair presses on the clamp, the other four press on the board.
            intersection() {
                outer();
                union() {
                    for (s = [-1, 1]) translate([clamp_x[0], s * clamp_screw_y, clamp_top]) cylinder(d = post_d - 0.5, h = 20);
                    for (x = hole_x, s = [-1, 1]) translate([board_x + x, s * hole_y, board_top]) cylinder(d = post_d - 0.5, h = 20);
                }
            }
            // Tongue that closes the shaft slot.
            translate([0.2, -(shaft_hole / 2 - 0.15), 0]) cube([front_wall - 0.2, shaft_hole - 0.3, split + 1]);
        }
        rotate([0, 90, 0]) translate([0, 0, -1]) cylinder(d = shaft_hole, h = front_wall + 2);
        for (p = concat([for (s = [-1, 1]) [clamp_x[0], s * clamp_screw_y]], [for (x = hole_x, s = [-1, 1]) [board_x + x, s * hole_y]]))
            translate([p[0], p[1], 0]) { cylinder(d = hole_d, h = 50); translate([0, 0, half_h - head_depth]) cylinder(d = head_d, h = 10); }
        // Screen window with a sloped edge.
        w = [lcd_active[0] + 2 * window_extra, lcd_active[1] + 2 * window_extra];
        translate([win_x, 0, in_z - 1]) linear_extrude(10) square(w, center = true);
        hull() for (e = [0, 1.2]) translate([win_x, 0, half_h - 1.2 + e]) linear_extrude(eps) square([w[0] + 2 * e, w[1] + 2 * e], center = true);
        for (i = [-1 : 1]) translate([board_x + btn_x, i * btn_pitch, 0]) cylinder(d = cap_d + 0.5, h = 50);
        usb_cut();
        slide_cut();
    }
}

module clamp() {
    difference() {
        translate([clamp_l[0], 0, block_top]) linear_extrude(clamp_t) rrect(clamp_l[1] - clamp_l[0], 2 * in_y - 1, 1);
        for (x = clamp_x, s = [-1, 1]) translate([x, s * clamp_screw_y, 0]) cylinder(d = hole_d, h = 20);
        // Clearance over the encoder, which is taller than the gearbox.
        translate([face_x + gearbox_can_len - 0.5, -enc_w / 2 - 0.5, 0]) cube([20, enc_w + 1, motor_h / 2 + enc_top + 0.3]);
    }
}

module cap() {   // modelled at y = 0, in its place in x and z
    sw_top = board_top + sw_h;
    translate([board_x + btn_x, 0, 0]) difference() {
        union() {
            translate([0, 0, sw_top - 0.6]) cylinder(d = cap_d, h = half_h + cap_proud - sw_top + 0.6);
            translate([0, 0, sw_top - 0.6]) cylinder(d = cap_flange, h = in_z - 0.2 - sw_top + 0.6);
        }
        translate([0, 0, sw_top - 5 + 0.1]) cylinder(d = 5.6, h = 5);   // fits over the switch body
    }
}

module board_shape() { translate([board_x, 0]) rrect(board_l, board_w, board_r); }
module holes_2d() { for (x = hole_x, s = [-1, 1]) translate([board_x + x, s * hole_y]) circle(d = hole_d); }
module board() { translate([0, 0, board_bot]) linear_extrude(board_t) difference() { board_shape(); holes_2d(); } }

module flex_conn() { translate([board_x + lcd_x + lcd[0] - flex_tip - 1.5, -4, board_top]) cube([4.5, 8, 1.0]); }   // [G] footprint
module screen()  { translate([board_x + lcd_x, -lcd[1] / 2, board_top + lcd_tape]) cube(lcd); }
module switches() { for (i = [-1 : 1]) translate([board_x + btn_x, i * btn_pitch, board_top + sw_h / 2]) cube([sw_body[1], sw_body[0], sw_h], center = true); }
module usb_part() { translate([board_x + board_l + usb_over - usb_len, -usb[0] / 2, board_bot - usb[1]]) cube([usb_len, usb[0], usb[1]]); }
module slide_part() {
    translate([board_x + slide_x - slide_body[0] / 2, board_w / 2 - slide_body[1], board_bot - slide_body[2]]) cube(slide_body);
    translate([board_x + slide_x - slide_knob[0] / 2, board_w / 2 - eps, board_bot - slide_body[2] / 2 - slide_knob[2] / 2]) cube(slide_knob);
}
module module_part() { translate([board_x + mod_x, -board_w / 2, board_bot - mod[2]]) cube(mod); }
module battery() { translate([batt_x, -batt[1] / 2, -in_z + batt_lift + 0.01]) cube(batt); }
module piezo() { translate([piezo_x, 0, clamp_top]) cylinder(d = piezo_d, h = piezo_t); }
module motor_box() {   // simple envelope for the fit check
    translate([face_x, -motor_w / 2, -motor_h / 2]) cube([gearbox_can_len, motor_w, motor_h - crush]);
    translate([face_x + gearbox_can_len, -enc_w / 2, -motor_h / 2 - enc_conn]) cube([motor_len - gearbox_can_len, enc_w, motor_h + enc_conn + enc_top]);
    translate([face_x - 10, 0, 0]) rotate([0, 90, 0]) cylinder(d = 3, h = 10);
}
module plug_box() { translate([motor_end, -5, -motor_h / 2 - enc_conn]) cube([plug_room, 10, stop_low + motor_h / 2 + enc_conn - 0.3]); }

module motor_mesh() { translate([face_x + 9, 0, 0]) rotate([0, 0, 180]) rotate([-90, 0, 0]) scale(1000) import(str(handle_dir, "preview/pololu_5200_motor.stl")); }
module hub_mesh()   { translate([-hub_gap - hub_t / 2, 0, 0]) rotate([0, 90, 0]) rotate([0, 0, 45]) scale(1000) import(str(handle_dir, "preview/pololu_1996_hub.stl")); }
module coupler_mesh() { translate([-hub_gap - hub_t + coupler_recess, 0, 0]) rotate([0, -90, 0]) import(str(handle_dir, "peg_coupler_stepped.stl")); }

module electronics() {
    color("SeaGreen") board();
    color("#181818") screen();
    color("#5080d0") translate([win_x, 0, board_top + lcd_tape + lcd[2]]) cube([lcd_active[0], lcd_active[1], 0.05], center = true);
    color("Silver") { switches(); usb_part(); slide_part(); }
    color("DimGray") module_part();
}

module all(e = 0, cut = false) {
    module c() { if (cut) difference() { children(); translate([-60, -100, -50]) cube([300, 100, 100]); } else children(); }
    color("SteelBlue") c() bottom();
    color("LightSteelBlue") translate([0, 0, 3.2 * e]) c() lid();
    color("Khaki") translate([0, 0, 1.3 * e]) c() clamp();
    color("Gold") translate([0, 0, 1.6 * e]) c() piezo();
    color("Tomato") translate([0, 0, 4 * e]) for (i = [-1 : 1]) translate([0, i * btn_pitch, 0]) c() cap();
    translate([0, 0, 2 * e]) electronics();
    color("Orange") translate([0, 0, 0.9 * e]) battery();
    color("Silver") translate([0, 0, 0.6 * e]) motor_mesh();
    color("Gainsboro") translate([-0.4 * e, 0, 0]) hub_mesh();
    color("DarkOrange") translate([-0.9 * e, 0, 0]) coupler_mesh();
}

if (part == "assembly") all();
else if (part == "exploded") all(14);
else if (part == "cutaway") all(0, true);
else if (part == "bottom") translate([0, 0, half_h]) bottom();                       // print as exported
else if (part == "lid") translate([0, 0, half_h]) rotate([180, 0, 0]) lid();          // print as exported, screen face down
else if (part == "clamp") translate([0, 0, clamp_top]) rotate([180, 0, 0]) clamp();   // print as exported, piezo face down
else if (part == "cap") translate([-(board_x + btn_x), 0, half_h + cap_proud]) rotate([180, 0, 0]) cap();
else if (part == "board_2d") translate([-board_x, 0]) difference() { board_shape(); holes_2d(); }
// Single parts in place, for the collision check.
else if (part == "check_bottom") bottom();
else if (part == "check_lid") lid();
else if (part == "check_clamp") clamp();
else if (part == "check_caps") for (i = [-1 : 1]) translate([0, i * btn_pitch, 0]) cap();
else if (part == "check_board") board();
else if (part == "check_screen") screen();
else if (part == "check_flexconn") flex_conn();
else if (part == "check_switches") switches();
else if (part == "check_usb") usb_part();
else if (part == "check_slide") slide_part();
else if (part == "check_module") module_part();
else if (part == "check_battery") battery();
else if (part == "check_motor") motor_box();
else if (part == "check_plug") plug_box();
else if (part == "check_piezo") piezo();

echo(body_l = body_l, board_x = board_x, board_top = board_top, board_bot = board_bot, split = split, batt_x = batt_x, win_x_board = win_x - board_x,
     under_board = board_bot - (-in_z + batt_lift + batt[2] + batt_swell), slide_z = board_bot - slide_body[2] / 2, clamp_top = clamp_top);
