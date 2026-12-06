// Simulator core for Task Sheet 1 (bucket-clearing robot), C++17, no dependencies.
//
// Contents: arena (walls, gaps, light, T-wall), pushable buckets, a
// differential-drive robot with noisy sensors and motors, seeded environment
// generation. No controller, no evolutionary algorithm, no fitness function:
// Simulator::info() only reports raw facts.
//
// Same model as the Python package evorob_sim (same parameters, same
// formulas). The random generator is different (std::mt19937_64 here, NumPy's
// PCG64 there), so a given seed does NOT give the same layout in both.
#pragma once

#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <random>
#include <string>
#include <vector>

namespace sim {

constexpr double PI = 3.14159265358979323846;
constexpr double INF = std::numeric_limits<double>::infinity();
inline double deg2rad(double d) { return d * PI / 180.0; }

// ------------------------------------------------------------------ 2-D vector
struct Vec2 {
    double x = 0, y = 0;
    Vec2() = default;
    Vec2(double x_, double y_) : x(x_), y(y_) {}
    Vec2 operator+(Vec2 o) const { return {x + o.x, y + o.y}; }
    Vec2 operator-(Vec2 o) const { return {x - o.x, y - o.y}; }
    Vec2 operator*(double k) const { return {x * k, y * k}; }
    Vec2& operator+=(Vec2 o) { x += o.x; y += o.y; return *this; }
    Vec2& operator-=(Vec2 o) { x -= o.x; y -= o.y; return *this; }
    double dot(Vec2 o) const { return x * o.x + y * o.y; }
    double cross(Vec2 o) const { return x * o.y - y * o.x; }   // z of the 3-D cross product
    double norm() const { return std::sqrt(x * x + y * y); }
};
inline Vec2 dir(double angle) { return {std::cos(angle), std::sin(angle)}; }

// ------------------------------------------------------------------ configuration
// "task sheet" = value from the scenario table; "choice" = not fixed by the
// task sheet, the team must justify it in the report.
struct Config {
    // arena
    double arena_size = 2.0;                              // task sheet
    double gap_width = 0.30;                              // task sheet
    std::array<double, 4> gap_centres{0.5, 0.5, 0.5, 0.5}; // fraction of each side: bottom, right, top, left
    Vec2 light_pos{0.05, 1.95};                           // top-left corner (Figure 1)
    double t_bar_length = 0.8, t_stem_length = 0.5, t_thickness = 0.05;   // task sheet
    Vec2 t_centre{1.0, 1.0};                              // bar on top, stem down (Figure 1)
    // buckets
    double bucket_radius = 0.05;                          // task sheet
    int n_buckets_min = 3, n_buckets_max = 7;             // task sheet
    // robot
    double robot_radius = 0.08;                           // task sheet
    double wheel_base = 0.14;                             // choice
    double v_max = 0.20;                                  // choice (m/s)
    // pushing plate (choice): thin curved plate in front of the body, hollow side facing forward,
    // so a pushed bucket stays in front instead of sliding off sideways. See plate_local_points().
    bool plate_enabled = true;
    double plate_radius = 0.08;                           // radius of the arc (a 0.05 bucket fits in the hollow)
    double plate_half_angle_deg = 70.0;                   // arc spans +-70 deg -> about 15 cm wide
    double plate_gap = 0.005;                             // body front -> middle of the plate
    double plate_thickness = 0.008;
    int plate_segments = 6;                               // the arc is simulated as 6 straight pieces
    // Other way to give the same arc (evolved plate, ea key evolve_plate): its LENGTH along the arc and its total
    // BEND angle. bend 0 = flat plate, 180 = half circle; length 0 = no plate. Used when plate_length >= 0
    // (then plate_radius and plate_half_angle_deg are ignored); the default plate is length 0.195, bend 140.
    double plate_length = -1;                             // m, < 0: use plate_radius / plate_half_angle_deg
    double plate_bend_deg = 140.0;
    // measurements for the fitness (they do not change the physics)
    double coverage_cell = 0.20;                          // size of the grid cells used to measure the area covered
    // time
    double episode_time = 60.0;                           // task sheet
    double dt = 0.05;                                     // choice (20 Hz)
    bool end_if_robot_leaves = true;                      // choice
    // environment generation
    double spawn_clearance = 0.03, robot_bucket_clearance = 0.05;
    // Radius of the robot (body + plate) used to GENERATE the layouts. < 0: the robot of this configuration. Set it to
    // the reference robot's (0.160830...) to give a robot with another plate exactly the same layouts (fair comparison).
    double layout_footprint = -1;
    // physics
    int contact_iterations = 4;
    // Sub-steps near obstacles: one step (dt) is cut so that no point of the robot or of its plate moves more than
    // contact_max_move between two contact resolutions. Without them, a horn of the plate (8 mm thick) could jump over
    // the end of a wall in one step (up to ~3.4 cm when driving and turning), and the correction then threw the robot
    // several cm ("teleport"). 0 = no sub-steps (the physics of the runs before experiment J).
    double contact_max_move = 0.002;
    // Sideways skid allowed per step when the plate turns against something that cannot give way (with sub-steps
    // only). Up to this distance the wheels skid and the robot turns; beyond it, the rest of the turn is blocked for
    // this step. 0 = the turn is always blocked (first version of physics 2: robots hooked on the end of a wall
    // could stay stuck for minutes, the reactive network giving the same command again and again).
    double contact_max_skid = 0.003;
    double robot_push_share = 0.15;                       // robot takes 15 % of a robot-bucket overlap
    // IR (angles: 0 = ahead, positive = left)
    std::vector<double> ir_angles_deg{15, 45, 90, 150, -150, -90, -45, -15};
    double ir_range = 0.20, ir_cone_half_angle_deg = 10.0;
    // Optional, one value per sensor (same order as ir_angles_deg), e.g. long-range, narrow-beam front
    // sensors. Empty: every sensor uses ir_range / ir_cone_half_angle_deg.
    std::vector<double> ir_ranges, ir_cone_half_angles_deg;
    int ir_rays_per_sensor = 3;
    double ir_noise_std = 0.02;
    // light sensors (left, right)
    std::array<double, 2> light_angles_deg{40, -40};     // front-left, front-right (task sheet)
    double light_ref_distance = 0.6, light_ambient = 0.02;
    bool light_occlusion = false;                         // choice: the T-wall does not hide the lamp
    double light_noise_std = 0.02;
    // bucket camera
    // bucket camera (choice): ONE front camera, 35 deg field of view, one value.
    // camera_enabled = false: the camera always reads 0 (ablation experiment: the robot cannot tell a bucket from a
    // wall). The input stays, so the network and the genome do not change. The fitness term "buckets seen" is a
    // measure of the experimenter, not a sensor: it is still computed in the same camera cone.
    bool camera_enabled = true;
    // camera_input = false: the camera is not an input of the network at all (n_inputs() is one smaller, so the
    // genome is shorter). The fitness term "buckets seen" is still computed in the camera cone, as above.
    bool camera_input = true;
    // 9 rays = 4.4 deg apart < ~10 deg covered by a bucket at 0.5 m: no bucket slips between rays.
    double cam_fov_deg = 35.0;
    int cam_sectors = 1, cam_rays_per_sector = 9;
    double cam_range = 0.50, cam_noise_std = 0.02;      // choice: sees buckets up to 50 cm ahead
    // motors
    double motor_noise_std = 0.05;                        // per step, fraction of v_max
    double motor_bias_std = 0.03;                         // per episode, fraction of v_max

