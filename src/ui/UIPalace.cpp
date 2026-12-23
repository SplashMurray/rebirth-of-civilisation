// Rebirth of Civilisation - the palace screen
// The leader's palace, drawn as a scene: a great hall flanked by towers and wings, gardens either side, a
// courtyard before it and an outer wall with a gate. Each part is built in the style of an era - timber and
// thatch, mud brick, marble, castle stone, domes of the reclamation, brick and iron, glass and concrete, and
// the living green of the rebirth - and the people add a part whenever they wish to honour their leader.
// SPDX-License-Identifier: MIT
#include "GameUI.h"
#include <algorithm>
#include <cmath>

namespace {
const int TOP = 36;  // matches GameUI.cpp
const Color C_TEXT = {234, 238, 242};
const Color C_DIM = {150, 160, 174};
const Color C_GOLD = {240, 200, 70};
const Color C_PANEL2 = {40, 48, 62};

enum RoofKind { RK_THATCH, RK_STEPPED, RK_PEDIMENT, RK_CASTLE, RK_DOME, RK_GABLE, RK_FLAT, RK_LIVING };
struct PStyle {
    Color wall, roof, trim, window;
    int roofKind;
    bool columns, courses;
};
// one for each era, 1 (Tribal) to 8 (Rebirth)
const PStyle STYLES[9] = {
    {{0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, RK_THATCH, false, false},
    {{142, 100, 62}, {204, 172, 96}, {96, 64, 38}, {40, 28, 18}, RK_THATCH, false, false},        // Tribal: timber and thatch
    {{206, 170, 118}, {176, 136, 86}, {150, 110, 66}, {58, 40, 26}, RK_STEPPED, false, true},     // Ancient: mud brick
    {{236, 232, 220}, {184, 92, 60}, {250, 248, 240}, {70, 62, 56}, RK_PEDIMENT, true, false},    // Classical: marble
    {{150, 148, 140}, {74, 84, 116}, {120, 118, 110}, {34, 34, 40}, RK_CASTLE, false, true},      // Kingdoms: castle stone
    {{222, 192, 134}, {92, 158, 138}, {250, 236, 200}, {60, 70, 90}, RK_DOME, true, false},       // Reclamation: stucco and domes
    {{160, 72, 52}, {72, 76, 88}, {210, 190, 160}, {150, 190, 210}, RK_GABLE, false, true},       // Industrial: brick and iron
    {{230, 232, 236}, {120, 130, 140}, {200, 204, 210}, {120, 172, 214}, RK_FLAT, false, false},  // Modern: concrete and glass
    {{222, 240, 228}, {86, 168, 102}, {250, 250, 240}, {170, 240, 220}, RK_LIVING, false, false}, // Rebirth: living green
};
}  // namespace

// A building of the palace: its body from (x0, top) to (x1, base), in a style; towers are tall and narrow
static void palaceBlock(Canvas* cv, int x0, int x1, int top, int base, int style, bool tower, bool hall) {
    const PStyle& s = STYLES[std::clamp(style, 1, 8)];
    int w = x1 - x0, h = base - top;
    // body
    cv->fillRectGrad(x0, top, w, h, lighten(s.wall, 0.08f), darken(s.wall, 0.82f));
    cv->fillRectA(x1 - std::max(3, w / 6), top, std::max(3, w / 6), h, rgb(0, 0, 0), 40);  // the shaded side
    if (s.courses)  // brick or stone courses
        for (int y = top + 8; y < base; y += 8) cv->lineA(x0, y, x1, y, darken(s.wall, 0.6f), 1, 90);
    if (style == 1)  // timber posts
        for (int x = x0 + 6; x < x1; x += std::max(10, w / 6)) cv->line(x, top, x, base, darken(s.wall, 0.6f), 2);
    // windows
    int rows = std::max(1, h / (tower ? 34 : 40)), cols = std::max(1, w / (tower ? 30 : 34));
    for (int r = 0; r < rows; r++)
        for (int c = 0; c < cols; c++) {
            int cw = w / cols, wx = x0 + c * cw + cw / 2, wy = top + 14 + r * (h - 20) / rows;
            int ww = std::max(4, cw / 3), wh = std::max(8, (h - 20) / rows / 2);
            if (style == 1) continue;  // no windows in a timber hall
            if (style == 7) {  // glass bands
                cv->fillRect(x0 + 3, wy, w - 6, wh, s.window);
                cv->lineA(x0 + 3, wy + 1, x1 - 3, wy + 1, rgb(255, 255, 255), 1, 120);
                break;
            }
            Color wc = s.window;
            if (style == 8) { cv->fillCircleA(wx, wy + wh / 2, ww, s.window, 200); cv->fillCircleA(wx, wy + wh / 2, ww + 3, s.window, 50); continue; }
            cv->fillRect(wx - ww / 2, wy, ww, wh, wc);
            if (style == 3 || style == 4 || style == 5) cv->fillCircle(wx, wy, ww / 2, wc);  // arched
            if (style == 6) { cv->line(wx, wy, wx, wy + wh, s.trim, 1); cv->line(wx - ww / 2, wy + wh / 2, wx + ww / 2, wy + wh / 2, s.trim, 1); }
        }
    // a door at the foot of the hall
    if (hall) {
        int dw = std::max(12, w / 7), dh = std::max(18, h / 3);
        cv->fillRect((x0 + x1) / 2 - dw / 2, base - dh, dw, dh, darken(s.window, 0.7f));
        if (style >= 3 && style <= 5) cv->fillCircle((x0 + x1) / 2, base - dh, dw / 2, darken(s.window, 0.7f));
    }
    // columns before the front
    if (s.columns && !tower) {
        int n = std::max(3, w / 22);
        for (int k = 0; k < n; k++) {
            int cx = x0 + 6 + k * (w - 12) / std::max(1, n - 1);
            cv->fillRect(cx - 3, top + 6, 6, h - 6, s.trim);
            cv->fillRectA(cx + 1, top + 6, 2, h - 6, rgb(0, 0, 0), 40);
        }
        cv->fillRect(x0 - 3, base - 4, w + 6, 4, s.trim);  // the steps
        cv->fillRect(x0 - 3, top, w + 6, 6, s.trim);
    }
    // the roof
    int cx = (x0 + x1) / 2;
    switch (s.roofKind) {
        case RK_THATCH: {
            int rh = tower ? w : w / 3;
            int p[6] = {x0 - 8, top + 4, cx, top - rh, x1 + 8, top + 4};
            cv->fillPoly(p, 3, s.roof);
            for (int k = 1; k < 6; k++) cv->lineA(cx, top - rh, x0 - 8 + k * (w + 16) / 6, top + 4, darken(s.roof, 0.7f), 1, 160);
            if (tower) {  // a lookout on stilts
                cv->line(x0 + 3, top + 4, x0 + 3, top - 4, s.trim, 2);
                cv->line(x1 - 3, top + 4, x1 - 3, top - 4, s.trim, 2);
            }
            break;
        }
        case RK_STEPPED: {
            int sh = std::max(8, h / 6);
            cv->fillRect(x0 + w / 8, top - sh, w - w / 4, sh, darken(s.wall, 0.95f));
            cv->fillRect(x0 + w / 4, top - sh * 2, w - w / 2, sh, darken(s.wall, 0.9f));
            cv->fillRect(x0 - 2, top - 3, w + 4, 4, s.trim);
            break;
        }
        case RK_PEDIMENT: {
            if (tower) {  // a round temple top
                cv->fillEllipseA(cx, top, w / 2 + 2, w / 3, s.roof, 255);
                cv->fillRect(x0 - 2, top - 2, w + 4, 4, s.trim);
            } else {
                int p[6] = {x0 - 6, top, cx, top - w / 5, x1 + 6, top};
                cv->fillPoly(p, 3, s.trim);
                int q[6] = {x0 + 4, top - 3, cx, top - w / 5 + 6, x1 - 4, top - 3};
                cv->fillPoly(q, 3, darken(s.trim, 0.88f));
                cv->line(x0 - 6, top, cx, top - w / 5, s.roof, 3);
                cv->line(cx, top - w / 5, x1 + 6, top, s.roof, 3);
            }
            break;
        }
        case RK_CASTLE: {
            int m = std::max(6, w / 8);
            for (int x = x0; x < x1; x += m * 2) cv->fillRect(x, top - m, std::min(m, x1 - x), m, s.wall);  // battlements
            if (tower) {  // a pointed spire with a pennant
                int p[6] = {x0 - 4, top - m, cx, top - m - w * 3 / 2, x1 + 4, top - m};
                cv->fillPoly(p, 3, s.roof);
                cv->line(cx, top - m - w * 3 / 2, cx, top - m - w * 3 / 2 - 14, rgb(60, 50, 40), 1);
                int f[6] = {cx, top - m - w * 3 / 2 - 14, cx + 12, top - m - w * 3 / 2 - 10, cx, top - m - w * 3 / 2 - 6};
                cv->fillPoly(f, 3, rgb(200, 50, 40));
            }
            break;
        }
        case RK_DOME: {
            int r = tower ? w / 2 + 2 : std::min(w / 3, h / 2);
            cv->fillRect(cx - r, top - 6, r * 2, 6, s.trim);
            cv->fillCircleGrad(cx, top - 6, r, lighten(s.roof, 0.35f), 255, darken(s.roof, 0.7f), 255, cx - r / 3, top - 6 - r / 2);
            cv->fillRect(cx - r - 1, top - 6, r * 2 + 2, r + 1, s.wall);  // (the lower half hidden behind the drum)
            cv->fillRect(cx - r, top - 6, r * 2, 6, s.trim);
            cv->fillRect(cx - 2, top - 6 - r - 10, 4, 10, s.trim);  // the lantern
            cv->fillCircle(cx, top - 6 - r - 12, 3, rgb(230, 200, 90));
            break;
        }
        case RK_GABLE: {
            int rh = tower ? w * 2 / 3 : w / 4;
            int p[8] = {x0 - 4, top, x0 + w / 5, top - rh, x1 - w / 5, top - rh, x1 + 4, top};
            if (tower) { int q[6] = {x0 - 4, top, cx, top - rh, x1 + 4, top}; cv->fillPoly(q, 3, s.roof); }
            else cv->fillPoly(p, 4, s.roof);
            if (!tower) {  // chimneys
                cv->fillRect(x0 + w / 4, top - rh - 10, 8, rh / 2 + 10, darken(s.wall, 0.8f));
                cv->fillRect(x1 - w / 4 - 8, top - rh - 10, 8, rh / 2 + 10, darken(s.wall, 0.8f));
            } else {  // a clock face
                cv->fillCircle(cx, top + 16, std::max(5, w / 4), rgb(240, 236, 220));
                cv->line(cx, top + 16, cx, top + 16 - std::max(3, w / 6), rgb(30, 30, 30), 1);
                cv->line(cx, top + 16, cx + std::max(3, w / 8), top + 16, rgb(30, 30, 30), 1);
            }
            break;
        }
        case RK_FLAT: {
            cv->fillRect(x0 - 3, top - 5, w + 6, 5, s.trim);
            if (!tower) {  // solar panels
                for (int k = 0; k < 3; k++) {
                    int sx = x0 + w / 6 + k * w / 4;
                    int p[8] = {sx, top - 5, sx + w / 6, top - 5, sx + w / 6 - 4, top - 14, sx - 4, top - 14};
                    cv->fillPoly(p, 4, rgb(40, 60, 110));
                }
            } else {  // an antenna mast
                cv->line(cx, top - 5, cx, top - 40, rgb(150, 150, 160), 2);
                cv->fillCircle(cx, top - 40, 3, rgb(240, 60, 50));
            }
            break;
        }
        case RK_LIVING: {
            int r = tower ? w / 2 + 4 : w / 2 + 6;
            cv->fillEllipseA(cx, top, r, tower ? r : r / 2, s.roof, 255);
            for (int k = 0; k < 7; k++) {  // leaves
                double a = 3.14159 * (0.1 + 0.8 * k / 6.0);
                cv->fillCircle(cx - (int)(std::cos(a) * r * 0.8), top - (int)(std::sin(a) * (tower ? r : r / 2) * 0.8), std::max(4, r / 5), lighten(s.roof, 0.15f * (k % 2)));
            }
            break;
        }
    }
}

#define K(v) ((int)std::lround((v) * ks_))
// trees and shrubs of each age
static void palaceTree(Canvas* cv, int x, int base, int size, int style, double ks_) {
    Color trunk = rgb(92, 64, 40);
    switch (style) {
        case 1: cv->fillCircle(x, base - size / 2, size / 2, rgb(60, 110, 50)); for (int k = 0; k < 4; k++) cv->fillCircle(x - size / 4 + k * size / 6, base - size / 2 + (k % 2) * K(4), K(2), rgb(170, 40, 60)); break;  // berry bush
        case 2:  // palm
            cv->line(x, base, x + size / 6, base - size, trunk, K(3));
            for (int k = -2; k <= 2; k++) cv->line(x + size / 6, base - size, x + size / 6 + k * size / 4, base - size + std::abs(k) * size / 8 + K(4), rgb(70, 140, 60), K(3));
            break;
        case 3:  // cypress
            { int p[6] = {x - size / 6, base - K(2), x, base - size * K(3) / 2, x + size / 6, base - K(2)}; cv->fillPoly(p, 3, rgb(40, 90, 50)); }
            break;
        case 4: cv->line(x, base, x, base - size / 2, trunk, K(3)); cv->fillCircle(x, base - size * K(2) / 3, size / 3, rgb(70, 120, 50)); cv->fillCircle(x - K(4), base - size * K(2) / 3, K(3), rgb(200, 60, 40)); break;  // orchard
        case 5: cv->fillRect(x - size / 3, base - size / 2, size * K(2) / 3, size / 2, rgb(56, 110, 56)); cv->fillCircle(x, base - size / 2, size / 3, rgb(66, 124, 62)); break;  // topiary
        case 6: cv->line(x, base, x, base - size * K(2) / 3, trunk, K(3)); cv->fillCircle(x, base - size * K(3) / 4, size / 3 + K(2), rgb(80, 130, 60)); break;  // park tree
        case 7: cv->line(x, base, x, base - size, rgb(120, 120, 130), K(2)); cv->fillCircle(x, base - size, size / 4, rgb(90, 160, 80)); break;  // slim modern planting
        default: cv->line(x, base, x - K(2), base - size, trunk, K(4)); cv->fillCircle(x, base - size, size / 2, rgb(70, 170, 90)); cv->fillCircleA(x, base - size, size / 2 + K(6), rgb(170, 255, 200), 50); break;  // a great tree
    }
}

static void palaceGarden(Canvas* cv, int x0, int x1, int base, int style, double ks_) {
    int w = x1 - x0;
    if (style == 2 || style == 5) {  // a pool or fountain basin
        cv->fillEllipseA((x0 + x1) / 2, base - K(6), w / 4, K(6), rgb(70, 130, 170), 255);
        if (style == 5) { cv->fillRect((x0 + x1) / 2 - K(2), base - K(26), K(4), K(20), rgb(220, 220, 210)); cv->fillCircleA((x0 + x1) / 2, base - K(28), K(6), rgb(170, 210, 240), 160); }
    }
    if (style == 6) {  // a glasshouse
        int gx = x0 + w / 4, gw = w / 2, gh = K(30);
        cv->fillRectA(gx, base - gh, gw, gh, rgb(190, 230, 240), 140);
        cv->fillEllipseA(gx + gw / 2, base - gh, gw / 2, K(14), rgb(190, 230, 240), 140);
        for (int k = 1; k < 5; k++) cv->line(gx + k * gw / 5, base - gh, gx + k * gw / 5, base, rgb(60, 70, 80), K(1));
    }
    if (style == 7) {  // a sculpture on the lawn
        cv->fillRect((x0 + x1) / 2 - K(3), base - K(30), K(6), K(30), rgb(200, 90, 60));
        cv->fillCircle((x0 + x1) / 2, base - K(34), K(8), rgb(230, 110, 70));
    }
    int n = std::max(K(2), w / 40);
    for (int k = 0; k < n; k++) {
        int x = x0 + K(12) + k * (w - K(24)) / std::max(K(1), n - K(1));
        if ((style == 2 || style == 5 || style == 6 || style == 7) && std::abs(x - (x0 + x1) / 2) < w / 4) continue;
        palaceTree(cv, x, base - (k % 2) * K(4), K(30) + (k % 3) * K(6), style, ks_);
    }
}

static void palaceCourt(Canvas* cv, int cx, int base, int style, double ks_) {
    switch (style) {
        case 1: cv->fillEllipseA(cx, base, K(14), K(4), rgb(60, 50, 40), 255); cv->fillCircleA(cx, base - K(8), K(8), rgb(250, 160, 50), 230); cv->fillCircleA(cx, base - K(14), K(5), rgb(255, 220, 90), 220); break;  // fire pit
        case 2: { int p[8] = {cx - K(6), base, cx + K(6), base, cx + K(3), base - K(50), cx - K(3), base - K(50)}; cv->fillPoly(p, 4, rgb(210, 180, 120)); int t[6] = {cx - K(3), base - K(50), cx, base - K(58), cx + K(3), base - K(50)}; cv->fillPoly(t, 3, rgb(240, 200, 90)); break; }  // obelisk
        case 3: cv->fillRect(cx - K(10), base - K(14), K(20), K(14), rgb(230, 228, 220)); cv->fillCircle(cx, base - K(34), K(8), rgb(238, 236, 228)); cv->fillRect(cx - K(7), base - K(28), K(14), K(14), rgb(238, 236, 228)); break;  // statue
        case 4: cv->fillEllipseA(cx, base - K(4), K(14), K(6), rgb(120, 118, 110), 255); cv->line(cx - K(10), base - K(4), cx - K(10), base - K(26), rgb(90, 70, 50), K(2)); cv->line(cx + K(10), base - K(4), cx + K(10), base - K(26), rgb(90, 70, 50), K(2)); cv->line(cx - K(12), base - K(26), cx + K(12), base - K(26), rgb(90, 70, 50), K(2)); break;  // well
        case 5: cv->fillEllipseA(cx, base - K(4), K(22), K(7), rgb(200, 196, 186), 255); cv->fillEllipseA(cx, base - K(6), K(18), K(5), rgb(80, 140, 180), 255); cv->fillRect(cx - K(2), base - K(30), K(4), K(24), rgb(210, 206, 196)); cv->fillCircleA(cx, base - K(32), K(7), rgb(170, 210, 240), 150); break;  // fountain
        case 6: cv->fillRect(cx - K(4), base - K(54), K(8), K(54), rgb(150, 70, 50)); cv->fillCircle(cx, base - K(48), K(7), rgb(240, 236, 220)); break;  // a clock column
        case 7: cv->fillRect(cx - K(14), base - K(4), K(28), K(4), rgb(200, 204, 210)); cv->fillRect(cx - K(1), base - K(50), K(2), K(46), rgb(220, 220, 230)); cv->fillRect(cx + K(1), base - K(50), K(16), K(10), rgb(200, 60, 50)); break;  // flagpole
        default: cv->line(cx, base, cx, base - K(40), rgb(100, 70, 40), K(5)); cv->fillCircle(cx, base - K(46), K(18), rgb(80, 170, 100)); cv->fillCircleA(cx, base - K(46), K(26), rgb(180, 255, 210), 60); break;  // the tree of life
    }
}

static void palaceWall(Canvas* cv, int x0, int x1, int top, int base, int style) {
    const PStyle& s = STYLES[std::clamp(style, 1, 8)];
    int cx = (x0 + x1) / 2, gate = 60;
    auto seg = [&](int a, int b) {
        if (style == 1) {  // palisade stakes
            for (int x = a; x < b; x += 8) { int p[6] = {x, base, x + 4, top - 6, x + 8, base}; cv->fillPoly(p, 3, rgb(130, 90, 56)); }
        } else if (style == 3) {  // a colonnade
            cv->fillRect(a, top, b - a, 5, s.trim);
            for (int x = a + 6; x < b; x += 18) cv->fillRect(x, top, 5, base - top, s.trim);
        } else if (style == 5 || style == 6) {  // railings on a low wall
            cv->fillRect(a, base - (base - top) / 3, b - a, (base - top) / 3, s.wall);
            for (int x = a + 4; x < b; x += 7) cv->line(x, base - (base - top) / 3, x, top, rgb(40, 40, 46), 1);
            cv->line(a, top + 4, b, top + 4, rgb(40, 40, 46), 1);
        } else if (style == 7) {  // a low glass screen
            cv->fillRectA(a, top + (base - top) / 3, b - a, (base - top) * 2 / 3, rgb(180, 220, 240), 110);
            cv->line(a, top + (base - top) / 3, b, top + (base - top) / 3, rgb(200, 204, 210), 2);
        } else if (style == 8) {  // a flowering hedge
            cv->fillRoundRectGrad(a, top + 4, b - a, base - top - 4, 8, rgb(90, 170, 100), rgb(50, 110, 60));
            for (int x = a + 6; x < b; x += 12) cv->fillCircle(x, top + 8 + (x % 3) * 3, 2, rgb(250, 220, 240));
        } else {  // mud brick or stone
            cv->fillRectGrad(a, top, b - a, base - top, lighten(s.wall, 0.05f), darken(s.wall, 0.8f));
            if (style == 4) for (int x = a; x < b; x += 14) cv->fillRect(x, top - 7, 7, 7, s.wall);
            for (int y = top + 7; y < base; y += 7) cv->lineA(a, y, b, y, darken(s.wall, 0.6f), 1, 80);
        }
    };
    seg(x0, cx - gate / 2);
    seg(cx + gate / 2, x1);
    // the gate
    if (style == 4 || style == 2) {
        cv->fillRect(cx - gate / 2 - 10, top - 20, 20, base - top + 20, s.wall);
        cv->fillRect(cx + gate / 2 - 10, top - 20, 20, base - top + 20, s.wall);
        if (style == 4) for (int k = 0; k < 2; k++) for (int x = 0; x < 20; x += 10) cv->fillRect(cx + (k ? gate / 2 - 10 : -gate / 2 - 10) + x, top - 27, 5, 7, s.wall);
    } else if (style != 7 && style != 8) {
        cv->fillRect(cx - gate / 2 - 5, top - 8, 7, base - top + 8, s.trim);
        cv->fillRect(cx + gate / 2 - 2, top - 8, 7, base - top + 8, s.trim);
    }
}

// The painted palace (assets/sprites/palace_*): the parts stand in their grounds like stage scenery, each as large as its
// box allows without stretching it. False if the pictures are missing: then it is drawn from simple shapes instead.
bool GameUI::paintedPalace(const std::vector<int>& pal, int x, int y, int w, int h, int highlight, std::vector<std::array<int, 4>>* areas) {
    float ps = cv->pixelScale();
    const Sprites::Image& grounds = sprites.grounds((int)std::lround(w * ps), (int)std::lround(h * ps));
    if (grounds.argb.empty()) return false;
    for (size_t k = 0; k < pal.size(); k++) {
        static const int SPR[PAL_COUNT] = {0, 1, 1, 2, 2, 3, 3, 4, 5};
        if (pal[k] > 0 && !sprites.has(Sprites::PALACE + SPR[k], pal[k])) return false;
    }
    cv->image(~1ull, grounds.argb.data(), grounds.w, grounds.h, x, y);
    // where each part stands, in a scene 1000 wide and 500 high: its middle, its foot, and the box it must fit; back to front
    struct Place { int part, sprite; double cx, foot, wide, high; };
    static const Place PLACES[PAL_COUNT] = {
        {PAL_LWING, 2, 200, 366, 210, 150}, {PAL_RWING, 2, 800, 366, 210, 150},
        {PAL_LTOWER, 1, 330, 374, 130, 262}, {PAL_RTOWER, 1, 670, 374, 130, 262},
        {PAL_HALL, 0, 500, 384, 290, 236},
        {PAL_LGARDEN, 3, 148, 412, 236, 100}, {PAL_RGARDEN, 3, 852, 412, 236, 100},
        {PAL_COURT, 4, 500, 420, 86, 78},
        {PAL_WALL, 5, 500, 495, 984, 120},
    };
    double s = w / 1000.0;
    Color own = civColor(game ? game->player : FIRST_PRIMATE_CIV);
    if (areas) areas->assign(PAL_COUNT, {0, 0, 0, 0});
    for (auto& p : PLACES) {
        int style = p.part < (int)pal.size() ? pal[p.part] : 0;
        double foot = y + p.foot * s;
        double bw = p.wide * s, bh = p.high * s;
        if (style > 0) {
            const Sprites::Sprite* sp = sprites.find(Sprites::PALACE + p.sprite, style);
            if (!sp) continue;
            double k = std::min(bw / sp->w, bh / sp->h);
            bw = sp->w * k; bh = sp->h * k;
            double left = x + p.cx * s - bw / 2;
            if (p.sprite != 5) cv->fillEllipseA((int)(x + p.cx * s), (int)foot, (int)(bw * 0.52), std::max(2, (int)(7 * s)), rgb(30, 40, 16), 90);  // its shadow on the grass
            uint64_t key = 0;
            const Sprites::Image& im = sprites.painted(Sprites::PALACE + p.sprite, style, own, std::max(1, (int)std::lround(bw * ps)), std::max(1, (int)std::lround(bh * ps)), key);
            if (!im.argb.empty()) cv->image(key, im.argb.data(), im.w, im.h, left, foot - bh);
        } else {  // an empty plot, marked out on the ground
            bw *= p.sprite == 1 ? 0.55 : p.sprite == 5 ? 1.0 : 0.8;
            double deep = (p.sprite == 5 ? 7 : 12) * s;
            bh = std::max(deep * 2, bh * 0.35);
            int x0 = (int)(x + p.cx * s - bw / 2), x1 = (int)(x + p.cx * s + bw / 2), y1 = (int)foot, y0 = (int)(foot - deep);
            int quad[8] = {x0 + (int)(6 * s), y0, x1 - (int)(6 * s), y0, x1, y1, x0, y1};
            cv->fillPolyA(quad, 4, highlight == p.part ? rgb(255, 230, 150) : rgb(150, 120, 80), highlight == p.part ? 150 : 90);
            for (int xx = x0; xx < x1; xx += 12) cv->lineA(xx, y1, std::min(x1, xx + 6), y1, rgb(255, 250, 230), 2, 170);
        }
        if (areas) (*areas)[p.part] = {(int)(x + p.cx * s - bw / 2), (int)(foot - bh), (int)bw, (int)bh + 2};
    }
    if (highlight >= 0 && areas && highlight < PAL_COUNT) {
        auto& a = (*areas)[highlight];
        cv->roundRect(a[0] - 4, a[1] - 4, a[2] + 8, a[3] + 8, 8, rgb(255, 220, 120), 2);
    }
    return true;
}

// The whole palace, scaled to fit (x, y, w, h); 'hot' gets each part's area for clicking.
void GameUI::drawPalace(const std::vector<int>& pal, int x, int y, int w, int h, int highlight, std::vector<std::array<int, 4>>* areas) {
    if (paintedPalace(pal, x, y, w, h, highlight, areas)) return;
    auto P = [&](int k) { return k < (int)pal.size() ? pal[k] : 0; };
    // sky, hills and ground
    cv->fillRectGrad(x, y, w, h * 2 / 3, rgb(120, 170, 220), rgb(236, 214, 170));
    cv->fillCircleA(x + w * 4 / 5, y + h / 6, h / 12, rgb(255, 240, 200), 220);
    for (int k = 0; k < 5; k++) cv->fillEllipseA(x + k * w / 4, y + h * 2 / 3, w / 4, h / 7, rgb(120 - k * 4, 150 - k * 6, 110), 255);
    int ground = y + h * 7 / 10;
    cv->fillRectGrad(x, ground, w, y + h - ground, rgb(120, 160, 80), rgb(80, 110, 50));
    double s = w / 1000.0;  // layout in a 1000-wide frame
    auto X = [&](double v) { return x + (int)(v * s); };
    int base = ground + (int)(30 * s);
    // the parts' footprints: x0, x1, top
    struct Part { double x0, x1, height; };
    const Part parts[PAL_COUNT] = {
        {390, 610, 220},  // hall
        {325, 380, 270},  // left tower
        {620, 675, 270},  // right tower
        {170, 325, 150},  // left wing
        {675, 830, 150},  // right wing
        {20, 170, 110},   // left garden
        {830, 980, 110},  // right garden
        {450, 550, 80},   // courtyard
        {20, 980, 46},    // outer wall
    };
    auto area = [&](int k, int x0, int y0, int x1, int y1) {
        if (areas) { if ((int)areas->size() < PAL_COUNT) areas->resize(PAL_COUNT); (*areas)[k] = {x0, y0, x1 - x0, y1 - y0}; }
    };
    // a path from the gate to the hall
    {
        int p[8] = {X(480), base, X(520), base, X(560), y + h - 4, X(440), y + h - 4};
        cv->fillPoly(p, 4, rgb(196, 176, 130));
    }
    auto plot = [&](int k, int x0, int x1, int top, int b) {  // an empty plot waiting to be built on
        cv->fillRectA(x0, top, x1 - x0, b - top, rgb(255, 255, 255), highlight == k ? 40 : 14);
        for (int xx = x0; xx < x1; xx += 10) { cv->lineA(xx, top, std::min(x1, xx + 5), top, rgb(255, 255, 255), 1, 120); cv->lineA(xx, b, std::min(x1, xx + 5), b, rgb(255, 255, 255), 1, 120); }
        for (int yy = top; yy < b; yy += 10) { cv->lineA(x0, yy, x0, std::min(b, yy + 5), rgb(255, 255, 255), 1, 120); cv->lineA(x1, yy, x1, std::min(b, yy + 5), rgb(255, 255, 255), 1, 120); }
    };
    // back to front: gardens, wings, towers, hall, courtyard, wall
    for (int k : {PAL_LGARDEN, PAL_RGARDEN}) {
        int x0 = X(parts[k].x0), x1 = X(parts[k].x1), top = base - (int)(parts[k].height * s);
        if (P(k)) palaceGarden(cv, x0, x1, base, P(k), s);
        else plot(k, x0, x1, base - (int)(20 * s), base);
        area(k, x0, top, x1, base);
    }
    for (int k : {PAL_LWING, PAL_RWING, PAL_LTOWER, PAL_RTOWER, PAL_HALL}) {
        int x0 = X(parts[k].x0), x1 = X(parts[k].x1), top = base - (int)(parts[k].height * s);
        if (P(k)) palaceBlock(cv, x0, x1, top, base, P(k), k == PAL_LTOWER || k == PAL_RTOWER, k == PAL_HALL);
        else plot(k, x0, x1, top, base);
        area(k, x0, top - (int)(40 * s), x1, base);
    }
    {
        int k = PAL_COURT, cx = X(500), b = base + (int)(60 * s);
        if (P(k)) palaceCourt(cv, cx, b, P(k), s);
        else plot(k, X(460), X(540), b - (int)(30 * s), b);
        area(k, X(450), b - (int)(80 * s), X(550), b + 4);
    }
    {
        int k = PAL_WALL, b = y + h - (int)(14 * s), top = b - (int)(parts[k].height * s);
        if (P(k)) palaceWall(cv, X(20), X(980), top, b, P(k));
        else plot(k, X(20), X(980), top + (int)(20 * s), b);
        area(k, X(20), top, X(980), b);
    }
    if (highlight >= 0 && areas && highlight < (int)areas->size()) {
        auto& a = (*areas)[highlight];
        cv->roundRect(a[0] - 4, a[1] - 4, a[2] + 8, a[3] + 8, 8, rgb(255, 220, 120), 2);
    }
}

void GameUI::renderPalace() {
    Game& g = *game;
    Civ& me = g.civs[g.player];
    if (me.palace.size() != PAL_COUNT) me.palace.assign(PAL_COUNT, 0);
    int px = 10, py = TOP + 6, pw = W - 20, ph = H - TOP - 16;
    hot(0, 0, W, H, nullptr);
    panel(px, py, pw, ph, rgb(20, 24, 32));
    cv->text(px + 20, py + 12, "The Palace of " + me.leader, 24, C_GOLD, AL_LEFT, true);
    button(px + pw - 40, py + 12, 28, 28, "X", true, [this] { overlay = OV_NONE; palacePreview = -1; });
    std::string fav = me.palaceFavours > 0 ? std::to_string(me.palaceFavours) + (me.palaceFavours == 1 ? " addition" : " additions") + " to build: choose a part, then a style"
                                           : "Your people will add to the palace when they wish to honour you";
    cv->text(px + pw - 60, py + 18, fav, 14, me.palaceFavours > 0 ? rgb(130, 220, 120) : C_DIM, AL_RIGHT, true);
    // the scene, with the part being considered shown in the style under the mouse
    int ctrlH = 150;
    int sw = pw - 40, sh = ph - 70 - ctrlH;
    if (sw > sh * 2) sw = sh * 2;
    else sh = sw / 2;
    int sx = px + (pw - sw) / 2, sy = py + 54;
    std::vector<int> shown = me.palace;
    if (palacePreview > 0 && palacePart >= 0) shown[palacePart] = palacePreview;
    std::vector<std::array<int, 4>> areas;
    cv->clip(sx, sy, sw, sh);
    drawPalace(shown, sx, sy, sw, sh, palacePart, &areas);
    cv->unclip();
    cv->roundRect(sx - 2, sy - 2, sw + 4, sh + 4, 6, rgb(150, 124, 76), 2);
    for (int k = PAL_COUNT - 1; k >= 0; k--) {  // the wall first in the list: smaller parts win where they overlap
        auto& a = areas[k];
        hot(a[0], a[1], a[2], a[3], [this, k] { palacePart = k; palacePreview = -1; },
            std::string(Game::palacePartName(k)) + (me.palace[k] ? " (" + std::string(ERA_NAMES[me.palace[k]]) + ")" : " (not yet built)"));
    }
    // choosing a style for the chosen part
    int cy = sy + sh + 16;
    if (palacePart < 0) {
        cv->text(px + pw / 2, cy + 10, "Click a part of the palace to build or rebuild it.", 16, C_TEXT, AL_CENTER, true);
    } else {
        int k = palacePart;
        cv->text(px + 30, cy, std::string(Game::palacePartName(k)) + ": " + (me.palace[k] ? std::string(ERA_NAMES[me.palace[k]]) + " style" : "not yet built"),
                 17, C_GOLD, AL_LEFT, true);
        int bw = std::min(150, (pw - 60) / 8 - 6), bx = px + 30, by = cy + 30;
        palacePreview = -1;
        for (int st = 1; st < NUM_ERAS; st++) {
            std::string why;
            bool ok = g.canBuildPalace(g.player, k, st, &why);
            bool reached = st <= std::max(1, g.era(g.player));
            bool cur = me.palace[k] == st;
            if (reached && over(bx, by, bw, 34)) palacePreview = st;
            button(bx, by, bw, 34, ERA_NAMES[st], ok, [this, k, st] {
                if (game->buildPalace(game->player, k, st)) { toast = std::string(Game::palacePartName(k)) + " built in the " + ERA_NAMES[st] + " style."; toastMs = 2500; }
            }, ok ? "Build it in this style (hover to preview)" : reached ? why + " (hover to preview)" : why,
                   cur ? rgb(110, 90, 40) : reached ? rgb(50, 80, 60) : C_PANEL2, 13);
            bx += bw + 6;
        }
        cv->text(px + 30, by + 48, "Your people add to the palace for your first city, each new era, each wonder, each new height of population "
                 "and your first victories in battle.", 13, C_DIM);
    }
}
