// Windows application: visual mode of the simulator (Win32 + GDI+, both part of Windows).
//
// The window only READS the simulator state to draw it; the physics is in sim.cpp.
// Controls: M = change who drives (random test input -> neural network -> keyboard),
// arrows = drive (switches to keyboard), A / B / C / D = network architecture, G = new random genome,
// drag and drop a best_genome.txt (written by evolve) on the window = watch that evolved genome,
// Space = pause, N / P = next / previous layout, R = restart, H = show/hide rays,
// + / - = speed, Esc = quit.
// Command line: SimulateurER.exe [--seed N] [--buckets N] [--config file.json]
//               [--arch A|B|C] [--hidden H] [--genome N] [--init-range R]   (network: see controller.hpp)
//               [--genome-file results\E1_tournament\seed_1\best_genome.txt]   (an evolved genome)
//               [--time 180]   (episode length in seconds; T in the window: 60 / 120 / 180 / 300 s)
//               [--compare-dir results\I50_B_genomes\families]   (comparison: every species_*.txt of the folder,
//                                                                  side by side on the same layout)
//               [--compare file1.txt file2.txt ...]                (comparison of chosen genome files)
// A file "config.json" next to the .exe is loaded automatically (same format as the Python version).
#ifndef UNICODE
#define UNICODE
#endif
#ifndef NOMINMAX
#define NOMINMAX   // stop windows.h from defining min/max macros (they break std::min / std::max with MSVC)
#endif
#include <algorithm>
#include <windows.h>
#include <objidl.h>
namespace Gdiplus {   // the GDI+ headers use min/max: give them the std versions
using std::max;
using std::min;
}  // namespace Gdiplus
#include <gdiplus.h>
#include <shellapi.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cwchar>
#include <filesystem>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "controller.hpp"
#include "sim.hpp"

using namespace Gdiplus;
using sim::Vec2;

