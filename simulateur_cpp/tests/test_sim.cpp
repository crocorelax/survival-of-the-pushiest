// Tests of the simulator core (same checks as the Python tests). Each test
// builds a tiny hand-made scene and checks one rule. Also prints a speed benchmark.
#include <chrono>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

#include "sim.hpp"

using namespace sim;

static int g_fail = 0;
#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) { std::printf("    failed: %s (line %d)\n", #cond, __LINE__); ++g_fail; } \
    } while (0)

static bool near(double a, double b, double tol = 1e-9) { return std::abs(a - b) <= tol; }

// Configuration without any noise, so that the expected results are exact.
static Config quiet() {
    Config c;
    c.ir_noise_std = c.light_noise_std = c.cam_noise_std = c.motor_noise_std = c.motor_bias_std = 0;
    return c;
}

static EnvSpec scene(double x, double y, double th, std::vector<Vec2> buckets) {
    EnvSpec e;
    e.robot_pos = {x, y};
    e.robot_theta = th;
    e.buckets = buckets;
    return e;
}

// ---------------------------------------------------------------- geometry
static void geometry() {
    CHECK(near(ray_segment({0, 0}, {1, 0}, {2, -1}, {2, 1}), 2.0));
    CHECK(near(ray_circle({0, 0}, {1, 0}, {3, 0}, 0.5), 2.5));
    CHECK(ray_circle({0, 0}, {-1, 0}, {3, 0}, 0.5) == INF);   // circle behind the ray
}

// ---------------------------------------------------------------- kinematics
static void straight_line() {
    Simulator s(quiet());
    s.reset(scene(0.5, 0.5, 0, {{1.8, 1.8}}));
    for (int i = 0; i < 20; ++i) s.step(1, 1);                // 1 s at v_max
    CHECK(near(s.pos.x, 0.5 + s.cfg().v_max, 1e-9) && near(s.pos.y, 0.5) && near(s.theta, 0));
}

static void turn_on_the_spot() {
    Simulator s(quiet());
    s.reset(scene(0.5, 0.5, 0, {{1.8, 1.8}}));
    s.step(-1, 1);
    double w = 2 * s.cfg().v_max / s.cfg().wheel_base;
    CHECK(near(s.pos.x, 0.5) && near(s.pos.y, 0.5));
    CHECK(near(s.theta, w * s.cfg().dt));
}

static void arc_matches_small_steps() {
    Config c = quiet();
    Simulator s(c);
    s.reset(scene(0.5, 0.5, 0.3, {{1.8, 1.8}}));
    s.step(0.3, 1.0);
    double vl = 0.3 * c.v_max, vr = c.v_max, x = 0.5, y = 0.5, th = 0.3;
    const int n = 10000;
    for (int i = 0; i < n; ++i) {
        x += (vl + vr) / 2 * std::cos(th) * c.dt / n;
        y += (vl + vr) / 2 * std::sin(th) * c.dt / n;
        th += (vr - vl) / c.wheel_base * c.dt / n;
    }
    CHECK(near(s.pos.x, x, 1e-6) && near(s.pos.y, y, 1e-6) && near(s.theta, th, 1e-6));
}

// ---------------------------------------------------------------- contacts
static void wall_stops_robot() {
    Simulator s(quiet());
    s.reset(scene(1.0, 1.7, 0, {{0.3, 0.3}}));               // into the right wall, above its gap
    for (int i = 0; i < 200; ++i) s.step(1, 1);
    CHECK(s.pos.x <= 2.0 - s.cfg().robot_radius + 1e-6);
    CHECK(s.info().wall_hits == 1);                          // one event for a long contact
    CHECK(s.info().steps_touching_wall > 50);
}

static void t_wall_blocks_robot() {
    Simulator s(quiet());
    s.reset(scene(0.6, 0.9, 0, {{0.3, 0.3}}));               // into the stem of the T
    for (int i = 0; i < 100; ++i) s.step(1, 1);
    CHECK(s.pos.x <= s.arena().t_rects[1].x0 - s.cfg().robot_radius + 1e-6);
}

