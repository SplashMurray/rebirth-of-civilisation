// Rebirth of Civilisation - painted unit sprites: reading, colouring and scaling them
// SPDX-License-Identifier: MIT
#include "Sprites.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>

static bool readFile(const std::string& path, std::vector<uint8_t>& out) {
    std::ifstream f(std::filesystem::u8path(path), std::ios::binary);
    if (!f) return false;
    out.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    return true;
}

bool Sprites::open(const std::string& d) {
    dir = d;
    byUnit.clear();
    cache.clear();
    titleIm = Image();
    titleMissing = groundsMissing = false;
    groundsIm = Image();
    std::vector<uint8_t> raw;
    if (!readFile(dir + "sprites.txt", raw)) return false;
    std::istringstream in(std::string(raw.begin(), raw.end()));
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        std::vector<std::string> f;
        std::istringstream ls(line);
        for (std::string s; std::getline(ls, s, '|');) f.push_back(s);
        if (f.size() < 6 || f[0].find_first_of("/\\:") != std::string::npos) continue;
        Sprite s;
        s.file = f[0];
        s.size = std::clamp(std::atof(f[2].c_str()), 0.2, 4.0);
        s.base = std::clamp(std::atof(f[3].c_str()), 0.2, 4.0);
        s.footX = std::atoi(f[4].c_str());
        s.footY = std::atoi(f[5].c_str());
        int people = -1;  // the seventh field, if any: the one people it is for
        s.flagRight = f.size() > 7 && f[7] == "right";
        s.flagLeft = f.size() > 7 && f[7] == "left";
        if (f[1].rfind("Palace ", 0) == 0 && f.size() > 6) {
            static const char* PARTS[] = {"Hall", "Tower", "Wing", "Garden", "Court", "Wall"};
            int style = std::atoi(f[6].c_str());
            for (int k = 0; k < 6; k++) if (f[1].substr(7) == PARTS[k] && style >= 1 && style <= 8) byUnit[id(PALACE + k, style)] = s;
            continue;
        }
        if (f.size() > 6 && !f[6].empty()) {
            for (size_t k = 0; k < g_primates.size(); k++) if (g_primates[k].name == f[6]) people = (int)k;
            for (size_t k = 0; k < g_tribes.size(); k++) if (g_tribes[k].name == f[6]) people = peopleOf(-1, (int)k);
            if (people < 0) continue;
        }
        for (size_t u = 0; u < g_units.size(); u++) if (g_units[u].name == f[1]) byUnit[id((int)u, people)] = s;
        if (f[1] == "Leader" && people >= 0) byUnit[id(LEADER, people)] = s;
    }
    return !byUnit.empty();
}

Sprites::Sprite* Sprites::find(int type, int people) {
    if (people >= 0) if (Sprite* own = read(id(type, people))) return own;
    return read(id(type, -1));
}

Sprites::Sprite* Sprites::read(int which) {
    auto it = byUnit.find(which);
    if (it == byUnit.end()) return nullptr;
    Sprite& s = it->second;
    if (!s.tried) {
        s.tried = true;
        std::vector<uint8_t> raw;
        int w2 = 0;
        if (readFile(dir + s.file, raw) && decodeQoi(raw, w2, s.h, s.px) && w2 % 2 == 0) s.w = w2 / 2;
        else s.px.clear();
    }
    return s.px.empty() ? nullptr : &s;
}

