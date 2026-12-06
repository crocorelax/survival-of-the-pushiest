// Implementation of the simulator core. See sim.hpp for the overview and
// EXPLICATION_FR.md for a walkthrough of every part.
#include "sim.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace sim {

static double clip(double v, double lo, double hi) { return std::max(lo, std::min(hi, v)); }
static double wrap_angle(double a) { return std::fmod(std::fmod(a + PI, 2 * PI) + 2 * PI, 2 * PI) - PI; }

// =================================================================== random numbers
double Rng::normal(double mean, double std) {
    if (std == 0) return mean;
    if (has_spare) { has_spare = false; return mean + std * spare; }
    // Box-Muller: two uniforms -> two independent standard normal values
    double u1 = 1.0 - uniform01(), u2 = uniform01();   // u1 in (0, 1] so log(u1) is finite
    double r = std::sqrt(-2.0 * std::log(u1));
    spare = r * std::sin(2 * PI * u2);
    has_spare = true;
    return mean + std * r * std::cos(2 * PI * u2);
}

// =================================================================== geometry
Vec2 closest_on_segment(Vec2 p, Vec2 a, Vec2 b) {
    Vec2 ab = b - a;
    double t = clip((p - a).dot(ab) / std::max(ab.dot(ab), 1e-12), 0.0, 1.0);
    return a + ab * t;
}

double ray_segment(Vec2 o, Vec2 u, Vec2 a, Vec2 b) {
    // Solve o + t u = a + s (b - a) with 2-D cross products.
    Vec2 e = b - a, w = a - o;
    double denom = u.cross(e);
    if (std::abs(denom) < 1e-12) return INF;           // parallel
    double t = w.cross(e) / denom;                      // distance along the ray
    double s = w.cross(u) / denom;                      // position along the segment, 0..1
    return (t >= 0 && s >= 0 && s <= 1) ? t : INF;
}

double ray_circle(Vec2 o, Vec2 u, Vec2 c, double r) {
    // |o + t u - c|^2 = r^2  ->  t^2 + 2 b t + q = 0
    Vec2 oc = o - c;
    double b = oc.dot(u), q = oc.dot(oc) - r * r;
    if (q <= 0) return 0.0;                             // the ray starts inside the circle
    double disc = b * b - q;
    if (disc < 0) return INF;
    double t = -b - std::sqrt(disc);                    // smallest root
    return t >= 0 ? t : INF;
}

// =================================================================== arena
Arena Arena::from_config(const Config& c) {
    Arena ar;
    double L = c.arena_size, g = c.gap_width;
    ar.size = L;
    ar.light = c.light_pos;
    const Vec2 corners[4] = {{0, 0}, {L, 0}, {L, L}, {0, L}};   // sides: bottom, right, top, left
    for (int side = 0; side < 4; ++side) {
        Vec2 p0 = corners[side], p1 = corners[(side + 1) % 4];
        double centre = c.gap_centres[side] * L, s0 = centre - g / 2, s1 = centre + g / 2;
        if (!(0 <= s0 && s0 < s1 && s1 <= L)) throw std::runtime_error("gap does not fit on its wall");
        Vec2 d = (p1 - p0) * (1.0 / L);
        // the wall of this side is two segments, one on each side of the gap
        ar.walls.push_back({p0, p0 + d * s0, false});
        ar.walls.push_back({p0 + d * s1, p1, false});
        ar.gaps.push_back({side, s0, s1});
    }
    // T-wall: bar on top, stem below, both as rectangles (4 edges each) so nothing slips through
    double h = c.t_thickness + c.t_stem_length, top = c.t_centre.y + h / 2, cx = c.t_centre.x;
    Rect bar{cx - c.t_bar_length / 2, top - c.t_thickness, cx + c.t_bar_length / 2, top};
    Rect stem{cx - c.t_thickness / 2, top - h, cx + c.t_thickness / 2, top - c.t_thickness};
    for (const Rect& r : {bar, stem}) {
        Vec2 p[4] = {{r.x0, r.y0}, {r.x1, r.y0}, {r.x1, r.y1}, {r.x0, r.y1}};
        for (int i = 0; i < 4; ++i) ar.walls.push_back({p[i], p[(i + 1) % 4], true});
        ar.t_rects.push_back(r);
    }
    return ar;
}

double Arena::distance_to_nearest_gap(Vec2 p) const {
    double best = INF;
    for (const auto& g : gaps) best = std::min(best, (p - gap_centre(g)).norm());
    return best;
}

Vec2 Arena::gap_centre(const Gap& g) const {
    double m = (g.s0 + g.s1) / 2, L = size;
    const Vec2 c[4] = {{m, 0}, {L, m}, {L - m, L}, {0, L - m}};
    return c[g.side];
}

// =================================================================== layouts
static bool free_of_walls(Vec2 p, double r, const Arena& ar, double clearance) {
    for (const auto& w : ar.walls)
        if ((p - closest_on_segment(p, w.a, w.b)).norm() < r + clearance) return false;
    return true;
}