namespace {

// ------------------------------------------------------------------ application state
// Who drives the robot. The neural network is ctrl::Controller (controller.cpp);
// the random wandering is only a test input.
enum class Mode { Wander, Network, Keyboard };

struct App {
    sim::Config cfg;
    sim::Config cfg_file;                            // the configuration as read from --config (before an evolved plate)
    std::unique_ptr<sim::Simulator> sim;
    std::wstring config_note = L"paramètres par défaut";
    uint64_t seed = 0;
    int forced_buckets = -1;
    Mode mode = Mode::Wander;
    bool paused = false, show_rays = true;
    // neural network: the evolved genome (--genome-file), else a random one
    ctrl::Arch arch = ctrl::Arch::B;
    int n_hidden = 9;
    uint64_t genome_seed = 0;
    double init_range = 1.0;
    std::vector<double> evolved;                     // genome loaded from a best_genome.txt (empty: random genome)
    std::wstring evolved_name;                       // e.g. E1_tournament\seed_1\best_genome.txt
    std::unique_ptr<ctrl::Controller> net;           // null if it could not be built
    std::wstring net_error;                          // why it could not be built
    int speed = 1;                                   // simulated seconds per real second
    sim::Rng wander{0};                              // random test input (not a controller)
    double cmd[2] = {0.6, 0.6};
    std::vector<Vec2> trail;
    std::unique_ptr<Bitmap> light_img;               // light field, computed once
    double accum = 0;                                // real time not yet simulated
    std::chrono::steady_clock::time_point last;
} app;

// Comparison mode (--compare-dir / --compare): several evolved robots, each in its own copy of the arena, on the
// same layout at the same time. They do not see each other.
struct Racer {
    std::wstring name;
    sim::Config cfg;                                 // app.cfg, with this robot's own plate if it was evolved
    std::unique_ptr<sim::Simulator> sim;
    std::unique_ptr<ctrl::Controller> net;
    std::vector<Vec2> trail;
    std::wstring error;
};
std::vector<Racer> racers;                           // comparison mode when not empty

std::wstring widen(const std::string& t) { return std::wstring(t.begin(), t.end()); }

const wchar_t* arch_name(ctrl::Arch a) {
    return a == ctrl::Arch::A ? L"A" : a == ctrl::Arch::B ? L"B" : a == ctrl::Arch::C ? L"C" : a == ctrl::Arch::D ? L"D" : L"NEAT";
}

// Builds the network (evolved genome, else make_random_controller()); keeps the error message if it fails
// (for example a genome that does not match the architecture).
void build_network() {
    try {
        if (!app.evolved.empty())
            app.net = std::make_unique<ctrl::Controller>(app.evolved, app.arch, app.n_hidden, app.cfg.n_inputs());
        else
            app.net = std::make_unique<ctrl::Controller>(
                ctrl::make_random_controller(app.arch, app.n_hidden, app.genome_seed, app.init_range, app.cfg.n_inputs()));
        app.net_error.clear();
    } catch (const std::exception& e) {
        app.net.reset();
        app.net_error = widen(e.what());
    }
}

std::wstring fmt(const wchar_t* f, ...);   // defined with the drawing helpers below

// Evolved plate (ea key evolve_plate): the header of best_genome.txt has "plate <length> <bend>" and the last 2 genes
// are the plate, not network weights. Puts the plate in cfg, removes the 2 genes. Returns a short label ("" if none).
std::wstring apply_evolved_plate(const std::string& header, sim::Config& cfg, std::vector<double>& genes) {
    std::istringstream h(header);
    std::string word;
    double length = -1, bend = 0;
    while (h >> word)
        if (word == "plate") h >> length >> bend;
    if (length < 0) return L"";
    cfg.plate_enabled = true;
    cfg.plate_length = length;
    cfg.plate_bend_deg = bend;
    if (genes.size() >= 2) genes.resize(genes.size() - 2);
    return fmt(L"  [plaque %.0f cm, %.0f°]", 100 * length, bend);
}

// Reads a best_genome.txt written by evolve (ea_tools.cpp): a header line
// "# arch B hidden 9 genes 128 ...", then one gene per line. Sets the architecture to match.
bool load_genome_file(const std::wstring& path) {
    std::ifstream f{std::filesystem::path(path)};
    std::string header;
    if (!f || !std::getline(f, header)) {
        MessageBoxW(nullptr, (L"Impossible de lire " + path).c_str(), L"Simulateur ER", MB_ICONWARNING);
        return false;
    }
    std::istringstream h(header);
    std::string word, arch_txt = "B";
    int hidden = app.n_hidden;
    while (h >> word) {
        if (word == "arch") h >> arch_txt;
        else if (word == "hidden") h >> hidden;
    }
    std::vector<double> genes;
    double x;
    while (f >> x) genes.push_back(x);
    sim::Config cfg = app.cfg_file;                  // the plate of the configuration file, unless this robot evolved its own
    cfg.episode_time = app.cfg.episode_time;
    const std::wstring plate_label = apply_evolved_plate(header, cfg, genes);
    try {
        ctrl::Arch arch = ctrl::parse_arch(arch_txt);
        ctrl::Controller test(genes, arch, hidden, cfg.n_inputs());       // throws if the length does not match
        app.arch = arch;
        app.n_hidden = hidden;
        app.evolved = genes;
        app.cfg = cfg;
        app.sim = std::make_unique<sim::Simulator>(app.cfg);
    } catch (const std::exception& e) {
        MessageBoxA(nullptr, e.what(), "Simulateur ER : génome illisible", MB_ICONWARNING);
        return false;
    }
    std::filesystem::path fp(path);
    app.evolved_name = (fp.parent_path().parent_path().filename() / fp.parent_path().filename() / fp.filename()).wstring()
                       + plate_label;
    app.mode = Mode::Network;
    return true;
}

void start_layout(uint64_t seed) {
    app.seed = seed;
    // layouts are generated for the robot of the configuration file, as during evolution (an evolved plate does not
    // change the layout)
    app.sim->reset(sim::generate_env(seed, app.cfg_file, app.forced_buckets));
    app.wander = sim::Rng(seed * 7919 + 1);
    app.cmd[0] = app.cmd[1] = 0.6;
    app.trail.assign(1, app.sim->pos);
    app.accum = 0;
    if (app.net) app.net->reset();                   // new episode: the network's memory starts from 0
    if (!racers.empty()) {
        sim::EnvSpec env = sim::generate_env(seed, app.cfg_file, app.forced_buckets);   // the same layout for everyone
        for (auto& r : racers) {
            r.sim->reset(env);
            r.trail.assign(1, r.sim->pos);
            if (r.net) r.net->reset();
        }
    }
}

// Reads a best_genome.txt (header "# arch B hidden 9 ...", then one gene per line) into a new racer.
Racer make_racer(const std::filesystem::path& path) {
    Racer r;
    r.name = path.stem().wstring();
    if (r.name == L"best_genome" && path.has_parent_path()) {   // results\RUN\seed_3\best_genome.txt -> "RUN seed_3"
        auto dir = path.parent_path();
        r.name = dir.filename().wstring();
        if (r.name.rfind(L"seed_", 0) == 0 && dir.has_parent_path()) r.name = dir.parent_path().filename().wstring() + L" " + r.name;
    }
    std::ifstream f{path};
    std::string header, word, arch_txt = "B";
    int hidden = 9;
    if (f && std::getline(f, header)) {
        std::istringstream h(header);
        while (h >> word) {
            if (word == "arch") h >> arch_txt;
            else if (word == "hidden") h >> hidden;
        }
    }
    std::vector<double> genes;
    double x;
    while (f >> x) genes.push_back(x);
    r.cfg = app.cfg;
    r.name += apply_evolved_plate(header, r.cfg, genes);   // this robot's own plate, if it evolved one
    r.sim = std::make_unique<sim::Simulator>(r.cfg);
    try {
        r.net = std::make_unique<ctrl::Controller>(genes, ctrl::parse_arch(arch_txt), hidden, r.cfg.n_inputs());
    } catch (const std::exception& e) {
        r.error = widen(e.what());
    }
    return r;
}

// Random wandering: a smooth random walk on the two wheel commands. Only a test input.
void wander_command(double* l, double* r) {
    for (double& c : app.cmd) c = std::clamp(0.9 * c + 0.1 * app.wander.uniform(-1, 1) + 0.03, -1.0, 1.0);
    *l = app.cmd[0];
    *r = app.cmd[1];
}

void keyboard_command(double* l, double* r) {
    auto down = [](int vk) { return (GetKeyState(vk) & 0x8000) != 0; };
    double fwd = down(VK_UP) - down(VK_DOWN), turn = down(VK_LEFT) - down(VK_RIGHT);
    *l = std::clamp(fwd - 0.6 * turn, -1.0, 1.0);
    *r = std::clamp(fwd + 0.6 * turn, -1.0, 1.0);
}

void advance_racers(double real_seconds) {
    bool all_done = true;
    for (auto& r : racers) all_done = all_done && (r.sim->done || !r.net);
    if (app.paused || all_done) { app.accum = 0; return; }
    const double dt = app.cfg.dt;
    app.accum += real_seconds * app.speed;
    for (int n = 0; app.accum >= dt && n < 400; ++n) {
        for (auto& r : racers) {
            if (r.sim->done || !r.net) continue;
            auto wheels = (*r.net)(r.sim->obs().vector());
            r.sim->step(wheels[0], wheels[1]);
            if ((r.sim->pos - r.trail.back()).norm() > 0.005) r.trail.push_back(r.sim->pos);
        }
        app.accum -= dt;
    }
    if (app.accum > dt) app.accum = 0;
}

void advance(double real_seconds) {
    if (!racers.empty()) { advance_racers(real_seconds); return; }
    auto& s = *app.sim;
    if (app.paused || s.done) { app.accum = 0; return; }
    app.accum += real_seconds * app.speed;
    for (int n = 0; app.accum >= s.cfg().dt && n < 400 && !s.done; ++n) {
        double l, r;
        if (app.mode == Mode::Keyboard) {
            keyboard_command(&l, &r);
        } else if (app.mode == Mode::Network) {
            if (!app.net) break;                       // no network: the robot waits (error shown in the panel)
            auto wheels = (*app.net)(s.obs().vector());
            l = wheels[0];
            r = wheels[1];
        } else {
            wander_command(&l, &r);
        }
        s.step(l, r);
        app.accum -= s.cfg().dt;
        if ((s.pos - app.trail.back()).norm() > 0.005) app.trail.push_back(s.pos);
    }
    if (app.accum > s.cfg().dt) app.accum = 0;      // could not keep up: drop the backlog
}

// ------------------------------------------------------------------ drawing helpers
struct View {   // world (metres, y up) -> screen (pixels, y down)
    float ox, oy, scale;
    double L, m;
    PointF p(Vec2 w) const { return PointF(float(ox + (w.x + m) * scale), float(oy + (L + m - w.y) * scale)); }
    float len(double metres) const { return float(metres * scale); }
};

constexpr double LIGHT_VIEW_RADIUS = 0.30;   // display only: size of the half-disc drawn in front of each light sensor

Color rgb(int r, int g, int b, int a = 255) { return Color(BYTE(a), BYTE(r), BYTE(g), BYTE(b)); }

void build_light_image() {
    const int N = 220;
    auto& s = *app.sim;
    double L = s.cfg().arena_size;
    app.light_img = std::make_unique<Bitmap>(N, N, PixelFormat32bppARGB);
    for (int j = 0; j < N; ++j)
        for (int i = 0; i < N; ++i) {
            double v = s.sensors().light_at({(i + 0.5) / N * L, (N - j - 0.5) / N * L});   // row 0 = top
            double k = std::min(1.0, v) * 0.75;
            auto mix = [&](int a, int b) { return int(a + (b - a) * k); };
            app.light_img->SetPixel(i, j, rgb(mix(250, 255), mix(248, 196), mix(242, 92)));
        }
}

void draw_text(Graphics& g, const std::wstring& t, float x, float y, float size, Color col, bool bold = false,
               const wchar_t* face = L"Segoe UI") {
    // Segoe UI / Consolas ship with Windows; fall back to the generic families if they are missing.
    FontFamily wanted(face);
    bool mono = std::wstring(face) == L"Consolas";
    const FontFamily* fam = wanted.IsAvailable() ? &wanted : (mono ? FontFamily::GenericMonospace() : FontFamily::GenericSansSerif());
    Font font(fam, size, bold ? FontStyleBold : FontStyleRegular, UnitPixel);
    SolidBrush br(col);
    g.DrawString(t.c_str(), -1, &font, PointF(x, y), &br);
}

std::wstring fmt(const wchar_t* f, ...) {
    wchar_t buf[256];
    va_list a;
    va_start(a, f);
    vswprintf(buf, 256, f, a);
    va_end(a);
    return buf;
}

void draw_arena(Graphics& g, const View& v, sim::Simulator& s, const std::vector<Vec2>& trail, bool axis_labels = true) {
    const auto& ar = s.arena();
    const auto& c = s.cfg();
    double L = ar.size;
    PointF tl = v.p({0, L});
    RectF arena_rect(tl.X, tl.Y, v.len(L), v.len(L));

    // floor with the light field (bright near the lamp, dark in the T's shadow)
    g.SetInterpolationMode(InterpolationModeBilinear);
    g.DrawImage(app.light_img.get(), arena_rect);
    Pen grid(rgb(0, 0, 0, 22), 1);
    for (double x = 0.5; x < L - 1e-9; x += 0.5) {
        g.DrawLine(&grid, v.p({x, 0}), v.p({x, L}));
        g.DrawLine(&grid, v.p({0, x}), v.p({L, x}));
    }
    for (double x = 0; axis_labels && x <= L + 1e-9; x += 0.5) {
        PointF a = v.p({x, 0}), b = v.p({0, x});
        draw_text(g, fmt(L"%.1f", x), a.X - 9, a.Y + 14, 11, rgb(120, 120, 120));
        draw_text(g, fmt(L"%.1f", x), b.X - 34, b.Y - 7, 11, rgb(120, 120, 120));
    }

    // fields of view, transparent, under everything else and clipped to the arena.
    // GDI+ angles are in degrees and go clockwise on screen, hence the minus signs.
    const double th_deg = s.theta * 180 / sim::PI;
    g.SetClip(arena_rect);
    if (app.show_rays) {
        // light sensors: they react to the lamp anywhere in the half-plane in front of them (cos > 0).
        // A light sensor has no range: the radius of the half-disc is only for display.
        SolidBrush lf(rgb(245, 196, 0, 38));
        Pen le(rgb(201, 160, 0, 120), 1.0f);
        float r = v.len(LIGHT_VIEW_RADIUS);
        for (double a : c.light_angles_deg) {
            PointF q = v.p(s.pos + sim::dir(s.theta + sim::deg2rad(a)) * c.robot_radius);
            RectF box(q.X - r, q.Y - r, 2 * r, 2 * r);
            g.FillPie(&lf, box, float(-(th_deg + a) - 90), 180.0f);
            g.DrawPie(&le, box, float(-(th_deg + a) - 90), 180.0f);
        }
        // camera: cone of cam_fov_deg starting at the front of the body, up to cam_range
        SolidBrush cf(rgb(59, 111, 216, 40));
        Pen ce(rgb(59, 111, 216, 140), 1.0f);
        float rc = v.len(c.cam_range);
        PointF q = v.p(s.pos + sim::dir(s.theta) * c.robot_radius);
        RectF box(q.X - rc, q.Y - rc, 2 * rc, 2 * rc);
        if (c.camera_enabled && c.camera_input) {                // ablation without camera: no cone
            g.FillPie(&cf, box, float(-th_deg - c.cam_fov_deg / 2), float(c.cam_fov_deg));
            g.DrawPie(&ce, box, float(-th_deg - c.cam_fov_deg / 2), float(c.cam_fov_deg));
        }
    }
    g.ResetClip();

    // outer walls, gaps, T-wall
    Pen wall(rgb(85, 85, 85), std::max(3.0f, v.len(0.02)));
    wall.SetStartCap(LineCapSquare);
    wall.SetEndCap(LineCapSquare);
    for (const auto& w : ar.walls)
        if (!w.t_wall) g.DrawLine(&wall, v.p(w.a), v.p(w.b));
    Pen gap(rgb(46, 158, 79), std::max(3.0f, v.len(0.015)));
    gap.SetDashStyle(DashStyleDash);
    const Vec2 sides[4][2] = {{{0, 0}, {1, 0}}, {{L, 0}, {0, 1}}, {{L, L}, {-1, 0}}, {{0, L}, {0, -1}}};
    for (const auto& gp : ar.gaps) {
        Vec2 o = sides[gp.side][0], d = sides[gp.side][1];
        g.DrawLine(&gap, v.p(o + d * gp.s0), v.p(o + d * gp.s1));
    }
    SolidBrush tb(rgb(68, 68, 68));
    for (const auto& r : ar.t_rects) {
        PointF a = v.p({r.x0, r.y1});
        g.FillRectangle(&tb, a.X, a.Y, v.len(r.x1 - r.x0), v.len(r.y1 - r.y0));
    }

    // lamp
    PointF lp = v.p(ar.light);
    SolidBrush glow(rgb(255, 210, 60, 70));
    float gr = v.len(0.07);
    g.FillEllipse(&glow, lp.X - gr, lp.Y - gr, 2 * gr, 2 * gr);
    PointF star[10];
    for (int i = 0; i < 10; ++i) {
        double a = -sim::PI / 2 + i * sim::PI / 5;
        float r = v.len(i % 2 ? 0.018 : 0.042);
        star[i] = PointF(lp.X + r * float(std::cos(a)), lp.Y + r * float(std::sin(a)));
    }
    SolidBrush sb(rgb(245, 196, 0));
    Pen sp(rgb(160, 124, 0), 1.2f);
    g.FillPolygon(&sb, star, 10);
    g.DrawPolygon(&sp, star, 10);

    // trail
    if (trail.size() > 1) {
        std::vector<PointF> pts;
        for (Vec2 q : trail) pts.push_back(v.p(q));
        pts.push_back(v.p(s.pos));
        Pen tp(rgb(59, 111, 216, 110), 1.3f);
        g.DrawLines(&tp, pts.data(), int(pts.size()));
    }

    // IR rays, drawn up to what the sensor detects (its reading gives the distance: d = range * (1 - value)):
    //   red = something detected (darker = closer), with a dot where it is;
    //   grey = nothing within range (short sensors);
    //   green dashed = nothing within range for a LONG-range sensor, e.g. its beam goes out through a gap.
    const auto& ob = s.obs();
    if (app.show_rays)
        for (size_t i = 0; i < c.ir_angles_deg.size(); ++i) {
            Vec2 u = sim::dir(s.theta + sim::deg2rad(c.ir_angles_deg[i]));
            Vec2 o = s.pos + u * c.robot_radius;
            double range = c.ir_range_of(i), val = ob.ir[i];
            bool hit = val > 0.08;                    // above the sensor noise (std 0.02): a real detection
            Vec2 end = o + u * (hit ? range * (1.0 - val) : range);
            if (hit) {
                Pen rp(rgb(214, 39, 40, int(110 + 145 * val)), range > 0.5 ? 1.6f : 2.0f);
                g.DrawLine(&rp, v.p(o), v.p(end));
                SolidBrush dot(rgb(214, 39, 40));
                PointF q = v.p(end);
                g.FillEllipse(&dot, q.X - 3.0f, q.Y - 3.0f, 6.0f, 6.0f);
            } else if (range > 0.5) {
                Pen gp(rgb(29, 158, 117, 200), 1.6f);
                gp.SetDashStyle(DashStyleDash);
                g.DrawLine(&gp, v.p(o), v.p(end));
            } else {
                Pen rp(rgb(130, 130, 130, 110), 1.0f);
                g.DrawLine(&rp, v.p(o), v.p(end));
            }
        }

    // dashed line from each light sensor to the lamp, when the lamp is in front of that sensor
    if (app.show_rays)
        for (double a : c.light_angles_deg) {
            Vec2 axis = sim::dir(s.theta + sim::deg2rad(a)), p = s.pos + axis * c.robot_radius;
            if ((ar.light - p).dot(axis) <= 0) continue;
            Pen lr(rgb(201, 160, 0, 200), 1.2f);
            lr.SetDashStyle(DashStyleDash);
            g.DrawLine(&lr, v.p(p), v.p(ar.light));
        }

    // buckets
    SolidBrush bb(rgb(240, 138, 36));
    Pen bp(rgb(154, 79, 0), 1.5f);
    float br = v.len(c.bucket_radius);
    for (size_t i = 0; i < s.buckets.size(); ++i) {
        if (!s.active[i]) continue;
        PointF q = v.p(s.buckets[i]);
        g.FillEllipse(&bb, q.X - br, q.Y - br, 2 * br, 2 * br);
        g.DrawEllipse(&bp, q.X - br, q.Y - br, 2 * br, 2 * br);
    }

    // robot: body, two wheels, heading
    PointF rc = v.p(s.pos);
    float rr = v.len(c.robot_radius);
    Vec2 fwd = sim::dir(s.theta), left = sim::dir(s.theta + sim::PI / 2);
    SolidBrush wb(rgb(40, 40, 40));
    for (int side : {-1, 1}) {
        Vec2 cen = s.pos + left * (side * c.wheel_base / 2);
        Vec2 a = fwd * 0.03, b = left * 0.012;
        PointF w[4] = {v.p(cen + a + b), v.p(cen + a - b), v.p(cen - a - b), v.p(cen - a + b)};
        g.FillPolygon(&wb, w, 4);
    }
    SolidBrush rb(rgb(59, 111, 216));
    Pen rpn(rgb(29, 61, 128), 2.0f);
    g.FillEllipse(&rb, rc.X - rr, rc.Y - rr, 2 * rr, 2 * rr);
    g.DrawEllipse(&rpn, rc.X - rr, rc.Y - rr, 2 * rr, 2 * rr);
    Pen hp(rgb(255, 255, 255), std::max(2.0f, v.len(0.012)));
    hp.SetEndCap(LineCapRound);
    g.DrawLine(&hp, rc, v.p(s.pos + fwd * (c.robot_radius * 0.6)));

    // pushing plate: curved, hollow side facing forward
    if (c.plate_enabled) {
        std::vector<PointF> pp;
        for (Vec2 q : s.plate_points()) pp.push_back(v.p(q));
        Pen plate(rgb(45, 45, 45), std::max(3.0f, v.len(c.plate_thickness)));
        plate.SetStartCap(LineCapRound);
        plate.SetEndCap(LineCapRound);
        plate.SetLineJoin(LineJoinRound);
        g.DrawLines(&plate, pp.data(), int(pp.size()));
    }

    // where each sensor sits on the body
    SolidBrush ir_b(rgb(214, 39, 40)), li_b(rgb(245, 196, 0)), ca_b(rgb(200, 220, 255));
    Pen outline(rgb(40, 40, 40), 1.0f);
    float d_ir = std::max(2.5f, v.len(0.009)), d_li = std::max(3.5f, v.len(0.014)), d_ca = std::max(3.5f, v.len(0.014));
    for (double a : c.ir_angles_deg) {
        PointF q = v.p(s.pos + sim::dir(s.theta + sim::deg2rad(a)) * c.robot_radius);
        g.FillEllipse(&ir_b, q.X - d_ir, q.Y - d_ir, 2 * d_ir, 2 * d_ir);
    }
    for (double a : c.light_angles_deg) {
        PointF q = v.p(s.pos + sim::dir(s.theta + sim::deg2rad(a)) * c.robot_radius);
        g.FillEllipse(&li_b, q.X - d_li, q.Y - d_li, 2 * d_li, 2 * d_li);
        g.DrawEllipse(&outline, q.X - d_li, q.Y - d_li, 2 * d_li, 2 * d_li);
    }
    PointF q = v.p(s.pos + fwd * c.robot_radius);
    g.FillRectangle(&ca_b, q.X - d_ca, q.Y - d_ca, 2 * d_ca, 2 * d_ca);
    g.DrawRectangle(&outline, q.X - d_ca, q.Y - d_ca, 2 * d_ca, 2 * d_ca);
}

void draw_bar(Graphics& g, float x, float y, float w, const std::wstring& label, double val, Color col) {
    draw_text(g, label, x, y - 2, 12, rgb(70, 70, 70));
    SolidBrush bg(rgb(232, 232, 232)), fg(col);
    float bx = x + 112, bw = w - 162;
    g.FillRectangle(&bg, bx, y, bw, 12.0f);
    g.FillRectangle(&fg, bx, y, float(bw * std::clamp(val, 0.0, 1.0)), 12.0f);
    draw_text(g, fmt(L"%.2f", val), bx + bw + 8, y - 2, 12, rgb(70, 70, 70), false, L"Consolas");
}

void draw_panel(Graphics& g, float x, float y, float w) {
    auto& s = *app.sim;
    auto in = s.info();
    const auto& c = s.cfg();
    draw_text(g, L"Simulateur ER", x, y, 22, rgb(30, 30, 30), true);
    y += 34;
    draw_text(g, fmt(L"Disposition (seed) %llu   ·   %d seaux", (unsigned long long)app.seed, in.n_buckets), x, y, 13, rgb(60, 60, 60));
    y += 20;
    std::wstring who = app.mode == Mode::Keyboard ? L"clavier (flèches)"
                     : app.mode == Mode::Wander ? L"aléatoire (entrée de test)"
                     : !app.evolved.empty()
                         ? fmt(L"réseau %ls (H = %d), génome évolué ", arch_name(app.arch), app.n_hidden) + app.evolved_name
                         : fmt(L"réseau %ls (H = %d), génome aléatoire n° %llu", arch_name(app.arch), app.n_hidden,
                               (unsigned long long)app.genome_seed);
    draw_text(g, L"Pilote : " + who + fmt(L"   ·   vitesse ×%d", app.speed), x, y, 13, rgb(60, 60, 60));
    y += 20;
    if (app.mode == Mode::Network && !app.net) {
        draw_text(g, L"Réseau indisponible : " + app.net_error, x, y, 12, rgb(200, 60, 30));
        y += 18;
    }
    draw_text(g, L"Config : " + app.config_note, x, y, 12, rgb(110, 110, 110));
    y += 30;

    // time bar
    double frac = in.time / c.episode_time;
    SolidBrush bg(rgb(232, 232, 232)), fg(rgb(59, 111, 216));
    g.FillRectangle(&bg, x, y, w, 8.0f);
    g.FillRectangle(&fg, x, y, float(w * std::min(1.0, frac)), 8.0f);
    y += 14;
    draw_text(g, fmt(L"t = %.1f s / %.0f s", in.time, c.episode_time), x, y, 14, rgb(30, 30, 30), true);
    y += 24;

    std::wstring state = L"en cours";
    Color sc = rgb(46, 158, 79);
    if (s.done) {
        sc = rgb(200, 60, 30);
        if (in.terminated_by == "all_out") state = L"FIN : tous les seaux sont sortis";
        else if (in.terminated_by == "robot_left") state = L"FIN : le robot est sorti de l'arène";
        else state = L"FIN : temps écoulé";
    } else if (app.paused) {
        state = L"pause";
        sc = rgb(200, 140, 0);
    }
    draw_text(g, state, x, y, 14, sc, true);
    if (s.done) draw_text(g, L"R : recommencer    N : disposition suivante", x, y + 20, 12, rgb(110, 110, 110));
    y += s.done ? 44 : 30;

    draw_text(g, fmt(L"Seaux sortis       %d / %d", in.buckets_out, in.n_buckets), x, y, 13, rgb(40, 40, 40), false, L"Consolas");
    y += 19;
    draw_text(g, fmt(L"Chocs murs         %d", in.wall_hits), x, y, 13, rgb(40, 40, 40), false, L"Consolas");
    y += 19;
    draw_text(g, fmt(L"Contacts seaux     %d", in.bucket_contacts), x, y, 13, rgb(40, 40, 40), false, L"Consolas");
    y += 19;
    draw_text(g, fmt(L"Distance parcourue %.2f m", in.distance_travelled), x, y, 13, rgb(40, 40, 40), false, L"Consolas");
    y += 19;
    int n_seen = 0, n_touched = 0;
    for (bool b : in.bucket_seen) n_seen += b;
    for (bool b : in.bucket_touched) n_touched += b;
    draw_text(g, fmt(L"Seaux vus / touchés %d / %d sur %d", n_seen, n_touched, in.n_buckets), x, y, 13,
              rgb(40, 40, 40), false, L"Consolas");
    y += 19;
    draw_text(g, fmt(L"Surface explorée   %.0f %%", 100 * in.area_covered), x, y, 13, rgb(40, 40, 40), false,
              L"Consolas");
    y += 30;

    const auto& ob = s.obs();
    draw_text(g, fmt(L"Capteurs (%d entrées du contrôleur, 0 à 1)", c.n_inputs()), x, y, 13, rgb(30, 30, 30), true);
    y += 22;
    {   // legend: same symbols as on the robot
        SolidBrush ir_b(rgb(214, 39, 40)), li_b(rgb(245, 196, 0)), ca_b(rgb(200, 220, 255));
        Pen outline(rgb(40, 40, 40), 1.0f);
        g.FillEllipse(&ir_b, x, y + 4, 7.0f, 7.0f);
        draw_text(g, L"IR", x + 11, y - 1, 12, rgb(70, 70, 70));
        g.FillEllipse(&li_b, x + 45, y + 3, 9.0f, 9.0f);
        g.DrawEllipse(&outline, x + 45, y + 3, 9.0f, 9.0f);
        draw_text(g, L"lumière (demi-disque = champ)", x + 58, y - 1, 12, rgb(70, 70, 70));
        g.FillRectangle(&ca_b, x + 235, y + 3, 9.0f, 9.0f);
        g.DrawRectangle(&outline, x + 235, y + 3, 9.0f, 9.0f);
        draw_text(g, fmt(L"caméra (cône %.0f°)", c.cam_fov_deg), x + 248, y - 1, 12, rgb(70, 70, 70));
    }
    y += 24;
    for (size_t i = 0; i < ob.ir.size(); ++i, y += 18)
        draw_bar(g, x, y, w, fmt(L"IR %+4.0f°", c.ir_angles_deg[i]), ob.ir[i], rgb(214, 39, 40));
    y += 6;
    draw_bar(g, x, y, w, fmt(L"Lum. av. G %+.0f°", c.light_angles_deg[0]), ob.light[0], rgb(230, 170, 0));
    y += 18;
    draw_bar(g, x, y, w, fmt(L"Lum. av. D %+.0f°", c.light_angles_deg[1]), ob.light[1], rgb(230, 170, 0));
    y += 24;
    if (!c.camera_input) {
        draw_text(g, L"Caméra : retirée (pas une entrée du réseau)", x, y - 2, 12, rgb(70, 70, 70));
        y += 18;
    }
    for (size_t i = 0; i < ob.cam.size(); ++i, y += 18)
        draw_bar(g, x, y, w, !c.camera_enabled ? std::wstring(L"Caméra (débranchée)")
                             : ob.cam.size() == 1 ? fmt(L"Caméra %.0f°", c.cam_fov_deg) : fmt(L"Caméra %zu", i), ob.cam[i],
                 rgb(240, 138, 36));
    y += 16;
    draw_text(g, L"M : pilote (aléatoire → réseau → clavier)    A / B / C / D : architecture    G : nouveau génome\n"
                 L"Flèches : conduire    Espace : pause    N / P : disposition suivante / précédente\n"
                 L"R : recommencer    H : rayons    + / − : vitesse    T : durée (60/120/180/300 s)    Échap : quitter",
              x, y, 12, rgb(110, 110, 110));
}

// Comparison mode: one small arena per robot in a grid, and a ranking on the right.
void paint_racers(Graphics& g, int W, int H) {
    const float panel_w = 300, label_h = 34;
    const int n = int(racers.size());
    const int cols = int(std::ceil(std::sqrt(double(n)))), rows = (n + cols - 1) / cols;
    const double L = app.cfg.arena_size, m = 0.05;
    const float cell_w = (W - panel_w - 20.0f) / cols, cell_h = (H - 20.0f) / rows;
    const float scale = float(std::max(10.0, std::min(double(cell_w) - 8, double(cell_h) - label_h - 8) / (L + 2 * m)));
    for (int k = 0; k < n; ++k) {
        auto& r = racers[k];
        float x0 = 10.0f + (k % cols) * cell_w, y0 = 10.0f + (k / cols) * cell_h;
        View v{x0, y0 + label_h, scale, L, m};
        draw_arena(g, v, *r.sim, r.trail, false);
        auto in = r.sim->info();
        bool all = in.n_buckets > 0 && in.buckets_out == in.n_buckets;
        std::wstring st = r.net ? fmt(L"%d / %d seaux", in.buckets_out, in.n_buckets) : L"génome illisible";
        if (all) {
            double t = 0;
            for (double b : in.bucket_out_times) t = std::max(t, b);
            st += fmt(L"  ✓ en %.0f s", t);
        }
        if (in.terminated_by == "robot_left") st += L"  (sorti de l'arène)";
        draw_text(g, r.name, x0 + 2, y0 + 1, 13, rgb(30, 30, 30), true);
        draw_text(g, st, x0 + 2, y0 + 17, 12, all ? rgb(29, 158, 117) : rgb(80, 80, 80), all);
    }
    // panel: time, layout, ranking
    float x = W - panel_w + 6, y = 14;
    draw_text(g, L"Comparaison", x, y, 20, rgb(30, 30, 30), true);
    y += 30;
    double t = racers[0].sim->info().time;
    for (auto& r : racers) t = std::max(t, r.sim->info().time);
    draw_text(g, fmt(L"Disposition (seed) %llu", (unsigned long long)app.seed), x, y, 13, rgb(60, 60, 60));
    y += 18;
    draw_text(g, fmt(L"t = %.1f s / %.0f s   ·   vitesse ×%d", t, app.cfg.episode_time, app.speed), x, y, 13,
              rgb(60, 60, 60));
    y += 18;
    draw_text(g, L"Config : " + app.config_note, x, y, 12, rgb(110, 110, 110));
    y += 28;
    draw_text(g, L"Classement", x, y, 14, rgb(30, 30, 30), true);
    y += 22;
    std::vector<int> order(n);
    for (int k = 0; k < n; ++k) order[k] = k;
    auto key = [&](int k) {                         // more buckets out first, then the earliest last bucket
        auto in = racers[k].sim->info();
        double last = 0;
        for (double b : in.bucket_out_times) if (!std::isnan(b)) last = std::max(last, b);
        return std::make_pair(-in.buckets_out, last);
    };
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return key(a) < key(b); });
    for (int k : order) {
        auto in = racers[k].sim->info();
        draw_text(g, fmt(L"%d / %d   ", in.buckets_out, in.n_buckets) + racers[k].name, x, y, 12.5f, rgb(50, 50, 50),
                  false, L"Consolas");
        y += 18;
    }
    y += 16;
    draw_text(g, L"N / P : disposition suivante / précédente\nR : recommencer    Espace : pause\n"
                 L"T : durée (60/120/180/300 s)\nH : rayons    + / − : vitesse\nÉchap : quitter",
              x, y, 12, rgb(110, 110, 110));
}