// The QOI image format (qoiformat.org): small, lossless and simple enough to need no library
bool Sprites::decodeQoi(const std::vector<uint8_t>& d, int& w, int& h, std::vector<uint8_t>& out) {
    if (d.size() < 22 || d[0] != 'q' || d[1] != 'o' || d[2] != 'i' || d[3] != 'f') return false;
    auto be = [&](int i) { return (uint32_t)d[i] << 24 | (uint32_t)d[i + 1] << 16 | (uint32_t)d[i + 2] << 8 | d[i + 3]; };
    uint32_t ww = be(4), hh = be(8);
    if (ww == 0 || hh == 0 || ww > 4096 || hh > 4096) return false;
    w = (int)ww;
    h = (int)hh;
    out.assign((size_t)ww * hh * 4, 0);
    uint8_t seen[64][4] = {}, p[4] = {0, 0, 0, 255};
    size_t i = 14, end = d.size() - 8;
    int run = 0;
    for (size_t o = 0; o < out.size(); o += 4) {
        if (run > 0) run--;
        else {
            if (i >= end) return false;  // cut short
            int b = d[i++];
            if (b == 0xFE || b == 0xFF) {
                size_t n = b == 0xFE ? 3 : 4;
                if (i + n > d.size()) return false;
                for (size_t k = 0; k < n; k++) p[k] = d[i++];
            } else if ((b >> 6) == 0) {
                for (int k = 0; k < 4; k++) p[k] = seen[b][k];
            } else if ((b >> 6) == 1) {
                p[0] = (uint8_t)(p[0] + ((b >> 4) & 3) - 2);
                p[1] = (uint8_t)(p[1] + ((b >> 2) & 3) - 2);
                p[2] = (uint8_t)(p[2] + (b & 3) - 2);
            } else if ((b >> 6) == 2) {
                int b2 = d[i++], dg = (b & 63) - 32;
                p[0] = (uint8_t)(p[0] + dg - 8 + ((b2 >> 4) & 15));
                p[1] = (uint8_t)(p[1] + dg);
                p[2] = (uint8_t)(p[2] + dg - 8 + (b2 & 15));
            } else run = b & 63;
            uint8_t* s = seen[(p[0] * 3 + p[1] * 5 + p[2] * 7 + p[3] * 11) % 64];
            for (int k = 0; k < 4; k++) s[k] = p[k];
        }
        for (int k = 0; k < 4; k++) out[o + k] = p[k];
    }
    return true;
}

namespace {
// Which source pixels make up each target pixel, and by how much (a cubic filter: soft enough not to shimmer, crisp enough to read)
struct Weights { std::vector<int> first; std::vector<std::vector<float>> w; };
Weights weights(int from, int to) {
    Weights r;
    double scale = (double)from / to, wide = std::max(1.0, scale), reach = 2 * wide;
    auto cubic = [](double x) {
        x = std::fabs(x);
        return x < 1 ? 1.5 * x * x * x - 2.5 * x * x + 1 : x < 2 ? -0.5 * x * x * x + 2.5 * x * x - 4 * x + 2 : 0.0;
    };
    for (int i = 0; i < to; i++) {
        double c = (i + 0.5) * scale - 0.5;
        int a = std::max(0, (int)std::ceil(c - reach)), b = std::min(from - 1, (int)std::floor(c + reach));
        std::vector<float> w;
        double sum = 0;
        for (int k = a; k <= b; k++) { double v = cubic((k - c) / wide); w.push_back((float)v); sum += v; }
        for (auto& v : w) v = (float)(v / sum);
        r.first.push_back(a);
        r.w.push_back(w);
    }
    return r;
}
}  // namespace

const Sprites::Image& Sprites::painted(int type, int people, Color c, int w, int h, uint64_t& key) {
    if (people >= 0 && !has(type, people)) people = -1;
    key = (uint64_t)id(type, people) << 48 | (uint64_t)c.r << 40 | (uint64_t)c.g << 32 | (uint64_t)c.b << 24 | (uint64_t)(w & 4095) << 12 | (uint64_t)(h & 4095);
    auto it = cache.find(key);
    if (it != cache.end()) return it->second;
    if (cache.size() > 1500) cache.clear();  // many zoom levels visited: start afresh
    Image& im = cache[key];
    Sprite* s = find(type, people);
    if (!s || w <= 0 || h <= 0) return im;
    im.w = w;
    im.h = h;
    // colour the cloth at full size (its grey is light and shade: 170 is the owner's colour itself), then scale down
    std::vector<float> full((size_t)s->w * s->h * 4), mid((size_t)w * s->h * 4, 0.f);
    const float own[3] = {(float)c.r, (float)c.g, (float)c.b};
    for (int y = 0; y < s->h; y++)
        for (int x = 0; x < s->w; x++) {
            const uint8_t* p = &s->px[((size_t)y * s->w * 2 + x) * 4];
            float a = p[3] / 255.f, m = p[(size_t)s->w * 4] / 255.f, light = p[0] / 170.f;
            float* o = &full[((size_t)y * s->w + x) * 4];
            for (int k = 0; k < 3; k++) {
                float dyed = light <= 1 ? own[k] * light : own[k] + (255 - own[k]) * std::min(1.f, (light - 1) * 1.4f);
                o[k] = (p[k] * (1 - m) + dyed * m) * a;
            }
            o[3] = p[3];
        }
    Weights wx = weights(s->w, w), wy = weights(s->h, h);
    for (int y = 0; y < s->h; y++)
        for (int x = 0; x < w; x++)
            for (size_t j = 0; j < wx.w[x].size(); j++)
                for (int k = 0; k < 4; k++) mid[((size_t)y * w + x) * 4 + k] += full[((size_t)y * s->w + wx.first[x] + j) * 4 + k] * wx.w[x][j];
    im.argb.resize((size_t)w * h);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            float v[4] = {0, 0, 0, 0};
            for (size_t j = 0; j < wy.w[y].size(); j++)
                for (int k = 0; k < 4; k++) v[k] += mid[((size_t)(wy.first[y] + j) * w + x) * 4 + k] * wy.w[y][j];
            int a = std::clamp((int)std::lround(v[3]), 0, 255);
            auto ch = [&](int k) { return (uint32_t)std::clamp((int)std::lround(v[k]), 0, a); };
            im.argb[(size_t)y * w + x] = (uint32_t)a << 24 | ch(0) << 16 | ch(1) << 8 | ch(2);
        }
    return im;
}