EnvSpec generate_env(uint64_t seed, const Config& c, int n_buckets) {
    // Rejection sampling: draw a candidate position, keep it only if it is free
    // ("no overlap with walls, other buckets or the robot start pose").
    Rng rng(seed);
    Arena ar = Arena::from_config(c);
    double L = c.arena_size;
    if (n_buckets < 0) n_buckets = rng.integer(c.n_buckets_min, c.n_buckets_max);
    EnvSpec env;
    env.seed = env.noise_seed = seed;
    const double rf = c.layout_footprint > 0 ? c.layout_footprint : footprint_radius(c);   // body + plate
    int tries = 0;
    do {
        env.robot_pos = {rng.uniform(rf, L - rf), rng.uniform(rf, L - rf)};
        if (++tries > 10000) throw std::runtime_error("could not place the robot");
    } while (!free_of_walls(env.robot_pos, rf, ar, c.spawn_clearance));
    env.robot_theta = rng.uniform(-PI, PI);

    double rb = c.bucket_radius;
    double min_robot = rf + rb + c.robot_bucket_clearance, min_bucket = 2 * rb + c.spawn_clearance;
    tries = 0;
    while (int(env.buckets.size()) < n_buckets) {
        if (++tries > 10000) throw std::runtime_error("could not place the buckets");
        Vec2 q{rng.uniform(rb, L - rb), rng.uniform(rb, L - rb)};
        if (!free_of_walls(q, rb, ar, c.spawn_clearance)) continue;
        if ((q - env.robot_pos).norm() < min_robot) continue;
        bool ok = true;
        for (Vec2 o : env.buckets) ok = ok && (q - o).norm() >= min_bucket;
        if (ok) env.buckets.push_back(q);
    }
    return env;
}

// =================================================================== pushing plate
// Is there a plate at all? (an evolved plate can have a length of 0)
static bool plate_present(const Config& c) { return c.plate_enabled && !(c.plate_length >= 0 && c.plate_length < 1e-3); }

std::vector<Vec2> plate_local_points(const Config& c) {
    if (c.plate_length >= 0) {
        // arc of length L and total bend B, middle point just in front of the body, hollow side forward.
        // Point at arc abscissa u (-L/2 .. L/2): with the curvature k = B / L, the tangent has turned by a = k u,
        // so the point is (front + (1 - cos a) / k, sin a / k); for a flat plate (k = 0): (front, u).
        const double L = c.plate_length, k = deg2rad(c.plate_bend_deg) / std::max(L, 1e-12);
        const double front = c.robot_radius + c.plate_gap;
        const int K = c.plate_segments;
        std::vector<Vec2> pts;
        for (int i = 0; i <= K; ++i) {
            const double u = -L / 2 + L * i / K, a = k * u;
            if (k < 1e-9) pts.push_back({front, u});
            else pts.push_back({front + (1 - std::cos(a)) / k, std::sin(a) / k});
        }
        return pts;
    }
    const double R = c.plate_radius, phi_max = deg2rad(c.plate_half_angle_deg);
    const double cx = c.robot_radius + c.plate_gap + R;
    const int K = c.plate_segments;
    std::vector<Vec2> pts;
    for (int i = 0; i <= K; ++i) {
        double phi = i == K ? phi_max : -phi_max + i * (2 * phi_max / K);
        pts.push_back({cx - R * std::cos(phi), R * std::sin(phi)});
    }
    return pts;
}

double footprint_radius(const Config& c) {
    if (!plate_present(c)) return c.robot_radius;
    double far = 0;
    for (Vec2 p : plate_local_points(c)) far = std::max(far, p.norm());
    return std::max(c.robot_radius, far + c.plate_thickness / 2);
}

// Deepest overlap between a circle (centre q, radius r) and the plate pieces.
// Returns the depth (may be negative) and the unit normal from the plate to q.
static double plate_circle_depth(Vec2 q, double r, const std::vector<Vec2>& pts, Vec2* normal) {
    double best = -INF;
    for (size_t s = 0; s + 1 < pts.size(); ++s) {
        Vec2 d = q - closest_on_segment(q, pts[s], pts[s + 1]);
        double dist = d.norm(), depth = r - dist;
        if (depth > best) { best = depth; *normal = d * (1.0 / std::max(dist, 1e-12)); }
    }
    return best;
}

// =================================================================== sensors
std::vector<double> Observation::vector() const {
    std::vector<double> v(ir);
    v.push_back(light[0]);
    v.push_back(light[1]);
    v.insert(v.end(), cam.begin(), cam.end());
    return v;
}

Sensors::Sensors(const Config& c, const Arena& a) : c_(c), a_(a) {
    // IR: each sensor is a small cone sampled by k rays (the reading is the max over its rays)
    int k = c.ir_rays_per_sensor;
    for (size_t s = 0; s < c.ir_angles_deg.size(); ++s)
        for (int i = 0; i < k; ++i) {
            double axis = c.ir_angles_deg[s];
            double spread = k > 1 ? -1.0 + 2.0 * i / (k - 1) : 0.0;
            ir_ray_dirs_.push_back(deg2rad(axis + spread * c.ir_cone_of(s)));
            ir_ray_mount_.push_back(deg2rad(axis));
        }
    // camera: rays evenly spread from +fov/2 (left) to -fov/2 (right)
    int n = c.cam_sectors * c.cam_rays_per_sector;
    double half = deg2rad(c.cam_fov_deg) / 2;
    for (int i = 0; i < n; ++i) cam_ray_dirs_.push_back(n > 1 ? half - 2 * half * i / (n - 1) : 0.0);
}