static void robot_pushes_bucket() {
    Simulator s(quiet());
    s.reset(scene(0.4, 0.4, 0, {{0.6, 0.4}}));
    for (int i = 0; i < 40; ++i) s.step(1, 1);
    CHECK(s.buckets[0].x > 0.75);
    CHECK((s.buckets[0] - s.pos).norm() >= s.cfg().robot_radius + s.cfg().bucket_radius - 1e-6);
    CHECK(s.info().bucket_contacts >= 1);
}

static void bucket_cannot_cross_wall() {
    Simulator s(quiet());
    s.reset(scene(0.3, 1.6, PI, {{0.15, 1.6}}));             // into the left wall, above the gap
    for (int i = 0; i < 100; ++i) s.step(1, 1);
    CHECK(s.buckets[0].x >= s.cfg().bucket_radius - 1e-6);
    CHECK(s.info().buckets_out == 0);
}

static void bucket_out_through_gap() {
    Simulator s(quiet());
    s.reset(scene(1.0, 0.35, -PI / 2, {{1.0, 0.2}}));        // straight down through the bottom gap
    while (!s.done) s.step(1, 1);
    Info in = s.info();
    CHECK(in.buckets_out == 1);
    CHECK(in.terminated_by == "all_out");
    CHECK(in.bucket_out_times[0] > 0 && in.bucket_out_times[0] < 5);
}

static void bucket_against_wall_stays_in() {
    Simulator s(quiet());
    s.reset(scene(0.3, 0.35, -PI / 2, {{0.3, 0.2}}));        // bottom wall, far from the gap
    for (int i = 0; i < 100; ++i) s.step(1, 1);
    CHECK(s.info().buckets_out == 0);
}

static void robot_leaving_ends_episode() {
    Simulator s(quiet());
    s.reset(scene(1.0, 0.3, -PI / 2, {{1.5, 1.7}}));
    while (!s.done) s.step(1, 1);
    CHECK(s.terminated_by == "robot_left");
}

static void time_limit() {
    Config c = quiet();
    c.episode_time = 2.0;
    Simulator s(c);
    s.reset(scene(0.5, 0.5, 0, {{1.8, 1.8}}));
    int n = 0;
    while (!s.done) { s.step(0, 0); ++n; }
    CHECK(n == 40 && s.terminated_by == "time_limit");
}

// ---------------------------------------------------------------- pushing plate
static Vec2 bucket_in_robot_frame(const Simulator& s) {
    Vec2 rel = s.buckets[0] - s.pos;
    return {std::cos(s.theta) * rel.x + std::sin(s.theta) * rel.y, -std::sin(s.theta) * rel.x + std::cos(s.theta) * rel.y};
}

static void plate_keeps_bucket_in_front_when_turning() {
    for (bool enabled : {true, false}) {
        Config c = quiet();
        c.plate_enabled = enabled;
        Simulator s(c);
        s.reset(scene(0.4, 0.4, 0, {{0.55, 0.4}}));
        for (int i = 0; i < 60; ++i) s.step(1.0, 0.6);           // 3 s of a right turn
        Vec2 rel = bucket_in_robot_frame(s);
        if (enabled) CHECK(rel.x > 0.12 && std::abs(rel.y) < 0.04);   // still in the hollow of the plate
        else CHECK(rel.x < 0);                                        // without plate it slid off
    }
}

static void plate_pushes_bucket_out_through_gap() {
    Simulator s(quiet());
    s.reset(scene(1.0, 0.45, -PI / 2, {{1.0, 0.31}}));
    while (!s.done) s.step(1, 1);
    CHECK(s.terminated_by == "all_out");
}

static double plate_wall_penetration(const Simulator& s) {
    double worst = -INF;
    for (Vec2 p : s.plate_points())
        for (const auto& w : s.arena().walls)
            worst = std::max(worst, s.cfg().plate_thickness / 2 - (p - closest_on_segment(p, w.a, w.b)).norm());
    return worst;
}

static void plate_never_goes_into_walls() {
    Config c = quiet();
    Simulator s(c);
    Rng r(3);
    double worst = -INF;
    for (uint64_t seed = 0; seed < 20; ++seed) {
        s.reset(generate_env(seed, c));
        for (int i = 0; i < 600 && !s.done; ++i) {
            s.step(r.uniform(-1, 1) + 0.5, r.uniform(-1, 1) + 0.5);
            worst = std::max(worst, plate_wall_penetration(s));
        }
    }
    CHECK(worst < 1e-9);
}