void paint(HWND hwnd, HDC hdc) {
    RECT rc;
    GetClientRect(hwnd, &rc);
    int W = rc.right, H = rc.bottom;
    if (W <= 0 || H <= 0) return;
    Bitmap buffer(W, H, PixelFormat32bppARGB);                  // double buffering: draw off-screen, then copy
    Graphics g(&buffer);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
    g.Clear(rgb(244, 244, 244));

    if (!racers.empty()) {
        paint_racers(g, W, H);
        Graphics screen(hdc);
        screen.DrawImage(&buffer, 0, 0);
        return;
    }
    const float panel_w = 360;
    double L = app.sim->cfg().arena_size, m = 0.14;
    float avail_w = std::max(200.0f, W - panel_w - 40.0f), avail_h = std::max(200.0f, H - 40.0f);
    float scale = float(std::min(avail_w, avail_h) / (L + 2 * m));
    View v{20.0f, 20.0f + (avail_h - float((L + 2 * m) * scale)) / 2, scale, L, m};
    draw_arena(g, v, *app.sim, app.trail);
    draw_panel(g, 40.0f + float((L + 2 * m) * scale), 24.0f, panel_w - 30);

    Graphics screen(hdc);
    screen.DrawImage(&buffer, 0, 0);
}

LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_TIMER: {
        auto now = std::chrono::steady_clock::now();
        double real = std::chrono::duration<double>(now - app.last).count();
        app.last = now;
        advance(std::min(real, 0.25));
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }
    case WM_KEYDOWN:
        if (!racers.empty() && (wp == 'M' || wp == 'A' || wp == 'B' || wp == 'C' || wp == 'D' || wp == 'G' || wp == VK_UP ||
                                wp == VK_DOWN || wp == VK_LEFT || wp == VK_RIGHT))
            return 0;                                             // single-robot keys: not in comparison mode
        switch (wp) {
        case VK_UP: case VK_DOWN: case VK_LEFT: case VK_RIGHT: app.mode = Mode::Keyboard; break;
        case 'M':
            app.mode = app.mode == Mode::Wander ? Mode::Network : app.mode == Mode::Network ? Mode::Keyboard : Mode::Wander;
            if (app.mode == Mode::Network) start_layout(app.seed);   // the network starts from the beginning
            break;
        case 'A': case 'B': case 'C': case 'D':                   // choose the architecture of the network
            app.arch = wp == 'A' ? ctrl::Arch::A : wp == 'B' ? ctrl::Arch::B : wp == 'C' ? ctrl::Arch::C : ctrl::Arch::D;
            app.evolved.clear();                                  // back to random genomes
            build_network();
            app.mode = Mode::Network;
            start_layout(app.seed);
            break;
        case 'G':                                                 // another random genome, same layout
            ++app.genome_seed;
            app.evolved.clear();                                  // back to random genomes
            build_network();
            app.mode = Mode::Network;
            start_layout(app.seed);
            break;
        case VK_SPACE: app.paused = !app.paused; break;
        case 'N': start_layout(app.seed + 1); break;
        case 'P': start_layout(app.seed > 0 ? app.seed - 1 : 0); break;
        case 'R': start_layout(app.seed); break;
        case 'H': app.show_rays = !app.show_rays; break;
        case 'T': {                                               // episode length: 60 -> 120 -> 180 -> 300 -> 60 s
            const double lengths[] = {60, 120, 180, 300};
            double next = lengths[0];
            for (double l : lengths)
                if (l > app.cfg.episode_time + 1e-9) { next = l; break; }
            app.cfg.episode_time = next;
            app.sim = std::make_unique<sim::Simulator>(app.cfg);  // the simulator keeps its own copy of the config
            app.cfg_file.episode_time = next;
            for (auto& r : racers) {
                r.cfg.episode_time = next;
                r.sim = std::make_unique<sim::Simulator>(r.cfg);
            }
            start_layout(app.seed);
            break;
        }
        case VK_ADD: case VK_OEM_PLUS: app.speed = std::min(16, app.speed * 2); break;
        case VK_SUBTRACT: case VK_OEM_MINUS: app.speed = std::max(1, app.speed / 2); break;
        case VK_ESCAPE: DestroyWindow(hwnd); break;
        }
        return 0;
    case WM_DROPFILES: {                                          // a best_genome.txt dropped on the window
        wchar_t path[MAX_PATH];
        if (DragQueryFileW(reinterpret_cast<HDROP>(wp), 0, path, MAX_PATH) && load_genome_file(path)) {
            build_network();
            start_layout(app.seed);
        }
        DragFinish(reinterpret_cast<HDROP>(wp));
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;                                                // everything is repainted in WM_PAINT
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        paint(hwnd, hdc);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_GETMINMAXINFO:
        reinterpret_cast<MINMAXINFO*>(lp)->ptMinTrackSize = {760, 620};
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProc(hwnd, msg, wp, lp);
}

