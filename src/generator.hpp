#pragma once
#include <algorithm>
#include <cmath>
#include <random>
#include <string>
#include <vector>

// Units: 30 = one block. Ground row center is y = 15.
namespace lay {

enum Mode { Cube, Ship, Ball, Ufo, Wave, Robot, Spider, Swing, ModeCount };

struct Options {
    int difficulty = 2;   // 0 (easy) .. 9 (extreme demon)
    int sync = 80;        // % of clicks snapped to the beat
    int bpm = 140;
    int fun = 5;          // 1..10
    int seconds = 45;
    bool speedChanges = true;
    bool modes[ModeCount] = {true, true, true, false, true, false, false, false};
};

class Generator {
public:
    Generator(Options o, int blockId, float startX, unsigned seed)
        : opt(o), block(blockId), x(std::ceil(startX / 30.f) * 30.f), rng(seed) {
        time = x / 311.58f;
    }

    std::string run() {
        std::vector<int> allowed;
        for (int i = 0; i < ModeCount; i++)
            if (opt.modes[i]) allowed.push_back(i);
        if (allowed.empty()) allowed.push_back(Cube);

        float end = time + opt.seconds;
        int mode = allowed.front();
        if (opt.modes[Cube]) mode = Cube;
        bool first = true;

        while (time < end) {
            if (!first && allowed.size() > 1) {
                int next = mode;
                while (next == mode) next = allowed[irand(0, allowed.size() - 1)];
                mode = next;
            }
            enter(mode, first);
            first = false;
            // more fun = shorter sections = more variety
            float length = std::min(end - time, 11.f - opt.fun * .7f + frand(0, 2));
            length = std::max(length, 3.f);
            float stop = time + length;
            switch (mode) {
                case Cube: case Robot: jumps(stop); break;
                case Ball: case Spider: flips(stop, mode == Spider); break;
                default: corridor(stop, mode); break;
            }
        }
        return out;
    }

private:
    Options opt;
    int block;
    float x, time = 0, speed = 311.58f;
    std::mt19937 rng;
    std::string out;

    int irand(int a, int b) { return std::uniform_int_distribution<int>(a, b)(rng); }
    float frand(float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng); }
    float hardness() const { return opt.difficulty / 9.f; }

    void add(int id, float px, float py, float sx = 1, float sy = 1, bool flipY = false) {
        out += "1," + std::to_string(id) + ",2," + std::to_string(px) + ",3," + std::to_string(py);
        if (sx != 1 || sy != 1)
            out += ",128," + std::to_string(sx) + ",129," + std::to_string(sy);
        if (flipY) out += ",5,1";
        out += ";";
    }

    void advance(float to) {
        if (to <= x) return;
        time += (to - x) / speed;
        x = to;
    }

    void enter(int mode, bool first) {
        static const int portals[] = {12, 13, 47, 111, 660, 745, 1331, 1933};
        advance(x + 90);
        add(10, x, 135, 1, 8);                 // normal gravity
        add(portals[mode], x, 105, 1, 4);      // tall so it can't be missed
        if (first) add(99, x + 30, 105, 1, 4); // normal size
        if (first || opt.speedChanges) {
            static const int ids[] = {200, 201, 202, 203, 1334};
            static const float v[] = {251.16f, 311.58f, 387.42f, 468.f, 576.f};
            int s = 1;
            if (opt.speedChanges) {
                int lo = opt.difficulty >= 7 ? 2 : (opt.difficulty >= 3 ? 1 : 0);
                int hi = opt.difficulty >= 7 ? 4 : (opt.difficulty >= 3 ? 3 : 2);
                if (opt.fun < 4) hi = std::max(lo, hi - 1);
                s = irand(lo, hi);
            }
            add(ids[s], x + 60, 105, 1, 4);
            speed = v[s];
        }
        advance(x + 60 + speed * .6f);         // reaction room
    }