// The contacts must never throw the robot further than its wheels can take it in one step
// (before the sub-steps: jumps of up to 8 cm at the ends of the walls, "teleports").
static void no_jump_bigger_than_one_step() {
    Config c = quiet();
    Simulator s(c);
    Rng r(4);
    double worst = 0;
    for (uint64_t seed = 0; seed < 30; ++seed) {
        s.reset(generate_env(seed, c));
        for (int i = 0; i < 800 && !s.done; ++i) {
            Vec2 before = s.pos;
            s.step(r.uniform(-1, 1) + 0.6, r.uniform(-1, 1) + 0.6);
            worst = std::max(worst, (s.pos - before).norm());
        }
    }
    CHECK(worst <= 0.015);   // 1 cm by the wheels, a few mm more when pivoting against a wall (was up to 8 cm)
}

// Spinning on the spot with a horn of the plate against the end of a wall (edge of a gap): the robot may skid
// sideways, but slowly (contact_max_skid per step). Case seen with an evolved robot: before, it went 7 cm sideways
// in 0.25 s and left the arena.
static void spinning_against_gap_edge_skids_slowly() {
    Config c = quiet();
    Simulator s(c);
    double worst = 0;
    for (double heading : {-94.0, -100.0, -80.0}) {
        s.reset(scene(0.05, 0.982, deg2rad(heading), {{1.5, 1.5}}));   // body half in the left gap (y 0.85 - 1.15)
        for (int i = 0; i < 20 && !s.done; ++i) {                      // 1 s of spinning on the spot
            Vec2 before = s.pos;
            s.step(-1, 1);
            worst = std::max(worst, (s.pos - before).norm());
        }
    }
    CHECK(worst <= c.contact_max_skid + 1e-3);   // spinning on the spot: only the skid moves the robot
}

// A robot pressed against a wall, facing it, can still turn away (it pivots against the wall)
static void can_turn_away_from_a_wall_in_front() {
    Config c = quiet();
    Simulator s(c);
    for (double a : {0.0, 20.0}) {
        for (double spin : {1.0, -1.0}) {
            s.reset(scene(1.5, 0.5, deg2rad(a), {{0.3, 1.5}}));    // facing the right wall
            for (int i = 0; i < 60; ++i) s.step(1, 1);              // pressed against it
            const double th0 = s.theta;
            for (int i = 0; i < 20; ++i) s.step(-spin, spin);       // 1 s of spinning
            CHECK(std::abs(std::remainder(s.theta - th0, 2 * PI)) > deg2rad(60));
        }
    }
}

// wheel odometry: distance driven forwards and backwards (used by the reverse penalty of the fitness)
static void odometry_forward_backward() {
    Config c = quiet();
    Simulator s(c);
    s.reset(scene(1.0, 0.5, 0.0, {{0.3, 1.8}}));
    for (int i = 0; i < 20; ++i) s.step(-1, -1);                // 1 s backwards at v_max
    for (int i = 0; i < 10; ++i) s.step(1, 1);                  // 0.5 s forwards
    for (int i = 0; i < 10; ++i) s.step(-1, 1);                 // spinning on the spot: neither
    Info in = s.info();
    CHECK(std::abs(in.distance_backward - c.v_max * 1.0) < 1e-9);
    CHECK(std::abs(in.distance_forward - c.v_max * 0.5) < 1e-9);
}