std::wstring exe_dir() {
    wchar_t path[MAX_PATH];
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    std::wstring p(path);
    return p.substr(0, p.find_last_of(L"\\/") + 1);
}

std::string narrow(const std::wstring& w) {
    int n = WideCharToMultiByte(CP_ACP, 0, w.c_str(), -1, nullptr, 0, nullptr, nullptr);
    std::string s(n > 0 ? n - 1 : 0, '\0');
    WideCharToMultiByte(CP_ACP, 0, w.c_str(), -1, s.data(), n, nullptr, nullptr);
    return s;
}

}  // namespace

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int show) {
    SetProcessDPIAware();                                        // sharp rendering on high-DPI screens
    GdiplusStartupInput gin;
    ULONG_PTR gtoken;
    GdiplusStartup(&gtoken, &gin, nullptr);

    // command line and configuration
    int argc = 0;
    wchar_t** argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    std::wstring config_path = exe_dir() + L"config.json";
    bool explicit_config = false;
    std::wstring genome_file;
    double episode_time = 0;                                     // --time: 0 = the value of the configuration
    std::vector<std::filesystem::path> compare;                  // --compare-dir / --compare
    if (argc == 2) genome_file = argv[1];                        // a file dropped on the .exe icon
    for (int i = 1; i + 1 < argc; ++i) {
        std::wstring a = argv[i];
        if (a == L"--seed") app.seed = std::wcstoull(argv[++i], nullptr, 10);
        else if (a == L"--buckets") app.forced_buckets = _wtoi(argv[++i]);
        else if (a == L"--config") { config_path = argv[++i]; explicit_config = true; }
        else if (a == L"--arch") {
            try {
                app.arch = ctrl::parse_arch(narrow(argv[++i]));
                app.mode = Mode::Network;
            } catch (const std::exception& e) {
                MessageBoxA(nullptr, e.what(), "Simulateur ER : --arch doit valoir A, B ou C", MB_ICONWARNING);
            }
        }
        else if (a == L"--hidden") app.n_hidden = _wtoi(argv[++i]);
        else if (a == L"--genome") { app.genome_seed = std::wcstoull(argv[++i], nullptr, 10); app.mode = Mode::Network; }
        else if (a == L"--init-range") app.init_range = _wtof(argv[++i]);
        else if (a == L"--genome-file") genome_file = argv[++i];
        else if (a == L"--time") episode_time = _wtof(argv[++i]);
        else if (a == L"--compare-dir") {
            // every species_*.txt of the folder (tools/export_families.py), or else every .txt but summary
            std::filesystem::path dir(argv[++i]);
            std::error_code ec;
            for (int pass = 0; pass < 2 && compare.empty(); ++pass)
                for (const auto& e : std::filesystem::directory_iterator(dir, ec)) {
                    auto name = e.path().filename().wstring();
                    if (e.path().extension() != L".txt") continue;
                    if (pass == 0 ? name.rfind(L"species_", 0) == 0 : name.rfind(L"summary", 0) != 0)
                        compare.push_back(e.path());
                }
            auto num = [](const std::filesystem::path& p) {     // species_2 before species_10
                std::wstring s = p.stem().wstring();
                size_t a = s.find_first_of(L"0123456789");
                return a == std::wstring::npos ? 0 : std::wcstol(s.c_str() + a, nullptr, 10);
            };
            std::sort(compare.begin(), compare.end(), [&](const auto& x, const auto& y) { return num(x) < num(y); });
            if (compare.empty())
                MessageBoxW(nullptr, (L"Aucun génome .txt dans " + dir.wstring()).c_str(), L"Simulateur ER", MB_ICONWARNING);
        } else if (a == L"--compare") {
            while (i + 1 < argc && std::wstring(argv[i + 1]).rfind(L"--", 0) != 0) compare.push_back(argv[++i]);
        }
    }
    LocalFree(argv);
    std::vector<std::string> unknown;
    if (app.cfg.load_json(narrow(config_path), &unknown)) {
        app.config_note = config_path.substr(config_path.find_last_of(L"\\/") + 1);
        // the keys of the "ea" section (evolution parameters) are expected in an experiment file: not counted
        static const char* ea_keys[] = {"ea", "simulator", "arch", "n_hidden", "init_range", "gene_bound", "pop_size",
            "generations", "episodes", "selection", "tournament_k", "truncation_fraction", "elites", "crossover",
            "p_crossover", "recurrent_follows_hidden", "mutation_rate", "mutation_sigma", "w_wall", "stage_threshold",
            "stage_patience", "stage_max_generations", "validation_size", "validation_seed", "validation_every",
            "seed", "threads", "islands", "migration_interval", "start_stage", "w_reverse", "evolve_plate",
            "plate_length_max", "plate_bend_max_deg", "algorithm"};
        size_t n_unknown = 0;
        for (const auto& k : unknown) {
            bool expected = k.rfind("_", 0) == 0 || k.rfind("neat_", 0) == 0;   // comments, NEAT parameters
            for (const char* e : ea_keys) expected = expected || k == e;
            n_unknown += !expected;
        }
        if (n_unknown) app.config_note += fmt(L" (%zu clé(s) inconnue(s) ignorée(s))", n_unknown);
    } else if (explicit_config) {
        MessageBoxW(nullptr, (L"Impossible de lire " + config_path).c_str(), L"Simulateur ER", MB_ICONWARNING);
    }

    if (episode_time > 0) app.cfg.episode_time = episode_time;
    app.cfg_file = app.cfg;
    try {
        app.sim = std::make_unique<sim::Simulator>(app.cfg);
        if (!genome_file.empty()) load_genome_file(genome_file);
        for (const auto& path : compare) racers.push_back(make_racer(path));
        if (!racers.empty()) app.show_rays = false;               // small arenas: rays off (H to show them)
        build_network();
        start_layout(app.seed);
    } catch (const std::exception& e) {
        MessageBoxA(nullptr, e.what(), "Simulateur ER : configuration invalide", MB_ICONERROR);
        return 1;
    }
    build_light_image();

    WNDCLASSW wc{};
    wc.lpfnWndProc = wnd_proc;
    wc.hInstance = inst;
    wc.lpszClassName = L"SimulateurER";
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hIcon = LoadIcon(inst, MAKEINTRESOURCE(1));
    RegisterClassW(&wc);
    HWND hwnd = CreateWindowW(L"SimulateurER", L"Simulateur ER : robot et seaux", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT,
                              CW_USEDEFAULT, 1180, 860, nullptr, nullptr, inst, nullptr);
    DragAcceptFiles(hwnd, TRUE);                                 // drag and drop of best_genome.txt
    ShowWindow(hwnd, racers.empty() ? show : SW_SHOWMAXIMIZED);
    app.last = std::chrono::steady_clock::now();
    SetTimer(hwnd, 1, 15, nullptr);                              // ~60 redraws per second

    MSG msg;
    while (GetMessage(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    app.light_img.reset();                                       // GDI+ objects must die before GDI+ shuts down
    GdiplusShutdown(gtoken);
    return 0;
}