double Sensors::cast(Vec2 o, Vec2 u, const std::vector<Vec2>& buckets, bool* is_bucket, int* bucket_index) const {
    double d_wall = INF, d_buck = INF;
    int best = -1;
    for (const auto& w : a_.walls) d_wall = std::min(d_wall, ray_segment(o, u, w.a, w.b));
    for (size_t j = 0; j < buckets.size(); ++j) {
        double d = ray_circle(o, u, buckets[j], c_.bucket_radius);
        if (d < d_buck) { d_buck = d; best = int(j); }
    }
    if (is_bucket) *is_bucket = d_buck < d_wall;
    if (bucket_index) *bucket_index = d_buck < d_wall ? best : -1;
    return std::min(d_wall, d_buck);
}

std::vector<int> Sensors::visible_buckets(Vec2 pos, double theta, const std::vector<Vec2>& buckets) const {
    std::vector<int> seen;
    Vec2 o = pos + dir(theta) * c_.robot_radius;          // same rays as the camera in read()
    for (double a : cam_ray_dirs_) {
        int j = -1;
        double d = cast(o, dir(theta + a), buckets, nullptr, &j);
        if (j >= 0 && d <= c_.cam_range && std::find(seen.begin(), seen.end(), j) == seen.end()) seen.push_back(j);
    }
    return seen;
}

bool Sensors::shadowed(Vec2 p, Vec2 u, double d) const {
    // the straight line p -> lamp crosses an edge of the T before reaching the lamp
    if (!c_.light_occlusion) return false;
    for (const auto& w : a_.walls)
        if (w.t_wall && ray_segment(p, u, w.a, w.b) <= d) return true;
    return false;
}

Observation Sensors::read(Vec2 pos, double theta, const std::vector<Vec2>& buckets, Rng& rng) const {
    Observation ob;
    // IR: closeness of anything (wall or bucket): 1 - d / range, max over the rays of a sensor
    int k = c_.ir_rays_per_sensor, n_ir = int(c_.ir_angles_deg.size());
    ob.ir.assign(n_ir, 0.0);
    for (size_t i = 0; i < ir_ray_dirs_.size(); ++i) {
        Vec2 o = pos + dir(theta + ir_ray_mount_[i]) * c_.robot_radius;   // ray starts on the body surface
        double d = cast(o, dir(theta + ir_ray_dirs_[i]), buckets, nullptr);
        double& s = ob.ir[i / k];
        s = std::max(s, clip(1.0 - d / c_.ir_range_of(i / k), 0.0, 1.0));
    }
    for (double& s : ob.ir) s = clip(s + rng.normal(0, c_.ir_noise_std), 0.0, 1.0);

    // camera: a ray counts only if the FIRST object it hits is a bucket (walls hide buckets)
    ob.cam.assign(c_.cam_sectors, 0.0);
    Vec2 o = pos + dir(theta) * c_.robot_radius;
    for (size_t i = 0; i < cam_ray_dirs_.size(); ++i) {
        bool is_bucket = false;
        double d = cast(o, dir(theta + cam_ray_dirs_[i]), buckets, &is_bucket);
        if (is_bucket) {
            double& s = ob.cam[i / c_.cam_rays_per_sector];
            s = std::max(s, clip(1.0 - d / c_.cam_range, 0.0, 1.0));
        }
    }
    for (double& s : ob.cam) s = clip(s + rng.normal(0, c_.cam_noise_std), 0.0, 1.0);
    if (!c_.camera_enabled) std::fill(ob.cam.begin(), ob.cam.end(), 0.0);   // ablation: camera disconnected
    if (!c_.camera_input) ob.cam.clear();                                   // ablation: no camera input at all

    ob.light = light(pos, theta, rng);
    return ob;
}

std::array<double, 2> Sensors::light(Vec2 pos, double theta, Rng& rng) const {
    // intensity = ambient + (1 - ambient) * max(0, cos beta) / (1 + (d / d_ref)^2), ambient only in the T's shadow
    std::array<double, 2> out{};
    for (int i = 0; i < 2; ++i) {
        Vec2 axis = dir(theta + deg2rad(c_.light_angles_deg[i]));
        Vec2 s = pos + axis * c_.robot_radius;             // sensor position on the body
        Vec2 v = a_.light - s;
        double d = v.norm();
        Vec2 u = v * (1.0 / std::max(d, 1e-9));
        double val = std::max(0.0, u.dot(axis)) / (1.0 + std::pow(d / c_.light_ref_distance, 2));
        if (shadowed(s, u, d)) val = 0.0;
        out[i] = clip(c_.light_ambient + (1 - c_.light_ambient) * val + rng.normal(0, c_.light_noise_std), 0.0, 1.0);
    }
    return out;
}

double Sensors::light_at(Vec2 p) const {
    Vec2 v = a_.light - p;
    double d = v.norm();
    if (shadowed(p, v * (1.0 / std::max(d, 1e-9)), d)) return 0.0;
    return 1.0 / (1.0 + std::pow(d / c_.light_ref_distance, 2));
}

// =================================================================== simulator
Simulator::Simulator(const Config& c) : cfg_(c), arena_(Arena::from_config(cfg_)), sensors_(cfg_, arena_) {
    if (!plate_present(cfg_)) cfg_.plate_enabled = false;     // evolved plate of length 0: no plate
    plate_local_ = plate_local_points(cfg_);
    footprint_ = footprint_radius(cfg_);
}