// Evolved plate: (length, bend) describes the same arc as (radius, half angle); flat plate; no plate
static void plate_from_length_and_bend() {
    Config a = quiet();                                          // default: radius 0.08, +-70 deg
    Config b = quiet();
    b.plate_length = a.plate_radius * deg2rad(2 * a.plate_half_angle_deg);   // arc length = R * total angle
    b.plate_bend_deg = 2 * a.plate_half_angle_deg;
    auto pa = plate_local_points(a), pb = plate_local_points(b);
    CHECK(pa.size() == pb.size());
    double worst = 0;
    for (size_t i = 0; i < pa.size() && i < pb.size(); ++i) worst = std::max(worst, (pa[i] - pb[i]).norm());
    CHECK(worst < 1e-12);
    Config f = quiet();
    f.plate_length = 0.30; f.plate_bend_deg = 0;                 // flat plate 30 cm wide, just in front of the body
    auto pf = plate_local_points(f);
    CHECK(near(pf.front().x, f.robot_radius + f.plate_gap) && near(pf.back().x, pf.front().x));
    CHECK(near(pf.back().y - pf.front().y, 0.30));
    Config n = quiet();
    n.plate_length = 0;                                          // no plate: the robot is a plain disc
    CHECK(near(footprint_radius(n), n.robot_radius));
    Simulator s(n);
    s.reset(scene(1.0, 0.5, 0.0, {{1.25, 0.5}}));                // a bucket 25 cm ahead
    for (int i = 0; i < 40 && !s.done; ++i) s.step(1, 1);        // the body itself pushes it
    CHECK(s.buckets[0].x > 1.3);
}

// layout_footprint: a robot with another plate gets exactly the layouts of the reference robot
static void same_layouts_with_another_plate() {
    Config ref;
    Config other;
    other.plate_length = 0.16; other.plate_bend_deg = 35;           // flatter, smaller plate: smaller footprint
    other.layout_footprint = footprint_radius(ref);
    bool same = true, differ_without = false;
    for (uint64_t seed = 0; seed < 50; ++seed) {
        EnvSpec a = generate_env(seed, ref), b = generate_env(seed, other);
        same = same && (a.robot_pos - b.robot_pos).norm() == 0 && a.buckets.size() == b.buckets.size();
        for (size_t i = 0; same && i < a.buckets.size(); ++i) same = (a.buckets[i] - b.buckets[i]).norm() == 0;
        Config free = other;
        free.layout_footprint = -1;
        EnvSpec c = generate_env(seed, free);
        differ_without = differ_without || (c.robot_pos - a.robot_pos).norm() > 0;
    }
    CHECK(same);
    CHECK(differ_without);                                         // the option is needed
}

// ---------------------------------------------------------------- sensors
static void ir_sees_wall_only_when_close() {
    Simulator s(quiet());
    auto o = s.reset(scene(0.4, 1.8, PI / 2, {{0.3, 0.3}})); // facing the top wall, 0.12 m away
    CHECK(o[0] > 0.3 && o[7] > 0.3);
    CHECK(o[3] == 0 && o[4] == 0);
    o = s.reset(scene(0.5, 0.5, 0, {{1.8, 1.8}}));          // open space
    for (int i = 0; i < 8; ++i) CHECK(o[i] == 0);
}

static void light_front_left_front_right() {
    Simulator s(quiet());
    auto f = s.reset(scene(0.4, 1.6, deg2rad(135), {{1.8, 0.2}}));
    auto a = s.reset(scene(0.4, 1.6, deg2rad(-45), {{1.8, 0.2}}));
    CHECK(std::min(f[8], f[9]) > std::max(a[8], a[9]));
    auto n = s.reset(scene(1.0, 1.6, PI / 2, {{1.8, 0.2}}));   // lamp ahead-left
    CHECK(n[8] > n[9]);                                         // index 8 = front-left
    auto w = s.reset(scene(1.0, 1.6, PI, {{1.8, 0.2}}));       // lamp ahead-right
    CHECK(w[9] > w[8]);                                         // index 9 = front-right
}

static void t_wall_does_not_hide_light_by_default() {
    auto lit = Simulator(quiet()).reset(scene(0.85, 1.0, deg2rad(110), {{1.8, 0.2}}));   // below the bar
    CHECK(std::min(lit[8], lit[9]) > 0.1);
    Config c = quiet();
    c.light_occlusion = true;
    auto dark = Simulator(c).reset(scene(0.85, 1.0, deg2rad(110), {{1.8, 0.2}}));
    CHECK(near(dark[8], c.light_ambient) && near(dark[9], c.light_ambient));
}