    // Snaps a click position to the half-beat grid (never earlier than px).
    float snap(float px) {
        if (irand(1, 100) > opt.sync) return px + frand(0, 30);
        float step = 30.f / opt.bpm;
        float t = time + (px - x) / speed;
        return x + (std::ceil(t / step) * step - time) * speed;
    }

    float targetWindow() const { // seconds in which the click still works
        return .22f - .175f * hardness();
    }

    void jumps(float stop) {
        const float airtime = .43f, height = 64.f;
        float L = speed * airtime;
        float x1 = L * (1 - std::sqrt(1 - 21.f / height)) / 2;
        int count = 1, repeat = 0;
        float gap = 0;
        while (time < stop) {
            if (repeat <= 0) { // a motif repeats a few times to feel rhythmic
                float best = 1e9f;
                count = 1;
                for (int n = 1; n <= 3; n++) {
                    float w = (L - 2 * x1 - (30 * (n - 1) + 36)) / speed;
                    if (w < .03f) continue;
                    float score = std::abs(w - targetWindow()) + frand(0, .02f + .004f * opt.fun);
                    if (score < best) { best = score; count = n; }
                }
                gap = speed * (.40f - .28f * hardness() + frand(0, .12f));
                repeat = opt.fun >= 7 ? irand(1, 2) : irand(2, 4);
            }
            repeat--;
            float width = 30.f * (count - 1) + 36;
            float window = std::max(0.f, L - 2 * x1 - width);
            float click = snap(x + gap);
            // left edge of first spike hitbox = a; click sits mid-window
            float a = click + window / 2 + 15 + x1;
            for (int i = 0; i < count; i++)
                add(8, a + 3 + 30 * i, 15);
            advance(click + window / 2 + L);
        }
    }

    void flips(float stop, bool spider) {
        float top = spider ? 270.f : 240.f;
        float from = x - 60;
        bool onFloor = true;
        float travel = spider ? 0.f : speed * .40f;
        while (time < stop) {
            int n = 1 + (frand(0, 1) < hardness()) + (opt.difficulty >= 7 && irand(0, 1));
            float window = targetWindow() * speed;
            float click = snap(x + speed * (.30f - .2f * hardness()));
            float a = click + window / 2 + 15 + (spider ? 0.f : speed * .1f);
            for (int i = 0; i < n; i++)
                add(8, a + 3 + 30 * i, onFloor ? 15 : top - 15, 1, 1, !onFloor);
            advance(std::max(click + window / 2 + travel, a + 30 * n + 15));
            onFloor = !onFloor;
        }
        for (float bx = from; bx <= x + 30; bx += 30) add(block, bx, top + 15);
        if (!onFloor) { // bring the player back down safely
            add(10, x + 30, 135, 1, 8);
            advance(x + speed * .5f);
        }
    }

    void corridor(float stop, int mode) {
        float h = hardness();
        float gap, slope;
        switch (mode) {
            case Wave:  gap = 165 - 105 * h; slope = .35f + .5f * h; break;
            case Ufo:   gap = 210 - 90 * h;  slope = .10f + .2f * h; break;
            case Swing: gap = 225 - 100 * h; slope = .15f + .25f * h; break;
            default:    gap = 210 - 120 * h; slope = .20f + .35f * h; break;
        }
        float center = 150, target = 150, open = 90;
        while (time < stop) {
            float g = gap + open; // wide entrance, then narrows
            open = std::max(0.f, open - 12);
            if (std::abs(target - center) < 5) {
                float range = 30 + 8.f * opt.fun;
                target = std::clamp(150 + frand(-range, range), g / 2 + 30, 270 - g / 2);
            }
            center += std::clamp(target - center, -30 * slope, 30 * slope);
            float low = center - g / 2, high = center + g / 2;
            add(block, x + 15, low - 15);
            add(block, x + 15, high + 15);
            if (open == 0 && irand(1, 100) <= int(4 + 14 * h)) {
                bool up = irand(0, 1);
                add(39, x + 15, up ? high - 7 : low + 7, 1, 1, up);
            }
            advance(x + 30);
        }
        advance(x + speed * .3f);
    }
};

} // namespace lay