std::vector<Vec2> Simulator::plate_points(Vec2 robot) const {
    const double c = std::cos(theta), s = std::sin(theta);
    std::vector<Vec2> out;
    for (Vec2 p : plate_local_) out.push_back({robot.x + c * p.x - s * p.y, robot.y + s * p.x + c * p.y});
    return out;
}

std::vector<Vec2> Simulator::active_buckets() const {
    std::vector<Vec2> out;
    for (size_t i = 0; i < buckets.size(); ++i)
        if (active[i]) out.push_back(buckets[i]);
    return out;
}

std::vector<double> Simulator::reset(const EnvSpec& env) {
    env_ = env;
    rng_ = Rng(env.noise_seed);
    pos = env.robot_pos;
    theta = env.robot_theta;
    buckets = env.buckets;
    active.assign(buckets.size(), true);
    out_time_.assign(buckets.size(), std::nan(""));
    motor_bias_ = {rng_.normal(0, cfg_.motor_bias_std), rng_.normal(0, cfg_.motor_bias_std)};   // drawn once per episode
    t = 0; k = 0; done = false; terminated_by.clear();
    wheel_speeds = {0, 0};
    wall_hits_ = bucket_contacts_ = steps_touching_wall_ = steps_reversing_ = 0;
    dist_forward_ = dist_backward_ = 0;
    distance_ = 0;
    was_on_wall_ = false;
    was_on_bucket_.assign(buckets.size(), false);
    seen_.assign(buckets.size(), false);
    wall_carry_.assign(buckets.size(), 1);
    touched_.assign(buckets.size(), false);
    gap_dist_start_.clear();
    for (Vec2 b : buckets) gap_dist_start_.push_back(arena_.distance_to_nearest_gap(b));
    grid_n_ = std::max(1, int(std::ceil(cfg_.arena_size / cfg_.coverage_cell - 1e-9)));
    visited_.assign(size_t(grid_n_) * grid_n_, false);
    mark_visited();
    mark_seen();
    obs_ = sensors_.read(pos, theta, active_buckets(), rng_);
    return obs_.vector();
}

std::vector<double> Simulator::step(double left, double right) {
    if (done) throw std::runtime_error("episode is over: call reset()");
    const Config& c = cfg_;
    double cmd[2] = {clip(left, -1, 1), clip(right, -1, 1)};
    for (int i = 0; i < 2; ++i) {
        double v = cmd[i] * c.v_max * (1 + motor_bias_[i]) + rng_.normal(0, c.motor_noise_std * c.v_max);
        wheel_speeds[i] = clip(v, -c.v_max, c.v_max);
    }
    Vec2 before = pos;
    {
        const double v = (wheel_speeds[0] + wheel_speeds[1]) / 2;   // wheel odometry, + = forwards
        (v > 0 ? dist_forward_ : dist_backward_) += std::abs(v) * c.dt;
    }
    const int n_sub = substeps(wheel_speeds[0], wheel_speeds[1]);
    double skid_left = c.contact_max_skid;   // sideways skid still allowed in this step
    for (int s = 0; s < n_sub; ++s) {
        const double th0 = theta;
        move_robot(wheel_speeds[0], wheel_speeds[1], c.dt / n_sub);
        // The contact corrections only move the robot, they never turn it back. When the plate TURNS into
        // something that cannot give way (a wall, or a bucket already against a wall), the correction pushes the
        // robot. Pushed straight back (a wall in front): fine, the robot pivots against the wall and backs off a
        // little, as a real one. Pushed sideways: the wheels skid, but only a little (contact_max_skid per step);
        // beyond that the rest of the turn is blocked for this step. Before, such sideways pushes added up while
        // spinning against the end of a wall and threw the robot several cm, out through the gap.
        if (c.plate_enabled && c.contact_max_move > 0 && theta != th0) {
            const Vec2 push = turn_push();
            const double depth_turned = push.norm();
            const bool sideways = depth_turned > 0 && push.dot(dir(theta)) > -0.7 * depth_turned;
            if (sideways && depth_turned <= skid_left) {
                skid_left -= depth_turned;                               // skid: the turn goes on
            } else if (sideways) {
                const double th1 = theta;
                theta = th0;
                if (turn_push().norm() >= depth_turned) theta = th1;   // not caused by the turn
            }
        }
        solve_contacts();
    }
    distance_ += (pos - before).norm();
    t += c.dt;
    k += 1;
    update_events();
    mark_visited();
    mark_seen();
    obs_ = sensors_.read(pos, theta, active_buckets(), rng_);
    return obs_.vector();
}

// The push that takes the plate out of what cannot give way (a wall, or a bucket already against a wall):
// the deepest overlap, as a displacement of the robot. Zero if the plate is free.
Vec2 Simulator::turn_push() const {
    const Config& c = cfg_;
    Vec2 push = plate_wall_correction(pos);
    const std::vector<Vec2> pts = plate_points(pos);
    for (size_t i = 0; i < buckets.size(); ++i) {
        if (!active[i] || (buckets[i] - pos).norm() > footprint_ + c.bucket_radius) continue;
        bool against_wall = false;
        for (const auto& wl : arena_.walls)
            against_wall = against_wall ||
                           (buckets[i] - closest_on_segment(buckets[i], wl.a, wl.b)).norm() < c.bucket_radius + 1e-3;
        if (!against_wall) continue;
        Vec2 nrm;
        const double d = plate_circle_depth(buckets[i], c.bucket_radius + c.plate_thickness / 2, pts, &nrm);
        if (d > push.norm()) push = nrm * -d;                    // nrm points from the plate to the bucket
    }
    return push;
}