static void single_front_camera_35_degrees_50_cm() {
    Config c = quiet();
    CHECK(c.n_inputs() == 11);
    Simulator s(c);
    const Vec2 robot{0.3, 0.4}, cam_pos = robot + Vec2(c.robot_radius, 0);   // robot facing +x
    // reading with one bucket at `dist` (centre) and `angle` (deg) from the camera
    auto cam = [&](double angle, double dist, double heading = 0) {
        return s.reset(scene(robot.x, robot.y, heading, {cam_pos + dir(deg2rad(angle)) * dist}))[10];
    };
    CHECK(cam(0, 0.25) > 0.5);                        // close, straight ahead
    CHECK(cam(12, 0.3) > 0);                          // inside +-17.5 deg
    CHECK(cam(30, 0.3) == 0);                         // outside the field of view
    CHECK(cam(0, 0.50) > 0);                          // surface 45 cm away: seen
    CHECK(cam(0, 0.65) == 0);                         // surface 60 cm away: beyond 50 cm
    CHECK(cam(0, 0.3, PI / 2) == 0);                  // robot turned away
    CHECK(cam(35.0 / 8 / 2, 0.5) > 0);                // between two rays, at the edge of the range
    CHECK(s.reset(scene(0.75, 1.0, 0, {{1.15, 1.0}}))[10] == 0);   // 27 cm away but behind the stem of the T
}

// 4 extra long-range front IR (experiment J): one input per sensor, and a narrow beam sees a bucket far ahead
static void twelve_ir_sensors() {
    Config c = quiet();
    c.ir_angles_deg = {5, 20, 35, 45, 90, 150, -150, -90, -45, -35, -20, -5};
    c.ir_ranges = {2, 2, 2, 0.2, 0.2, 0.2, 0.2, 0.2, 0.2, 2, 2, 2};
    c.ir_cone_half_angles_deg = {1, 1, 1, 10, 10, 10, 10, 10, 10, 1, 1, 1};
    CHECK(c.n_inputs() == 15);
    Simulator s(c);
    const Vec2 robot{0.4, 0.4};                                    // facing +x, away from the T
    auto o = s.reset(scene(robot.x, robot.y, 0, {robot + dir(deg2rad(5)) * 0.8}));
    CHECK(int(o.size()) == 15);
    CHECK(o[0] > 0.4);                                             // +5 deg sensor: bucket 80 cm away
    CHECK(o[11] < o[0]);                                           // -5 deg sensor misses it (sees farther)
}

static void observation_range() {
    Config c;
    Simulator s(c);
    Rng r(1);
    auto o = s.reset(generate_env(5, c));
    for (int i = 0; i < 300 && !s.done; ++i) {
        CHECK(int(o.size()) == c.n_inputs());
        for (double v : o) CHECK(v >= 0 && v <= 1);
        o = s.step(r.uniform(-1, 1), r.uniform(-1, 1));
    }
}

// ---------------------------------------------------------------- layouts and reproducibility
static void layouts_valid() {
    Config c;
    Arena ar = Arena::from_config(c);
    bool seen[16] = {};
    for (uint64_t seed = 0; seed < 200; ++seed) {
        EnvSpec e = generate_env(seed, c);
        int n = int(e.buckets.size());
        CHECK(n >= c.n_buckets_min && n <= c.n_buckets_max);
        seen[n] = true;
        for (size_t i = 0; i < e.buckets.size(); ++i) {
            CHECK((e.buckets[i] - e.robot_pos).norm() >= c.robot_radius + c.bucket_radius);
            for (size_t j = i + 1; j < e.buckets.size(); ++j) CHECK((e.buckets[i] - e.buckets[j]).norm() >= 2 * c.bucket_radius);
            for (const auto& w : ar.walls) CHECK((e.buckets[i] - closest_on_segment(e.buckets[i], w.a, w.b)).norm() >= c.bucket_radius);
            CHECK(ar.inside(e.buckets[i]));
        }
        for (const auto& w : ar.walls) CHECK((e.robot_pos - closest_on_segment(e.robot_pos, w.a, w.b)).norm() >= c.robot_radius);
        Simulator s(c);                                       // the plate overlaps nothing at the start either
        s.reset(e);
        CHECK(plate_wall_penetration(s) <= 0);
        auto pts = s.plate_points();
        for (Vec2 b : e.buckets)
            for (size_t k = 0; k + 1 < pts.size(); ++k)
                CHECK((b - closest_on_segment(b, pts[k], pts[k + 1])).norm() >= c.bucket_radius + c.plate_thickness / 2);
    }
    for (int n = c.n_buckets_min; n <= c.n_buckets_max; ++n) CHECK(seen[n]);
}