    int n_inputs() const { return int(ir_angles_deg.size()) + 2 + (camera_input ? cam_sectors : 0); }
    double ir_range_of(size_t i) const { return i < ir_ranges.size() ? ir_ranges[i] : ir_range; }
    double ir_cone_of(size_t i) const {
        return i < ir_cone_half_angles_deg.size() ? ir_cone_half_angles_deg[i] : ir_cone_half_angle_deg;
    }
    int n_steps() const { return int(std::lround(episode_time / dt)); }

    // Reads the same JSON file as the Python version (config_example.json).
    // Known keys are applied, unknown keys are listed in `unknown`.
    // Returns false if the file cannot be read.
    bool load_json(const std::string& path, std::vector<std::string>* unknown = nullptr);
};

// ------------------------------------------------------------------ random numbers
// Small wrapper so that every random draw goes through one seeded generator.
struct Rng {
    std::mt19937_64 g;
    bool has_spare = false;
    double spare = 0;
    explicit Rng(uint64_t seed = 0) : g(seed) {}
    double uniform01() { return double(g() >> 11) * 0x1.0p-53; }   // 53 random bits in [0, 1)
    double uniform(double a, double b) { return a + (b - a) * uniform01(); }
    int integer(int lo, int hi) { return lo + int(uniform01() * (hi - lo + 1)); }   // lo..hi inclusive
    double normal(double mean, double std);                         // Box-Muller
};

// ------------------------------------------------------------------ geometry
// Closest point of segment [a, b] to p (projection clamped to the segment).
Vec2 closest_on_segment(Vec2 p, Vec2 a, Vec2 b);
// Distance along the ray o + t u (u unit) to segment [a, b], INF if missed.
double ray_segment(Vec2 o, Vec2 u, Vec2 a, Vec2 b);
// Distance along the ray to the circle (c, r), INF if missed, 0 if o is inside.
double ray_circle(Vec2 o, Vec2 u, Vec2 c, double r);

// ------------------------------------------------------------------ arena
struct Segment { Vec2 a, b; bool t_wall; };
struct Rect { double x0, y0, x1, y1; };
struct Gap { int side; double s0, s1; };   // side: 0 bottom, 1 right, 2 top, 3 left; s in metres along the side

struct Arena {
    double size = 2.0;
    std::vector<Segment> walls;   // outer walls (split around the gaps) + 8 edges of the T
    std::vector<Gap> gaps;
    std::vector<Rect> t_rects;    // bar, stem
    Vec2 light;
    static Arena from_config(const Config& c);
    bool inside(Vec2 p) const { return p.x >= 0 && p.x <= size && p.y >= 0 && p.y <= size; }
    Vec2 gap_centre(const Gap& g) const;
    // Distance from p to the centre of the nearest gap.
    double distance_to_nearest_gap(Vec2 p) const;
};

// ------------------------------------------------------------------ layouts
struct EnvSpec {
    uint64_t seed = 0;
    Vec2 robot_pos;
    double robot_theta = 0;
    std::vector<Vec2> buckets;
    uint64_t noise_seed = 0;   // seed of the sensor/motor noise during the episode (= seed by default)
};
// Random layout fully determined by `seed`. n_buckets < 0: drawn in [min, max].
EnvSpec generate_env(uint64_t seed, const Config& c, int n_buckets = -1);

// ------------------------------------------------------------------ pushing plate
// Robot frame (x forward, y left): arc centre C = (robot_radius + plate_gap + R, 0),
// points p(phi) = C + R (-cos phi, sin phi), phi in [-phi_max, phi_max]: the middle of the
// plate is just in front of the body and the two ends ("horns") reach further forward.
// Assumption: the plate is low, the sensors see over it (it does not block any ray).
std::vector<Vec2> plate_local_points(const Config& c);
// Radius of the smallest circle around the robot centre containing the body and the plate.
double footprint_radius(const Config& c);

// ------------------------------------------------------------------ sensors
struct Observation {
    std::vector<double> ir;         // 8 values
    std::array<double, 2> light{};  // left, right
    std::vector<double> cam;        // cam_sectors values (1 by default; with more, sector 0 = leftmost)
    std::vector<double> vector() const;   // [ir..., light..., cam...], the controller input
};

class Sensors {
public:
    Sensors(const Config& c, const Arena& a);
    // `buckets`: only the buckets still in the arena.
    Observation read(Vec2 pos, double theta, const std::vector<Vec2>& buckets, Rng& rng) const;
    std::array<double, 2> light(Vec2 pos, double theta, Rng& rng) const;
    // Light reaching point p from the lamp, ignoring sensor orientation (for display only).
    double light_at(Vec2 p) const;
    // Indices (in `buckets`) of the buckets the camera sees right now: first object hit by at least
    // one camera ray, within range. Exact geometry, no noise (used to measure the fitness).
    std::vector<int> visible_buckets(Vec2 pos, double theta, const std::vector<Vec2>& buckets) const;

private:
    const Config& c_;
    const Arena& a_;
    std::vector<double> ir_ray_dirs_, ir_ray_mount_, cam_ray_dirs_;
    // first object hit along a ray: distance, whether it is a bucket, and which one (-1 for a wall)
    double cast(Vec2 o, Vec2 u, const std::vector<Vec2>& buckets, bool* is_bucket, int* bucket_index = nullptr) const;
    bool shadowed(Vec2 p, Vec2 u, double d) const;
};

// ------------------------------------------------------------------ simulator
struct Info {
    double time = 0;
    int step = 0;
    bool done = false;
    std::string terminated_by;   // "", "all_out", "robot_left", "time_limit"
    int n_buckets = 0, buckets_out = 0;
    std::vector<double> bucket_out_times;   // NaN while the bucket is in
    int wall_hits = 0, bucket_contacts = 0, steps_touching_wall = 0;
    int steps_reversing = 0;                     // steps driving backwards (mean wheel speed below -10 % of v_max)
    // wheel odometry (what encoders on the wheels would give): distance driven forwards and backwards, i.e. the
    // sum over the steps of max(v, 0) dt and max(-v, 0) dt, v = mean speed of the two wheels (+ = forwards)
    double distance_forward = 0, distance_backward = 0;
    double distance_travelled = 0;
    bool robot_inside = true;
    // Facts for the fitness (report, Task 2). Exact values, not the noisy sensor readings.
    std::vector<bool> bucket_seen;               // bucket has been in the camera's view at least once
    std::vector<bool> bucket_touched;            // bucket has been touched by the robot (body or plate) at least once
    std::vector<double> bucket_gap_dist_start;   // distance from the bucket to the nearest gap centre, at the start
    std::vector<double> bucket_gap_dist_now;     // same, now (for a bucket that is out: when it left)
    double area_covered = 0;                     // fraction of the grid cells (coverage_cell) the robot centre entered
};

class Simulator {
public:
    explicit Simulator(const Config& c = Config());
    Simulator(const Simulator&) = delete;              // sensors_ keeps references to cfg_ and arena_
    Simulator& operator=(const Simulator&) = delete;
    std::vector<double> reset(const EnvSpec& env);          // returns the first observation vector
    std::vector<double> step(double left, double right);    // wheel commands in [-1, 1]
    Info info() const;