int Simulator::substeps(double vl, double vr) const {
    // Fastest point of the robot: v + |w| * footprint radius (the tip of a plate horn when turning).
    const Config& c = cfg_;
    if (c.contact_max_move <= 0) return 1;
    const double v = (vl + vr) / 2, w = (vr - vl) / c.wheel_base;
    const double sweep = (std::abs(v) + std::abs(w) * footprint_) * c.dt;
    if (sweep <= c.contact_max_move) return 1;
    // Only thin things can be jumped over: the plate (8 mm) against a wall (no thickness) or the end of a wall.
    // The body (16 cm) and the buckets (10 cm) cannot, so far from walls one step is as good as several.
    const double margin = sweep + c.plate_thickness / 2 + 0.002;
    const int fine = std::min(64, int(std::ceil(sweep / c.contact_max_move)));
    auto wall_dist = [&](Vec2 q) {
        double d = INF;
        for (const auto& wl : arena_.walls) d = std::min(d, (q - closest_on_segment(q, wl.a, wl.b)).norm());
        return d;
    };
    if (c.plate_enabled && wall_dist(pos) < footprint_ + margin) {
        const std::vector<Vec2> pts = plate_points(pos);
        for (const auto& wl : arena_.walls) {
            for (Vec2 p : pts)
                if ((p - closest_on_segment(p, wl.a, wl.b)).norm() < margin) return fine;
            for (size_t s = 0; s + 1 < pts.size(); ++s)
                if ((wl.a - closest_on_segment(wl.a, pts[s], pts[s + 1])).norm() < margin ||
                    (wl.b - closest_on_segment(wl.b, pts[s], pts[s + 1])).norm() < margin) return fine;
        }
    }
    // a bucket squeezed between the robot and a wall: the robot takes the whole overlap, keep it small
    for (size_t i = 0; i < buckets.size(); ++i) {
        if (!active[i] || (buckets[i] - pos).norm() > footprint_ + c.bucket_radius + margin) continue;
        if (wall_dist(buckets[i]) < c.bucket_radius + margin) return fine;
    }
    return 1;
}

void Simulator::move_robot(double vl, double vr, double dt) {
    // Exact differential-drive update: arc of radius v / w (straight line if w = 0).
    double v = (vl + vr) / 2, w = (vr - vl) / cfg_.wheel_base;
    if (std::abs(w) < 1e-9) {
        pos += dir(theta) * (v * dt);
    } else {
        double R = v / w;
        pos.x += R * (std::sin(theta + w * dt) - std::sin(theta));
        pos.y -= R * (std::cos(theta + w * dt) - std::cos(theta));
    }
    theta = wrap_angle(theta + w * dt);
}

Vec2 Simulator::wall_correction(Vec2 p, double r) const {
    // Move the circle out of the wall it penetrates most (one wall per pass:
    // adding all corrections would over-push in corners; the next pass does the rest).
    double best = 0;
    Vec2 corr;
    for (const auto& w : arena_.walls) {
        Vec2 d = p - closest_on_segment(p, w.a, w.b);
        double dist = d.norm(), pen = r - dist;
        if (pen > best) { best = pen; corr = d * (pen / std::max(dist, 1e-12)); }
    }
    return corr;
}

static constexpr double TOL = 1e-12;   // corrections smaller than this are ignored (rounding errors)
static double max_abs(Vec2 v) { return std::max(std::abs(v.x), std::abs(v.y)); }

Vec2 Simulator::plate_wall_correction(Vec2 robot, double extra) const {
    // Moves the robot so that the plate leaves the wall it penetrates most. Three kinds of contact
    // between a plate piece (a capsule of half-thickness ht) and a wall segment:
    //  1. a plate point is closer than ht to a wall;
    //  2. a wall end point (corner of the T, edge of a gap) is closer than ht to a plate piece;
    //  3. a plate piece crosses a wall line (fast turn): push back to the robot's side of that wall.
    // Two segments that do not cross are closest at an end point of one of them, so 1 + 2 cover that case.
    const double ht = cfg_.plate_thickness / 2 + extra;
    std::vector<const Segment*> near;                    // only walls reaching into the footprint circle
    for (const auto& w : arena_.walls)
        if ((robot - closest_on_segment(robot, w.a, w.b)).norm() < footprint_ + extra) near.push_back(&w);
    if (near.empty()) return {};
    const std::vector<Vec2> pts = plate_points(robot);
    double best = -INF;
    Vec2 best_n;
    auto consider = [&](double depth, Vec2 n) { if (depth > best) { best = depth; best_n = n; } };
    for (Vec2 p : pts)                                                                   // 1.
        for (const Segment* w : near) {
            Vec2 d = p - closest_on_segment(p, w->a, w->b);
            double dist = d.norm();
            consider(ht - dist, d * (1.0 / std::max(dist, 1e-12)));
        }
    std::vector<Vec2> ends;                                                              // 2.
    for (const Segment* w : near) ends.push_back(w->a);
    for (const Segment* w : near) ends.push_back(w->b);
    for (Vec2 e : ends)
        for (size_t s = 0; s + 1 < pts.size(); ++s) {
            Vec2 d = e - closest_on_segment(e, pts[s], pts[s + 1]);
            double dist = d.norm();
            consider(ht - dist, d * (-1.0 / std::max(dist, 1e-12)));                     // move away from the wall point
        }
    for (size_t s = 0; s + 1 < pts.size(); ++s)                                          // 3.
        for (const Segment* w : near) {
            Vec2 pa = pts[s], pb = pts[s + 1], e = w->b - w->a, f = pb - pa;
            bool crossing = e.cross(pa - w->a) * e.cross(pb - w->a) < 0 && f.cross(w->a - pa) * f.cross(w->b - pa) < 0;
            if (!crossing) continue;
            Vec2 n = Vec2(-e.y, e.x) * (1.0 / e.norm());
            double side = (robot - w->a).dot(n);
            if (side < 0) n = n * -1.0;                                                  // wall normal towards the robot
            double beyond = std::max(-(pa - w->a).dot(n), -(pb - w->a).dot(n));
            consider(beyond + ht, n);
        }
    return best > 0 ? best_n * best : Vec2();
}