static void same_seed_same_trajectory() {
    Config c;
    EnvSpec a = generate_env(42, c), b = generate_env(42, c);
    CHECK(a.robot_pos.x == b.robot_pos.x && a.buckets.size() == b.buckets.size());
    auto run = [&] {
        Simulator s(c);
        Rng r(0);
        s.reset(generate_env(42, c));
        std::vector<double> trace;
        for (int i = 0; i < 200 && !s.done; ++i) {
            s.step(r.uniform(-1, 1), r.uniform(-1, 1));
            trace.insert(trace.end(), {s.pos.x, s.pos.y, s.theta});
        }
        return trace;
    };
    CHECK(run() == run());
}

static void config_json() {
    const char* path = "test_cfg.json";
    if (FILE* f = std::fopen(path, "w")) {
        std::fputs("{\"_comment\": \"x\", \"simulator\": {\"v_max\": 0.25, \"gap_centres\": [0.25, 0.5, 0.75, 0.5],"
                   " \"light_occlusion\": false, \"oops\": 1}}", f);
        std::fclose(f);
    }
    Config c;
    std::vector<std::string> unknown;
    CHECK(c.load_json(path, &unknown));
    CHECK(near(c.v_max, 0.25) && near(c.gap_centres[2], 0.75) && !c.light_occlusion);
    CHECK(unknown.size() == 1 && unknown[0] == "oops");
    std::remove(path);
}

// ---------------------------------------------------------------- fitness measurements
static void seen_touched_and_area() {
    Simulator s(quiet());
    s.reset(scene(0.3, 0.4, 0, {{0.75, 0.4}, {0.3, 1.5}}));  // bucket 0 ahead (seen), bucket 1 far to the left
    Info in = s.info();
    CHECK(in.bucket_seen[0] && !in.bucket_seen[1]);
    CHECK(!in.bucket_touched[0] && !in.bucket_touched[1]);
    CHECK(near(in.area_covered, 1.0 / 100));                  // one cell of a 10 x 10 grid
    for (int i = 0; i < 40; ++i) s.step(1, 1);                // drive 0.4 m forward into bucket 0
    in = s.info();
    CHECK(in.bucket_touched[0] && !in.bucket_touched[1]);
    CHECK(in.area_covered >= 3.0 / 100);                       // crossed at least 2 more cells
    CHECK(in.bucket_seen[0] && !in.bucket_seen[1]);            // seen stays true once set
}

static void camera_can_be_disabled() {
    Config c = quiet();
    Simulator on(c);
    auto o1 = on.reset(scene(0.3, 0.4, 0, {{0.6, 0.4}}));     // a bucket 0.3 m straight ahead
    CHECK(o1.back() > 0.2);                                     // the camera is the last input
    c.camera_enabled = false;
    Simulator off(c);
    auto o2 = off.reset(scene(0.3, 0.4, 0, {{0.6, 0.4}}));
    CHECK(o2.back() == 0.0);                                    // disconnected: always 0
    CHECK(off.info().bucket_seen[0]);                           // the fitness measure is unchanged
    CHECK(o2.size() == o1.size());                              // same number of inputs: same genome
}

static void camera_input_can_be_removed() {
    Config c = quiet();
    c.camera_enabled = false;
    c.camera_input = false;
    CHECK(c.n_inputs() == 10);                                  // 8 IR + 2 light, no camera
    Simulator s(c);
    auto o = s.reset(scene(0.3, 0.4, 0, {{0.6, 0.4}}));
    CHECK(int(o.size()) == 10);
    CHECK(s.info().bucket_seen[0]);                             // the fitness measure is unchanged
}