    const Config& cfg() const { return cfg_; }
    const Arena& arena() const { return arena_; }
    const Sensors& sensors() const { return sensors_; }
    const Observation& obs() const { return obs_; }
    const EnvSpec& env() const { return env_; }
    // plate polyline in world coordinates (plate_segments + 1 points), robot at `robot` with heading theta
    std::vector<Vec2> plate_points(Vec2 robot) const;
    std::vector<Vec2> plate_points() const { return plate_points(pos); }

    // state (read by the viewer and the tests)
    Vec2 pos;
    double theta = 0;
    std::vector<Vec2> buckets;
    std::vector<bool> active;
    double t = 0;
    int k = 0;
    bool done = false;
    std::string terminated_by;
    std::array<double, 2> wheel_speeds{};

private:
    Config cfg_;
    Arena arena_;
    Sensors sensors_;
    EnvSpec env_;
    Rng rng_;
    Observation obs_;
    std::array<double, 2> motor_bias_{};
    std::vector<double> out_time_;
    int wall_hits_ = 0, bucket_contacts_ = 0, steps_touching_wall_ = 0, steps_reversing_ = 0;
    double dist_forward_ = 0, dist_backward_ = 0;
    double distance_ = 0;
    bool was_on_wall_ = false;
    std::vector<bool> was_on_bucket_;
    std::vector<char> wall_carry_;               // bucket still against a wall after the last contact pass (corner)
    // fitness measurements
    std::vector<bool> seen_, touched_;
    std::vector<double> gap_dist_start_;
    std::vector<bool> visited_;                  // grid of grid_n_ x grid_n_ cells
    int grid_n_ = 1;
    void mark_seen();
    void mark_visited();

    void move_robot(double vl, double vr, double dt);
    int substeps(double vl, double vr) const;
    Vec2 turn_push() const;
    Vec2 wall_correction(Vec2 p, double r) const;
    Vec2 plate_wall_correction(Vec2 robot, double extra = 0.0) const;
    std::vector<Vec2> plate_local_;
    double footprint_ = 0;
    void solve_contacts();
    void update_events();
    std::vector<Vec2> active_buckets() const;
};

}  // namespace sim