void Simulator::solve_contacts() {
    // Position-based contacts: every overlap is removed by moving the objects apart
    // along the contact normal. Walls never move. Buckets have no momentum.
    // The plate is part of the robot: only the robot's position is corrected, not its heading.
    const double rr = cfg_.robot_radius, rb = cfg_.bucket_radius, share = cfg_.robot_push_share;
    const double ht = cfg_.plate_thickness / 2;
    const bool plate = cfg_.plate_enabled;
    std::vector<size_t> idx;
    for (size_t i = 0; i < buckets.size(); ++i)
        if (active[i]) idx.push_back(i);
    const size_t n = idx.size();
    // Only a bucket that moved during this call can be in a wall: the others were taken out of the walls at the end
    // of the previous call (walls are the last correction of every pass). Saves most of the wall tests.
    std::vector<char> pushed(n, 0);
    for (size_t a = 0; a < n; ++a) pushed[a] = wall_carry_[idx[a]];   // a corner needs one pass per wall
    bool settled = false;
    for (int it = 0; it < cfg_.contact_iterations; ++it) {
        bool moved = false;
        if (n) {
            // robot body <-> buckets: the bucket takes (1 - share) of the overlap, the robot the rest
            Vec2 robot_shift;
            for (size_t a = 0; a < n; ++a) {
                const size_t j = idx[a];
                Vec2 d = buckets[j] - pos;
                double dist = d.norm(), pen = rr + rb - dist;
                if (pen > 0) {
                    Vec2 nrm = d * (1.0 / std::max(dist, 1e-12));
                    buckets[j] += nrm * ((1 - share) * pen);
                    pushed[a] = 1;
                    robot_shift -= nrm * (share * pen);
                    moved = true;
                }
            }
            pos += robot_shift;
            // plate <-> buckets: same sharing, the plate moves with the robot
            bool near = false;
            for (size_t j : idx) near = near || (buckets[j] - pos).dot(buckets[j] - pos) < (footprint_ + rb) * (footprint_ + rb);
            if (plate && near) {
                const std::vector<Vec2> pts = plate_points(pos);
                Vec2 shift;
                for (size_t a = 0; a < n; ++a) {
                    const size_t j = idx[a];
                    Vec2 nrm;
                    double pen = plate_circle_depth(buckets[j], rb + ht, pts, &nrm);
                    if (pen > 0) {
                        buckets[j] += nrm * ((1 - share) * pen);
                        pushed[a] = 1;
                        shift -= nrm * (share * pen);
                        moved = true;
                    }
                }
                pos += shift;
            }
            // bucket <-> bucket: each pair shares the overlap equally (computed from the same snapshot)
            std::vector<Vec2> shift(n);
            for (size_t a = 0; a < n; ++a)
                for (size_t b = a + 1; b < n; ++b) {
                    Vec2 d = buckets[idx[b]] - buckets[idx[a]];
                    double dist = d.norm(), pen = 2 * rb - dist;
                    if (pen > 0) {
                        Vec2 nrm = d * (1.0 / std::max(dist, 1e-12));
                        shift[a] -= nrm * (0.5 * pen);
                        shift[b] += nrm * (0.5 * pen);
                        pushed[a] = pushed[b] = 1;
                        moved = true;
                    }
                }
            for (size_t a = 0; a < n; ++a) buckets[idx[a]] += shift[a];
        }
        // walls never move: push the robot (body, then plate) and every bucket out
        Vec2 c = wall_correction(pos, rr);
        if (max_abs(c) > TOL) { pos += c; moved = true; }
        if (plate) {
            c = plate_wall_correction(pos);
            if (max_abs(c) > TOL) { pos += c; moved = true; }
        }
        std::vector<Vec2> cb(n);
        double biggest = 0;
        for (size_t a = 0; a < n; ++a)
            if (pushed[a]) { cb[a] = wall_correction(buckets[idx[a]], rb); biggest = std::max(biggest, max_abs(cb[a])); }
        if (biggest > TOL) {
            for (size_t a = 0; a < n; ++a) buckets[idx[a]] += cb[a];
            moved = true;
        }
        for (size_t a = 0; a < n; ++a) wall_carry_[idx[a]] = max_abs(cb[a]) > TOL;
        if (!moved) { settled = true; break; }
    }
    // final pass: the robot must not stay inside a bucket that is stuck against a wall
    if (n) {
        double best = 0;
        Vec2 out;
        for (size_t j : idx) {
            Vec2 d = pos - buckets[j];
            double dist = d.norm(), pen = rr + rb - dist;
            if (pen > best) { best = pen; out = d * (pen / std::max(dist, 1e-12)); }
        }
        if (best > 0) { pos += out; settled = false; }
        if (plate) {
            const std::vector<Vec2> pts = plate_points(pos);
            double deepest = -INF;
            Vec2 dn;
            for (size_t j : idx) {
                Vec2 nrm;
                double pen = plate_circle_depth(buckets[j], rb + ht, pts, &nrm);
                if (pen > deepest) { deepest = pen; dn = nrm; }
            }
            if (deepest > TOL) { pos -= dn * deepest; settled = false; }
        }
    }
    if (!settled) {   // walls always win: the robot (body and plate) never ends inside a wall
        pos += wall_correction(pos, rr);
        if (plate) pos += plate_wall_correction(pos);
    }
}