static void gap_distances() {
    Simulator s(quiet());
    s.reset(scene(1.0, 0.45, -PI / 2, {{1.0, 0.31}}));        // bucket 0.31 m above the bottom gap centre (1, 0)
    Info in = s.info();
    CHECK(near(in.bucket_gap_dist_start[0], 0.31, 1e-9));
    for (int i = 0; i < 10; ++i) s.step(1, 1);                 // push it 0.1 m towards the gap
    in = s.info();
    CHECK(in.bucket_gap_dist_now[0] < 0.31 - 0.05);
    CHECK(near(in.bucket_gap_dist_start[0], 0.31, 1e-9));      // the start value does not change
}

int main() {
    const std::vector<std::pair<const char*, std::function<void()>>> tests = {
        {"geometry", geometry}, {"straight_line", straight_line}, {"turn_on_the_spot", turn_on_the_spot},
        {"arc_matches_small_steps", arc_matches_small_steps}, {"wall_stops_robot", wall_stops_robot},
        {"t_wall_blocks_robot", t_wall_blocks_robot}, {"robot_pushes_bucket", robot_pushes_bucket},
        {"bucket_cannot_cross_wall", bucket_cannot_cross_wall}, {"bucket_out_through_gap", bucket_out_through_gap},
        {"bucket_against_wall_stays_in", bucket_against_wall_stays_in}, {"robot_leaving_ends_episode", robot_leaving_ends_episode},
        {"time_limit", time_limit},
        {"plate_keeps_bucket_in_front_when_turning", plate_keeps_bucket_in_front_when_turning},
        {"plate_pushes_bucket_out_through_gap", plate_pushes_bucket_out_through_gap},
        {"plate_never_goes_into_walls", plate_never_goes_into_walls},
        {"seen_touched_and_area", seen_touched_and_area},
        {"gap_distances", gap_distances}, {"camera_can_be_disabled", camera_can_be_disabled}, {"ir_sees_wall_only_when_close", ir_sees_wall_only_when_close},
        {"light_front_left_front_right", light_front_left_front_right},
        {"t_wall_does_not_hide_light_by_default", t_wall_does_not_hide_light_by_default},
        {"single_front_camera_35_degrees_50_cm", single_front_camera_35_degrees_50_cm},
        {"twelve_ir_sensors", twelve_ir_sensors},
        {"same_layouts_with_another_plate", same_layouts_with_another_plate},
        {"plate_from_length_and_bend", plate_from_length_and_bend},
        {"odometry_forward_backward", odometry_forward_backward},
        {"no_jump_bigger_than_one_step", no_jump_bigger_than_one_step},
        {"spinning_against_gap_edge_skids_slowly", spinning_against_gap_edge_skids_slowly},
        {"can_turn_away_from_a_wall_in_front", can_turn_away_from_a_wall_in_front},
        {"camera_input_can_be_removed", camera_input_can_be_removed},
        {"observation_range", observation_range}, {"layouts_valid", layouts_valid},
        {"same_seed_same_trajectory", same_seed_same_trajectory}, {"config_json", config_json},
    };
    int failed_tests = 0;
    for (const auto& [name, fn] : tests) {
        int before = g_fail;
        fn();
        bool ok = g_fail == before;
        failed_tests += !ok;
        std::printf("%s %s\n", ok ? "ok  " : "FAIL", name);
    }
    std::printf("%d/%zu passed\n", int(tests.size()) - failed_tests, tests.size());

    // speed: random wheel commands, full 60-s episodes
    Config c;
    Simulator s(c);
    Rng r(0);
    long steps = 0;
    auto t0 = std::chrono::steady_clock::now();
    for (int e = 0; e < 50; ++e) {
        s.reset(generate_env(e, c));
        double l = 0.6, rr = 0.6;
        while (!s.done) {
            l = 0.9 * l + 0.1 * r.uniform(-1, 1) + 0.03;
            rr = 0.9 * rr + 0.1 * r.uniform(-1, 1) + 0.03;
            s.step(l, rr);
            ++steps;
        }
    }
    double sec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    std::printf("speed: %.0f steps/s, %.4f s per 60-s episode (single core)\n", steps / sec, sec / 50 * c.n_steps() * 50 / steps);
    return failed_tests ? 1 : 0;
}