const Sprites::Image& Sprites::portrait(int primate, Color c, int d, uint64_t& key) {
    static const Image none;
    Sprite* s = primate >= 0 && has(LEADER, primate) ? read(id(LEADER, primate)) : nullptr;
    if (!s || d < 8 || d > 2000) return none;
    key = (uint64_t)id(LEADER, primate) << 48 | (uint64_t)c.r << 40 | (uint64_t)c.g << 32 | (uint64_t)c.b << 24 | (uint64_t)d << 12;
    auto it = cache.find(key);
    if (it != cache.end()) return it->second;
    // the bust stands on the lower edge of the circle, its shoulders cut off by it
    double k = std::min(d * 0.95 / s->h, d * 1.12 / s->w);
    int w = std::max(1, (int)std::lround(s->w * k)), h = std::max(1, (int)std::lround(s->h * k));
    uint64_t whole;
    Image bust = painted(LEADER, primate, c, w, h, whole);
    cache.erase(whole);
    Image& im = cache[key];
    if (bust.argb.empty()) return im;
    im.w = im.h = d;
    im.argb.assign((size_t)d * d, 0);
    int left = (int)std::lround(d / 2.0 - s->footX * k), top = d - h;
    for (int y = std::max(0, top); y < d; y++)
        for (int x = 0; x < d; x++) {
            if (x < left || x >= left + w) continue;
            double in = std::clamp(d / 2.0 - std::hypot(x + 0.5 - d / 2.0, y + 0.5 - d / 2.0) + 0.5, 0.0, 1.0);  // a soft round edge
            uint32_t p = bust.argb[(size_t)(y - top) * w + (x - left)], out = 0;
            for (int sh = 0; sh < 32; sh += 8) out |= (uint32_t)std::lround(((p >> sh) & 255) * in) << sh;
            im.argb[(size_t)y * d + x] = out;
        }
    return im;
}

const Sprites::Image& Sprites::scene(Image& im, bool& missing, const char* file, int w, int h) {
    if (missing || w <= 0 || h <= 0 || (im.w == w && im.h == h)) return im;
    std::vector<uint8_t> raw, px;
    int sw = 0, sh = 0;
    if (!readFile(dir + file, raw) || !decodeQoi(raw, sw, sh, px)) {
        missing = true;
        return im;
    }
    // the largest part of the picture with the window's shape, from its middle
    int cw = std::min(sw, std::max(1, (int)std::lround((double)sh * w / h))), ch = std::min(sh, std::max(1, (int)std::lround((double)sw * h / w)));
    int x0 = (sw - cw) / 2, y0 = (sh - ch) / 2;
    Weights wx = weights(cw, w), wy = weights(ch, h);
    std::vector<float> mid((size_t)w * ch * 3, 0.f);
    for (int y = 0; y < ch; y++)
        for (int x = 0; x < w; x++)
            for (size_t j = 0; j < wx.w[x].size(); j++)
                for (int k = 0; k < 3; k++) mid[((size_t)y * w + x) * 3 + k] += px[((size_t)(y + y0) * sw + x0 + wx.first[x] + j) * 4 + k] * wx.w[x][j];
    im.w = w;
    im.h = h;
    im.argb.resize((size_t)w * h);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            float v[3] = {0, 0, 0};
            for (size_t j = 0; j < wy.w[y].size(); j++)
                for (int k = 0; k < 3; k++) v[k] += mid[((size_t)(wy.first[y] + j) * w + x) * 3 + k] * wy.w[y][j];
            auto ch8 = [&](int k) { return (uint32_t)std::clamp((int)std::lround(v[k]), 0, 255); };
            im.argb[(size_t)y * w + x] = 0xFF000000u | ch8(0) << 16 | ch8(1) << 8 | ch8(2);
        }
    return im;
}