void Simulator::update_events() {
    const Config& c = cfg_;
    // a bucket is out when its centre leaves the square (only possible through a gap)
    bool any_active = false;
    for (size_t i = 0; i < buckets.size(); ++i) {
        if (active[i] && !arena_.inside(buckets[i])) { active[i] = false; out_time_[i] = t; }
        any_active = any_active || active[i];
    }
    // contacts, counted on the rising edge: a long scrape along a wall counts once
    const double margin = 1e-3;
    bool on_wall = false;
    for (const auto& w : arena_.walls)
        on_wall = on_wall || (pos - closest_on_segment(pos, w.a, w.b)).norm() < c.robot_radius + margin;
    if (cfg_.plate_enabled && !on_wall) on_wall = max_abs(plate_wall_correction(pos, margin)) > 0;
    wall_hits_ += (on_wall && !was_on_wall_);
    steps_touching_wall_ += on_wall;
    steps_reversing_ += (wheel_speeds[0] + wheel_speeds[1]) / 2 < -0.1 * c.v_max;
    was_on_wall_ = on_wall;
    for (size_t i = 0; i < buckets.size(); ++i) {
        bool on = active[i] && (buckets[i] - pos).norm() <= c.robot_radius + c.bucket_radius + margin;
        if (c.plate_enabled && active[i] && !on) {
            Vec2 nrm;
            on = plate_circle_depth(buckets[i], c.bucket_radius + margin + c.plate_thickness / 2, plate_points(pos), &nrm) > 0;
        }
        bucket_contacts_ += (on && !was_on_bucket_[i]);
        if (on) touched_[i] = true;
        was_on_bucket_[i] = on;
    }
    // end of the episode
    if (!any_active) { done = true; terminated_by = "all_out"; }
    else if (c.end_if_robot_leaves && !arena_.inside(pos)) { done = true; terminated_by = "robot_left"; }
    else if (k >= c.n_steps()) { done = true; terminated_by = "time_limit"; }
}

// Marks the buckets the camera sees now (exact geometry, active buckets only).
void Simulator::mark_seen() {
    std::vector<size_t> idx;
    std::vector<Vec2> act;
    for (size_t i = 0; i < buckets.size(); ++i)
        if (active[i]) { idx.push_back(i); act.push_back(buckets[i]); }
    for (int j : sensors_.visible_buckets(pos, theta, act)) seen_[idx[j]] = true;
}

// Marks the grid cell that contains the robot centre (if it is inside the arena).
void Simulator::mark_visited() {
    if (!arena_.inside(pos)) return;
    int cx = std::min(grid_n_ - 1, int(pos.x / cfg_.coverage_cell));
    int cy = std::min(grid_n_ - 1, int(pos.y / cfg_.coverage_cell));
    visited_[size_t(cy) * grid_n_ + cx] = true;
}

Info Simulator::info() const {
    Info in;
    in.time = t; in.step = k; in.done = done; in.terminated_by = terminated_by;
    in.n_buckets = int(buckets.size());
    for (bool a : active) in.buckets_out += !a;
    in.bucket_out_times = out_time_;
    in.wall_hits = wall_hits_; in.bucket_contacts = bucket_contacts_;
    in.steps_touching_wall = steps_touching_wall_; in.distance_travelled = distance_;
    in.steps_reversing = steps_reversing_;
    in.distance_forward = dist_forward_; in.distance_backward = dist_backward_;
    in.robot_inside = arena_.inside(pos);
    in.bucket_seen = seen_;
    in.bucket_touched = touched_;
    in.bucket_gap_dist_start = gap_dist_start_;
    for (Vec2 b : buckets) in.bucket_gap_dist_now.push_back(arena_.distance_to_nearest_gap(b));
    int visited = 0;
    for (bool v : visited_) visited += v;
    in.area_covered = double(visited) / double(visited_.size());
    return in;
}

// =================================================================== JSON config (tiny reader)
// Reads flat "key": value pairs (numbers, true/false, arrays of numbers) anywhere
// in the file, which is enough for config_example.json. Not a general JSON parser.
bool Config::load_json(const std::string& path, std::vector<std::string>* unknown) {
    std::ifstream f(path);
    if (!f) return false;
    std::stringstream ss;
    ss << f.rdbuf();
    const std::string s = ss.str();
    size_t i = 0;
    auto skip = [&] { while (i < s.size() && std::isspace((unsigned char)s[i])) ++i; };
    auto number = [&](double* out) {
        skip();
        size_t j = i;
        while (j < s.size() && (std::isdigit((unsigned char)s[j]) || std::string("+-.eE").find(s[j]) != std::string::npos)) ++j;
        if (j == i) return false;
        *out = std::stod(s.substr(i, j - i));
        i = j;
        return true;
    };
    while ((i = s.find('"', i)) != std::string::npos) {
        size_t e = s.find('"', i + 1);
        if (e == std::string::npos) break;
        std::string key = s.substr(i + 1, e - i - 1);
        i = e + 1;
        skip();
        if (i >= s.size() || s[i] != ':') continue;     // a string value, not a key
        ++i;
        skip();
        std::vector<double> vals;
        if (s.compare(i, 4, "true") == 0) { vals = {1}; i += 4; }
        else if (s.compare(i, 5, "false") == 0) { vals = {0}; i += 5; }
        else if (s[i] == '[') {
            ++i;
            double v;
            while (number(&v)) { vals.push_back(v); skip(); if (s[i] == ',') ++i; }
        } else {
            double v;
            if (!number(&v)) continue;                  // object or string: not a parameter
            vals = {v};
        }
        auto num = [&](double& dst) { dst = vals.at(0); };
        auto integer = [&](int& dst) { dst = int(vals.at(0)); };
        auto flag = [&](bool& dst) { dst = vals.at(0) != 0; };
        auto vec2 = [&](Vec2& dst) { dst = {vals.at(0), vals.at(1)}; };
        if (key == "arena_size") num(arena_size);
        else if (key == "gap_width") num(gap_width);
        else if (key == "gap_centres") for (int q = 0; q < 4; ++q) gap_centres[q] = vals.at(q);
        else if (key == "light_pos") vec2(light_pos);
        else if (key == "t_bar_length") num(t_bar_length);
        else if (key == "t_stem_length") num(t_stem_length);
        else if (key == "t_thickness") num(t_thickness);
        else if (key == "t_centre") vec2(t_centre);
        else if (key == "bucket_radius") num(bucket_radius);
        else if (key == "n_buckets_min") integer(n_buckets_min);
        else if (key == "n_buckets_max") integer(n_buckets_max);
        else if (key == "robot_radius") num(robot_radius);
        else if (key == "wheel_base") num(wheel_base);
        else if (key == "plate_enabled") flag(plate_enabled);
        else if (key == "plate_length") num(plate_length);
        else if (key == "plate_bend_deg") num(plate_bend_deg);
        else if (key == "plate_radius") num(plate_radius);
        else if (key == "plate_half_angle_deg") num(plate_half_angle_deg);
        else if (key == "plate_gap") num(plate_gap);
        else if (key == "plate_thickness") num(plate_thickness);
        else if (key == "plate_segments") integer(plate_segments);
        else if (key == "coverage_cell") num(coverage_cell);
        else if (key == "v_max") num(v_max);
        else if (key == "episode_time") num(episode_time);
        else if (key == "dt") num(dt);
        else if (key == "end_if_robot_leaves") flag(end_if_robot_leaves);
        else if (key == "spawn_clearance") num(spawn_clearance);
        else if (key == "robot_bucket_clearance") num(robot_bucket_clearance);
        else if (key == "layout_footprint") num(layout_footprint);
        else if (key == "contact_iterations") integer(contact_iterations);
        else if (key == "contact_max_move") num(contact_max_move);
        else if (key == "contact_max_skid") num(contact_max_skid);
        else if (key == "robot_push_share") num(robot_push_share);
        else if (key == "ir_angles_deg") ir_angles_deg = vals;
        else if (key == "ir_range") num(ir_range);
        else if (key == "ir_cone_half_angle_deg") num(ir_cone_half_angle_deg);
        else if (key == "ir_ranges") ir_ranges = vals;
        else if (key == "ir_cone_half_angles_deg") ir_cone_half_angles_deg = vals;
        else if (key == "ir_rays_per_sensor") integer(ir_rays_per_sensor);
        else if (key == "ir_noise_std") num(ir_noise_std);
        else if (key == "light_angles_deg") { light_angles_deg[0] = vals.at(0); light_angles_deg[1] = vals.at(1); }
        else if (key == "light_ref_distance") num(light_ref_distance);
        else if (key == "light_ambient") num(light_ambient);
        else if (key == "light_occlusion") flag(light_occlusion);
        else if (key == "camera_enabled") flag(camera_enabled);
        else if (key == "camera_input") flag(camera_input);
        else if (key == "light_noise_std") num(light_noise_std);
        else if (key == "cam_fov_deg") num(cam_fov_deg);
        else if (key == "cam_sectors") integer(cam_sectors);
        else if (key == "cam_rays_per_sector") integer(cam_rays_per_sector);
        else if (key == "cam_range") num(cam_range);
        else if (key == "cam_noise_std") num(cam_noise_std);
        else if (key == "motor_noise_std") num(motor_noise_std);
        else if (key == "motor_bias_std") num(motor_bias_std);
        else if (key == "record_history") {}            // Python-only option
        else if (unknown) unknown->push_back(key);
    }
    return true;
}

}  // namespace sim
