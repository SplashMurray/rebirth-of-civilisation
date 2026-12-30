// Rebirth of Civilisation - screens, panels and input
// SPDX-License-Identifier: MIT
#include "GameUI.h"
#include <cmath>
#include <fstream>
#include <ctime>
#include <cstdio>

namespace {
const int TOP = 36;
const Color C_TEXT = {234, 238, 242};
const Color C_DIM = {150, 160, 174};
const Color C_GOLD = {240, 200, 70};
const Color C_SCI = {100, 178, 255};
const Color C_CULT = {206, 130, 236};
const Color C_FOOD = {124, 206, 92};
const Color C_PROD = {236, 148, 64};
const Color C_RED = {232, 84, 70};
const Color C_PANEL = {28, 34, 44};
const Color C_PANEL2 = {40, 48, 62};
const Color C_BORDER = {88, 102, 124};

std::string fmtPct(int v) { return (v >= 0 ? "+" : "") + std::to_string(v); }
}  // namespace

GameUI::GameUI() { initData(); }

// ============================================================ small drawing helpers
void GameUI::hot(int x, int y, int w, int h, std::function<void()> fn, const std::string& tip) {
    hots.push_back({x, y, w, h, fn, tip, false});
}

void GameUI::panel(int x, int y, int w, int h, Color fill, Color border) {
    for (int k = 3; k >= 1; k--) cv->fillRoundRectGrad(x - k + 2, y - k + 4, w + 2 * k, h + 2 * k, 7 + k, rgb(0, 0, 0), rgb(0, 0, 0), 26);  // soft shadow
    cv->fillRoundRectGrad(x, y, w, h, 7, lighten(fill, 0.06f), darken(fill, 0.8f));
    cv->roundRect(x, y, w, h, 7, border, 1);
    cv->lineA(x + 7, y + 1, x + w - 8, y + 1, rgb(255, 255, 255), 1, 30);  // top highlight
    hot(x, y, w, h, nullptr);  // absorb clicks
}

void GameUI::button(int x, int y, int w, int h, const std::string& label, bool enabled, std::function<void()> fn,
                    const std::string& tip, Color base, int size) {
    bool hv = enabled && over(x, y, w, h);
    Color f = !enabled ? darken(base, 0.7f) : hv ? lighten(base, 0.18f) : base;
    int r = std::min(6, h / 3);
    cv->fillRoundRectGrad(x, y + 1, w, h, r, rgb(0, 0, 0), rgb(0, 0, 0), 90);  // drop shadow
    cv->fillRoundRectGrad(x, y, w, h, r, lighten(f, enabled ? 0.17f : 0.06f), darken(f, 0.76f));
    if (enabled) cv->lineA(x + r, y + 1, x + w - r - 1, y + 1, rgb(255, 255, 255), 1, hv ? 80 : 44);  // gloss
    cv->roundRect(x, y, w, h, r, hv ? rgb(236, 204, 120) : lighten(base, 0.28f), 1, hv ? 255 : 200);
    int ty = y + (h - size) / 2 - 1;
    if (enabled) cv->textA(x + w / 2 + 1, ty + 1, label, size, rgb(0, 0, 0), AL_CENTER, true, 120);
    cv->text(x + w / 2, ty, label, size, enabled ? C_TEXT : C_DIM, AL_CENTER, true);
    hot(x, y, w, h, enabled ? fn : std::function<void()>(), tip);
}

void GameUI::bar(int x, int y, int w, int h, double frac, Color fill, Color back) {
    frac = std::clamp(frac, 0.0, 1.0);
    int r = std::min(4, h / 2);
    cv->fillRoundRectGrad(x, y, w, h, r, darken(back, 0.7f), back);
    int fw = (int)(w * frac);
    if (fw > 0) cv->fillRoundRectGrad(x, y, std::max(fw, std::min(w, 2 * r)), h, r, lighten(fill, 0.3f), darken(fill, 0.75f));
}

std::vector<std::string> GameUI::wrap(const std::string& s, int width, int size, bool bold) {
    std::vector<std::string> out;
    size_t start = 0;
    while (start <= s.size()) {
        size_t nl = s.find('\n', start);
        std::string para = s.substr(start, nl == std::string::npos ? std::string::npos : nl - start);
        std::string line;
        size_t p = 0;
        while (p < para.size()) {
            size_t sp = para.find(' ', p);
            std::string word = para.substr(p, sp == std::string::npos ? std::string::npos : sp - p);
            std::string cand = line.empty() ? word : line + " " + word;
            if (!line.empty() && cv->textWidth(cand, size, bold) > width) {
                out.push_back(line);
                line = word;
            } else {
                line = cand;
            }
            if (sp == std::string::npos) break;
            p = sp + 1;
        }
        out.push_back(line);
        if (nl == std::string::npos) break;
        start = nl + 1;
    }
    return out;
}

int GameUI::textBlock(int x, int y, int w, const std::string& s, int size, Color c, int gap, bool bold) {
    for (auto& l : wrap(s, w, size, bold)) {
        cv->text(x, y, l, size, c, AL_LEFT, bold);
        y += size + gap;
    }
    return y;
}

void GameUI::tooltip() {
    for (int i = (int)hots.size() - 1; i >= 0; i--) {
        const Hot& h = hots[i];
        if (!over(h.x, h.y, h.w, h.h)) continue;
        if (h.tip.empty()) return;  // topmost element has no tooltip
        auto lines = wrap(h.tip, 320, 13);
        int tw = 0;
        for (auto& l : lines) tw = std::max(tw, cv->textWidth(l, 13));
        int th = (int)lines.size() * 17 + 10;
        int x = std::min(mouseX + 16, W - tw - 24), y = mouseY + 20;
        if (y + th > H) y = mouseY - th - 6;
        cv->fillRoundRectGrad(x + 2, y + 3, tw + 16, th, 6, rgb(0, 0, 0), rgb(0, 0, 0), 80);
        cv->fillRoundRectGrad(x, y, tw + 16, th, 6, rgb(30, 34, 44), rgb(14, 16, 22), 245);
        cv->roundRect(x, y, tw + 16, th, 6, rgb(200, 180, 120), 1);
        int ly = y + 5;
        for (auto& l : lines) { cv->text(x + 8, ly, l, 13, C_TEXT); ly += 17; }
        return;
    }
}

// A people's colour. With the colour-blind setting, the species take the Okabe-Ito colours, which stay apart for
// every common kind of colour-blindness; tribes take lighter and darker versions of them.
Color GameUI::civColor(int c) const {
    const Game& g = *game;
    if (c < 0 || c >= (int)g.civs.size()) return rgb(128, 128, 128);
    if (!colourblind || c < FIRST_PRIMATE_CIV) return g.civs[c].color;
    static const Color CB[8] = {{230, 159, 0},   {86, 180, 233},  {0, 158, 115},  {240, 228, 66},
                                {0, 114, 178},   {213, 94, 0},    {204, 121, 167}, {245, 245, 245}};
    int major = 0, minor = 0;
    for (int o = FIRST_PRIMATE_CIV; o < c; o++) (g.civs[o].minor ? minor : major)++;
    if (!g.civs[c].minor) return CB[major % 8];
    Color base = CB[(minor * 3 + 1) % 8];
    return (minor / 8) % 2 == 0 ? blend(base, rgb(40, 40, 40), 0.45f) : blend(base, rgb(255, 255, 255), 0.45f);
}

Unit* GameUI::sel() {
    if (!game || selUnit < 0 || selUnit >= (int)game->units.size()) return nullptr;
    Unit& u = game->units[selUnit];
    return u.alive ? &u : nullptr;
}

std::string GameUI::yieldsStr(const Yields& y) const {
    std::string s = "Food " + std::to_string(y.food) + "  Prod " + std::to_string(y.prod);
    if (y.gold) s += "  Gold " + std::to_string(y.gold);
    if (y.sci) s += "  Sci " + std::to_string(y.sci);
    if (y.cult) s += "  Cult " + std::to_string(y.cult);
    return s;
}

// ============================================================ top level
void GameUI::render(Canvas& c) {
    cv = &c;
    W = c.width();
    H = c.height();
    hots.clear();
    if (splashOn() && renderSplash()) return;
    switch (screen) {
        case SCR_TITLE: renderTitle(); break;
        case SCR_SETUP: renderSetup(); break;
        case SCR_GAME:
            if (handover && game) renderHandover();  // nothing of the last player's view shows through
            else renderGame();
            break;
    }
    renderToast();
    if (!(screen == SCR_GAME && handover)) renderAchBanner();
    tooltip();
    if (splashT >= SPLASH_END) cv->fillRectA(0, 0, W, H, rgb(0, 0, 0), std::clamp(255 - 255 * (splashT - SPLASH_END) / SPLASH_FADE, 0, 255));
}

// "Jash Gaming Presents": the studio's logo on black. False if there is no picture, and then the title comes straight away.
bool GameUI::renderSplash() {
    float ps = cv->pixelScale();
    int d = std::min(W, H);
    const Sprites::Image& logo = sprites.splash((int)std::ceil(d * ps));
    if (logo.argb.empty()) { splashT = -1; return false; }
    int x = (W - d) / 2, y = (H - d) / 2;
    cv->fillRect(0, 0, W, H, rgb(0, 0, 0));
    cv->image(~2ull, logo.argb.data(), logo.w, logo.h, x, y);
    const char* words = "Jash Gaming Presents";
    int size = std::max(18, d / 15), ty = y + d * 79 / 100;
    int words_a = std::clamp((splashT - 500) * 255 / 700, 0, 255);  // the words follow the logo
    if (words_a > 0) {
        cv->glowEllipse(W / 2, ty + size / 2, cv->textWidth(words, size, true) * 6 / 10, size * 5 / 4, rgb(0, 0, 0), words_a * 200 / 255);
        for (int k = 0; k < 4; k++) cv->textA(W / 2 + (k % 2 ? 2 : -2), ty + (k < 2 ? 2 : -2), words, size, rgb(30, 130, 255), AL_CENTER, true, words_a / 5);
        cv->textA(W / 2, ty, words, size, rgb(232, 243, 255), AL_CENTER, true, words_a);
    }
    int dark = splashT < SPLASH_FADE ? 255 - 255 * splashT / SPLASH_FADE : splashT > SPLASH_END - SPLASH_FADE ? 255 - 255 * (SPLASH_END - splashT) / SPLASH_FADE : 0;
    if (dark > 0) cv->fillRectA(0, 0, W, H, rgb(0, 0, 0), std::min(255, dark));
    return true;
}

// A click or key press skips the nuclear war animation (after a moment, so the click that ended the
// turn does not skip it before it is seen).
void GameUI::skipNuke() {
    if (nukeT > 300) nukeT = -1;
}

bool GameUI::tick(int ms) {
    updateSound(ms);
    animMs += ms;
    bool redraw = false;
    if (splashT >= 0) {  // small steps, so that a slow first frame does not eat the fade
        splashT += std::min(ms, 50);
        if (splashT > SPLASH_END + SPLASH_FADE) splashT = -1;
        redraw = true;
    }
    if (toastMs > 0) { toastMs -= ms; redraw = true; }
    if (nukeT >= 0 && !handover) {  // (held while a hotseat screen is covered, so the next player sees it)
        nukeT += ms;
        if (nukeT > NUKE_LEN) nukeT = -1;
        redraw = true;
    }
    if (boxT >= 0) {
        boxT += ms;
        if (boxT > BOX_LEN) boxT = -1;
        redraw = true;
    }
    if (achBannerMs > 0 && !(screen == SCR_GAME && handover)) {  // kept for the player it belongs to, not the handover screen
        achBannerMs -= ms;
        if (achBannerMs <= 0 && !achBanners.empty()) {
            achBanners.erase(achBanners.begin());
            if (!achBanners.empty()) achBannerMs = 4500;
        }
        redraw = true;
    }
    if (blastT >= 0 && !handover) {
        blastT += ms;
        if (blastT > 3400) blastT = -1;
        redraw = true;
    }
    if (screen == SCR_GAME && game && turnMsLeft >= 0 && !handover && nukeT < 0 && boxT < 0) {  // the hotseat turn clock
        int before = turnMsLeft;
        turnMsLeft = std::max(0, turnMsLeft - ms);
        if (before / 1000 != turnMsLeft / 1000) redraw = true;
        if (!timerWarned && turnMsLeft <= 30000 && before > 30000) {
            timerWarned = true;
            toast = "30 seconds left this turn!";
            toastMs = 2500;
        }
        if (turnMsLeft == 0) {
            turnMsLeft = -1;
            toast = "Time is up";
            toastMs = 2000;
            endTurnNow();
            redraw = true;
        }
    }
    if (screen == SCR_GAME && game) {
        achPollMs += ms;
        if (achPollMs >= 400) {
            achPollMs = 0;
            size_t before = achBanners.size();
            pollAchievements();
            if (achBanners.size() != before) redraw = true;
        }
    }
    if (screen == SCR_GAME && (nukeMode || nukeArmX >= 0 || strikeCity >= 0 || (overlay == OV_TIMELINE && tlPlay))) redraw = true;
    if (screen == SCR_GAME && selUnit >= 0 && overlay == OV_NONE) redraw = true;  // pulsing selection
    if (screen == SCR_GAME && (!glides.empty() || !fxs.empty())) redraw = true;  // units moving, combat effects
    if (screen == SCR_GAME && animOn && hs >= 16 && overlay != OV_TECH && animMs / 66 != (animMs - ms) / 66) redraw = true;  // water, ~15 fps
    if (screen == SCR_TITLE) redraw = (animMs / 100) % 2 == 0 || redraw;
    return redraw;
}

void GameUI::renderToast() {
    if (toastMs <= 0 || toast.empty()) return;
    int tw = cv->textWidth(toast, 16, true) + 40;
    int x = (W - tw) / 2, y = TOP + 50;
    cv->fillRoundRectGrad(x + 2, y + 4, tw, 34, 9, rgb(0, 0, 0), rgb(0, 0, 0), 90);
    cv->fillRoundRectGrad(x, y, tw, 34, 9, rgb(40, 46, 58), rgb(16, 19, 25));
    cv->roundRect(x, y, tw, 34, 9, C_GOLD, 2);
    cv->text(W / 2, y + 8, toast, 16, C_TEXT, AL_CENTER, true);
}

// ============================================================ title
void GameUI::renderTitle() {
    drawTitleScene();
    int ts = std::min(72, W / 14);
    cv->glowEllipse(W / 2, H / 6 + ts / 2, W * 4 / 10, ts * 3 / 2, rgb(10, 4, 12), 150);  // darken the sky behind the title
    for (int k = 0; k < 4; k++) cv->textA(W / 2 + (k % 2 ? 2 : -2), H / 6 + (k < 2 ? 2 : -2), "REBIRTH OF CIVILISATION", ts, rgb(255, 150, 60), AL_CENTER, true, 40);
    cv->textA(W / 2 + 3, H / 6 + 4, "REBIRTH OF CIVILISATION", ts, rgb(20, 8, 8), AL_CENTER, true, 200);
    cv->text(W / 2, H / 6, "REBIRTH OF CIVILISATION", ts, rgb(255, 238, 204), AL_CENTER, true);
    cv->textA(W / 2 + 1, H / 6 + ts + 15, "2034. Humanity destroys itself. The primates inherit the Earth.", 20, rgb(0, 0, 0), AL_CENTER, false, 160);
    cv->text(W / 2, H / 6 + ts + 14, "2034. Humanity destroys itself. The primates inherit the Earth.", 20, rgb(255, 230, 210), AL_CENTER);
    int bw = 280, bx = (W - bw) / 2, by = H / 6 + ts + 70;
    bool titleVolumes = by + 494 <= H;
    cv->fillRoundRectGrad(bx - 22, by - 20, bw + 44, 348 + 74 + (titleVolumes ? 88 : 0), 14, rgb(20, 14, 20), rgb(8, 6, 10), 150);
    cv->roundRect(bx - 22, by - 20, bw + 44, 348 + 74 + (titleVolumes ? 88 : 0), 14, rgb(220, 170, 100), 1, 90);
    button(bx, by, bw, 46, "New Game", true, [this] { setupTutorial = false; screen = SCR_SETUP; }, "", rgb(92, 66, 46), 18);
    button(bx, by + 58, bw, 46, "Tutorial", true, [this] { setupTutorial = true; setupSize = 0; setupDiff = 0; screen = SCR_SETUP; },
           "A guided first game: choose your primate, then follow the steps (small map, Easy rivals)", rgb(92, 66, 46), 18);
    if (titleScanMs < 0 || animMs - titleScanMs > 3000) { scanSaves(); titleScanMs = animMs; }
    bool hasSave = !slList.empty();
    button(bx, by + 116, bw, 46, "Load Game", hasSave, [this] { loadGame(); }, hasSave ? "" : "No saved games yet", rgb(92, 66, 46), 18);
    button(bx, by + 174, bw, 46, "How to Play", true, [this] { overlay = OV_HELP; helpScroll = 0; }, "", rgb(92, 66, 46), 18);
    button(bx, by + 232, bw, 46, "Achievements (" + std::to_string(ach.unlocked.size()) + "/" + std::to_string(g_achievements.size()) + ")", true,
           [this] { overlay = OV_ACHIEVEMENTS; achScroll = 0; }, "", rgb(92, 66, 46), 18);
    button(bx, by + 290, bw, 46, "Exit", true, [this] { quit = true; }, "", rgb(92, 66, 46), 18);
    uiScaleControl(bx, by + 348, bw);
    if (titleVolumes) {  // when there is room (the in-game menu always has them)
        volumeControl(bx, by + 392, bw, "Music", musicVol);
        volumeControl(bx, by + 436, bw, "Sound effects", sfxVol);
    }
    cv->text(W - 12, H - 22, "Open source - MIT licence", 12, rgb(170, 200, 170), AL_RIGHT);
    if (overlay == OV_HELP) renderHelp();
    if (overlay == OV_ACHIEVEMENTS) renderAchievements();
    if (overlay == OV_SAVELOAD) renderSaveLoad();
}

// ============================================================ setup
void GameUI::renderSetup() {
    cv->fillRectGrad(0, 0, W, H, rgb(30, 36, 48), rgb(10, 12, 16));
    cv->glowEllipse(W / 2, 0, W / 2, H / 3, rgb(240, 170, 90), 40);
    cv->textA(W / 2 + 2, 26, "Choose Your Primate", 34, rgb(0, 0, 0), AL_CENTER, true, 140);
    cv->text(W / 2, 24, "Choose Your Primate", 34, C_TEXT, AL_CENTER, true);
    setupHot[0] = setupPrimate;
    if (setupPlayers > 1) {  // the player choosing, with a box for their name
        std::string pre = "Player " + std::to_string(setupEditing + 1) + ", your name:";
        std::string post = "- then click your primate.";
        int bw = 190;
        int tw = cv->textWidth(pre, 15, true) + 10 + bw + 10 + cv->textWidth(post, 15, true);
        int tx = W / 2 - tw / 2;
        cv->text(tx, 72, pre, 15, rgb(255, 214, 120), AL_LEFT, true);
        tx += cv->textWidth(pre, 15, true) + 10;
        bool editing = nameEditing == setupEditing;
        cv->fillRoundRectGrad(tx, 68, bw, 26, 5, editing ? rgb(56, 64, 80) : rgb(40, 46, 58), rgb(30, 34, 44));
        cv->roundRect(tx, 68, bw, 26, 5, editing ? rgb(255, 214, 120) : rgb(90, 100, 120), 1);
        std::string nm = setupNames[setupEditing];
        bool blink = editing && (animMs / 500) % 2 == 0;
        cv->text(tx + 8, 72, nm.empty() && !editing ? "Player " + std::to_string(setupEditing + 1) : nm + (blink ? "|" : ""), 14,
                 nm.empty() && !editing ? C_DIM : C_TEXT, AL_LEFT, true);
        int ed = setupEditing;
        hot(tx, 68, bw, 26, [this, ed] { nameEditing = ed; }, "Click and type a name (Enter when done)");
        cv->text(tx + bw + 10, 72, post, 15, rgb(255, 214, 120), AL_LEFT, true);
    }
    else cv->text(W / 2, 66, "Each primate has its own strengths. Humans are not playable - they will not survive 2034.", 15, C_DIM, AL_CENTER);
    int cols = 4, gap = 14;
    int cw = std::min(330, (W - 80 - gap * (cols - 1)) / cols), ch = std::min(236, (H - 100 - 346) / 2);
    int gx = (W - (cw * cols + gap * (cols - 1))) / 2, gy = 100;
    for (int i = 0; i < (int)g_primates.size(); i++) {
        const PrimateDef& p = g_primates[i];
        int x = gx + (i % cols) * (cw + gap), y = gy + (i / cols) * (ch + gap);
        int owner = -1;  // which human picked this species
        for (int h = 0; h < setupPlayers; h++) if (setupHot[h] == i) owner = h;
        bool selp = setupPlayers > 1 ? owner >= 0 : setupPrimate == i;
        bool hvp = over(x, y, cw, ch);
        cv->fillRoundRectGrad(x + 2, y + 4, cw, ch, 9, rgb(0, 0, 0), rgb(0, 0, 0), 90);
        cv->fillRoundRectGrad(x, y, cw, ch, 9, selp ? rgb(56, 66, 84) : hvp ? rgb(44, 52, 66) : rgb(36, 42, 54), selp ? rgb(32, 38, 50) : rgb(22, 26, 34));
        int band[8] = {x + 1, y + 1, x + cw - 1, y + 1, x + cw - 1, y + 70, x + 1, y + 70};
        cv->fillPolyGrad(band, 4, p.color, 120, p.color, 0, x, y, x, y + 70);  // the species' colour washing down the card
        cv->roundRect(x, y, cw, ch, 9, selp ? rgb(255, 222, 140) : hvp ? lighten(C_BORDER, 0.2f) : C_BORDER, selp ? 3 : 1);
        drawPortrait(i, x + 34, y + 38, 24, p.color);
        cv->textA(x + 69, y + 21, p.name, 19, rgb(0, 0, 0), AL_LEFT, true, 120);
        cv->text(x + 68, y + 20, p.name, 19, C_TEXT, AL_LEFT, true);
        cv->text(x + 68, y + 44, p.leader, 13, rgb(214, 220, 228));
        cv->text(x + 12, y + 70, p.ability, 15, C_GOLD, AL_LEFT, true);
        int ty = textBlock(x + 12, y + 92, cw - 24, p.abilityDesc + (p.evoPct ? " Evolves +" + std::to_string(p.evoPct) + "% faster." : "") + " Leans towards the " + STRAND_NAMES[p.evoLean] + ".", 13, C_TEXT, 3);
        bool flavourFits = ty + 6 + (int)wrap(p.flavor, cw - 24, 12).size() * 15 <= y + ch - 4;  // short screens: it moves to the tooltip
        if (flavourFits) textBlock(x + 12, ty + 6, cw - 24, p.flavor, 12, C_DIM, 2);
        if (setupPlayers > 1 && owner >= 0) {
            cv->fillRoundRectGrad(x + cw - 46, y + 8, 38, 22, 6, rgb(110, 90, 40), rgb(80, 64, 28));
            cv->text(x + cw - 27, y + 11, "P" + std::to_string(owner + 1), 13, C_TEXT, AL_CENTER, true);
        }
        hot(x, y, cw, ch, [this, i] {
            if (setupPlayers > 1) {
                for (int h = 0; h < setupPlayers; h++) if (setupHot[h] == i && h != setupEditing) std::swap(setupHot[h], setupHot[setupEditing]);
                setupHot[setupEditing] = i;
                setupPrimate = setupHot[0];
                setupEditing = (setupEditing + 1) % setupPlayers;
            } else setupPrimate = i;
            snd->call(i, 0.6f, 0.0f, 0);
        }, flavourFits ? "" : p.flavor);
    }
    int oy = gy + 2 * (ch + gap) + 10;
    const char* sizes[] = {"Small (4 primates)", "Standard (6 primates)", "Large (8 primates)"};
    static const char* SIZE_TIPS[] = {"Small: 60 x 38 hexes, 4 species", "Standard: 74 x 46 hexes, 6 species", "Large: 84 x 54 hexes, 8 species"};
    int beginX = W - 260 - gx + 20, rowW = std::min(600, beginX - 16 - (gx + 110));
    int s3 = rowW / 3, s4 = rowW / 4;  // button pitch for 3 and 4 choices
    const int RP = 38, BH = 30;  // row pitch, button height
    cv->text(gx, oy + 6, "Map size:", 16, C_TEXT, AL_LEFT, true);
    for (int i = 0; i < 3; i++)
        button(gx + 110 + i * s3, oy, s3 - 10, BH, sizes[i], true, [this, i] { setupSize = i; }, SIZE_TIPS[i],
               setupSize == i ? rgb(110, 90, 40) : C_PANEL2, 14);
    cv->text(gx, oy + RP + 6, "Map type:", 16, C_TEXT, AL_LEFT, true);
    static const char* TYPE_TIPS[MT_COUNT] = {
        "Continents: two (three on large maps) great landmasses divided by ocean. Boats matter.",
        "Pangaea: one huge landmass with a ring of sea. Neighbours are close - expect war by land.",
        "Archipelago: many islands, large and small. Boats and navies decide everything.",
        "Fractal: wild, unpredictable land - big and small landmasses of every shape."};
    for (int i = 0; i < MT_COUNT; i++)
        button(gx + 110 + i * s4, oy + RP, s4 - 8, BH, MAP_TYPE_NAMES[i], true, [this, i] { setupMapType = i; }, TYPE_TIPS[i],
               setupMapType == i ? rgb(110, 90, 40) : C_PANEL2, 14);
    cv->text(gx, oy + 2 * RP + 6, "Sea level:", 16, C_TEXT, AL_LEFT, true);
    static const char* SEA_TIPS[3] = {"Low: more land (about half the world)", "Medium: about 42% land", "High: less land (about a third of the world)"};
    for (int i = 0; i < 3; i++)
        button(gx + 110 + i * s3, oy + 2 * RP, s3 - 10, BH, SEA_LEVEL_NAMES[i], true, [this, i] { setupSea = i; }, SEA_TIPS[i],
               setupSea == i ? rgb(110, 90, 40) : C_PANEL2, 14);
    cv->text(gx, oy + 3 * RP + 6, "Difficulty:", 16, C_TEXT, AL_LEFT, true);
    for (int i = 0, step = rowW / LEVEL_COUNT; i < LEVEL_COUNT; i++) {  // easiest to hardest, as large as the names allow
        static int fs = 0, fsW = 0;
        if (fsW != step) for (fsW = step, fs = 14; fs > 9; fs--) {
            int w = 0;
            for (int k = 0; k < LEVEL_COUNT; k++) w = std::max(w, cv->textWidth(g_levels[k].name, fs, true));
            if (w <= step - 10) break;
        }
        button(gx + 110 + i * step, oy + 3 * RP, step - 4, BH, g_levels[i].name, true, [this, i] { setupDiff = i; }, g_levels[i].tip,
               setupDiff == i ? rgb(110, 90, 40) : C_PANEL2, fs);
    }
    cv->text(gx, oy + 4 * RP + 6, "Game speed:", 16, C_TEXT, AL_LEFT, true);
    static const char* SPEED_TIPS[3] = {"Quick: 330 turns. Everything costs less; a shorter game.",
                                        "Standard: 500 turns, like Civilization VI's standard speed.",
                                        "Epic: 750 turns. Everything costs more; a long, slow game."};
    for (int i = 0; i < 3; i++)
        button(gx + 110 + i * s3, oy + 4 * RP, s3 - 10, BH, std::string(SPEED_NAMES[i]) + " (" + std::to_string(SPEED_TURNS[i]) + " turns)", true,
               [this, i] { setupSpeed = i; }, SPEED_TIPS[i], setupSpeed == i ? rgb(110, 90, 40) : C_PANEL2, 14);
    // how many rivals and tribes, and which victories count
    {
        static const int NCIV[] = {4, 6, 8}, NTRIBES[] = {4, 6, 8};
        int s8 = rowW / 8, humans = setupPlayers;
        cv->text(gx, oy + 5 * RP + 6, "Rivals:", 16, C_TEXT, AL_LEFT, true);
        int autoR = NCIV[setupSize] - humans;
        button(gx + 110, oy + 5 * RP, s8 - 6, BH, "Auto", true, [this] { setupRivals = -1; },
               "As suits the map size: " + std::to_string(std::max(1, autoR)) + " computer-played species", setupRivals < 0 ? rgb(110, 90, 40) : C_PANEL2, 13);
        for (int n = 1; n <= 7; n++) {
            bool ok = humans + n <= 8;
            button(gx + 110 + n * s8, oy + 5 * RP, s8 - 6, BH, std::to_string(n), ok, [this, n] { setupRivals = n; },
                   ok ? std::to_string(n) + " computer-played species" + (n + humans > NCIV[setupSize] ? " (a crowded map)" : "") : "There are only 8 species",
                   setupRivals == n ? rgb(110, 90, 40) : C_PANEL2, 13);
        }
        cv->text(gx, oy + 6 * RP + 6, "Tribes:", 16, C_TEXT, AL_LEFT, true);
        const int TR[8] = {-1, 0, 2, 4, 6, 8, 10, 12};
        for (int k = 0; k < 8; k++) {
            int n = TR[k];
            button(gx + 110 + k * s8, oy + 6 * RP, s8 - 6, BH, n < 0 ? "Auto" : std::to_string(n), true, [this, n] { setupTribes = n; },
                   n < 0 ? "As suits the map size: " + std::to_string(NTRIBES[setupSize]) + " tribes" : n == 0 ? "No minor tribes" : std::to_string(n) + " minor tribes",
                   setupTribes == n ? rgb(110, 90, 40) : C_PANEL2, 13);
        }
        cv->text(gx, oy + 7 * RP + 6, "Victories:", 16, C_TEXT, AL_LEFT, true);
        struct VK { int bit; const char* name; const char* tip; };
        const VK vks[4] = {{VK_REBIRTH, "Rebirth", "Research Rebirth and complete the Rebirth Project"},
                           {VK_DOMINATION, "Domination", "Control every original primate capital"},
                           {VK_CULTURAL, "Cultural", "Adopt 16 Traditions"},
                           {VK_TIME, "Time limit", "When the last turn comes, the highest score wins. Off: the game goes on for as long as you like"}};
        for (int k = 0; k < 4; k++) {
            int bit = vks[k].bit;
            bool on = setupVictories & bit;
            button(gx + 110 + k * s4, oy + 7 * RP, s4 - 8, BH, std::string(on ? "On: " : "Off: ") + vks[k].name, true, [this, bit] { setupVictories ^= bit; },
                   std::string(vks[k].tip) + ". The last species standing always wins.", on ? rgb(60, 100, 60) : C_PANEL2, 13);
        }
    }
    // guidance: the tutorial and advisor tips
    if (setupPlayers > 1) {  // hotseat: a turn clock instead of the tutorial
        std::string tl = setupTimer == 0 ? "Clock: off" : "Clock: " + std::to_string(setupTimer / 60) + " min";
        button(beginX, oy + 84, 108, 34, tl, true, [this] { setupTimer = setupTimer == 0 ? 120 : setupTimer == 120 ? 300 : setupTimer == 300 ? 600 : 0; },
               "A time limit for each player's turn (click to change): off, 2, 5 or 10 minutes. When it runs out the turn ends by itself.",
               setupTimer ? rgb(110, 90, 40) : C_PANEL2, 12);
    } else
        button(beginX, oy + 84, 108, 34, std::string("Tutorial: ") + (setupTutorial ? "On" : "Off"), true, [this] { setupTutorial = !setupTutorial; },
               "Step-by-step guidance through your first game", setupTutorial ? rgb(110, 90, 40) : C_PANEL2, 12);
    button(beginX + 112, oy + 84, 108, 34, std::string("Tips: ") + (advisorTips ? "On" : "Off"), true, [this] { advisorTips = !advisorTips; },
           "Advisor tips: your advisors speak up at the start of a turn when something needs you", advisorTips ? rgb(110, 90, 40) : C_PANEL2, 12);
    button(beginX, oy + 204, 220, 30, std::string("Colour-blind colours: ") + (colourblind ? "On" : "Off"), true, [this] { colourblind = !colourblind; },
           "Give the peoples colours that stay distinct with every common kind of colour-blindness. Also in the Menu during a game.",
           colourblind ? rgb(110, 90, 40) : C_PANEL2, 12);
    // hotseat: up to four humans take turns at this computer
    {
        int maxP = std::min(4, setupSize == 0 ? 4 : setupSize == 1 ? 6 : 8);
        cv->text(beginX, oy + 132, "Players:", 13, C_DIM);
        for (int n = 1; n <= maxP; n++)
            button(beginX + 66 + (n - 1) * 39, oy + 126, 35, 28, std::to_string(n), true, [this, n] {
                setupPlayers = n;
                setupEditing = std::min(setupEditing, n - 1);
                // make sure every human has a species of their own
                for (int h = 1; h < n; h++)
                    for (int a = 0; a < h; a++)
                        if (setupHot[h] == setupHot[a]) {
                            for (int p = 0; p < (int)g_primates.size(); p++) {
                                bool used = false;
                                for (int b = 0; b < h; b++) if (setupHot[b] == p) used = true;
                                if (!used) { setupHot[h] = p; break; }
                            }
                        }
                if (n > 1) setupTutorial = false;
            }, n == 1 ? "One player against the computer" : std::to_string(n) + " players taking turns at this computer (hotseat)",
                   setupPlayers == n ? rgb(110, 90, 40) : C_PANEL2, 13);
        if (setupPlayers > 1) {
            cv->text(beginX, oy + 168, "Choosing:", 13, C_DIM);
            for (int h = 0; h < setupPlayers; h++)
                button(beginX + 66 + h * 39, oy + 162, 35, 28, "P" + std::to_string(h + 1), true, [this, h] { setupEditing = h; nameEditing = -1; },
                       "Player " + std::to_string(h + 1) + ": " + g_primates[setupHot[h]].name + ". Click, then click a primate card to change it.",
                       setupEditing == h ? rgb(150, 110, 50) : C_PANEL2, 12);
        }
    }
    button(beginX, oy + 4, 220, 70, "Begin", true, [this] {
        GameSettings s;
        s.tutorial = setupTutorial && setupPlayers == 1;
        for (int h = 1; h < setupPlayers; h++) s.hotseat.push_back(setupHot[h]);
        if (setupPlayers > 1) {
            for (int h = 0; h < setupPlayers; h++) s.playerNames.push_back(setupNames[h]);
            s.turnTimer = setupTimer;
        }
        nameEditing = -1;
        s.primate = setupPrimate;
        s.mapSize = setupSize;
        s.difficulty = setupDiff;
        s.speed = setupSpeed;
        s.mapType = setupMapType;
        s.seaLevel = setupSea;
        s.rivals = setupRivals < 0 ? -1 : std::min(setupRivals, 8 - setupPlayers);
        s.tribes = setupTribes;
        s.victories = setupVictories;
        s.seed = (uint64_t)std::time(nullptr) ^ ((uint64_t)animMs << 20);
        startGame(s);
    }, "", rgb(60, 110, 60), 24);
    button(20, 20, 110, 34, "< Back", true, [this] { screen = SCR_TITLE; }, "Return to the title screen (Esc)");
}

void GameUI::startGame(const GameSettings& s) {
    game.reset(new Game());
    game->newGame(s);
    handover = false;
    views.clear();
    seenLog.clear();
    turnMsLeft = -1;
    resetMotion();
    boxPlayed = false;
    boxT = -1;
    screen = SCR_GAME;
    overlay = OV_NONE;
    selUnit = selCity = -1;
    nukeT = -1;
    hs = 36;
    int first = nextUnitNeedingOrders(-1);
    for (auto& u : game->units)
        if (u.alive && u.owner == game->player && (g_units[u.type].cls == UnitClass::Settler || g_units[u.type].cls == UnitClass::Band)) first = u.id;
    if (first >= 0) {
        selectUnit(first, true);
    }
    if (game->numHumans() > 1) beginHandover();  // hotseat: player 1 takes the chair
}

// ============================================================ game screen
void GameUI::renderGame() {
    Game& g = *game;
    if (!boxPlayed && g.cassandraTurn >= 0 && g.civs[g.player].metCassandra && nukeT < 0) {  // the blue box: play its fall once
        boxPlayed = true;
        for (auto& p : g.popups)
            if (p.kind == POP_GREAT && p.x == g.cassandraX && p.y == g.cassandraY && animOn) {
                boxT = 0;
                overlay = OV_NONE;
                centerOn(g.cassandraX, g.cassandraY);
                sfx(Sfx::Thunder, 0.35f, -1, 1500);
                break;
            }
    }
    renderMap();
    if (nukeT >= 0) {
        renderNuke();
        return;
    }
    if (boxT >= 0) {
        renderBlueBox();
        return;
    }
    if (overlay != OV_CITY && overlay != OV_LAND && overlay != OV_CANAL) {
        renderNotifications();
        renderUnitPanel();
        renderPromote();
        renderRoadTo();
        renderTileInfo();
    }
    renderMinimap();
    if (overlay != OV_LAND && overlay != OV_CANAL) renderEndTurn();
    switch (overlay) {
        case OV_LAND: renderLand(); break;
        case OV_CANAL: renderCanal(); break;
        case OV_CITY: renderCity(); break;
        case OV_TECH: renderTech(); break;
        case OV_POLICY: renderPolicies(); break;
        case OV_DIPLO: renderDiplomacy(); break;
        case OV_TRIBES: renderTribes(); break;
        case OV_EMPIRE: renderEmpire(); break;
        case OV_RELIGION: renderReligion(); break;
        case OV_COUNCIL: renderCouncil(); break;
        case OV_TIMELINE: renderTimeline(); break;
        case OV_PALACE: renderPalace(); break;
        case OV_SAVELOAD: renderSaveLoad(); break;
        case OV_ADVISORS: renderAdvisors(); break;
        case OV_TRADE: renderTrade(); break;
        case OV_ROUTES: renderRoutes(); break;
        case OV_MENU: renderMenu(); break;
        case OV_HELP: renderHelp(); break;
        case OV_LOG: renderLog(); break;
        case OV_EVO: renderEvolution(); break;
        case OV_ACHIEVEMENTS: renderAchievements(); break;
        default: break;
    }
    renderTopBar();
    if (blastT >= 0) { renderBlast(); return; }
    renderAdvisorTip();
    renderTutorial();
    if (strikeCity >= 0) renderStrikeTargeting();
    if (nukeMode || nukeArmX >= 0) renderNukeTargeting();
    if (!g.popups.empty()) renderPopup();
}

void GameUI::renderTopBar() {
    Game& g = *game;
    const Civ& me = g.civs[g.player];
    bool compact = W < 1500;
    cv->fillRectGrad(0, 0, W, TOP, rgb(40, 46, 58), rgb(14, 17, 23));
    int shade[8] = {0, TOP, W, TOP, W, TOP + 8, 0, TOP + 8};
    cv->fillPolyGrad(shade, 4, rgb(0, 0, 0), 120, rgb(0, 0, 0), 0, 0, TOP, 0, TOP + 8);  // shadow cast on the map
    cv->line(0, TOP - 1, W, TOP - 1, rgb(150, 124, 64), 2);
    cv->lineA(0, TOP - 3, W, TOP - 3, rgb(255, 220, 140), 1, 40);
    hot(0, 0, W, TOP, nullptr);
    // right side first: buttons and date
    int bx = W - 8;
    auto rb = [&](const char* id, const std::string& l, std::function<void()> fn, const std::string& tip) {
        int w = cv->textWidth(l, 13, true) + (compact ? 12 : 18);
        bx -= w + 4;
        button(bx, 6, w, TOP - 12, l, true, fn, tip, C_PANEL2, 13);
        markRect(id, bx, 6, w, TOP - 12);
    };
    rb("menu", "Menu", [this] { overlay = overlay == OV_MENU ? OV_NONE : OV_MENU; }, "Save, load, help (Esc)");
    rb("log", "Log", [this] { overlay = overlay == OV_LOG ? OV_NONE : OV_LOG; logScroll = 0; }, "Event log (L)");
    rb("advisors", compact ? "Adv" : "Advisors", [this] { overlay = overlay == OV_ADVISORS ? OV_NONE : OV_ADVISORS; }, "Your advisors' advice (A)");
    rb("evo", compact ? "Evo" : "Evolution", [this] { overlay = overlay == OV_EVO ? OV_NONE : OV_EVO; }, "Evolutionary traits and pressures (V)");
    if (g.council.formed)
        rb("council", compact ? "WC" : "Council", [this] { overlay = overlay == OV_COUNCIL ? OV_NONE : OV_COUNCIL; }, "The World Council (N)");
    rb("religion", compact ? "Rel" : "Religion", [this] { overlay = overlay == OV_RELIGION ? OV_NONE : OV_RELIGION; }, "Faith and religions (H)");
    rb("empire", compact ? "Emp" : "Empire", [this] { overlay = overlay == OV_EMPIRE ? OV_NONE : OV_EMPIRE; empireScroll = 0; }, "Empire overview: all your cities (O)");
    rb("tribes", "Tribes", [this] { overlay = overlay == OV_TRIBES ? OV_NONE : OV_TRIBES; tribeWarArm = -1; }, "Minor tribes: influence, gifts, allies (I)");
    rb("diplo", compact ? "Diplo" : "Diplomacy", [this] { overlay = overlay == OV_DIPLO ? OV_NONE : OV_DIPLO; }, "Other civilisations (D)");
    rb("trad", compact ? "Trad" : "Traditions", [this] { overlay = overlay == OV_POLICY ? OV_NONE : OV_POLICY; }, "Adopt traditions with culture (P)");
    rb("tech", "Tech", [this] { overlay = overlay == OV_TECH ? OV_NONE : OV_TECH; }, "Technology tree (T)");
    std::string date = "Turn " + std::to_string(g.turn) + "  |  " + g.dateString(g.turn);
    if (compact) {
        date = "T" + std::to_string(g.turn) + " | ";
        date += g.shortDate();
    }
    int dw = cv->textWidth(date, 14, true);
    cv->text(bx - 12, 10, date, 14, g.warHappened ? C_TEXT : rgb(255, 150, 120), AL_RIGHT, true);
    hot(bx - 12 - dw, 0, dw, TOP, nullptr, g.dateString(g.turn) + ". " + g.calendarPhase() +
        ". Time passes quickly while species are still evolving, then more slowly as science advances.\n" + SPEED_NAMES[g.settings.speed] + " speed: the game ends at turn " +
        std::to_string(g.maxTurns) + " if nobody has won before then.");
    int limit = bx - 12 - dw - 14;
    // left side, skipping whatever no longer fits
    int x = 10, y = 10;
    auto item = [&](const std::string& s, Color c, const std::string& tip, std::function<void()> fn = nullptr) {
        int w = cv->textWidth(s, 14, true);
        if (x + w > limit) return;
        cv->text(x, y, s, 14, c, AL_LEFT, true);
        hot(x - 4, 0, w + 8, TOP, fn, tip);
        x += w + (compact ? 14 : 22);
    };
    cv->fillCircle(x + 8, TOP / 2, 9, civColor(g.player));
    cv->circle(x + 8, TOP / 2, 9, rgb(0, 0, 0), 1);
    x += 26;
    if (g.numCities(g.player) == 0 && g.numBands(g.player) > 0) {
        int nb = g.numBands(g.player), nm = g.bandMembers(g.player);
        std::string need = g.canSettle(g.player) ? "Your people can now settle: move a band to a good spot and press B."
                         : !g.hasTrait(g.player, TR_SPEECH) ? "To settle down your species must first evolve Speech (see Evolution), then discover Cultivation."
                                                             : "Discover Cultivation to settle down.";
        item((compact ? "Nomads " : "Nomads: ") + std::to_string(nb) + (nb == 1 ? " band, " : " bands, ") + std::to_string(nm), rgb(222, 190, 130),
             "Your people are wanderers: " + std::to_string(nb) + (nb == 1 ? " band" : " bands") + " with " + std::to_string(nm) +
                 " members in all. Bands forage the land around them; keep them moving to fresh ground.\n" + need,
             [this] { int n = -1; for (auto& u : game->units) if (u.alive && u.owner == game->player && g_units[u.type].cls == UnitClass::Band) { n = u.id; break; } if (n >= 0) selectUnit(n, true); });
    }
    if (g.civs[g.player].warheads > 0) {
        int n = g.civs[g.player].warheads;
        item((compact ? "Nukes " : "Nuclear warheads: ") + std::to_string(n), rgb(255, 120, 90),
             "You have " + std::to_string(n) + (n == 1 ? " nuclear warhead" : " nuclear warheads") +
                 " in your silos.\nClick to choose a target within 12 tiles of one of your cities.",
             [this] { nukeMode = true; nukeArmX = nukeArmY = -1; selUnit = -1; overlay = OV_NONE; });
    }
    if (hotseatGame()) {  // whose turn it is, and the clock
        std::string who = me.playerName.empty() ? me.name : me.playerName;
        std::string lab = compact ? who : who + " (" + me.adjective + ")";
        Color wc = civColor(g.player);
        if (turnMsLeft >= 0) {
            int sLeft = (turnMsLeft + 999) / 1000;
            char buf[16];
            std::snprintf(buf, sizeof buf, " %d:%02d", sLeft / 60, sLeft % 60);
            lab += buf;
            if (sLeft <= 30) wc = rgb(255, 110, 90);
        }
        item(lab, lighten(wc, 0.35f), "Hotseat: it is " + who + "'s turn, playing the " + me.name + "." +
             (turnMsLeft >= 0 ? " When the clock runs out the turn ends by itself." : ""));
    }
    if (g.hasTrait(g.player, TR_NEOCORTEX))
        item((compact ? "Sci +" : "Science +") + std::to_string(me.sciencePerTurn), C_SCI, "Science per turn. Science is used to research new technologies.",
             [this] { overlay = OV_TECH; });
    else
        item(compact ? "Sci: none" : "Science: none", rgb(110, 130, 160),
             "Your primates' brains cannot yet learn deliberately, so no science is earned. Evolve an Enlarged Neocortex first (see Evolution).",
             [this] { overlay = OV_EVO; });
    {
        std::string label, tip = pressureTip(g.player);
        Color col = rgb(130, 220, 150);
        if (me.evoGoal >= 0) {
            int tt = g.evolveTurns(g.player, me.evoGoal);
            label = (compact ? "" : "Evolving: ") + g_traits[me.evoGoal].name + (tt < 0 ? " (stalled)" : " (" + std::to_string(tt) + ")");
            if (tt < 0) col = rgb(240, 150, 110);
            tip = "Evolving towards " + g_traits[me.evoGoal].name + ": " + g_traits[me.evoGoal].effect + ".\n" + tip;
        } else {
            bool any = false;
            for (int t = 0; t < TR_COUNT; t++) if (g.canEvolve(g.player, t)) any = true;
            label = any ? "Choose Evolution" : "Fully evolved";
            col = any ? rgb(255, 190, 110) : rgb(130, 220, 150);
        }
        item(label, col, tip, [this] { overlay = OV_EVO; });
    }
    {
        int upkeep = g.unitUpkeep(g.player), paid = 0, supply = g.unitSupply(g.player);
        for (auto& u : g.units) if (u.owner == g.player && g.paysUpkeep(u)) paid++;
        std::string army = "\nArmy: " + std::to_string(paid) + " units, " + std::to_string(std::min(paid, supply)) + " of them supported for free (2, and 2 per city)" +
                           (upkeep > 0 ? "; the rest cost " + std::to_string(upkeep) + " a turn." : ".") +
                           " If the treasury runs dry, units are disbanded. A city with nothing to build can work for Prosperity.";
        int net = g.tributeNet(g.player);
        std::string deals = net == 0 ? "" : std::string("\nDeals: ") + (net > 0 ? "+" : "") + std::to_string(net) + " a turn on top of this.";
        if (g.hasGold(g.player))
            item("Gold " + std::to_string(me.gold) + " (" + fmtPct(me.goldPerTurn) + ")", me.goldPerTurn < 0 ? rgb(240, 120, 90) : C_GOLD,
                 "Gold in the treasury (per turn, after upkeep). Spend it to buy units and buildings, or in deals." + deals +
                     "\nBuildings: " + std::to_string(g.civBuildingUpkeep(g.player)) + " a turn in upkeep." + army);
        else if (g.numCities(g.player) > 0 || me.gold > 0) {
            bool cache = g.hasCache(g.player);
            int cap = g.storesCap(g.player);
            item((compact ? "Stores " : "Food stores ") + std::to_string(me.gold) + (cache ? "" : "/" + std::to_string(cap)) + " (" + fmtPct(me.goldPerTurn) + ")",
                 me.goldPerTurn < 0 ? rgb(240, 120, 90) : rgb(200, 220, 120),
                 std::string("Food put by (per turn, after the army's upkeep). ") +
                 (cache ? "Each city stores 1, and 1 more for every 3 citizens; 3% spoils every turn."
                        : "Without a Food Cache your people keep only a small larder: 1 food a turn from each city, and no more than " + std::to_string(cap) +
                          " in all - enough for a small army. Build a Food Cache (Foraging) in any city to store without limit, and more each turn.") +
                 " Before money, the stores are your treasury: they feed your soldiers and can be offered in deals, at once or per turn, above all to buy "
                 "peace. With Currency they become your first gold." + deals + army);
        }
        else
            item(compact ? "Gold ?" : "Gold: unknown", rgb(130, 120, 90), "Your people do not yet understand money. Until Currency, your cities will keep food stores instead." + army);
    }
    if (me.faithTotal > 0 || g.numCities(g.player) > 0) {
        std::string fl = (compact ? "Faith " : "Faith ") + std::to_string(me.faith) + " (+" + std::to_string(me.faithPerTurn) + ")";
        if (me.zealPenalty > 0) fl += compact ? " -" + std::to_string(me.zealPenalty) + "%" : "  Zeal -" + std::to_string(me.zealPenalty) + "% Sci";
        item(fl, me.zealPenalty >= 20 ? rgb(240, 120, 90) : me.zealPenalty > 0 ? rgb(240, 190, 110) : rgb(250, 232, 180),
             "Faith (per turn): founds religions, buys Missionaries, holy festivals and buildings. See Religion (H).\n" + zealTip(g.player),
             [this] { overlay = OV_RELIGION; });
        if (g.canFoundReligion(g.player))
            item(compact ? "RELIGION!" : "FOUND A RELIGION", rgb(255, 236, 150), "You have the Faith to found a religion. Open the Religion screen (H).",
                 [this] { overlay = OV_RELIGION; });
    }
    if (g.tradeCapacity(g.player) > 0) {
        int used = g.tradeUsed(g.player), cap = g.tradeCapacity(g.player);
        item((compact ? "Trade " : "Trade routes ") + std::to_string(g.routesOf(g.player)) + "/" + std::to_string(cap), used < cap ? rgb(240, 200, 110) : rgb(200, 180, 140),
             tradeTip(), [this] {
                 for (auto& u : game->units)
                     if (u.alive && u.owner == game->player && g_units[u.type].cls == UnitClass::Trader) { selectUnit(u.id, true); return; }
             });
    }
    if (g.numCities(g.player) > 0) {  // luxuries and the mood of your cities
        auto lux = g.luxuriesOf(g.player);
        int sad = 0, riot = 0, party = 0;
        for (auto& ci : g.cities) {
            if (!ci.alive || ci.owner != g.player) continue;
            int m = g.moodOf(ci);
            if (m == MOOD_UNREST) riot++;
            else if (m == MOOD_UNHAPPY) sad++;
            else if (m == MOOD_CELEBRATING) party++;
        }
        std::string names;
        for (int r : lux) names += (names.empty() ? "" : ", ") + g_resources[r].name;
        std::string tip = "Luxuries: " + (names.empty() ? std::string("none yet") : names) +
                          ".\nEach kind of luxury you own or are lent makes every city 1 happier. Luxuries are found on the map (Honey, Cacao, Spices, "
                          "Grapes, Salt, Pearls, Furs, Gems, Gold Ore) and count once inside your borders - or trade for them in Diplomacy.\n";
        tip += std::to_string(party) + " celebrating, " + std::to_string(sad) + " unhappy, " + std::to_string(riot) + " in unrest.";
        if (me.weariness >= 25) tip += "\nWar weariness: " + std::to_string(std::min(4, me.weariness / 25)) + " unhappy in every city. Peace lets it fade.";
        Color lc = riot ? rgb(240, 90, 80) : sad ? rgb(240, 170, 90) : party ? rgb(140, 230, 120) : rgb(210, 200, 150);
        std::string label = (compact ? "Lux " : "Luxuries ") + std::to_string(lux.size());
        if (riot || sad) label += compact ? " (" + std::to_string(riot + sad) + "!)" : " (" + std::to_string(riot + sad) + " unhappy)";
        item(label, lc, tip, [this] {
            for (auto& ci : game->cities)
                if (ci.alive && ci.owner == game->player && game->moodOf(ci) < MOOD_CONTENT) { openCity(ci.id); return; }
        });
    }
    int pc = g.policyCost(g.player);
    bool can = false;
    for (size_t p = 0; p < g_policies.size(); p++) if (g.canAdopt(g.player, (int)p)) can = true;
    item((compact ? "Cult " : "Culture ") + std::to_string(me.culture) + "/" + std::to_string(pc) + " (+" + std::to_string(me.culturePerTurn) + ")", C_CULT,
         "Culture accumulates towards your next Tradition. Adopting " + std::to_string(CULTURE_WIN_POLICIES) + " Traditions wins a Cultural victory.", [this] { overlay = OV_POLICY; });
    if (can) item(compact ? "TRADITION!" : "TRADITION READY", rgb(255, 160, 255), "Choose a new Tradition", [this] { overlay = OV_POLICY; });
    {
        std::string tip;
        for (int r = 1; r < R_COUNT; r++) {
            if (g_resources[r].kind != RK_STRATEGIC || !g.hasTech(g.player, g_resources[r].revealTechId)) continue;
            int n = g.resourceCount(g.player, r);
            tip += (tip.empty() ? "" : ", ") + g_resources[r].name + " " + std::to_string(n);
        }
        std::string fullTip = "Strategic resources inside your borders: " + tip +
                              ". Some units and buildings need them (Bronze Phalanx: Copper and Tin; riders: Horses; Iron Blades: Iron or Scrap Metal; Factory: Coal; tanks: Oil).";
        std::vector<std::pair<int, int>> have;  // resource, count
        for (int r = 1; r < R_COUNT; r++)
            if (g_resources[r].kind == RK_STRATEGIC && g.hasTech(g.player, g_resources[r].revealTechId) && g.hasResource(g.player, r))
                have.push_back({r, g.resourceCount(g.player, r)});
        if (!tip.empty() && have.empty()) item("No resources", rgb(230, 170, 120), fullTip);
        else if (!have.empty()) {  // each resource's icon and how many you have
            int w = 0;
            auto label = [](int n) { return n > 0 ? std::to_string(n) : std::string("+"); };  // "+": lent or from an ally
            for (auto& hv : have) w += 20 + cv->textWidth(label(hv.second), 12, true) + 6;
            if (x + w <= limit) {
                int ix = x;
                for (auto& hv : have) {
                    drawResourceIcon(hv.first, ix + 9, TOP / 2, 9);
                    std::string n = label(hv.second);
                    cv->text(ix + 20, y + 1, n, 12, rgb(230, 200, 160), AL_LEFT, true);
                    ix += 20 + cv->textWidth(n, 12, true) + 6;
                }
                hot(x - 4, 0, w + 8, TOP, nullptr, fullTip);
                x += w + (compact ? 14 : 22);
            }
        }
    }
    // research, in whatever space is left
    std::string rs = me.research >= 0 ? g_techs[me.research].name + " (" + std::to_string(g.researchTurns(g.player)) + ")" : "Choose research";
    if (me.research < 0) {
        bool any = false;
        for (size_t t = 0; t < g_techs.size(); t++) if (g.canResearch(g.player, (int)t)) any = true;
        if (!any && !g.hasTrait(g.player, TR_NEOCORTEX)) rs = "No science until Enlarged Neocortex";
        else if (!any) {
            int need = !g.hasTrait(g.player, TR_SPEECH) ? TR_SPEECH : !g.hasTrait(g.player, TR_ADV_SPEECH) ? TR_ADV_SPEECH : TR_ABSTRACT;
            rs = "Awaiting " + g_traits[need].name + " (" + std::to_string(me.scienceBank) + " science stored)";
        }
    }
    double frac = me.research >= 0 ? (double)me.techProgress[me.research] / g.techCost(me.research) : 0;
    int rw = std::min(300, limit - x);
    if (rw >= 130) {
        int rx = std::clamp((W - rw) / 2, x, limit - rw);
        cv->fillRect(rx, 6, rw, TOP - 12, rgb(30, 40, 56));
        bar(rx, TOP - 10, rw, 4, frac, C_SCI);
        std::string shown = rs;
        while (shown.size() > 4 && cv->textWidth(shown, 14, true) > rw - 10) shown = shown.substr(0, shown.size() - 4) + "..";
        cv->text(rx + rw / 2, 9, shown, 14, me.research >= 0 ? C_TEXT : rgb(255, 200, 120), AL_CENTER, true);
        hot(rx, 6, rw, TOP - 12, [this] { overlay = OV_TECH; }, rs + ". Click to open the technology tree.");
    }
}

static const char* noteCatName(int c) {
    static const char* names[NC_COUNT] = {"Combat", "Diplomacy", "Cities", "Trade", "World"};
    return c >= 0 && c < NC_COUNT ? names[c] : "World";
}
static Color noteCatColor(int c) {
    switch (c) {
        case NC_COMBAT: return rgb(220, 70, 60);
        case NC_DIPLO: return rgb(120, 150, 240);
        case NC_CITY: return rgb(110, 200, 110);
        case NC_TRADE: return rgb(230, 190, 70);
        default: return rgb(170, 140, 220);
    }
}

void GameUI::renderNotifications() {
    Game& g = *game;
    int y = TOP + 8, shown = 0;
    for (int i = (int)g.log.size() - 1; i >= 0 && shown < 7; i--) {
        const Notification& n = g.log[i];
        if (n.turn < g.turn - 1) break;
        if (!(noteMask & (1 << n.cat))) continue;
        auto lines = wrap(n.text, 290, 13);
        int h = (int)lines.size() * 16 + 8;
        int x = W - 318;
        Color bg = n.turn == g.turn ? rgb(34, 40, 52) : rgb(26, 30, 38);
        cv->fillRoundRectGrad(x + 2, y + 3, 310, h, 6, rgb(0, 0, 0), rgb(0, 0, 0), 70);
        cv->fillRoundRectGrad(x, y, 310, h, 6, lighten(bg, 0.06f), darken(bg, 0.8f), 238);
        cv->fillRoundRectGrad(x, y, 5, h, 2, noteCatColor(n.cat), darken(noteCatColor(n.cat), 0.6f));
        int ly = y + 4;
        for (auto& l : lines) { cv->text(x + 10, ly, l, 13, n.turn == g.turn ? C_TEXT : C_DIM); ly += 16; }
        int nx = n.x, ny = n.y;
        hot(x, y, 310, h, nx >= 0 ? std::function<void()>([this, nx, ny] { centerOn(nx, ny); }) : std::function<void()>(), nx >= 0 ? "Click to view" : "");
        y += h + 4;
        shown++;
    }
}

std::string GameUI::combatPreview(const Unit& u, int tx, int ty) {
    Game& g = *game;
    const UnitDef& d = g_units[u.type];
    bool ranged = d.ranged();
    double A = g.unitStrength(u, true, ranged, u.x, u.y);
    double D;
    std::string target;
    if (const City* c = g.cityAt(tx, ty)) {
        D = g.cityStrength(*c);
        A *= (d.cls == UnitClass::Siege ? 3.0 : 1.5) * g.cityAttackMult(u);
        target = c->name;
    } else {
        Unit* m = g.militaryAt(tx, ty);
        if (!m) m = g.civilianAt(tx, ty);
        if (!m) return "";
        D = g.unitStrength(*m, false, false, tx, ty);
        target = g_units[m->type].name;
    }
    if (d.air() && g.cityAt(tx, ty)) A = A / 1.5 * (d.interceptor ? 1.0 : 2.4);
    int deal = std::min(100, (int)(30 * std::pow(A / D, 1.25)));
    int take = ranged ? 0 : std::min(100, (int)(30 * std::pow(D / A, 1.25)));
    std::string extra;
    if (d.air()) {
        double F = g.flakStrength(u.owner, tx, ty), self = g.unitStrength(u, false, false, u.x, u.y);
        if (F > 0) take = std::min(100, (int)(30 * std::pow(F / self, 1.25)));
        if (const Unit* f = g.interceptorFor(u.owner, tx, ty)) extra = " - a " + g_units[f->type].name + " will intercept!";
    }
    if (const City* c = g.cityAt(tx, ty); c && c->walls > 0) {  // standing walls take the blow
        deal = std::max(1, (int)(deal * Game::wallDamageMult(d)));
        if (!ranged) take = std::min(100, take * 5 / 2);
        target = "the walls of " + target + " (" + std::to_string(c->walls) + " left)";
        if (!ranged) extra += " - storming standing walls: heavy losses, and the city cannot fall until they are breached";
        else if (d.cls != UnitClass::Siege && !d.air() && !d.naval()) extra += " - archers barely scratch walls: bring siege engines";
    }
    char buf[320];
    std::snprintf(buf, sizeof buf, "Attack %s: strength %.1f vs %.1f - deal ~%d, take ~%d%s", target.c_str(), A / 10, D / 10, deal, take, extra.c_str());
    return buf;
}

void GameUI::renderTileInfo() {
    Game& g = *game;
    if (!g.inMap(hoverX, hoverY) || !g.civs[g.player].explored[g.idx(hoverX, hoverY)]) return;
    if (over(0, H - 190, 420, 190) || over(W - 260, H - 260, 260, 260)) return;
    const Tile& t = g.at(hoverX, hoverY);
    std::vector<std::pair<std::string, Color>> lines;
    int resLine = -1;  // this line gets the resource's icon
    std::string terr = t.feature == F_WONDER && t.natural >= 0 ? g_naturals[t.natural].name
                       : t.feature == F_LAKE ? std::string("Lake")
                       : t.feature == F_VOLCANO ? std::string("Volcano")
                       : t.mountain ? "Mountains" : g_terrain[t.terrain].name;
    if (t.hills) terr += ", Hills";
    if (t.feature == F_FLOODPLAIN || t.feature == F_MARSH || t.feature == F_OASIS || t.feature == F_REEF) terr += ", " + g_features[t.feature].name;
    if (t.veg == V_FOREST) terr += ", Forest";
    if (t.veg == V_JUNGLE) terr += ", Jungle";
    if (g.resourceVisible(g.player, hoverX, hoverY)) terr += ", " + g_resources[t.res].name;
    if (t.imp) terr += ", " + g_improvements[t.imp].name;
    if (t.road) terr += ", " + g_roads[t.road].name;
    lines.push_back({terr, C_TEXT});
    if (g.hasRiver(hoverX, hoverY)) {
        static const char* RS[] = {"", "Stream", "River", "Great river"};
        std::string rv = std::string(RS[t.riverSize]) + ": navigable by river boats, downstream is faster; +1 gold";
        if (g.isFalls(hoverX, hoverY)) rv = "Waterfall: boats cannot pass";
        lines.push_back({rv, rgb(130, 190, 240)});
    }
    if (t.canal) lines.push_back({std::string(t.hills ? "Canal Lock" : "Canal") + ": open to every ship; +1 production, +1 gold", rgb(130, 190, 240)});
    if (t.feature == F_WONDER && t.natural >= 0) lines.push_back({"Natural wonder: " + g_naturals[t.natural].desc, rgb(240, 214, 140)});
    else if (t.feature != F_NONE && !g_features[t.feature].desc.empty()) lines.push_back({g_features[t.feature].desc, rgb(170, 200, 150)});
    if (!g.isWater(hoverX, hoverY) && !t.mountain && g.freshWater(hoverX, hoverY) && g.canFoundAt(g.player, hoverX, hoverY))
        lines.push_back({"Fresh water: a city here gets +1 food", rgb(130, 190, 240)});
    for (auto& r : g.routes) {  // trade routes through here
        if (r.owner != g.player && (r.to < 0 || g.cities[r.to].owner != g.player)) continue;
        if (std::find(r.path.begin(), r.path.end(), g.idx(hoverX, hoverY)) == r.path.end()) continue;
        lines.push_back({"Trade route: " + g.cities[r.from].name + " - " + g.cities[r.to].name + " (" + std::to_string(std::max(0, r.until - g.turn)) + " turns left)",
                         rgb(240, 200, 110)});
    }
    if (!t.mountain || t.feature == F_WONDER) lines.push_back({yieldsStr(g.tileYields(g.player, hoverX, hoverY)), C_DIM});
    if (g.resourceVisible(g.player, hoverX, hoverY)) {
        const ResourceDef& rd = g_resources[t.res];
        static const char* KIND[] = {"Bonus resource", "Strategic resource", "Luxury resource", "Crop"};
        resLine = (int)lines.size();
        lines.push_back({std::string(KIND[rd.kind]) + ": " + rd.name + ". " + rd.hint, rgb(230, 190, 120)});
        if (int need = g.neededImp(g.player, hoverX, hoverY); need != IMP_NONE && (t.owner < 0 || t.owner == g.player)) {
            const ImprovementDef& im = g_improvements[need];
            std::string gives;
            auto add = [&](int v, const char* n) { if (v) gives += (gives.empty() ? " It adds " : ", ") + std::string("+") + std::to_string(v) + " " + n; };
            add(rd.food, "food"); add(rd.prod, "production"); add(rd.gold, "gold");
            lines.push_back({std::string(t.owner == g.player ? "Not in use: needs " : "To use it: needs ") + (need == IMP_BOATS ? "" : need == IMP_OILWELL ? "an " : "a ") + im.name + (g.hasTech(g.player, im.techId) ? "" : " (" + im.tech + ")") + "." + gives,
                             rgb(255, 160, 90)});
        }
        if (rd.kind == RK_LUXURY)
            lines.push_back({g.hasResource(g.player, t.res) ? std::string("You already enjoy this luxury: another source adds nothing, but you can trade it")
                                                            : std::string("Once in use: +1 happiness in every city"), rgb(140, 230, 120)});
    }
    if (t.owner >= 0) {
        std::string o = g.civs[t.owner].name;
        if (t.city >= 0) o = g.cities[t.city].name + " (" + o + ")";
        lines.push_back({"Territory: " + o, civColor(t.owner)});
        if (g.isMinor(t.owner) && g.civs[g.player].met[t.owner]) {
            int t2 = t.owner, st = g.tribeStatus(g.player, t2);
            static const char* ST[] = {"at war with you", "neutral", "your friends", "your allies"};
            std::string al = g.civs[t2].ally >= 0 && g.civs[t2].ally != g.player ? "; ally: " + g.civs[g.civs[t2].ally].name : "";
            lines.push_back({std::string(TRIBE_KIND_NAMES[g_tribes[g.civs[t2].tribe].kind]) + " tribe, " + ST[st + 1] + al, rgb(220, 200, 150)});
            lines.push_back({"Your influence " + std::to_string(g.influenceFor(g.player, t2)) + " (Tribes screen: I)", rgb(220, 200, 150)});
        }
    }
    if (t.fallout) lines.push_back({"Fallout level " + std::to_string(t.fallout) + ": damages units, reduces yields", rgb(220, 220, 60)});
    if (t.site >= 0) {
        const HumanSite& s = g.sites[t.site];
        if (!g.warHappened) {
            std::string pop = s.population >= 1000 ? std::to_string(s.population / 1000) + "." + std::to_string(s.population % 1000 / 100) + " million" : std::to_string(s.population) + " thousand";
            lines.push_back({g_ruins[s.type].liveName + ": " + s.name + (s.population ? " - " + pop + " humans" : ""), rgb(220, 220, 240)});
        } else {
            lines.push_back({g_ruins[s.type].ruinName + ": " + s.name, rgb(230, 190, 140)});
            std::string tiers;
            for (int k = 0; k < RUIN_TIERS; k++) {
                if (!(g_ruins[s.type].tierMask & (1 << k))) continue;
                std::string st = (t.ruinDone & (1 << k)) ? "taken" : g.hasTech(g.player, g_ruinTierTech[k]) ? "ready" : std::string("needs ") + RUIN_TIER_TECH[k];
                tiers += std::string(tiers.empty() ? "" : ", ") + RUIN_TIER_NAME[k] + " (" + st + ")";
            }
            lines.push_back({"Salvage: " + tiers, rgb(255, 170, 80)});
        }
    }
    if (g.civs[g.player].visible[g.idx(hoverX, hoverY)]) {
        for (auto& u : g.units) {
            if (!u.alive || u.x != hoverX || u.y != hoverY) continue;
            const UnitDef& d = g_units[u.type];
            std::string s = g.civs[u.owner].adjective + " " + d.name + "  HP " + std::to_string(u.hp);
            if (d.military()) s += "  Str " + std::to_string(d.str) + (d.ranged() ? " / Rng " + std::to_string(d.rstr) : "");
            lines.push_back({s, civColor(u.owner)});
        }
        Unit* su = sel();
        if (su && su->owner == g.player && g_units[su->type].military() && g.isEnemyTarget(g.player, hoverX, hoverY)) {
            std::string cp = combatPreview(*su, hoverX, hoverY);
            if (!cp.empty()) lines.push_back({cp, rgb(255, 120, 100)});
        }
        if (const City* c = g.cityAt(hoverX, hoverY))
            lines.push_back({c->name + " - size " + std::to_string(c->pop) + ", defence " + std::to_string(g.cityStrength(*c) / 10) +
                             ", HP " + std::to_string(c->hp) + "/" + std::to_string(g.cityMaxHP(*c)), civColor(c->owner)});
    }
    int w = 470, h = (int)lines.size() * 18 + 12;
    int x = (W - w) / 2, y = H - h - 8;
    if (x < 440) x = 440;
    if (x + w > W - 270) w = std::max(260, W - 270 - x);
    cv->fillRoundRectGrad(x + 2, y + 3, w, h, 7, rgb(0, 0, 0), rgb(0, 0, 0), 80);
    cv->fillRoundRectGrad(x, y, w, h, 7, rgb(32, 38, 48), rgb(16, 19, 25), 240);
    cv->roundRect(x, y, w, h, 7, C_BORDER);
    int ly = y + 6;
    for (size_t li = 0; li < lines.size(); li++) {
        const auto& l = lines[li];
        int tx = x + 8;
        if ((int)li == resLine) {
            drawResourceIcon(t.res, x + 16, ly + 8, 8);
            tx += 20;
        }
        std::string s = l.first;
        while (s.size() > 4 && cv->textWidth(s, 13) > w - 8 - (tx - x)) s = s.substr(0, s.size() - 4) + "..";
        cv->text(tx, ly, s, 13, l.second);
        ly += 18;
    }
}

void GameUI::renderUnitPanel() {
    Game& g = *game;
    Unit* up = sel();
    if (!up || up->owner != g.player) return;
    Unit& u = *up;
    const UnitDef& d = g_units[u.type];
    int pw = 420, ph = 178, px = 0, py = H - ph;
    panel(px, py, pw, ph, rgb(22, 27, 35));
    int wash[8] = {px + 1, py + 1, px + pw - 1, py + 1, px + pw - 1, py + 60, px + 1, py + 60};
    cv->fillPolyGrad(wash, 4, civColor(u.owner), 110, civColor(u.owner), 0, px, py, px, py + 60);
    Sprites::Sprite* art = painted ? sprites.find(u.type, Sprites::peopleOf(g.civs[u.owner].primate, g.civs[u.owner].tribe)) : nullptr;
    if (art) {  // its painting alone, as large as fits the corner: 54 x 60
        double k = 2.5 / 235.0 * art->size, wide = std::max(art->w * k, 2.2 * art->base), tall = d.air() ? 1.2 + art->h * k / 2 : 1.2 + art->footY * k - 0.9;
        if (d.air()) tall = std::max(tall, art->h * k);
        int r = std::max(8, (int)std::min({24.0, 54 / wide, 60 / tall}));
        // the box, from the top of the picture to the bottom of its base (1.2 r below the middle)
        drawUnitSprite(u.type, u.owner, px + 32, py + 34 + (int)(tall * r / 2 - 1.2 * r), r, 0);
    } else drawUnitToken(u, px + 32, py + 36, 20);
    cv->text(px + 62, py + 12, u.name.empty() ? d.name : u.name, 19, C_TEXT, AL_LEFT, true);
    std::string stats;
    if (d.military()) {
        int ar = g.attackRange(u, u.x, u.y, -1, -1);
        stats = "Strength " + std::to_string(d.str) + (d.ranged() ? "   Ranged " + std::to_string(d.rstr) + " (range " + std::to_string(d.range) +
                                                         (ar > d.range ? " +1 spotter" : "") + ")" : "");
    } else if (d.support()) stats = "Spotter: archers and siege engines on or next to its tile fire 1 tile further";
    else if (d.cls == UnitClass::Band) {
        int forage = g.bandForage(u);
        stats = "Band of " + std::to_string(u.band) + "   Forage " + std::to_string(forage) + " food, eats " + std::to_string(u.band) +
                " (" + (forage - u.band >= 0 ? "+" : "") + std::to_string(forage - u.band) + ")";
    } else if (d.cls == UnitClass::Trader) {
        stats = "Trade routes in use " + std::to_string(g.routesOf(u.owner)) + " of " + std::to_string(g.tradeCapacity(u.owner));
    } else if (d.cls == UnitClass::Great) {
        stats = u.type == ID.uMissionary && u.religion >= 0 ? "Missionary of " + g.religions[u.religion].name : d.name;
        hot(px + 62, py + 32, 340, 20, nullptr, d.desc);
    } else stats = d.cls == UnitClass::Settler ? "Founds settlements" : "Builds improvements, roads; excavates ruins";
    if (d.naval() && d.cargo > 0) {
        std::string aboard;
        for (auto& o : g.units) if (o.alive && o.carrier == u.id) aboard += std::string(aboard.empty() ? "" : ", ") + g_units[o.type].name;
        stats += "   Cargo " + std::to_string(g.cargoCount(u)) + "/" + std::to_string(d.cargo);
        if (!aboard.empty()) hot(px + 62, py + 32, 340, 20, nullptr, "Aboard: " + aboard);
    }
    if (u.carrier >= 0 && u.carrier < (int)g.units.size()) stats += "   Aboard " + g_units[g.units[u.carrier].type].name;
    if (int way = u.lonMax - u.lonMin; (d.naval() || u.autoMode == 2) && g.civs[u.owner].circledTurn < 0 && way * 4 >= g.W)
        stats += "   Round the world " + std::to_string(way * 100 / g.W) + "%";
    cv->text(px + 62, py + 36, stats, 13, C_DIM);
    cv->text(px + 62, py + 54, "Moves " + fmtMoves(u.moves) + "/" + fmtMoves(g.maxMoves(u)) + "    HP " + std::to_string(u.hp) + "    " +
             orderName(u.order) + (u.order == ORD_BUILD || u.order == ORD_EXCAVATE || u.order == ORD_DECON ? " (" + std::to_string(u.work) + " turns)" : ""),
             13, u.moves > 0 ? C_TEXT : C_DIM);
    bar(px + 62, py + 72, 200, 5, u.hp / 100.0, u.hp > 50 ? rgb(90, 210, 90) : C_RED);
    if (d.military()) {
        int lv = Game::unitLevel(u), prev = Game::xpForLevel(lv), next = Game::xpForLevel(lv + 1);
        bool ready = g.canPromote(u);
        bar(px + 270, py + 72, 140, 5, ready ? 1.0 : std::clamp((double)(u.xp - prev) / std::max(1, next - prev), 0.0, 1.0), ready ? C_GOLD : rgb(200, 170, 90));
        std::string lvs = "Level " + std::to_string(lv) + "   XP " + std::to_string(u.xp) + "/" + std::to_string(next);
        cv->text(px + 270, py + 56, lvs, 12, ready ? C_GOLD : C_DIM, AL_LEFT, ready);
        hot(px + 262, py + 52, 156, 30, nullptr, "Experience from battle: attacking, surviving attacks and winning. Each level brings a promotion. "
            "Fights with wild beasts teach at most 30.\n" + promoSummary(u));
    }
    if (d.cls == UnitClass::Band) {
        int need = g.bandGrowth(u.band);
        bool full = u.band >= Game::BAND_MAX;
        bar(px + 270, py + 72, 140, 5, full ? 1.0 : (double)u.bandFood / need, rgb(120, 200, 80));
        hot(px + 262, py + 62, 156, 20, nullptr, full ? "The band is as large as the land can feed (" + std::to_string(Game::BAND_MAX) + "). Split it to grow further."
                           : "Food stored " + std::to_string(u.bandFood) + "/" + std::to_string(need) + " towards the next member. "
                             "A band forages the best tiles around it, one per member plus one. Foraged land is picked over and recovers slowly - keep moving.");
    }
    // actions
    struct Act { std::string label; bool en; std::function<void()> fn; std::string tip; };
    std::vector<Act> acts;
    int uid = u.id;
    if (d.cls == UnitClass::Band) {
        std::string why;
        bool ok = g.canFoundAt(u.owner, u.x, u.y, &why);
        acts.push_back({"Settle Here (B)", ok && u.moves > 0, [this] { unitCommand('B'); },
                        ok ? "End the wandering: found a city of size " + std::to_string(g.settlePop(u)) + " here" : why});
        acts.push_back({"Split Band (G)", u.band >= 4 && u.moves > 0, [this] { unitCommand('G'); },
                        u.band >= 4 ? "Half the band leaves to forage on its own" : "The band needs at least 4 members to split"});
        acts.push_back({"War Party (R)", u.band >= 3 && u.moves > 0, [this] { unitCommand('R'); },
                        u.band >= 3 ? "Two members become a " + g_units[g.uniqueFor(u.owner, ID.uWarband)].name + " to guard the band" : "The band needs at least 3 members"});
        bool scouting = g.scoutCount(u.owner) > 0;
        acts.push_back({"Send Scout", u.band >= 3 && u.moves > 0 && !scouting, [this, uid] { game->sendScout(game->units[uid]); afterUnitAction(); },
                        scouting ? "Your people already have a scout out: a wandering people can spare only one" :
                        u.band >= 3 ? "One member becomes a " + g_units[g.uniqueFor(u.owner, ID.uScout)].name + " (only one scout at a time)" : "The band needs at least 3 members"});
    }
    if (d.cls == UnitClass::Settler) {
        std::string why;
        bool ok = g.canFoundAt(u.owner, u.x, u.y, &why);
        acts.push_back({"Found City (B)", ok && u.moves > 0, [this] { unitCommand('B'); }, ok ? "Found a new settlement here" : why});
    }
    if (d.cls == UnitClass::Worker) {
        for (int im : g.buildOptions(u)) {
            const ImprovementDef& idf = g_improvements[im];
            std::string tip = idf.name + ": ";
            if (idf.food) tip += "+" + std::to_string(idf.food) + " Food ";
            if (idf.prod) tip += "+" + std::to_string(idf.prod) + " Production ";
            if (idf.gold) tip += "+" + std::to_string(idf.gold) + " Gold ";
            tip += "(" + std::to_string(g.workTurns(u, idf.turns)) + " turns)";
            if (g.neededImp(u.owner, u.x, u.y) == im) tip += ". Opens the " + g_resources[g.at(u.x, u.y).res].name + " here for use.";
            acts.push_back({idf.name, u.moves > 0, [this, uid, im] { game->startBuild(game->units[uid], im); buildSound(im); afterUnitAction(); }, tip});
        }
        int tier = g.excavateTier(u);
        if (tier >= 0)
            acts.push_back({std::string("Excavate ") + RUIN_TIER_NAME[tier] + " (E)", u.moves > 0, [this] { unitCommand('E'); },
                            "Dig through the human ruins. The reward arrives when the work is done."});
        else if (g.at(u.x, u.y).ruin && g.warHappened) {
            std::string need;
            for (int k = 0; k < RUIN_TIERS; k++) {
                const Tile& t = g.at(u.x, u.y);
                if ((g_ruins[t.ruin].tierMask & (1 << k)) && !(t.ruinDone & (1 << k))) { need = RUIN_TIER_TECH[k]; break; }
            }
            acts.push_back({"Excavate", false, nullptr, need.empty() ? "Nothing left to salvage here" : "Research " + need + " to salvage more from these ruins"});
        }
        int ro = g.roadOption(u);
        if (ro > 0) {
            const RoadDef& rd = g_roads[ro];
            acts.push_back({rd.name, u.moves > 0, [this, uid] { game->startBuild(game->units[uid], IMP_ROAD); buildSound(IMP_ROAD); afterUnitAction(); },
                            rd.name + " (" + std::to_string(g.workTurns(u, rd.turns)) + " turns): moving along it costs " + fmtMoves(rd.cost) +
                                (ro == ROAD_TRACK ? " or two-thirds of the usual," : "") + " of a move between road tiles, and trade routes over it earn +" +
                                std::to_string(rd.tradePct) + "%."});
        } else if (g.at(u.x, u.y).road > 0 && g.at(u.x, u.y).road + 1 < ROAD_LEVELS && g.at(u.x, u.y).owner == u.owner) {
            const RoadDef& nx = g_roads[g.at(u.x, u.y).road + 1];
            acts.push_back({nx.name, false, nullptr, "Research " + nx.tech + " to upgrade this road"});
        }
        if (g.canDecon(u)) acts.push_back({"Decontaminate (X)", u.moves > 0, [this] { unitCommand('X'); }, "Reduce fallout on this tile by one level"});
    }
    if (u.type == ID.uMissionary) {
        std::string why;
        bool ok = g.canPreach(u, &why);
        City* t = ok ? g.preachTarget(u) : nullptr;
        acts.push_back({"Preach", ok, [this, uid] {
                            Unit& mu = game->units[uid];
                            game->preach(mu);
                            sfx(Sfx::Culture, 0.8f);
                            selUnit = -1;
                            afterUnitAction();
                        },
                        ok ? "Preach " + (u.religion >= 0 ? g.religions[u.religion].name : std::string("the faith")) + " in " + t->name +
                                 ": wins many followers at once (the Missionary is used up)"
                           : why});
    }
    if (d.cls == UnitClass::Great && g.greatKind(u) >= 0) {
        for (int act : {Game::GA_USE, Game::GA_JOIN}) {
            if (act == Game::GA_JOIN && (g.greatKind(u) == GK_WARLEADER || g.greatKind(u) == GK_LAST_HUMAN)) continue;
            std::string why;
            bool ok = g.canGreatAct(u, act, &why);
            std::string tip = g.greatActTip(u, act);
            acts.push_back({g.greatActName(u, act), ok, [this, uid, act] {
                                Unit& gu = game->units[uid];
                                game->greatAct(gu, act);
                                sfx(Sfx::Culture, 0.8f);
                                afterUnitAction();
                            },
                            ok ? tip : why + ". (" + tip + ")"});
        }
    }
    if (d.cls == UnitClass::Trader) {
        const City* here = g.cityAt(u.x, u.y);
        bool inCity = here && here->owner == u.owner;
        acts.push_back({"Trade Route...", inCity && u.moves > 0, [this, uid] { openRoutes(uid); },
                        inCity ? "Choose a city for a caravan from " + here->name + " to trade with"
                               : "Move the caravan into one of your cities: its routes start from the city it stands in"});
    }
    if (d.military() && g.canPromote(u))
        acts.push_back({"Promote! (Z)", true, [this, uid] { promoteFor = promoteFor == uid ? -1 : uid; },
                        "This unit has earned a promotion: choose one"});
    if (d.military()) {
        int to = g.upgradeTarget(u);
        if (to >= 0) {
            std::string why;
            bool ok = g.canUpgrade(u, &why);
            std::string price = g.hasGold(u.owner) ? std::to_string(g.upgradeGold(u, to)) + " gold"
                                                    : std::to_string(g.upgradeProd(u, to)) + " production from the city it stands in";
            acts.push_back({"Upgrade: " + g_units[to].name + " (U)", ok, [this] { unitCommand('U'); },
                            ok ? "Refit as a " + g_units[to].name + " for " + price + ". Keeps its health; ends its turn."
                               : why + " (refit as a " + g_units[to].name + " for " + price + ")"});
        }
    }
    if (!d.naval() && d.cls != UnitClass::Nuke) {
        if (u.carrier >= 0 && !g.isWater(u.x, u.y))
            acts.push_back({"Leave Ship (K)", true, [this] { unitCommand('K'); }, "Step ashore in this harbour"});
        else if (u.carrier < 0 && !g.isWater(u.x, u.y) && g.transportAt(u.owner, u.x, u.y, u.id))
            acts.push_back({"Board Ship (K)", u.moves > 0, [this] { unitCommand('K'); }, "Go aboard the ship docked here. It will carry this unit wherever it sails."});
    }
    if (d.naval() && g.cargoCount(u) > 0)
        for (auto& o : g.units)
            if (o.alive && o.carrier == u.id) {
                int oid = o.id;
                acts.push_back({"Select " + g_units[o.type].name, true, [this, oid] { selectUnit(oid, false); },
                                "Select this unit aboard, then move it onto an adjacent land tile to land it"});
            }
    if (d.air())
        acts.push_back({moveMode ? "Pick target..." : "Strike / Rebase (M)", u.moves > 0 && !u.attacked, [this] { moveMode = !moveMode; },
                        "Click an enemy within " + std::to_string(d.range) + " tiles to strike it, or one of your cities within " +
                            std::to_string(g.rebaseRange(u)) + " tiles to rebase there. Right-click also works." +
                            (d.interceptor ? " While it waits, it intercepts enemy air strikes within its range." : "")});
    if (d.military() && !d.air()) acts.push_back({"Fortify (F)", u.order != ORD_FORTIFY, [this] { unitCommand('F'); }, "+25% defence after one turn. Heals while resting."});
    acts.push_back({"Sleep (S)", u.order != ORD_SLEEP, [this] { unitCommand('S'); }, "Stay put until woken or an enemy appears"});
    if (u.order != ORD_NONE) acts.push_back({"Wake (W)", true, [this] { unitCommand('W'); }, "Cancel current orders"});
    if (!d.air()) acts.push_back({moveMode ? "Pick target..." : "Move (M)", u.moves > 0, [this] { moveMode = !moveMode; }, "Then left-click a destination. Right-click also moves."});
    if (d.cls == UnitClass::Worker) {
        acts.push_back({u.autoMode == 1 ? "Automated" : "Automate (J)", true, [this] { unitCommand('J'); },
                        u.autoMode == 1 ? "Working on its own. Click (or give any order) to take charge again."
                                        : "Let it work on its own: dig ruins, improve the land your cities work and build roads between them"});
        acts.push_back({u.autoMode == 3 ? "On the roads" : "Roads (Y)", true, [this] { unitCommand('Y'); },
                        u.autoMode == 3 ? "Seeing to the roads on its own. Click (or give any order) to take charge again."
                                        : "Let it see to the roads on its own, and nothing else: join up your cities, follow your trade routes, and upgrade every "
                                          "old road as better ones are discovered"});
        const City* to = u.autoMode == 4 ? g.cityAt(u.routeX, u.routeY) : nullptr;
        acts.push_back({u.autoMode == 4 ? "Road: " + (to ? to->name : std::string("on its way")) : "Road to...", true, [this, uid] {
            Unit& w = game->units[uid];
            if (w.autoMode == 4) { w.autoMode = 0; w.order = ORD_NONE; roadFor = -1; }
            else { roadFor = roadFor == uid ? -1 : uid; promoteFor = -1; }
        }, u.autoMode == 4 ? "Building a road on its own. Click (or give any order) to stop."
                           : "Pick a city: it builds a road all the way there from where it stands, or brings the old one up to date"});
    }
    if (d.cls == UnitClass::Recon || (d.naval() && d.military()))
        acts.push_back({u.autoMode == 2 ? "Exploring" : "Explore (Q)", true, [this] { unitCommand('Q'); },
                        u.autoMode == 2 ? "Exploring on its own. Click (or give any order) to take charge again."
                                        : "Explore on its own until there is nothing left to find within reach"});
    acts.push_back({"Skip (Space)", true, [this] { unitCommand(' '); }, "Do nothing this turn"});
    bool loaded = d.naval() && g.cargoCount(u) > 0;
    acts.push_back({disbandArm == uid ? "Confirm?" : "Disband", !loaded, [this, uid] {
        if (disbandArm == uid) { unitCommand('D'); }
        else disbandArm = uid;
    }, loaded ? "Land the units aboard first" : "Delete this unit"});
    int bx = px + 10, by = py + 86, bw = 98, bh = 26;
    for (size_t i = 0; i < acts.size() && i < 12; i++) {
        auto& a = acts[i];
        int w = a.label.size() > 13 ? bw * 2 + 4 : bw;
        if (bx + w > px + pw - 6) { bx = px + 10; by += bh + 4; }
        if (by + bh > H - 2) break;
        button(bx, by, w, bh, a.label, a.en, a.fn, a.tip, C_PANEL2, 12);
        bx += w + 4;
    }
}

std::string GameUI::promoSummary(const Unit& u) const {
    std::string s;
    for (int p = 0; p < PR_COUNT; p++)
        if (hasPromo(u, p)) s += (s.empty() ? "" : "\n") + g_promotions[p].name + ": " + g_promotions[p].desc;
    return s.empty() ? "No promotions yet." : "Promotions:\n" + s;
}

// The chooser that opens above the unit panel when a unit has earned a promotion.
void GameUI::renderPromote() {
    Game& g = *game;
    Unit* up = sel();
    if (promoteFor < 0 || !up || up->id != promoteFor || up->owner != g.player || !g.canPromote(*up)) { promoteFor = -1; return; }
    Unit& u = *up;
    std::vector<int> opts;
    for (int p = 0; p < PR_COUNT; p++) if (g.promotionAllowed(u, p)) opts.push_back(p);
    int rowH = 40, pw = 420, ph = 46 + (int)opts.size() * (rowH + 4) + 6;
    int px = 0, py = H - 178 - ph - 6;
    if (py < TOP + 4) py = TOP + 4;
    panel(px, py, pw, ph, rgb(26, 30, 40));
    Hot area{px, py, pw, ph, nullptr, "", true};
    hots.push_back(area);
    cv->text(px + 14, py + 12, "Promote " + (u.name.empty() ? g_units[u.type].name : u.name), 17, C_GOLD, AL_LEFT, true);
    button(px + pw - 36, py + 8, 26, 26, "X", true, [this] { promoteFor = -1; }, "Decide later");
    int y = py + 42;
    for (int p : opts) {
        const PromotionDef& pd = g_promotions[p];
        int uid = u.id;
        cv->fillRoundRectGrad(px + 10, y, pw - 20, rowH, 6, rgb(48, 56, 72), rgb(34, 40, 52));
        drawPromoBadge(p, px + 30, y + rowH / 2, 12);
        cv->text(px + 50, y + 4, pd.name, 14, C_TEXT, AL_LEFT, true);
        cv->text(px + 50, y + 21, pd.desc, 12, C_DIM);
        hot(px + 10, y, pw - 20, rowH, [this, uid, p] {
            Game& gg = *game;
            if (uid < (int)gg.units.size() && gg.promote(gg.units[uid], p)) { toast = gg.units[uid].name.empty() ? g_units[gg.units[uid].type].name + " promoted: " + g_promotions[p].name : gg.units[uid].name + " promoted"; toastMs = 1800; }
            promoteFor = -1;
        }, "Take this promotion (also restores 25 HP)");
        y += rowH + 4;
    }
}

// "Road to": the player's cities, nearest first (or any place clicked on the map).
void GameUI::renderRoadTo() {
    Game& g = *game;
    Unit* up = sel();
    if (roadFor < 0 || !up || up->id != roadFor || up->owner != g.player || g_units[up->type].cls != UnitClass::Worker) { roadFor = -1; return; }
    Unit& u = *up;
    struct Opt { int id, tiles, turns; };
    std::vector<Opt> opts;
    for (auto& ci : g.cities) {
        if (!ci.alive || ci.owner != g.player || (ci.x == u.x && ci.y == u.y)) continue;
        std::vector<int> path = g.roadPath(g.player, u.x, u.y, ci.x, ci.y);
        if (path.empty() || path.size() > 40) continue;
        int n = 0;
        for (int ti : path) {
            Unit probe = u;
            probe.x = ti % g.W; probe.y = ti / g.W;
            if (g.roadOption(probe) >= 0) n++;
        }
        opts.push_back({ci.id, n, n * (g.workTurns(u, g_roads[g.bestRoad(g.player)].turns) + 1)});
    }
    std::sort(opts.begin(), opts.end(), [&](const Opt& a, const Opt& b) {
        return g.dist(u.x, u.y, g.cities[a.id].x, g.cities[a.id].y) < g.dist(u.x, u.y, g.cities[b.id].x, g.cities[b.id].y); });
    if (opts.size() > 10) opts.resize(10);
    int rowH = 28, pw = 420, ph = 68 + std::max(1, (int)opts.size()) * (rowH + 3) + 6;
    int px = 0, py = std::max(TOP + 4, H - 178 - ph - 6);
    panel(px, py, pw, ph, rgb(26, 30, 40));
    Hot area{px, py, pw, ph, nullptr, "", true};
    hots.push_back(area);
    cv->text(px + 14, py + 12, "Road to...", 17, C_GOLD, AL_LEFT, true);
    cv->text(px + 14, py + 36, "Pick a city here, or click any place on the map", 12, C_DIM);
    button(px + pw - 36, py + 8, 26, 26, "X", true, [this] { roadFor = -1; }, "Never mind");
    int y = py + 58;
    if (opts.empty()) cv->text(px + 14, y + 6, "No other city of yours can be reached by road from here.", 12, C_DIM);
    for (auto& o : opts) {
        const City& ci = g.cities[o.id];
        cv->fillRoundRectGrad(px + 10, y, pw - 20, rowH, 6, rgb(48, 56, 72), rgb(34, 40, 52));
        cv->text(px + 22, y + 6, ci.name, 14, o.tiles ? C_TEXT : C_DIM, AL_LEFT, true);
        cv->text(px + pw - 22, y + 7, o.tiles ? std::to_string(o.tiles) + (o.tiles == 1 ? " tile" : " tiles") + ", about " + std::to_string(o.turns) + " turns" : "already joined", 12, C_DIM, AL_RIGHT);
        int tx = ci.x, ty = ci.y;
        if (o.tiles) hot(px + 10, y, pw - 20, rowH, [this, tx, ty] { orderRoadTo(tx, ty); }, "Build a road to " + ci.name);
        y += rowH + 3;
    }
}

void GameUI::orderRoadTo(int tx, int ty) {
    Game& g = *game;
    Unit* up = sel();
    roadFor = -1;
    if (!up || up->owner != g.player) return;
    Unit& u = *up;
    std::vector<int> path = g.roadPath(g.player, u.x, u.y, tx, ty);
    if (path.empty()) { toast = "There is no way to build a road there"; toastMs = 2200; return; }
    u.routeX = tx; u.routeY = ty;
    u.autoMode = 4;
    u.order = ORD_NONE;
    g.autoUnits(g.player);
    g.updateVisibility(g.player);
    afterUnitAction();
}

// A small emblem for each promotion: chevrons for attack, a shield for defence, and so on.
void GameUI::drawPromoBadge(int p, int cx, int cy, int r) {
    cv->fillCircle(cx, cy, r, rgb(20, 22, 28));
    cv->fillCircleGrad(cx, cy, r - 1, rgb(230, 200, 110), 255, rgb(140, 100, 40), 255, cx - r / 2, cy - r / 2);
    Color ink = rgb(40, 30, 16);
    int s = std::max(3, r * 2 / 3);
    switch (p) {
        case PR_SHOCK1: case PR_SHOCK2: {
            int n = p == PR_SHOCK1 ? 1 : 2;
            for (int k = 0; k < n; k++) {
                int oy = cy - (n - 1) * s / 3 + k * s * 2 / 3;
                cv->line(cx - s, oy + s / 3, cx, oy - s / 3, ink, 2);
                cv->line(cx, oy - s / 3, cx + s, oy + s / 3, ink, 2);
            }
            break;
        }
        case PR_GUARD1: case PR_GUARD2: {
            int sh[10] = {cx - s, cy - s, cx + s, cy - s, cx + s, cy, cx, cy + s, cx - s, cy};
            cv->fillPoly(sh, 5, ink);
            if (p == PR_GUARD2) cv->line(cx, cy - s + 2, cx, cy + s - 2, rgb(230, 200, 110), 2);
            break;
        }
        case PR_WOODSMAN: {
            int tr[6] = {cx, cy - s, cx + s, cy + s / 2, cx - s, cy + s / 2};
            cv->fillPoly(tr, 3, ink);
            cv->fillRect(cx - 1, cy + s / 2, 3, s / 2, ink);
            break;
        }
        case PR_HIGHLANDER: {
            int m[8] = {cx - s, cy + s / 2, cx - s / 3, cy - s / 2, cx + s / 3, cy + s / 4, cx + s, cy + s / 2};
            cv->fillPoly(m, 4, ink);
            break;
        }
        case PR_RAIDER: {
            cv->fillRect(cx - s, cy - s / 3, s * 2, s, ink);
            for (int k = -1; k <= 1; k++) cv->fillRect(cx + k * s * 2 / 3 - s / 5, cy - s * 2 / 3, s * 2 / 5, s / 3 + 1, ink);
            break;
        }
        case PR_MEDIC:
            cv->fillRect(cx - s / 4, cy - s, s / 2 + 1, s * 2, rgb(190, 40, 40));
            cv->fillRect(cx - s, cy - s / 4, s * 2, s / 2 + 1, rgb(190, 40, 40));
            break;
        case PR_SWIFT:
            for (int k = 0; k < 2; k++) {
                int ox = cx - s / 2 + k * s * 2 / 3;
                cv->line(ox - s / 3, cy - s * 2 / 3, ox + s / 3, cy, ink, 2);
                cv->line(ox + s / 3, cy, ox - s / 3, cy + s * 2 / 3, ink, 2);
            }
            break;
        case PR_SIGHT:
            cv->fillEllipseA(cx, cy, s, s / 2 + 1, ink, 255);
            cv->fillCircle(cx, cy, std::max(1, s / 3), rgb(230, 200, 110));
            break;
        case PR_SEALEGS: {
            cv->line(cx, cy - s, cx, cy + s / 2, ink, 2);
            cv->line(cx - s * 2 / 3, cy - s / 3, cx + s * 2 / 3, cy - s / 3, ink, 2);
            cv->line(cx - s, cy, cx - s / 2, cy + s * 2 / 3, ink, 2);
            cv->line(cx - s / 2, cy + s * 2 / 3, cx + s / 2, cy + s * 2 / 3, ink, 2);
            cv->line(cx + s / 2, cy + s * 2 / 3, cx + s, cy, ink, 2);
            break;
        }
    }
}

void GameUI::renderMinimap() {
    Game& g = *game;
    const Civ& me = g.civs[g.player];
    int maxW = 240, maxH = 150;
    double sc = std::min((double)maxW / (g.W + 0.5), (double)maxH / g.H);
    mmW = (int)(sc * (g.W + 0.5));
    mmH = (int)(sc * g.H);
    mmX = W - mmW - 10;
    mmY = H - mmH - 10;
    mmScale = sc;
    cv->fillRoundRectGrad(mmX - 6, mmY - 3, mmW + 12, mmH + 12, 8, rgb(0, 0, 0), rgb(0, 0, 0), 90);
    cv->fillRoundRectGrad(mmX - 6, mmY - 6, mmW + 12, mmH + 12, 8, rgb(150, 124, 76), rgb(70, 54, 32));  // bronze frame
    cv->fillRect(mmX - 2, mmY - 2, mmW + 4, mmH + 4, rgb(10, 12, 16));
    int pw = std::max(1, (int)std::ceil(sc)), ph = std::max(1, (int)std::ceil(sc));
    // each row is drawn as runs of one colour, so big maps stay cheap to draw every frame
    for (int y = 0; y < g.H; y++) {
        int runStart = -1;
        Color runC{0, 0, 0};
        auto flush = [&](int xEnd) {
            if (runStart < 0) return;
            int x0 = mmX + (int)((runStart + 0.5 * (y & 1)) * sc), x1 = mmX + (int)((xEnd - 1 + 0.5 * (y & 1)) * sc) + pw;
            cv->fillRect(x0, mmY + (int)(y * sc), x1 - x0, ph, runC);
            runStart = -1;
        };
        for (int x = 0; x < g.W; x++) {
            int i = g.idx(x, y);
            if (!me.explored[i]) { flush(x); continue; }
            const Tile& t = g.tiles[i];
            Color c = t.owner >= 0 ? civColor(t.owner) : t.mountain ? rgb(120, 116, 110) : g_terrain[t.terrain].color;
            if (t.owner < 0 && t.fallout) c = blend(c, rgb(150, 168, 40), 0.4f);
            if (!me.visible[i]) c = darken(c, 0.6f);
            if (runStart >= 0 && (c.r != runC.r || c.g != runC.g || c.b != runC.b)) flush(x);
            if (runStart < 0) { runStart = x; runC = c; }
        }
        flush(g.W);
    }
    for (auto& c : g.cities)
        if (c.alive && me.explored[g.idx(c.x, c.y)])
            cv->fillRect(mmX + (int)((c.x + 0.5 * (c.y & 1)) * sc) - 1, mmY + (int)(c.y * sc) - 1, 4, 4, rgb(255, 255, 255));
    // viewport
    const double SQ3 = 1.7320508075688772;
    double vx = camX / (hs * SQ3), vy = camY / (hs * 1.5), vw = W / (hs * SQ3), vh = H / (hs * 1.5);
    cv->clip(mmX - 2, mmY - 2, mmW + 4, mmH + 4);
    for (int side = 0; side < 2; side++)  // a view over the map's edge shows on both sides
        cv->rect(mmX + (int)((vx - side * g.W) * sc), mmY + (int)(vy * sc), (int)(vw * sc), (int)(vh * sc), rgb(255, 255, 255));
    cv->unclip();
    hot(mmX, mmY, mmW, mmH, [this] {
        int tx = (int)((mouseX - mmX) / mmScale), ty = (int)((mouseY - mmY) / mmScale);
        centerOn(std::clamp(tx, 0, game->W - 1), std::clamp(ty, 0, game->H - 1));
    }, "");
}

std::string GameUI::endTurnPrompt(int& action) const {
    Game& g = *game;
    const Civ& me = g.civs[g.player];
    action = 0;
    if (g.gameOver && g.winner >= 0) { /* continue playing */ }
    if (me.research < 0) {
        for (size_t t = 0; t < g_techs.size(); t++)
            if (g.canResearch(g.player, (int)t)) { action = 1; return "Choose Research"; }
    }
    if (me.evoGoal < 0)
        for (int t = 0; t < TR_COUNT; t++)
            if (g.canEvolve(g.player, t)) { action = 5; return "Choose Evolution"; }
    for (size_t p = 0; p < g_policies.size(); p++)
        if (g.canAdopt(g.player, (int)p)) { action = 2; return "Choose Tradition"; }
    for (auto& c : g.cities)
        if (c.alive && c.owner == g.player && c.buildKind == BK_NONE) { action = 3; return "Choose Production"; }
    if (nextUnitNeedingOrders(-1) >= 0) { action = 4; return "Unit Needs Orders"; }
    if (cityReadyToStrike() >= 0) { action = 6; return "City Can Strike"; }
    return "Next Turn";
}

void GameUI::endTurnButton() {
    int action;
    endTurnPrompt(action);
    Game& g = *game;
    switch (action) {
        case 1: overlay = OV_TECH; break;
        case 2: overlay = OV_POLICY; break;
        case 5: overlay = OV_EVO; break;
        case 3:
            for (auto& c : g.cities)
                if (c.alive && c.owner == g.player && c.buildKind == BK_NONE) { openCity(c.id); break; }
            break;
        case 4: selectUnit(nextUnitNeedingOrders(selUnit), true); break;
        case 6: beginStrike(cityReadyToStrike()); break;
        default: endTurnNow(); break;
    }
}

void GameUI::renderEndTurn() {
    int action;
    std::string label = endTurnPrompt(action);
    int bw = mmW + 8, bh = 54;
    int x = mmX - 4, y = mmY - 4 - bh - 8;
    Color c = action == 0 ? rgb(52, 112, 64) : rgb(132, 96, 36);
    markRect("endturn", x, y, bw, bh);
    button(x, y, bw, bh, label, true, [this] { endTurnButton(); },
           action == 0 ? "End your turn (Enter)" : "Click to resolve. Press Enter to end the turn anyway.", c, 18);
}

// ============================================================ city screen
void GameUI::openCity(int id) {
    selCity = id;
    overlay = OV_CITY;
    listScroll = 0;
    selUnit = -1;
    const City& c = game->cities[id];
    // place the city to the right of the panel
    centerOn(c.x, c.y);
    camX -= 210;
}

void GameUI::renderCity() {
    Game& g = *game;
    if (selCity < 0 || !g.cities[selCity].alive || g.cities[selCity].owner != g.player) { overlay = OV_NONE; return; }
    City& c = g.cities[selCity];
    g.computeCity(c);
    int pw = 440, px = 0, py = TOP, ph = H - TOP;
    panel(px, py, pw, ph, rgb(22, 27, 35));
    int wash[8] = {px + 1, py + 1, px + pw - 1, py + 1, px + pw - 1, py + 90, px + 1, py + 90};
    cv->fillPolyGrad(wash, 4, civColor(c.owner), 120, civColor(c.owner), 0, px, py, px, py + 90);
    cv->text(px + 16, py + 14, (c.capital ? "* " : "") + c.name, 26, C_TEXT, AL_LEFT, true);
    cv->text(px + 16, py + 46, "Population " + std::to_string(c.pop) + (c.capital ? "  -  Capital" : "") + "    Defence " +
             std::to_string(g.cityStrength(c) / 10) + "    HP " + std::to_string(c.hp) + "/" + std::to_string(g.cityMaxHP(c)) +
             (g.wallMax(c) > 0 ? "    Walls " + std::to_string(c.walls) + "/" + std::to_string(g.wallMax(c)) : std::string()), 13, C_DIM);
    button(pw - 40, py + 12, 28, 28, "X", true, [this] { overlay = OV_NONE; }, "Close (Esc)");
    // prev/next city
    std::vector<int> mine;
    for (auto& o : g.cities) if (o.alive && o.owner == g.player) mine.push_back(o.id);
    if (mine.size() > 1) {
        int pos = 0;
        for (size_t i = 0; i < mine.size(); i++) if (mine[i] == c.id) pos = (int)i;
        int prev = mine[(pos + mine.size() - 1) % mine.size()], next = mine[(pos + 1) % mine.size()];
        button(pw - 106, py + 12, 28, 28, "<", true, [this, prev] { openCity(prev); }, "Previous city");
        button(pw - 74, py + 12, 28, 28, ">", true, [this, next] { openCity(next); }, "Next city");
    }
    int y = py + 70;
    struct YI { const char* n; int v; Color c; };
    YI ys[] = {{"Food", c.yields.food, C_FOOD}, {"Production", c.yields.prod, C_PROD}, {"Science", c.yields.sci, C_SCI},
               {"Culture", c.yields.cult, C_CULT}, {"Gold", c.yields.gold, C_GOLD}, {"Faith", c.yields.faith, rgb(250, 232, 180)}};
    int x = px + 16;
    for (auto& yi : ys) {
        if (std::string(yi.n) == "Gold" && !g.hasGold(g.player)) continue;
        cv->text(x, y, std::to_string(yi.v), 20, yi.c, AL_LEFT, true);
        cv->text(x, y + 22, yi.n, 11, C_DIM);
        if (std::string(yi.n) == "Science" && g.civs[g.player].zealPenalty > 0) {
            cv->text(x + cv->textWidth(std::to_string(yi.v), 20, true) + 3, y + 6, "-" + std::to_string(g.civs[g.player].zealPenalty) + "%", 11, rgb(240, 150, 90), AL_LEFT, true);
            hot(x - 2, y - 2, 68, 38, nullptr, zealTip(g.player));
        }
        x += 70;
    }
    y += 46;
    int need = g.growthThreshold(c.pop);
    int tg = g.turnsToGrow(c);
    cv->text(px + 16, y, "Growth: " + std::to_string(c.food) + "/" + std::to_string(need) + " food (" + fmtPct(c.foodSurplus) + "/turn)" +
             (tg > 0 ? " - grows in " + std::to_string(tg) + " turns" : c.foodSurplus < 0 ? " - STARVING" : g.moodOf(c) <= MOOD_UNHAPPY ? " - not growing (unhappy)" : c.happy <= c.unhappy ? " - not growing: no happiness to spare" : " - stagnant"),
             13, C_FOOD);
    bar(px + 16, y + 18, pw - 32, 6, (double)c.food / need, C_FOOD);
    y += 32;
    {  // the citizens' mood
        int m = g.moodOf(c);
        std::string ms = std::string("Mood: ") + Game::moodName(m) + "  (" + std::to_string(c.happy) + " happy, " + std::to_string(c.unhappy) + " unhappy)";
        if (m == MOOD_CELEBRATING) ms += "  +10% Food and Gold";
        if (m == MOOD_UNHAPPY) ms += "  - not growing";
        if (m == MOOD_UNREST) ms += "  - no growth, -25% output";
        int mw = cv->textWidth(ms, 13, true);
        drawMoodFace(px + 24, y + 3, 8, m);
        cv->text(px + 38, y - 4, ms, 13, moodColor(m), AL_LEFT, true);
        hot(px + 12, y - 6, mw + 34, 18, nullptr, moodTip(c));
        y += 18;
    }
    if (c.rule != RULE_FREE) {  // the aftermath of conquest
        int left = std::max(0, c.ruleUntil - g.turn);
        std::string rs = c.rule == RULE_OCCUPIED ? "Occupied: -30% Prod, +1 unhappy" :
                         c.rule == RULE_ENSLAVED ? "Enslaved: +20% Prod, -25% Sci/Cult, +" + std::to_string(3 + c.pop / 5) + " unhappy" :
                                                   "Its people were massacred";
        rs += " (" + std::to_string(left) + "t)";
        std::string tip = c.rule == RULE_ENSLAVED ? "While its slaves are unhappy they may rise up and go back to their old masters (or turn on the city). "
                                                    "Military units in or next to the city make an uprising much less likely: with three, about a quarter as likely as with one."
                                                    " Enslaved: +20% Production, -25% Science and Culture."
                        : c.rule == RULE_OCCUPIED ? "Its people resent your rule for now, and work sullenly. In time they will accept it."
                                                  : "Few are left to resist you. The world remembers what was done here.";
        cv->text(px + 38, y - 4, rs, 13, c.rule == RULE_ENSLAVED ? rgb(240, 130, 100) : rgb(220, 180, 120), AL_LEFT, true);
        hot(px + 12, y - 6, cv->textWidth(rs, 13, true) + 34, 18, nullptr, tip);
        y += 18;
    }
    {  // its faith
        std::string rs;
        std::string tip = "Religions spread on their own from city to city (within 10 tiles, stronger from holy cities and those with Temples and "
                          "Cathedrals) and along trade routes; Missionaries win many followers at once.";
        if (c.religion >= 0) {
            const Religion& rel = g.religions[c.religion];
            rs = "Follows " + rel.name + (rel.holyCity == c.id ? " (its holy city)" : "");
            tip = rel.name + ". Beliefs:\n";
            for (int b : rel.beliefs) tip += std::string("  ") + g_beliefs[b].name + ": " + g_beliefs[b].desc + "\n";
        } else if (!g.religions.empty()) rs = "Follows no religion yet";
        if (!rs.empty()) {
            std::string pr;
            for (size_t r = 0; r < g.religions.size() && r < c.pressure.size(); r++)
                if (c.pressure[r] > 0) pr += (pr.empty() ? "\nPressure: " : ", ") + g.religions[r].name + " " + std::to_string(c.pressure[r]);
            if (c.religion >= 0) drawReligionSymbol(c.religion, px + 24, y + 3, 8);
            cv->text(px + 38, y - 4, rs, 13, rgb(250, 232, 180), AL_LEFT, true);
            hot(px + 12, y - 6, cv->textWidth(rs, 13, true) + 34, 18, nullptr, tip + pr);
            y += 18;
        }
    }
    if (c.droughtTurns > 0) {
        cv->text(px + 16, y - 4, "DROUGHT: -33% Food for " + std::to_string(c.droughtTurns) + " more turns", 13, rgb(240, 160, 80), AL_LEFT, true);
        y += 16;
    }
    {
        Yields ty = g.cityTradeYields(c);
        int n = 0;
        for (auto& r : g.routes) if ((r.from == c.id && r.owner == c.owner) || (r.to == c.id && r.owner != c.owner)) n++;
        if (n > 0) {
            cv->text(px + 16, y - 4, "Trade: " + std::to_string(n) + (n == 1 ? " route" :  " routes") + " bring " + tradeYieldStr(ty) + " a turn", 13, rgb(240, 200, 110), AL_LEFT, true);
            y += 16;
        }
    }
    {  // resources inside the city's land, worked ones bright
        std::vector<std::pair<int, int>> rs;  // resource, tile index
        for (int ty = 0; ty < g.H; ty++)
            for (int tx = 0; tx < g.W; tx++) {
                const Tile& t = g.at(tx, ty);
                if (t.city == c.id && t.res != R_NONE && g.resourceVisible(g.player, tx, ty)) rs.push_back({t.res, g.idx(tx, ty)});
            }
        if (!rs.empty()) {
            std::stable_sort(rs.begin(), rs.end(), [](auto& a, auto& b) { return g_resources[a.first].kind < g_resources[b.first].kind; });
            cv->text(px + 16, y - 2, "Resources:", 13, C_DIM);
            int rx = px + 98;
            for (auto& [res, ti] : rs) {
                if (rx > pw - 20) break;
                bool worked = std::find(c.worked.begin(), c.worked.end(), ti) != c.worked.end();
                drawResourceIcon(res, rx, y + 6, 9);
                if (!worked) cv->fillCircleA(rx, y + 6, 10, rgb(22, 27, 35), 120);
                const ResourceDef& rd = g_resources[res];
                static const char* KIND[] = {"Bonus resource", "Strategic resource", "Luxury resource", "Crop"};
                bool idle = !g.resourceTapped(ti % g.W, ti / g.W);
                if (idle) drawIdleMark(rx + 6, y, 4);
                hot(rx - 9, y - 3, 19, 19, nullptr, rd.name + " (" + KIND[rd.kind] + ")" + (idle ? " - not in use: send a Gatherer to improve it" : worked ? " - worked by this city" : " - not worked at the moment") +
                    ". " + rd.hint);
                rx += 23;
            }
            y += 20;
        }
    }
    // current production
    cv->fillRect(px + 10, y, pw - 20, 64, rgb(32, 38, 50));
    if (c.buildKind != BK_NONE) {
        std::string nm = g.buildName(c.buildKind, c.buildId);
        int cost = g.cityBuildCost(c, c.buildKind, c.buildId);
        cv->text(px + 20, y + 6, "Producing: " + nm, 15, C_TEXT, AL_LEFT, true);
        if (c.buildKind == BK_PROJECT && isConversion(c.buildId)) {
            int q = std::max(0, c.yields.prod) / 5;
            std::string what = c.buildId == PRJ_PROSPERITY ? (g.hasGold(g.player) ? " gold" : g.hasCache(g.player) ? " food for the stores" : " food for the larder, up to " + std::to_string(g.storesCap(g.player)))
                             : c.buildId == PRJ_SCHOLARSHIP ? " Science" : c.buildId == PRJ_FESTIVITIES ? " Culture" : " Faith";
            cv->text(px + 20, y + 26, "+" + std::to_string(q) + what + " a turn (a fifth of the city's production)", 13, C_DIM);
        } else if (c.buildKind == BK_PROJECT) {  // repairs land every turn: show the walls themselves
            int wm = std::max(1, g.wallMax(c)), per = g.repairPerTurn(c, c.yields.prod);
            bool paused = g.repairWait(c) > 0;
            cv->text(px + 20, y + 26, "Walls " + std::to_string(c.walls) + "/" + std::to_string(wm) + "  -  " +
                         (paused ? "paused: under attack" : "+" + std::to_string(std::max(1, per)) + " a turn, whole in " + std::to_string(g.turnsToBuild(c)) + " turns"),
                     13, paused ? rgb(220, 130, 100) : C_DIM);
            bar(px + 20, y + 46, pw - 160, 8, (double)c.walls / wm, rgb(170, 170, 160));
        } else {
            cv->text(px + 20, y + 26, std::to_string(std::min(c.prod, cost)) + "/" + std::to_string(cost) + "  -  " + std::to_string(g.turnsToBuild(c)) + " turns", 13, C_DIM);
            bar(px + 20, y + 46, pw - 160, 8, (double)c.prod / cost, C_PROD);
        }
        int bc = g.buyCost(c), fc = g.faithBuyCost(c);
        bool zealHint = fc <= 0 && c.buildKind == BK_UNIT && g.civs[g.player].faithTotal > 0 && g_units[c.buildId].cls != UnitClass::Nuke &&
                        g.civs[g.player].zeal < ZEAL_UNITS;
        bool both = g.hasGold(g.player) && bc > 0 && (fc > 0 || zealHint);
        if (g.hasGold(g.player) && bc > 0) {
            bool afford = g.civs[g.player].gold >= bc;
            button(pw - 126, both ? y + 4 : y + 14, 106, both ? 27 : 36, "Buy " + std::to_string(bc) + "g", afford, [this] { City& cc = game->cities[selCity]; game->buy(cc); },
                   "Complete this item at the end of the turn for gold.", rgb(110, 90, 30), 13);
        }
        if (fc > 0) {
            bool afford = g.civs[g.player].faith >= fc;
            button(pw - 126, both ? y + 34 : y + 14, 106, both ? 27 : 36, std::to_string(fc) + " Faith", afford,
                   [this] { City& cc = game->cities[selCity]; game->buyWithFaith(cc); },
                   c.buildKind == BK_UNIT ? "Complete this unit at the end of the turn with Faith: your zeal (" + std::to_string(g.civs[g.player].zeal) +
                                                ") raises soldiers of the faith. The more zealous, the cheaper."
                                          : "Complete this building at the end of the turn with Faith: the devout give their labour.",
                   rgb(110, 100, 60), 12);
        } else if (zealHint) {
            button(pw - 126, both ? y + 34 : y + 14, 106, both ? 27 : 36, "Faith: zeal " + std::to_string(ZEAL_UNITS), false, nullptr,
                   "Faith buys units only for a zealous people: zeal " + std::to_string(ZEAL_UNITS) + " or more (yours is " + std::to_string(g.civs[g.player].zeal) +
                       "). Zeal also costs Science - see Religion (H).",
                   rgb(80, 76, 60), 11);
        }
    } else {
        cv->text(px + 20, y + 10, "Choose something to produce", 16, rgb(255, 190, 110), AL_LEFT, true);
        cv->text(px + 20, y + 34, std::to_string(c.prod) + " production stored", 13, C_DIM);
    }
    y += 72;
    if (!c.queue.empty()) {  // what comes next: click one to take it out of the queue
        cv->text(px + 20, y + 4, "Then:", 13, C_DIM, AL_LEFT, true);
        int qx = px + 64;
        for (size_t q = 0; q + 1 < c.queue.size(); q += 2) {
            std::string nm = g.buildName(c.queue[q], c.queue[q + 1]);
            if (nm.size() > 16) nm = nm.substr(0, 15) + ".";
            int bw = cv->textWidth(nm, 12, true) + 30;
            if (qx + bw > pw - 16) { cv->text(qx, y + 4, "...", 13, C_DIM); break; }
            size_t at = q;
            button(qx, y, bw, 24, std::to_string(q / 2 + 1) + ". " + nm, true, [this, at] {
                City& cc = game->cities[selCity];
                if (at + 1 < cc.queue.size()) cc.queue.erase(cc.queue.begin() + at, cc.queue.begin() + at + 2);
            }, "Remove from the queue", rgb(50, 58, 74), 12);
            qx += bw + 4;
        }
        y += 30;
    }
    // production list
    struct Row { int kind, id; std::string name, info, tip; };
    std::vector<Row> rows;
    if (c.walls < g.wallMax(c)) {
        std::string tip = std::string("Repair Walls: ") + Game::projectDesc(PRJ_REPAIR_WALLS);
        int wait = g.repairWait(c);
        if (wait > 0 && !g.canBuild(c, BK_PROJECT, PRJ_REPAIR_WALLS))
            tip += " Under attack: can be started in " + std::to_string(wait) + (wait == 1 ? " turn" : " turns") + " if the city is not hit again.";
        rows.push_back({BK_PROJECT, PRJ_REPAIR_WALLS, "Repair Walls (" + std::to_string(c.walls) + "/" + std::to_string(g.wallMax(c)) + ")", "", tip});
    }
    int cheap[2] = {-1, -1};  // the easiest place for a canal, and for a lock
    for (int d : g.canalSites(c)) {
        int& best = cheap[g.tiles[d].hills ? 1 : 0];
        if (best < 0 || g.canalCost(d) < g.canalCost(best)) best = d;
    }
    if (cheap[0] >= 0)
        rows.push_back({BK_CANAL, cheap[0], "Build Canal...", "", "Build Canal: choose a tile within 3 of the city to dig. Every kind of ship can sail through a canal, warships and "
                        "transports too. It joins the sea, lakes, rivers, other canals and cities beside it, and makes an inland city a port. One tile at a time: +1 production and +1 gold on each. "
                        "Hills need a lock (Steam Power)."});
    if (cheap[1] >= 0)
        rows.push_back({BK_CANAL, cheap[1], "Build Lock...", "", "Build Lock: gates and chambers that lift ships over hills, where an ordinary canal cannot go. Choose a hill tile within 3 of the city, "
                        "beside water, a river, a city or another canal. It joins up with canals like any other stretch, and gives +1 production and +1 gold."});
    std::vector<size_t> groupEnds{rows.size()};
    for (int u : g.availableUnits(g.player)) {
        if (!g.canBuild(c, BK_UNIT, u) && g_units[u].cls != UnitClass::Settler) continue;
        const UnitDef& d = g_units[u];
        std::string tip = d.name + ": " + d.desc;
        if (d.military()) tip += " Strength " + std::to_string(d.str) + (d.ranged() ? ", ranged " + std::to_string(d.rstr) : "") + ", moves " + std::to_string(d.moves) + ".";
        if (d.primate >= 0) tip += " (Unique unit)";
        if (!d.needs.empty()) tip += " Uses " + needsText(d.needs) + ".";
        rows.push_back({BK_UNIT, u, d.name, "", tip});
    }
    groupEnds.push_back(rows.size());
    for (size_t u = 0; u < g_units.size(); u++) {  // known but missing strategic resources
        const UnitDef& d = g_units[u];
        if (!g.unitBelongsTo(g.player, (int)u) || !g.hasTech(g.player, d.techId) || g.hasNeeds(g.player, d.needs)) continue;
        rows.push_back({BK_UNIT, (int)u, d.name, "", d.name + ": " + d.desc + " Strength " + std::to_string(d.str) + ". Requires " + needsText(d.needs) +
                       ": improve a source of it inside your borders."});
    }
    groupEnds.push_back(rows.size());
    for (size_t b = 0; b < g_buildings.size(); b++) {
        const BuildingDef& bd = g_buildings[b];
        if (bd.needs.empty() || c.has[b] || !g.hasTech(g.player, bd.techId) || g.hasNeeds(g.player, bd.needs)) continue;
        rows.push_back({BK_BUILDING, (int)b, bd.name, "", bd.name + ": requires " + needsText(bd.needs) + ": improve a source of it inside your borders."});
    }
    groupEnds.push_back(rows.size());
    for (int b : g.availableBuildings(c)) {
        const BuildingDef& bd = g_buildings[b];
        std::string eff;
        auto add = [&](int v, const char* n, bool pct) { if (v) eff += (eff.empty() ? "" : ", ") + fmtPct(v) + (pct ? "% " : " ") + n; };
        add(bd.flat.food, "Food", false); add(bd.flat.prod, "Production", false); add(bd.flat.sci, "Science", false);
        add(bd.flat.cult, "Culture", false); add(bd.flat.gold, "Gold", false);
        add(bd.pct.food, "Food", true); add(bd.pct.prod, "Production", true); add(bd.pct.sci, "Science", true);
        add(bd.pct.cult, "Culture", true); add(bd.pct.gold, "Gold", true);
        if (bd.defense) eff += (eff.empty() ? "" : ", ") + std::string("+") + std::to_string(bd.defense) + " Defence";
        if (bd.happy) eff += (eff.empty() ? "" : ", ") + std::string("+") + std::to_string(bd.happy) + " Happiness";
        if (!bd.desc.empty()) eff += (eff.empty() ? "" : ". ") + bd.desc;
        if (!bd.needs.empty()) eff += ". Uses " + needsText(bd.needs);
        if (int up = g.buildingUpkeep(b); up > 0) eff += std::string(eff.empty() ? "" : ". ") + "Upkeep " + std::to_string(up) + " gold a turn" + (g.hasGold(g.player) ? "" : " once you have money");
        rows.push_back({BK_BUILDING, b, bd.name + (bd.wonder ? " (Wonder)" : ""), "", bd.name + ": " + eff});
    }
    groupEnds.push_back(rows.size());
    for (size_t b = 0; b < g_buildings.size(); b++) {  // the next step of a line whose step before is not built yet
        const BuildingDef& bd = g_buildings[b];
        if (bd.prev < 0 || c.has[b] || c.has[bd.prev] || !g.hasTech(g.player, bd.techId) || !g.canQueue(c, BK_BUILDING, bd.prev)) continue;
        if (!g.hasNeeds(g.player, bd.needs) || (c.buildKind == BK_BUILDING && c.buildId == (int)b)) continue;
        rows.push_back({BK_BUILDING, (int)b, bd.name, "", bd.name + ": requires " + g_buildings[bd.prev].name + " in this city first."});
    }
    // cheapest first within each group, so entries appended to the data tables (saves need them appended) still list in a sensible place
    groupEnds.push_back(rows.size());
    for (size_t k = 0; k + 1 < groupEnds.size(); k++)
        std::stable_sort(rows.begin() + groupEnds[k], rows.begin() + groupEnds[k + 1], [&](const Row& x, const Row& y2) {
            return g.cityBuildCost(c, x.kind, x.id) < g.cityBuildCost(c, y2.kind, y2.id); });
    {   // always there, at the end: work for the treasury, learning, culture or faith
        int q = std::max(0, c.yields.prod) / 5;
        for (int id = PRJ_PROSPERITY; id < PRJ_COUNT; id++) {
            if (!g.canBuild(c, BK_PROJECT, id)) continue;
            const char* what = id == PRJ_PROSPERITY ? (g.hasGold(g.player) ? " gold)" : " food)") : id == PRJ_SCHOLARSHIP ? " science)" : id == PRJ_FESTIVITIES ? " culture)" : " faith)";
            rows.push_back({BK_PROJECT, id, std::string(Game::projectName(id)) + " (+" + std::to_string(q) + what, "", std::string(Game::projectName(id)) + ": " + Game::projectDesc(id)});
        }
    }
    int listTop = y, listH = ph - (y - py) - 110;
    cv->text(px + 16, y - 2, "Projects, units, buildings and wonders", 12, C_DIM);
    listTop += 16;
    listH -= 16;
    int rh = 30;
    int maxScroll = std::max(0, (int)rows.size() * rh - listH);
    listScroll = std::clamp(listScroll, 0, maxScroll);
    cv->clip(px, listTop, pw, listH);
    Hot area{px, listTop, pw, listH, nullptr, "", true};
    hots.push_back(area);
    for (size_t i = 0; i < rows.size(); i++) {
        int ry = listTop + (int)i * rh - listScroll;
        if (ry + rh < listTop || ry > listTop + listH) continue;
        const Row& r = rows[i];
        bool dig = r.kind == BK_CANAL;
        bool cur = c.buildKind == r.kind && (dig ? g.tiles[c.buildId].hills == g.tiles[r.id].hills : c.buildId == r.id);
        bool ok = dig || g.canBuild(c, r.kind, r.id);
        bool hv = over(px + 10, ry, pw - 20, rh - 2) && mouseY >= listTop && mouseY < listTop + listH;
        Color bg = cur ? rgb(80, 66, 30) : hv ? rgb(48, 58, 76) : (i % 2 ? rgb(30, 36, 46) : rgb(34, 40, 52));
        cv->fillRect(px + 10, ry, pw - 20, rh - 2, bg);
        Color kc = dig ? rgb(90, 170, 230) : r.kind == BK_PROJECT ? rgb(170, 160, 140) : r.kind == BK_UNIT ? rgb(200, 120, 90) : g_buildings[r.id].wonder ? C_GOLD : rgb(120, 170, 220);
        cv->fillRect(px + 10, ry, 4, rh - 2, kc);
        int cost = g.cityBuildCost(c, r.kind, r.id);
        int turns = r.kind == BK_PROJECT && isConversion(r.id) ? 0 : r.kind == BK_PROJECT ? g.repairWait(c) + (g.wallMax(c) - c.walls + std::max(1, g.repairPerTurn(c, c.yields.prod)) - 1) / std::max(1, g.repairPerTurn(c, c.yields.prod))
                                         : std::max(1, (cost - c.prod + std::max(1, c.yields.prod) - 1) / std::max(1, c.yields.prod));
        cv->text(px + 22, ry + 7, r.name, 13, ok ? C_TEXT : C_DIM, AL_LEFT, true);
        bool needLocked = !dig && r.kind != BK_PROJECT && (r.kind == BK_UNIT ? !g.hasNeeds(g.player, g_units[r.id].needs) : !g.hasNeeds(g.player, g_buildings[r.id].needs));
        bool stepLocked = !needLocked && r.kind == BK_BUILDING && !ok && g_buildings[r.id].prev >= 0 && !c.has[g_buildings[r.id].prev];
        bool canAdd = ok || (stepLocked && g.canQueue(c, r.kind, r.id));
        if (stepLocked) cv->text(px + 30 + cv->textWidth(r.name, 13, true), ry + 8, "after " + g_buildings[g_buildings[r.id].prev].name, 11, rgb(220, 130, 100));
        if (needLocked) cv->text(px + 30 + cv->textWidth(r.name, 13, true), ry + 8, "needs " + needsText(r.kind == BK_UNIT ? g_units[r.id].needs : g_buildings[r.id].needs), 11, rgb(220, 130, 100));
        if (r.kind == BK_PROJECT && isConversion(r.id)) cv->text(pw - 20, ry + 7, "every turn", 13, C_DIM, AL_RIGHT);
        else cv->text(pw - 20, ry + 7, (dig ? "from " : "") + std::to_string(cost) + "  (" + std::to_string(turns) + "t)", 13, C_DIM, AL_RIGHT);
        int queued = 0;  // its place in the queue, if it is there
        for (size_t q = 0; q + 1 < c.queue.size(); q += 2) if (c.queue[q] == r.kind && c.queue[q + 1] == r.id) { queued = (int)q / 2 + 1; break; }
        if (queued) cv->text(pw - 138, ry + 8, "#" + std::to_string(queued), 12, C_GOLD, AL_RIGHT, true);
        if (ry >= listTop && ry + rh <= listTop + listH + 2) {
            int kind = r.kind, id = r.id;
            hot(px + 10, ry, pw - 20, rh - 2, canAdd ? std::function<void()>([this, kind, id] {
                City& cc = game->cities[selCity];
                if (kind == BK_CANAL) { openCanal(selCity, shiftHeld); return; }
                if (shiftHeld || !game->canBuild(cc, kind, id)) game->enqueue(cc, kind, id);
                else game->setProduction(cc, kind, id);
            }) : std::function<void()>(), r.tip + (ok || r.kind == BK_PROJECT || r.tip.find("Requires") != std::string::npos || r.tip.find("requires") != std::string::npos ? "" : " (city must be size 2)") +
                                                (dig ? "\nClick to choose the tile; + to dig it after what the city is making now." : ok ? "\nClick to build now; Shift+click (or +) to add to the queue." : canAdd ? "\nClick to add it to the queue." : ""));
            if (canAdd && c.buildKind != BK_NONE && (!cur || dig) && r.kind != BK_PROJECT)
                button(pw - 128 - (dig ? 26 : 0), ry + 3, 24, rh - 8, "+", true, [this, kind, id] { if (kind == BK_CANAL) { openCanal(selCity, true); return; } City& cc = game->cities[selCity]; game->enqueue(cc, kind, id); },
                       "Add to the queue: built after what this city is making now", rgb(46, 66, 56), 13);
        }
    }
    cv->unclip();
    // buildings owned
    int by = py + ph - 100;
    cv->line(px + 10, by - 6, pw - 10, by - 6, C_BORDER);
    cv->text(px + 16, by, "Buildings:", 13, C_DIM, AL_LEFT, true);
    std::string built;
    for (size_t b = 0; b < g_buildings.size(); b++) if (c.has[b]) built += (built.empty() ? "" : ", ") + g_buildings[b].name;
    textBlock(px + 16, by + 18, pw - 32, built.empty() ? "None yet" : built, 12, C_TEXT, 3);
}

// ============================================================ tech tree
void GameUI::renderTech() {
    Game& g = *game;
    const Civ& me = g.civs[g.player];
    int top = TOP, h = H - TOP;
    cv->fillRectGrad(0, top, W, h, rgb(22, 27, 36), rgb(10, 12, 17));
    hot(0, top, W, h, nullptr);
    Hot area{0, top, W, h, nullptr, "", true};
    hots.push_back(area);
    const int colW = 232, boxW = 206, boxH = 62, rowH = 78, left = 24;
    int totalW = left + TECH_COLS * colW + 40;
    techScroll = std::clamp(techScroll, 0, std::max(0, totalW - W));
    int ox = left - techScroll, oy = top + 56;
    // eras
    int eraStart[NUM_ERAS + 1];
    for (int e = 0; e <= NUM_ERAS; e++) eraStart[e] = 99;
    for (auto& t : g_techs) eraStart[t.era] = std::min(eraStart[t.era], t.col);
    eraStart[NUM_ERAS] = TECH_COLS;
    for (int e = 0; e < NUM_ERAS; e++) {
        int x0 = ox + eraStart[e] * colW - 8, x1 = ox + eraStart[e + 1] * colW - 14;
        cv->fillRect(x0, top + 8, x1 - x0, 28, e % 2 ? rgb(34, 40, 54) : rgb(40, 34, 50));
        std::string hdr = std::string(ERA_NAMES[e]) + " Era";
        int need = e == 0 ? TR_NEOCORTEX : e == 1 ? TR_SPEECH : e == 2 ? TR_ADV_SPEECH : TR_ABSTRACT;
        if (need >= 0 && e <= 3) hdr += g.hasTrait(g.player, need) ? "" : "  -  requires " + g_traits[need].name;
        cv->text((x0 + x1) / 2, top + 14, hdr, 14, need >= 0 && !g.hasTrait(g.player, need) ? rgb(240, 140, 110) : C_GOLD, AL_CENTER, true);
    }
    auto boxPos = [&](int t, int& bx, int& by) { bx = ox + g_techs[t].col * colW; by = oy + g_techs[t].row * rowH / 2; };
    // goal path
    std::vector<uint8_t> onPath = g.techPath(g.player, me.goal);
    // lines: each technology has its own lane between the columns; those of the one under the mouse stand out
    int hov = -1;
    for (size_t t = 0; t < g_techs.size(); t++) {
        int bx, by;
        boxPos((int)t, bx, by);
        if (over(bx, by, boxW, boxH)) hov = (int)t;
    }
    for (int pass = 0; pass < 2; pass++)
    for (size_t t = 0; t < g_techs.size(); t++) {
        int bx, by;
        boxPos((int)t, bx, by);
        for (int p : g_techs[t].prereqs) {
            int px, py;
            bool lit = hov >= 0 && ((int)t == hov || p == hov);
            if (lit != (pass == 1)) continue;
            boxPos(p, px, py);
            int x1 = px + boxW, y1 = py + boxH / 2, x2 = bx, y2 = by + boxH / 2;
            int mx = x2 - 5 - (g_techs[p].row * 2 % 11) * 2;
            Color lc = lit ? rgb(255, 214, 110) : me.techs[p] ? rgb(96, 140, 98) : rgb(80, 88, 104);
            cv->line(x1, y1, mx, y1, lc, 2);
            cv->line(mx, y1, mx, y2, lc, 2);
            cv->line(mx, y2, x2, y2, lc, 2);
        }
    }
    // boxes
    for (size_t ti = 0; ti < g_techs.size(); ti++) {
        int t = (int)ti;
        const TechDef& td = g_techs[t];
        int bx, by;
        boxPos(t, bx, by);
        if (bx > W || bx + boxW < 0) continue;
        bool known = me.techs[t], cur = me.research == t, avail = g.canResearch(g.player, t);
        Color bg = known ? rgb(36, 74, 46) : cur ? rgb(92, 76, 30) : onPath[t] ? rgb(40, 62, 96) : avail ? rgb(38, 54, 78) : rgb(34, 36, 44);
        if (over(bx, by, boxW, boxH)) bg = lighten(bg, 0.12f);
        cv->fillRoundRectGrad(bx + 2, by + 3, boxW, boxH, 6, rgb(0, 0, 0), rgb(0, 0, 0), 70);
        cv->fillRoundRectGrad(bx, by, boxW, boxH, 6, lighten(bg, 0.1f), darken(bg, 0.78f));
        cv->roundRect(bx, by, boxW, boxH, 6, cur ? C_GOLD : known ? rgb(90, 160, 100) : avail ? rgb(100, 140, 200) : rgb(70, 74, 86), cur ? 2 : 1);
        bool tier = false;
        for (int k = 0; k < RUIN_TIERS; k++) if (g_ruinTierTech[k] == t) tier = true;
        cv->text(bx + 8, by + 5, td.name, 14, known ? rgb(200, 240, 200) : C_TEXT, AL_LEFT, true);
        if (tier) cv->text(bx + boxW - 8, by + 5, "RUINS", 10, rgb(255, 170, 80), AL_RIGHT, true);
        if (t == ID.tCurrency) cv->text(bx + boxW - 8, by + 5, "GOLD", 10, C_GOLD, AL_RIGHT, true);
        std::string info;
        bool traitLocked = td.trait >= 0 && !g.hasTrait(g.player, td.trait);
        int gate = known ? -1 : g.eraGate(g.player, t);
        if (known) info = "Researched";
        else if (traitLocked) info = "Needs " + g_traits[td.trait].name + " (evolution)";
        else if (gate >= 0) info = "First finish the " + std::string(ERA_NAMES[gate]) + " era";
        else {
            int sp = std::max(1, me.sciencePerTurn);
            int left = g.techCost(t) - me.techProgress[t];
            info = std::to_string(g.techCost(t)) + " science  (" + std::to_string((left + sp - 1) / sp) + " turns)";
        }
        cv->text(bx + 8, by + 24, info, 11, !known && (traitLocked || gate >= 0) ? rgb(240, 140, 110) : C_DIM);
        std::string un;
        for (auto& u : g_units)
            if (u.techId == t && u.primate != -2 && (u.primate == -1 ? g.uniqueFor(g.player, unitIndex(u.name)) == unitIndex(u.name) : u.primate == me.primate))
                un += (un.empty() ? "" : ", ") + u.name;
        for (auto& b : g_buildings) if (b.techId == t) un += (un.empty() ? "" : ", ") + b.name;
        for (auto& im : g_improvements) if (im.techId == t && !im.name.empty()) un += (un.empty() ? "" : ", ") + im.name;
        for (auto& rs2 : g_resources) if (rs2.revealTechId == t && !rs2.name.empty()) un += (un.empty() ? "" : ", ") + std::string("Reveals ") + rs2.name;
        while (un.size() > 4 && cv->textWidth(un, 11) > boxW - 16) un = un.substr(0, un.size() - 4) + "..";
        cv->text(bx + 8, by + 40, un, 11, rgb(190, 200, 150));
        if (cur) bar(bx + 1, by + boxH - 4, boxW - 2, 3, (double)me.techProgress[t] / g.techCost(t), C_SCI);
        std::string tip = td.name + " - " + td.flavor;
        if (!known) {
            std::string pre;
            for (int p : td.prereqs) pre += (pre.empty() ? "" : ", ") + g_techs[p].name + (me.techs[p] ? " (known)" : "");
            if (!pre.empty()) tip += "\nNeeds: " + pre + ".";
            if (gate >= 0) {
                std::string miss;
                for (auto& o : g_techs) if (o.era <= td.era - 2 && !me.techs[&o - &g_techs[0]]) miss += (miss.empty() ? "" : ", ") + o.name;
                tip += "\nEvery technology of the " + std::string(ERA_NAMES[td.era - 2]) + " era must be known first. Still missing: " + miss + ".";
            }
        }
        if (std::string all = g.techUnlocks(g.player, t); !all.empty()) tip += "\nUnlocks: " + all + ".";
        if (!known && !avail) tip += "\n(Click to set as a research goal.)";
        hot(bx, by, boxW, boxH, known ? std::function<void()>() : std::function<void()>([this, t] { game->setGoal(game->player, t); }), tip);
    }
    cv->fillRect(0, H - 34, W, 34, rgb(20, 24, 31));
    cv->text(16, H - 25, "Click a technology to research it (or set it as a goal). Scroll with the mouse wheel or arrow keys.", 13, C_DIM);
    button(W - 110, H - 30, 100, 26, "Close", true, [this] { overlay = OV_NONE; });
    if (g.hasGold(g.player)) {  // research grants
        int room = g.grantRoom(g.player), afford = std::min(room, me.gold / Game::GRANT_RATE);
        std::string tip = "Research grants: gold buys science for the current research, " + std::to_string(Game::GRANT_RATE) +
                          " gold each, up to a fifth of your own science each turn (" + std::to_string(room) + " more this turn).";
        button(W - 420, H - 30, 300, 26, afford > 0 ? "Fund research: " + std::to_string(afford * Game::GRANT_RATE) + " gold for +" + std::to_string(afford)
                                                    : std::string("Fund research (nothing more this turn)"),
               afford > 0, [this, afford] { game->fundResearch(game->player, afford); }, tip, rgb(46, 66, 96), 13);
    }
}

// ============================================================ traditions
void GameUI::renderPolicies() {
    Game& g = *game;
    const Civ& me = g.civs[g.player];
    int pw = std::min(980, W - 40), ph = std::min(620, H - TOP - 30);
    int px = (W - pw) / 2, py = TOP + 14;
    panel(px, py, pw, ph);
    cv->text(px + 20, py + 14, "Traditions", 26, C_CULT, AL_LEFT, true);
    cv->text(px + 20, py + 48, "Culture " + std::to_string(me.culture) + " / " + std::to_string(g.policyCost(g.player)) + " needed for the next tradition (+" +
             std::to_string(me.culturePerTurn) + " per turn).  Adopted " + std::to_string(me.policiesAdopted) + " of " + std::to_string(g_policies.size()) +
             " - adopting " + std::to_string(CULTURE_WIN_POLICIES) + " wins a Cultural victory.", 13, C_DIM);
    button(px + pw - 40, py + 12, 28, 28, "X", true, [this] { overlay = OV_NONE; });
    // five lines, one to a column: each tradition asks for the one above it
    int cols = (int)(sizeof(POLICY_LINES) / sizeof(POLICY_LINES[0])), rows = 1, gap = 10, gapY = 20;
    for (auto& p : g_policies) rows = std::max(rows, p.tier + 1);
    int cw = (pw - 40 - gap * (cols - 1)) / cols, ch = std::min(112, (ph - 112 - gapY * (rows - 1)) / rows);
    for (int l = 0; l < cols; l++) cv->text(px + 20 + l * (cw + gap) + cw / 2, py + 76, POLICY_LINES[l], 15, C_GOLD, AL_CENTER, true);
    for (size_t i = 0; i < g_policies.size(); i++) {
        const PolicyDef& p = g_policies[i];
        int x = px + 20 + p.line * (cw + gap), y = py + 100 + p.tier * (ch + gapY);
        bool has = me.policies[i], can = g.canAdopt(g.player, (int)i), noTech = !g.hasTech(g.player, p.techId);
        bool noPrev = p.prev >= 0 && !me.policies[p.prev], locked = !has && (noTech || noPrev);
        if (p.prev >= 0) {  // the arrow down to it
            Color ac = me.policies[p.prev] ? C_CULT : rgb(80, 82, 96);
            int ax = x + cw / 2;
            cv->line(ax, y - gapY + 2, ax, y - 7, ac, 2);
            int tri[6] = {ax - 6, y - 9, ax + 6, y - 9, ax, y - 2};
            cv->fillPoly(tri, 3, ac);
        }
        Color bg = has ? rgb(70, 44, 84) : can ? rgb(52, 46, 74) : rgb(32, 34, 44);
        if (can && over(x, y, cw, ch)) bg = lighten(bg, 0.15f);
        cv->fillRect(x, y, cw, ch, bg);
        cv->rect(x, y, cw, ch, has ? C_CULT : can ? rgb(240, 200, 255) : rgb(70, 72, 84), can ? 2 : 1);
        cv->text(x + 10, y + 8, p.name, 15, locked ? C_DIM : C_TEXT, AL_LEFT, true);
        textBlock(x + 10, y + 30, cw - 20, p.desc, 13, locked ? C_DIM : rgb(220, 210, 240), 3);
        std::string st = has ? "ADOPTED" : noPrev ? "First: " + g_policies[p.prev].name : noTech ? "Requires " + p.tech : can ? "Click to adopt" : "Not enough culture";
        cv->text(x + 10, y + ch - 20, st, 11, has ? C_CULT : locked ? rgb(200, 120, 100) : C_DIM, AL_LEFT, true);
        int pi = (int)i;
        hot(x, y, cw, ch, can ? std::function<void()>([this, pi] {
            game->adoptPolicy(game->player, pi);
            bool more = false;
            for (size_t q = 0; q < g_policies.size(); q++) if (game->canAdopt(game->player, (int)q)) more = true;
            if (!more) overlay = OV_NONE;
        }) : std::function<void()>(), has || !locked ? "" : p.name + " needs" + (noPrev ? " the tradition " + g_policies[p.prev].name : std::string()) +
                                          (noPrev && noTech ? " and" : "") + (noTech ? " the technology " + p.tech : std::string()) + " first.");
    }
}

// ============================================================ diplomacy
void GameUI::renderDiplomacy() {
    Game& g = *game;
    int p = g.player;
    int pw = std::min(1180, W - 30), ph = H - TOP - 20;
    int px = (W - pw) / 2, py = TOP + 8;
    panel(px, py, pw, ph);
    cv->text(px + 20, py + 12, "Diplomacy", 24, C_TEXT, AL_LEFT, true);
    cv->text(px + 170, py + 18, "Your score " + std::to_string(g.score(p)) + "   Military strength " + std::to_string(g.militaryPower(p)), 13, C_DIM);
    button(px + pw - 40, py + 10, 28, 28, "X", true, [this] { overlay = OV_NONE; });
    auto attColor = [](int a) { return a <= -2 ? rgb(230, 80, 70) : a == -1 ? rgb(230, 150, 90) : a == 0 ? rgb(200, 200, 200) : a == 1 ? rgb(130, 220, 120) : rgb(90, 230, 200); };
    // ---- the list
    int lw = std::min(420, pw / 2 - 20), y = py + 50;
    if (diploSel < 0 || diploSel >= (int)g.civs.size() || diploSel == p || !g.civs[p].met[diploSel] || g.civs[diploSel].minor) {
        diploSel = -1;
        for (int c = FIRST_PRIMATE_CIV; c < (int)g.civs.size(); c++) if (c != p && g.isMajor(c) && g.civs[p].met[c] && g.civs[c].alive) { diploSel = c; break; }
    }
    int rh = std::min(70, (ph - 60) / std::max(1, g.numMajors() - 1));
    for (int c = FIRST_PRIMATE_CIV; c < (int)g.civs.size(); c++) {
        if (c == p || g.civs[c].minor) continue;
        const Civ& o = g.civs[c];
        bool met = g.civs[p].met[c];
        cv->fillRect(px + 14, y, lw, rh - 6, c == diploSel ? rgb(48, 58, 76) : rgb(32, 38, 50));
        int cy = y + (rh - 6) / 2;
        if (!met) {
            cv->fillCircle(px + 40, cy, 15, rgb(60, 60, 60));
            cv->text(px + 40, cy - 9, "?", 16, C_DIM, AL_CENTER, true);
            cv->text(px + 66, cy - 9, "An unknown civilisation", 15, C_DIM, AL_LEFT, true);
            y += rh;
            continue;
        }
        drawPortrait(o.primate, px + 40, cy, 16, civColor(o.id));
        cv->text(px + 66, y + 6, o.name, 15, o.alive ? C_TEXT : C_DIM, AL_LEFT, true);
        if (!o.alive) {
            cv->text(px + 66, y + 26, "Destroyed", 13, C_RED, AL_LEFT, true);
        } else {
            int a = g.attitude(c, p);
            std::string line = g.civs[p].war[c] ? std::string("AT WAR") : Game::attitudeName(a);
            cv->text(px + 66, y + 26, line, 13, g.civs[p].war[c] ? C_RED : attColor(a), AL_LEFT, true);
            std::string tags;
            if (g.hasAgreement(AG_DEFENSIVE, p, c)) tags += "Pact  ";
            if (g.hasAgreement(AG_FRIENDSHIP, p, c)) tags += "Friends  ";
            if (g.hasAgreement(AG_OPEN_BORDERS, c, p) || g.hasAgreement(AG_OPEN_BORDERS, p, c)) tags += "Borders  ";
            if (g.embargoed(p, c)) tags += "EMBARGO  ";
            if (g.hasAgreement(AG_RESEARCH, p, c)) tags += "Research  ";
            if (!g.civs[p].war[c] && g.civs[p].peaceUntil[c] > g.turn) tags += "Treaty  ";
            cv->text(px + lw + 6, y + 26, tags, 12, C_GOLD, AL_RIGHT);
            hot(px + 14, y, lw, rh - 6, [this, c] { diploSel = c; warArm = -1; primateCall(c, -1, -1, 0.55f); }, "");
        }
        y += rh;
    }
    // ---- details of the selected civilisation
    if (diploSel < 0) {
        cv->text(px + lw + 50, py + 60, "You have not met anyone yet.", 16, C_DIM);
        return;
    }
    int c = diploSel;
    const Civ& o = g.civs[c];
    int dx = px + lw + 34, dw = pw - lw - 54;
    y = py + 50;
    drawPortrait(o.primate, dx + 20, y + 20, 22, civColor(o.id));
    cv->text(dx + 50, y, o.leader + " of the " + o.name, 19, C_TEXT, AL_LEFT, true);
    if (o.primate >= 0) {
        const PrimateDef& pd = g_primates[o.primate];
        cv->text(dx + 50, y + 24, pd.persona, 14, C_GOLD, AL_LEFT, true);
        y += 46;
        y = textBlock(dx, y, dw, pd.personaDesc, 13, C_DIM, 3) + 6;
    }
    cv->text(dx, y, "Score " + std::to_string(g.score(c)) + "   Cities " + std::to_string(g.numCities(c)) + "   Military " + std::to_string(g.militaryPower(c)) +
             "   Era: " + ERA_NAMES[g.era(c)], 13, C_TEXT);
    y += 20;
    {  // war conduct: theirs, and yours
        auto cc = [](int v) { return v >= 10 ? rgb(240, 130, 100) : v <= -10 ? rgb(130, 210, 140) : C_DIM; };
        std::string t1 = "Their conduct: " + g.conductName(c), t2 = "Yours: " + g.conductName(p);
        cv->text(dx, y, t1, 12, cc(o.conduct), AL_LEFT, true);
        bool stack = cv->textWidth(t1, 12, true) > dw / 2 - 12;  // a narrow window: one under the other
        if (stack) y += 16;
        cv->text(stack ? dx : dx + dw / 2, y, t2, 12, cc(g.civs[p].conduct), AL_LEFT, true);
        hot(dx, y - (stack ? 18 : 2), dw, stack ? 32 : 16, nullptr,
            "War conduct runs from -100 (peacekeeper) to +100 (warmonger), and every people's opinion of you follows it. Wars with a just cause "
            "(reclaiming your cities, liberating others', defending a friend, enforcing sanctions) count for peace; wars without one, and harsh "
            "treatment of conquered peoples, count for war. Taking back your own cities and liberating others' are the surest way to be seen "
            "as a peacekeeper. It drifts back towards zero over time.");
        y += 22;
    }
    if (!o.alive) return;
    // opinion
    std::vector<std::pair<std::string, int>> why;
    int op = g.opinion(c, p, &why);
    int a = g.attitude(c, p);
    cv->text(dx, y, std::string("Their view of you: ") + Game::attitudeName(a) + " (" + (op >= 0 ? "+" : "") + std::to_string(op) + ")", 15, attColor(a), AL_LEFT, true);
    y += 22;
    int colW = dw / 2 - 8, yy = y, k = 0;
    for (auto& w : why) {
        int cx = dx + (k % 2) * (colW + 16);
        cv->text(cx, yy, w.first, 12, C_DIM);
        cv->text(cx + colW, yy, (w.second > 0 ? "+" : "") + std::to_string(w.second), 12, w.second > 0 ? rgb(130, 220, 120) : rgb(230, 120, 100), AL_RIGHT, true);
        if (k % 2 == 1) yy += 17;
        k++;
    }
    y = yy + (k % 2 ? 17 : 0) + 8;
    // treaties
    std::string tr;
    auto addT = [&](int kind, const char* name) {
        int left = g.agreementTurnsLeft(kind, p, c);
        if (left > 0) tr += std::string(tr.empty() ? "" : ",  ") + name + " (" + std::to_string(left) + ")";
    };
    addT(AG_FRIENDSHIP, "Friendship");
    addT(AG_DEFENSIVE, "Defensive pact");
    {
        int left = g.agreementTurnsLeft(AG_OPEN_BORDERS, c, p);
        if (left > 0) tr += std::string(tr.empty() ? "" : ",  ") + "Their borders open to you (" + std::to_string(left) + ")";
        left = g.agreementTurnsLeft(AG_OPEN_BORDERS, p, c);
        if (left > 0) tr += std::string(tr.empty() ? "" : ",  ") + "Your borders open to them (" + std::to_string(left) + ")";
    }
    addT(AG_RESEARCH, "Research pact");
    for (auto& ag : g.agreements) {
        if (ag.until <= g.turn) continue;
        bool mine = ag.a == p && ag.b == c, theirs = ag.a == c && ag.b == p;
        if (!mine && !theirs) continue;
        if (ag.kind == AG_RESOURCE) tr += std::string(tr.empty() ? "" : ",  ") + g_resources[ag.value].name + (mine ? " to them" : " to you") + " (" + std::to_string(ag.until - g.turn) + ")";
        if (ag.kind == AG_GOLD_PER_TURN) tr += std::string(tr.empty() ? "" : ",  ") + std::to_string(ag.value) + " gold/turn" + (mine ? " to them" : " to you") + " (" + std::to_string(ag.until - g.turn) + ")";
    }
    if (!g.civs[p].war[c] && g.civs[p].peaceUntil[c] > g.turn) tr += std::string(tr.empty() ? "" : ",  ") + "Peace treaty (" + std::to_string(g.civs[p].peaceUntil[c] - g.turn) + ")";
    std::string borders = std::string("Their borders: ") + (!g.bordersClosed(c) ? "open to all (no Tribal Law yet)" : g.bordersOpenTo(c, p) ? "open to you" : "closed to your armies") +
                          "     Yours: " + (!g.bordersClosed(p) ? "open to all (no Tribal Law yet)" : g.bordersOpenTo(p, c) ? "open to them" : "closed to their armies");
    if (g.civs[p].embargo[c]) borders += "     You embargo them";
    if (g.civs[c].embargo[p]) borders += "     They embargo you";
    y = textBlock(dx, y, dw, borders, 12, g.embargoed(p, c) ? rgb(240, 150, 110) : C_DIM, 3) + 6;
    cv->text(dx, y, "Treaties with you (turns left):", 13, C_TEXT, AL_LEFT, true);
    y += 18;
    y = textBlock(dx, y, dw, tr.empty() ? "None" : tr, 12, C_DIM, 3) + 6;
    // their relations
    std::string wars, friends;
    for (int x = FIRST_PRIMATE_CIV; x < (int)g.civs.size(); x++) {
        if (x == c || !g.civs[x].alive || !g.civs[p].met[x]) continue;
        std::string nm = x == p ? "you" : g.civs[x].minor ? g.tribeTitle(x) : g.civs[x].name;
        if (o.war[x]) wars += (wars.empty() ? "" : ", ") + nm;
        else if (x != p && (g.hasAgreement(AG_DEFENSIVE, c, x) || g.hasAgreement(AG_FRIENDSHIP, c, x)))
            friends += (friends.empty() ? "" : ", ") + nm + (g.hasAgreement(AG_DEFENSIVE, c, x) ? " (pact)" : "");
    }
    y = textBlock(dx, y, dw, "At war with: " + (wars.empty() ? std::string("nobody") : wars) + "      Friends: " + (friends.empty() ? std::string("none") : friends), 12, C_DIM, 3) + 4;
    std::string res;
    for (int r : g.tradeableResources(c, p)) res += (res.empty() ? "" : ", ") + g_resources[r].name;
    y = textBlock(dx, y, dw, "Could trade you: " + (res.empty() ? std::string("nothing you lack") : res), 12, C_DIM, 3) + 10;
    // actions
    int by = py + ph - 56, bx = dx;
    drawLeaderLarge(c, dx, y, dw, by - 22 - y);
    bool war = g.civs[p].war[c];
    button(bx, by, 150, 38, "Negotiate", true, [this, c] { openTrade(c); }, "Propose a deal: gold, resources, treaties, pacts", rgb(50, 80, 120), 15);
    bx += 160;
    if (war) {
        button(bx, by, 150, 38, "Propose Peace", true, [this, c] { openTrade(c, DI_PEACE); }, "Open the negotiation with peace on the table", rgb(50, 100, 60), 15);
    } else {
        std::string whyNot;
        bool ok = g.canDeclareWar(p, c, &whyNot);
        bool friendsNow = g.hasAgreement(AG_FRIENDSHIP, p, c) || g.hasAgreement(AG_DEFENSIVE, p, c);
        std::string label = warArm == c ? "Betray them?" : "Declare War";
        std::string cbWhy;
        int cb = g.casusBelli(p, c, &cbWhy);
        int cost = g.warConductCost(p, c) + (friendsNow ? 10 : 0);
        std::string cbTip = std::string(Game::casusBelliName(cb)) + ": " + cbWhy + " War conduct " + (cost >= 0 ? "+" : "") + std::to_string(cost) +
                            (cost > 0 ? " (towards warmonger)." : cost < 0 ? " (towards peacekeeper)." : ".");
        button(bx, by, 150, 38, label, ok, [this, c, friendsNow] {
            if (friendsNow && warArm != c) { warArm = c; return; }
            warArm = -1;
            game->declareWar(game->player, c);
        }, ok ? (friendsNow ? "You are sworn friends: declaring war is a betrayal that everyone will remember. Click again to confirm.\n" + cbTip : cbTip) : whyNot,
               rgb(120, 46, 40), 15);
        if (ok) cv->text(bx + 75, by - 16, cb == CB_NONE ? "No just cause" : std::string("Just cause: ") + Game::casusBelliName(cb), 11,
                         cb == CB_NONE ? rgb(230, 140, 110) : rgb(140, 220, 150), AL_CENTER, true);
    }
    bx += 160;
    bx += 140;
    if (g.civs[p].embargo[c]) {
        button(bx, by, 150, 38, "Lift Embargo", true, [this, c] { game->setEmbargo(game->player, c, false); },
               "Allow trade with them again", C_PANEL2, 15);
    } else {
        std::string whyNot;
        bool ok = g.canEmbargo(p, c, &whyNot);
        button(bx, by, 150, 38, "Embargo", ok, [this, c] { game->setEmbargo(game->player, c, true); },
               ok ? "Refuse all trade with them: no gold, gold per turn, resources or research pacts. Ends such deals now. They will resent it." : whyNot,
               rgb(110, 70, 40), 15);
    }
    bx -= 140;
    bool denounced = g.civs[p].denouncedUntil[c] > g.turn;
    button(bx, by, 130, 38, "Denounce", !denounced && !war, [this, c] { game->denounce(game->player, c); },
           denounced ? "Already denounced" : "Publicly condemn them: they will resent it, and your friends will think less of them. Ends your treaties.", C_PANEL2, 15);
}

// ---- trade screen
DealItem* GameUI::draftItem(int kind, int from, int value) {
    for (auto& it : draft.items)
        if (it.kind == kind && it.from == from && (value < 0 || it.value == value)) return &it;
    return nullptr;
}

void GameUI::toggleDraft(int kind, int from, int value) {
    for (size_t i = 0; i < draft.items.size(); i++) {
        auto& it = draft.items[i];
        if (it.kind == kind && it.from == from && it.value == value) { draft.items.erase(draft.items.begin() + i); return; }
    }
    draft.items.push_back({kind, from, value});
}

void GameUI::adjustDraftGold(int kind, int from, int delta) {
    Game& g = *game;
    DealItem* it = draftItem(kind, from);
    int cur = it ? it->value : 0;
    int cap = kind == DI_GOLD ? g.civs[from].gold : g.perTurnToGive(from);
    int v = std::max(0, std::min(cap, cur + delta));
    if (it && v == 0) { toggleDraft(kind, from, cur); return; }
    if (it) it->value = v;
    else if (v > 0) draft.items.push_back({kind, from, v});
}

void GameUI::openTrade(int c, int preset) {
    draft = Deal();
    draft.a = game->player;
    draft.b = c;
    if (preset >= 0) draft.items.push_back({preset, -1, 0});
    overlay = OV_TRADE;
}

void GameUI::balanceDraft() {
    Game& g = *game;
    int c = draft.b, p = draft.a;
    std::string why;
    double v = g.dealValue(c, draft, &why);
    if (v < -1e8) { toast = why; toastMs = 2500; return; }
    double need = (g.skillOf(c) >= 2 ? 5 : 0) - v;
    if (need <= 0) { toast = "They already like this deal."; toastMs = 2000; return; }
    DealItem* gi = draftItem(DI_GOLD, p);
    int have = g.civs[p].gold - (gi ? gi->value : 0);
    int add = (int)std::ceil(need);
    if (add <= have) {
        adjustDraftGold(DI_GOLD, p, add);
        return;
    }
    adjustDraftGold(DI_GOLD, p, have);
    // the rest as gold per turn
    DealItem* tmp = draftItem(DI_GOLD, p);
    double left = need - have;
    int perTurn = (int)std::ceil(left / (g.dealTurns() * 0.7));
    int income = g.perTurnToGive(p) - (draftItem(DI_GPT, p) ? draftItem(DI_GPT, p)->value : 0);
    (void)tmp;
    if (perTurn <= income) adjustDraftGold(DI_GPT, p, perTurn);
    else { toast = "They want more than you can afford."; toastMs = 2500; }
}

void GameUI::renderTrade() {
    Game& g = *game;
    int p = g.player, c = draft.b;
    if (c < 0 || !g.civs[c].alive) { overlay = OV_DIPLO; return; }
    int pw = std::min(1180, W - 30), ph = H - TOP - 20;
    int px = (W - pw) / 2, py = TOP + 8;
    hot(0, 0, W, H, nullptr);
    panel(px, py, pw, ph);
    drawPortrait(g.civs[c].primate, px + 30, py + 26, 16, civColor(c));
    cv->text(px + 54, py + 12, "Negotiate with " + g.civs[c].leader + " of the " + g.civs[c].name, 22, C_TEXT, AL_LEFT, true);
    button(px + pw - 40, py + 10, 28, 28, "X", true, [this] { overlay = OV_DIPLO; });
    int colW = (pw - 60) / 3, top = py + 56;
    int cols[3] = {px + 20, px + 30 + colW, px + 40 + colW * 2};
    const char* heads[3] = {"You give", "Both sides agree to", "They give"};
    for (int k = 0; k < 3; k++) {
        cv->fillRect(cols[k], top, colW, ph - 160, rgb(30, 36, 48));
        cv->text(cols[k] + colW / 2, top + 8, heads[k], 16, C_GOLD, AL_CENTER, true);
    }
    // a small picture for each kind of term
    auto termIcon = [&](int kind, int value, int cx, int cy, int r, Color ink) {
        Color dark = rgb(30, 26, 20);
        switch (kind) {
            case DI_RESOURCE: drawResourceIcon(value, cx, cy, r + 3, false); break;
            case DI_CITY: {  // walls and towers
                int b = cy + r * 3 / 4, w = r * 2;
                cv->fillRect(cx - w / 2, cy - r / 4, w, b - (cy - r / 4), ink);
                cv->fillRect(cx - w / 2 - 1, cy - r * 3 / 4, r * 2 / 3, b - (cy - r * 3 / 4), ink);
                cv->fillRect(cx + w / 2 - r * 2 / 3 + 1, cy - r * 3 / 4, r * 2 / 3, b - (cy - r * 3 / 4), ink);
                for (int k = 0; k < 2; k++) {
                    int tx = k ? cx + w / 2 - r * 2 / 3 + 1 : cx - w / 2 - 1;
                    cv->fillRect(tx, cy - r, r / 4 + 1, r / 4 + 1, ink);
                    cv->fillRect(tx + r * 2 / 3 - r / 4 - 1, cy - r, r / 4 + 1, r / 4 + 1, ink);
                }
                cv->fillRect(cx - r / 4, b - r / 2, r / 2, r / 2, dark);  // the gate
                break;
            }
            case DI_PEACE: {  // an olive branch
                cv->line(cx - r, cy + r * 2 / 3, cx + r, cy - r * 2 / 3, ink, 2);
                for (int k = -2; k <= 2; k++) {
                    int lx = cx + k * r / 3, ly = cy - k * r / 3 * 2 / 3;
                    cv->fillEllipseA(lx - r / 4, ly - r / 3, r / 4, r / 7, rgb(150, 200, 110), 255);
                    cv->fillEllipseA(lx + r / 5, ly + r / 6, r / 4, r / 7, rgb(150, 200, 110), 255);
                }
                break;
            }
            case DI_FRIENDSHIP: {  // a heart
                cv->fillCircle(cx - r * 2 / 5, cy - r / 4, r / 2, rgb(230, 110, 120));
                cv->fillCircle(cx + r * 2 / 5, cy - r / 4, r / 2, rgb(230, 110, 120));
                int t[6] = {cx - r * 9 / 10, cy - r / 6, cx + r * 9 / 10, cy - r / 6, cx, cy + r * 4 / 5};
                cv->fillPoly(t, 3, rgb(230, 110, 120));
                break;
            }
            case DI_RESEARCH: {  // an open book
                int L[8] = {cx, cy - r / 2, cx - r, cy - r * 3 / 4, cx - r, cy + r / 2, cx, cy + r * 3 / 4};
                int R[8] = {cx, cy - r / 2, cx + r, cy - r * 3 / 4, cx + r, cy + r / 2, cx, cy + r * 3 / 4};
                cv->fillPoly(L, 4, rgb(150, 200, 240));
                cv->fillPoly(R, 4, rgb(120, 175, 225));
                cv->line(cx, cy - r / 2, cx, cy + r * 3 / 4, dark, 1);
                break;
            }
            case DI_DEFENSIVE: {  // a shield
                int sh[10] = {cx - r * 4 / 5, cy - r * 4 / 5, cx + r * 4 / 5, cy - r * 4 / 5, cx + r * 4 / 5, cy, cx, cy + r, cx - r * 4 / 5, cy};
                cv->fillPoly(sh, 5, rgb(110, 150, 210));
                cv->line(cx, cy - r * 3 / 5, cx, cy + r * 3 / 5, rgb(235, 225, 190), 2);
                cv->line(cx - r / 2, cy - r / 6, cx + r / 2, cy - r / 6, rgb(235, 225, 190), 2);
                break;
            }
            case DI_OPEN_BORDERS: {  // an open gate
                cv->fillRect(cx - r, cy - r * 3 / 4, r / 3, r * 3 / 2, ink);
                cv->fillRect(cx + r - r / 3, cy - r * 3 / 4, r / 3, r * 3 / 2, ink);
                int lg[8] = {cx - r * 2 / 3, cy - r / 2, cx - r / 5, cy - r * 3 / 4, cx - r / 5, cy + r / 2, cx - r * 2 / 3, cy + r * 3 / 4};
                int rg[8] = {cx + r * 2 / 3, cy - r / 2, cx + r / 5, cy - r * 3 / 4, cx + r / 5, cy + r / 2, cx + r * 2 / 3, cy + r * 3 / 4};
                cv->fillPoly(lg, 4, rgb(170, 130, 80));
                cv->fillPoly(rg, 4, rgb(170, 130, 80));
                break;
            }
            case DI_WAR_ON: {  // crossed swords
                for (int sgn : {-1, 1}) {
                    cv->line(cx - sgn * r * 4 / 5, cy + r * 4 / 5, cx + sgn * r * 4 / 5, cy - r * 4 / 5, rgb(220, 220, 230), 2);
                    cv->line(cx - sgn * r * 4 / 5 + sgn * r / 3, cy + r * 4 / 5 - r / 2, cx - sgn * r * 4 / 5 - sgn * r / 6 + sgn * r / 2, cy + r * 4 / 5 + r / 6 - r / 6, rgb(200, 160, 80), 2);
                }
                break;
            }
            case DI_TILE: {  // a hex of land with a boundary stone - or the resource on it, if we know of it
                int t = value;
                if (t >= 0 && t < (int)g.tiles.size() && g.resourceVisible(p, t % g.W, t / g.W)) { drawResourceIcon(g.tiles[t].res, cx, cy, r + 3, false); break; }
                int hx[12];
                hexCorners(cx, cy, r + 1, hx);
                cv->fillPoly(hx, 6, rgb(112, 158, 84));
                cv->fillRect(cx - r / 4, cy - r / 2, r / 2 + 1, r, ink);
                break;
            }
            case DI_SLAVES: {  // a figure, and a chain at its wrists
                cv->fillCircle(cx, cy - r / 2, r / 3, ink);
                int body[8] = {cx - r / 2, cy + r, cx - r / 3, cy - r / 8, cx + r / 3, cy - r / 8, cx + r / 2, cy + r};
                cv->fillPoly(body, 4, ink);
                for (int k = -1; k <= 1; k++) cv->circle(cx + k * r / 3, cy + r / 3, r / 6 + 1, rgb(190, 190, 200), 2);
                break;
            }
            default: cv->fillCircle(cx, cy, r * 2 / 3, ink); break;
        }
    };
    // a term on the table: picture, name, and a seal that fills in when it is part of the deal
    auto chip = [&](int x, int y, int w, const std::string& label, bool on, bool enabled, std::function<void()> fn, const std::string& tip,
                    int kind = -1, int value = 0) {
        const int h = 30;
        bool live = enabled || on;
        bool hv = live && over(x, y, w, h);
        Color base = on ? rgb(48, 84, 58) : C_PANEL2;
        Color f = !live ? darken(base, 0.7f) : hv ? lighten(base, 0.15f) : base;
        cv->fillRoundRectGrad(x, y + 1, w, h, 6, rgb(0, 0, 0), rgb(0, 0, 0), 90);
        cv->fillRoundRectGrad(x, y, w, h, 6, lighten(f, 0.14f), darken(f, 0.78f));
        cv->roundRect(x, y, w, h, 6, on ? rgb(222, 190, 100) : hv ? rgb(200, 180, 130) : lighten(base, 0.25f), on ? 2 : 1, on || hv ? 255 : 180);
        // the picture, on a dark disc
        int ix = x + 18, iy = y + h / 2;
        cv->fillCircle(ix, iy, 12, rgb(22, 26, 34));
        if (kind >= 0) termIcon(kind, value, ix, iy, 8, live ? rgb(214, 200, 168) : rgb(120, 116, 108));
        cv->text(x + 36, y + (h - 13) / 2 - 1, label, 13, live ? C_TEXT : C_DIM, AL_LEFT, on);
        // the seal: an empty ring to add, a gold disc with a tick once it is in
        int sx = x + w - 17;
        if (on) {
            cv->fillCircle(sx, iy, 9, rgb(214, 176, 80));
            cv->circle(sx, iy, 9, rgb(255, 230, 150), 1);
            cv->line(sx - 4, iy, sx - 1, iy + 4, rgb(40, 34, 20), 2);
            cv->line(sx - 1, iy + 4, sx + 5, iy - 4, rgb(40, 34, 20), 2);
        } else {
            cv->circle(sx, iy, 8, live ? (hv ? rgb(220, 200, 140) : rgb(130, 140, 155)) : rgb(80, 84, 92), 1);
            if (hv) { cv->line(sx - 4, iy, sx + 4, iy, rgb(220, 200, 140), 2); cv->line(sx, iy - 4, sx, iy + 4, rgb(220, 200, 140), 2); }
        }
        hot(x, y, w, h, live ? fn : std::function<void()>(), tip);
    };
    // one side's offers
    auto side = [&](int col, int giver) {
        int taker = giver == p ? c : p;
        int x = cols[col] + 10, y = top + 40, w = colW - 20;
        if (!g.embargoed(p, c)) {
            DealItem* gi = draftItem(DI_GOLD, giver);
            bool coin = g.hasGold(giver);
            cv->text(x, y + 7, (coin ? "Gold: " : "Food stores: ") + std::to_string(gi ? gi->value : 0) + " / " + std::to_string(g.civs[giver].gold), 13,
                     coin ? C_GOLD : rgb(200, 220, 120));
            button(x + w - 130, y, 40, 28, "-50", true, [this, giver] { adjustDraftGold(DI_GOLD, giver, -50); });
            button(x + w - 86, y, 40, 28, "+10", true, [this, giver] { adjustDraftGold(DI_GOLD, giver, 10); });
            button(x + w - 42, y, 42, 28, "+50", true, [this, giver] { adjustDraftGold(DI_GOLD, giver, 50); });
            y += 34;
            DealItem* gp = draftItem(DI_GPT, giver);
            cv->text(x, y + 7, (coin ? "Gold per turn: " : "Food per turn: ") + std::to_string(gp ? gp->value : 0) + " / " + std::to_string(g.perTurnToGive(giver)), 13,
                     coin ? C_GOLD : rgb(200, 220, 120));
            button(x + w - 86, y, 40, 28, "-1", true, [this, giver] { adjustDraftGold(DI_GPT, giver, -1); });
            button(x + w - 42, y, 42, 28, "+1", true, [this, giver] { adjustDraftGold(DI_GPT, giver, 1); });
            y += 40;
        }
        {  // borders
            DealItem probe{DI_OPEN_BORDERS, giver, 0};
            std::string why;
            bool valid = g.dealItemValid(draft, probe, &why);
            bool on = draftItem(DI_OPEN_BORDERS, giver) != nullptr;
            if (valid || on) {
                chip(x, y, w, giver == p ? "Open your borders to them" : "Open their borders to you", on, valid,
                     [this, giver] { toggleDraft(DI_OPEN_BORDERS, giver, 0); },
                     "Lets the other side's armies enter these lands in peacetime (" + std::to_string(g.dealTurns()) + " turns)", DI_OPEN_BORDERS);
                y += 38;
            } else {
                cv->text(x, y, why, 11, C_DIM);
                y += 20;
            }
        }
        if (g.embargoed(p, c)) {
            cv->text(x, y + 4, "Trade is under embargo.", 13, rgb(240, 150, 110), AL_LEFT, true);
            y += 26;
        }
        auto res = g.embargoed(p, c) ? std::vector<int>() : g.tradeableResources(giver, taker);
        for (auto& it : draft.items)  // keep chosen ones visible
            if (it.kind == DI_RESOURCE && it.from == giver && std::find(res.begin(), res.end(), it.value) == res.end()) res.push_back(it.value);
        if (!res.empty()) { cv->text(x, y, "Resources (" + std::to_string(g.dealTurns()) + " turns):", 13, C_TEXT, AL_LEFT, true); y += 20; }
        for (int r : res) {
            bool on = draftItem(DI_RESOURCE, giver, r) != nullptr;
            chip(x, y, w, g_resources[r].name, on, true, [this, giver, r] { toggleDraft(DI_RESOURCE, giver, r); },
                 std::string(g_resources[r].kind == RK_STRATEGIC ? "Strategic resource" : "Luxury (+1 happiness in every city)") + ": counts as the receiver's own while the deal lasts",
                 DI_RESOURCE, r);
            y += 34;
            if (y > top + ph - 220) break;
        }
        if (g.civs[p].war[c] || !g.embargoed(p, c)) {  // land on the shared border: what is chosen, else the best of it; the rest on the map
            auto land = g.borderTiles(giver, taker);
            std::vector<int> show;
            for (auto& it : draft.items) if (it.kind == DI_TILE && it.from == giver) show.push_back(it.value);
            size_t chosen = show.size();
            for (int kind : {RK_STRATEGIC, RK_LUXURY})
                for (int i : land) {
                    if (show.size() >= std::max<size_t>(2, chosen)) break;
                    int r = g.tiles[i].res;
                    if (r != R_SCRAP && g.resourceVisible(p, i % g.W, i / g.W) && g_resources[r].kind == kind && !draftItem(DI_TILE, giver, i)) show.push_back(i);
                }
            if (!land.empty() || chosen) {
                cv->text(x, y + 6, g.civs[p].war[c] ? "Land (with peace):" : "Land on the border:", 13, C_TEXT, AL_LEFT, true);
                button(x + w - 150, y, 150, 26, "Choose on the map", !land.empty(), [this] { openLand(); },
                       std::to_string(land.size()) + (land.size() == 1 ? " tile" : " tiles") + " along the shared border could change hands. Tiles with strategic and luxury resources are "
                       "worth the most. The tile, what is built on it and its resource become the new owner's for good.", C_PANEL2, 13);
                y += 32;
            }
            for (size_t k = 0; k < show.size() && k < 4; k++) {
                int i = show[k];
                std::string label = g.tileText(i, p);
                label[0] = (char)std::toupper((unsigned char)label[0]);
                if (chosen > 4 && k == 3) label = "...and " + std::to_string(chosen - 3) + " more tiles";
                else while (label.size() > 8 && cv->textWidth(label, 13, true) > w - 66) label = label.substr(0, label.size() - 4) + "...";
                bool more = chosen > 4 && k == 3;
                chip(x, y, w, label, draftItem(DI_TILE, giver, i) != nullptr, true, [this, i, more] { if (more) openLand(); else toggleLand(i); },
                     more ? "See them on the map" : "This tile becomes the new owner's for good", DI_TILE, i);
                y += 34;
            }
        }
        if (!g.embargoed(p, c) && !g.resolutionActive(RS_ABOLITION) && y <= top + ph - 260) {  // people, as slaves: one citizen at a time
            std::vector<int> towns;
            for (auto& ci : g.cities) if (ci.alive && ci.owner == giver && ci.pop >= 2) towns.push_back(ci.id);
            std::stable_sort(towns.begin(), towns.end(), [&](int a2, int b2) { return g.cities[a2].pop > g.cities[b2].pop; });
            size_t room = ph < 760 ? 1 : 3;  // keep space for the rest on small screens
            if (towns.size() > room) towns.resize(room);
            for (auto& it : draft.items)  // keep chosen ones visible
                if (it.kind == DI_SLAVES && it.from == giver && std::find(towns.begin(), towns.end(), it.value) == towns.end()) towns.push_back(it.value);
            bool header = false;
            for (int id : towns) {
                DealItem probe{DI_SLAVES, giver, id};
                std::string why;
                bool valid = g.dealItemValid(draft, probe, &why);
                bool on = draftItem(DI_SLAVES, giver, id) != nullptr;
                if (!valid && !on) continue;
                if (!header) { cv->text(x, y + 4, "Slaves:", 13, C_TEXT, AL_LEFT, true); y += 24; header = true; }
                const City& ci = g.cities[id];
                chip(x, y, w, "A citizen of " + ci.name + " (size " + std::to_string(ci.pop) + ")", on, valid, [this, giver, id] { toggleDraft(DI_SLAVES, giver, id); },
                     valid ? "One citizen leaves " + ci.name + " to work in the other side's capital, as a slave. Until the World Council abolishes slavery." : why,
                     DI_SLAVES, id);
                y += 34;
            }
        }
        if (g.civs[p].war[c]) {  // cities, in a peace treaty
            auto cand = g.cessionCandidates(giver, taker);
            for (auto& it : draft.items)  // keep chosen ones visible
                if (it.kind == DI_CITY && it.from == giver && std::find(cand.begin(), cand.end(), it.value) == cand.end()) cand.insert(cand.begin(), it.value);
            if (!cand.empty()) { cv->text(x, y + 4, "Cities (with peace):", 13, C_TEXT, AL_LEFT, true); y += 24; }
            for (int id : cand) {
                const City& ci = g.cities[id];
                if (!ci.alive) continue;
                DealItem probe{DI_CITY, giver, id};
                std::string why;
                bool valid = g.dealItemValid(draft, probe, &why) || (why.rfind("Add peace", 0) == 0);
                bool on = draftItem(DI_CITY, giver, id) != nullptr;
                bool back = g.cityReturns(ci, taker);
                std::string label = ci.name + " (size " + std::to_string(ci.pop) + ")" + (back ? (giver == p ? " - theirs once" : " - yours once") : "");
                std::string tip = back ? "Returning a city to the people it was taken from counts as peacekeeping for the giver."
                                       : "Taking land by treaty counts a little towards the taker's warmonger score.";
                chip(x, y, w, label, on, valid, [this, giver, id] {
                    if (!draftItem(DI_PEACE, -1)) toggleDraft(DI_PEACE, -1, 0);  // a city comes with peace
                    toggleDraft(DI_CITY, giver, id);
                    if (draftItem(DI_CITY, giver, id))  // its land goes with it
                        draft.items.erase(std::remove_if(draft.items.begin(), draft.items.end(), [&](const DealItem& it) { return it.kind == DI_TILE && game->tiles[it.value].city == id; }), draft.items.end());
                }, valid ? tip : why, DI_CITY, id);
                y += 34;
                if (y > top + ph - 250) break;
            }
        }
        bool header = false;
        for (int x3 = FIRST_PRIMATE_CIV; x3 < (int)g.civs.size(); x3++) {
            if (x3 == p || x3 == c || !g.civs[x3].alive || g.civs[x3].minor) continue;
            if (y > top + ph - (header ? 190 : 214)) break;
            DealItem probe{DI_WAR_ON, giver, x3};
            std::string why;
            bool valid = g.dealItemValid(draft, probe, &why);
            bool on = draftItem(DI_WAR_ON, giver, x3) != nullptr;
            if (!valid && !on) continue;
            if (!header) { cv->text(x, y + 4, "Declare war on:", 13, C_TEXT, AL_LEFT, true); y += 24; header = true; }
            chip(x, y, w, g.civs[x3].name, on, valid, [this, giver, x3] { toggleDraft(DI_WAR_ON, giver, x3); }, valid ? "" : why, DI_WAR_ON, x3);
            y += 34;
            if (y > top + ph - 220) break;
        }
    };
    side(0, p);
    side(2, c);
    // mutual
    {
        int x = cols[1] + 10, y = top + 40, w = colW - 20;
        struct M { int kind; const char* name; const char* tip; };
        const M ms[] = {
            {DI_PEACE, "Peace", "End the war. A peace treaty then forbids either side from declaring war for a while."},
            {DI_FRIENDSHIP, "Declaration of friendship", "A public promise of goodwill. Needed before a defensive pact. Breaking it by war is a betrayal."},
            {DI_RESEARCH, "Research pact", "+15% science for both sides while it lasts."},
            {DI_DEFENSIVE, "Defensive pact", "If anyone declares war on one of you, the other joins the war automatically."},
        };
        for (auto& m : ms) {
            DealItem probe{m.kind, -1, 0};
            std::string why;
            bool valid = g.dealItemValid(draft, probe, &why);
            bool on = draftItem(m.kind, -1) != nullptr;
            if (m.kind == DI_PEACE && !g.civs[p].war[c]) continue;
            if (m.kind != DI_PEACE && g.civs[p].war[c]) continue;
            chip(x, y, w, m.name, on, valid, [this, m] {
                toggleDraft(m.kind, -1, 0);
                if (m.kind == DI_PEACE && !draftItem(DI_PEACE, -1))  // no peace, no cities or land changing hands
                    draft.items.erase(std::remove_if(draft.items.begin(), draft.items.end(), [](const DealItem& it) { return it.kind == DI_CITY || it.kind == DI_TILE; }), draft.items.end());
            }, valid ? m.tip : why, m.kind);
            y += 38;
        }
        drawLeaderLarge(c, x, y, w, top + ph - 160 - y);
    }
    // their reaction
    int ry = py + ph - 96;
    std::string verdict;
    Color vc;
    if (draft.items.empty()) { verdict = "Add something to the deal."; vc = C_DIM; }
    else {
        std::string why;
        if (g.human(c)) {
            verdict = "The " + g.civs[c].name + " are played by a human: they will answer on their turn.";
            vc = C_TEXT;
        } else {
            bool ok = g.aiAccepts(c, draft, &why);
            verdict = ok ? "The " + g.civs[c].name + " would accept this deal." : g.civs[c].leader + ": \"" + why + ".\"";
            vc = ok ? rgb(130, 220, 120) : rgb(240, 140, 110);
        }
    }
    cv->text(px + 24, ry, verdict, 16, vc, AL_LEFT, true);
    int by = py + ph - 56;
    button(px + 24, by, 150, 38, "Propose", !draft.items.empty(), [this] {
        Game& gg = *game;
        std::string why;
        if (gg.human(draft.b)) {
            toast = gg.offerToHuman(draft) ? "Proposal sent: the " + gg.civs[draft.b].name + " will answer on their turn."
                                           : "Cannot send this proposal (one open proposal at a time).";
            if (toast[0] == 'P') { draft.items.clear(); overlay = OV_DIPLO; }
        } else if (gg.aiAccepts(draft.b, draft, &why) && gg.executeDeal(draft)) {
            toast = "Deal agreed with the " + gg.civs[draft.b].name + ".";
            draft.items.clear();
            overlay = OV_DIPLO;
        } else toast = "Refused: " + why;
        toastMs = 2800;
    }, "", rgb(50, 100, 60), 15);
    button(px + 184, by, 210, 38, "What would it take?", !draft.items.empty() && !g.human(c), [this] { balanceDraft(); },
           "Add the gold they would want from you to make this deal acceptable", C_PANEL2, 14);
    button(px + 404, by, 110, 38, "Clear", true, [this] { draft.items.clear(); }, "", C_PANEL2, 14);
    button(px + pw - 134, by, 110, 38, "Back", true, [this] { overlay = OV_DIPLO; }, "", C_PANEL2, 14);
}

// ============================================================ evolution
static Color catColor(int k) {
    static const Color C[PC_COUNT] = {{232, 150, 210}, {124, 212, 110}, {240, 112, 92}, {214, 232, 64}};
    return C[k];
}

std::string GameUI::pressureTip(int c) {
    Game& g = *game;
    const Civ& cv = g.civs[c];
    std::vector<int> r = g.evolutionRates(c);
    std::string s = "Evolution pools:";
    for (int k = 0; k < PC_COUNT; k++)
        s += std::string("\n  ") + PRESSURE_NAMES[k] + " " + std::to_string(cv.evoPool[k]) + " (+" + std::to_string(r[k]) + " per turn)";
    s += "\nOpen the Evolution screen (V) to choose what to evolve.";
    return s;
}

void GameUI::renderEvolution() {
    Game& g = *game;
    const Civ& me = g.civs[g.player];
    int pw = std::min(1180, W - 30), ph = std::min(700, H - TOP - 16);
    int px = (W - pw) / 2, py = TOP + 8;
    panel(px, py, pw, ph);
    cv->text(px + 20, py + 12, "Evolution", 24, rgb(130, 220, 150), AL_LEFT, true);
    button(px + pw - 40, py + 10, 28, 28, "X", true, [this] { overlay = OV_NONE; });
    cv->text(px + 170, py + 18, "Pressures fill four pools; each trait needs particular kinds. Commit to at most two strands - and only one final adaptation.", 13, C_DIM);
    std::vector<int> rate = g.evolutionRates(g.player);
    std::vector<Pressure> pres = g.evolutionPressures(g.player);
    // ---- pools
    int y = py + 48;
    int bw = (pw - 40 - 3 * 10) / 4, bh = 98;
    for (int k = 0; k < PC_COUNT; k++) {
        int x = px + 20 + k * (bw + 10);
        Color cc = catColor(k);
        cv->fillRect(x, y, bw, bh, rgb(30, 34, 44));
        cv->fillRect(x, y, 4, bh, cc);
        cv->text(x + 12, y + 6, PRESSURE_NAMES[k], 15, cc, AL_LEFT, true);
        cv->text(x + bw - 10, y + 6, std::to_string(me.evoPool[k]) + "  (+" + std::to_string(rate[k]) + ")", 15, C_TEXT, AL_RIGHT, true);
        int ly = y + 28, n = 0;
        std::string tip;
        for (auto& p : pres) {
            if (p.cat != k) continue;
            tip += (tip.empty() ? "" : "\n") + std::string("+") + std::to_string(p.value) + " " + p.name + ": " + p.why;
            if (n < 4) {
                cv->text(x + 12, ly, "+" + std::to_string(p.value) + " " + p.name, 12, C_DIM);
                ly += 16;
            }
            n++;
        }
        if (!n) cv->text(x + 12, ly, "No pressure of this kind", 12, rgb(200, 120, 100));
        static const char* HINT[PC_COUNT] = {"Grows with cities, population and culture.", "Grows with territory, harsh lands and hard times.",
                                             "Grows with war, battles and predators.", "Grows with fallout in your lands."};
        hot(x, y, bw, bh, nullptr, std::string(PRESSURE_NAMES[k]) + " pressure. " + HINT[k] + (tip.empty() ? "" : "\n" + tip));
    }
    // ---- trait card
    auto card = [&](int t, int x, int cy, int w, int h) {
        const TraitDef& td = g_traits[t];
        bool has = g.hasTrait(g.player, t), goal = me.evoGoal == t, can = g.canEvolve(g.player, t);
        int turns = can ? g.evolveTurns(g.player, t) : -1;
        Color bg = has ? rgb(34, 78, 50) : goal ? rgb(70, 62, 30) : can ? rgb(36, 46, 60) : rgb(30, 32, 38);
        if (can && over(x, cy, w, h)) bg = lighten(bg, 0.12f);
        cv->fillRect(x, cy, w, h, bg);
        cv->rect(x, cy, w, h, goal ? C_GOLD : has ? rgb(110, 200, 130) : can ? rgb(100, 130, 170) : rgb(60, 64, 74), goal ? 2 : 1);
        std::string nm = td.name;
        while (nm.size() > 4 && cv->textWidth(nm, 13, true) > w - (td.capstone ? 56 : 14)) nm = nm.substr(0, nm.size() - 3) + ".";
        cv->text(x + 7, cy + 5, nm, 13, has ? rgb(200, 250, 210) : can ? C_TEXT : C_DIM, AL_LEFT, true);
        if (td.capstone) cv->text(x + w - 6, cy + 6, "FINAL", 10, C_GOLD, AL_RIGHT, true);
        int cx = x + 7;
        for (int k = 0; k < PC_COUNT; k++) {
            if (!td.cost[k]) continue;
            std::string cs = std::string(PRESSURE_ABBR[k]) + " " + std::to_string(g.traitCost(t, k));
            cv->text(cx, cy + 23, cs, 11, has ? C_DIM : catColor(k), AL_LEFT, true);
            cx += cv->textWidth(cs, 11, true) + 8;
        }
        std::string eff = td.effect;
        while (eff.size() > 4 && cv->textWidth(eff, 11) > w - 14) eff = eff.substr(0, eff.size() - 4) + "..";
        cv->text(x + 7, cy + 39, eff, 11, rgb(200, 210, 220));
        std::string st;
        Color sc = C_DIM;
        if (has) { st = "EVOLVED"; sc = rgb(130, 220, 150); }
        else if (!can) { st = g.traitBlocker(g.player, t); sc = rgb(150, 150, 160); }
        else if (turns < 0) { st = g.traitBlocker(g.player, t); sc = rgb(240, 140, 110); }
        else { st = (goal ? "Evolving - " : "") + (turns == 0 ? std::string("ready") : std::to_string(turns) + " turns"); sc = goal ? C_GOLD : C_TEXT; }
        while (st.size() > 4 && cv->textWidth(st, 11, true) > w - 14) st = st.substr(0, st.size() - 4) + "..";
        cv->text(x + 7, cy + h - 17, st, 11, sc, AL_LEFT, true);
        std::string tip = td.name + ": " + td.effect + ".\n" + td.flavor;
        std::string blk = g.traitBlocker(g.player, t);
        if (!blk.empty() && !has) tip += "\n" + blk + ".";
        if (td.capstone) tip += "\nFinal adaptation: a species can only ever have one.";
        hot(x, cy, w, h, can ? std::function<void()>([this, t] { game->setEvoGoal(game->player, t); }) : std::function<void()>(), tip);
    };
    // ---- trunk
    y += bh + 12;
    cv->text(px + 20, y, std::string(STRAND_NAMES[ST_TRUNK]) + "  -  required for science", 14, C_GOLD, AL_LEFT, true);
    y += 20;
    int tw = (pw - 40 - 5 * 8) / 6, th = 76;
    for (int i = 0; i < 6; i++) {
        int x = px + 20 + i * (tw + 8);
        card(i, x, y, tw, th);
        if (i < 5) cv->line(x + tw, y + th / 2, x + tw + 8, y + th / 2, rgb(110, 140, 120), 2);
    }
    // ---- strands
    y += th + 16;
    int sw = (pw - 40 - 3 * 12) / 4, sh = std::min(76, (py + ph - (y + 40) - 2 * 8) / 3);
    static const int MAIN_CAT[ST_COUNT] = {PC_SOCIAL, PC_ECOLOGY, PC_SOCIAL, PC_CONFLICT, PC_MUTATION};
    for (int st = ST_TOOL; st < ST_COUNT; st++) {
        int x = px + 20 + (st - 1) * (sw + 12);
        bool closed = !g.strandStarted(g.player, st) && g.strandsStarted(g.player) >= MAX_STRANDS;
        cv->text(x, y, std::string(STRAND_NAMES[st]) + (closed ? " (closed)" : ""), 14, closed ? C_DIM : C_TEXT, AL_LEFT, true);
        cv->text(x + sw, y + 2, std::string("needs ") + PRESSURE_NAMES[MAIN_CAT[st]], 11, catColor(MAIN_CAT[st]), AL_RIGHT, true);
        int cy = y + 20, i = 0;
        for (int t = 0; t < TR_COUNT; t++) {
            if (g_traits[t].strand != st) continue;
            card(t, x, cy + i * (sh + 8), sw, sh);
            if (i < 2) cv->line(x + sw / 2, cy + i * (sh + 8) + sh, x + sw / 2, cy + (i + 1) * (sh + 8), rgb(110, 140, 120), 2);
            i++;
        }
    }
    if (const PrimateDef* pd = g.primate(g.player))
        cv->text(px + 20, py + ph - 20, std::string("The ") + pd->plural + " lean towards the " + STRAND_NAMES[pd->evoLean] +
                 (pd->evoPct ? " and evolve " + std::to_string(pd->evoPct) + "% faster than most primates." : "."), 12, C_DIM);
}

// ============================================================ menu, help, log
const int GameUI::AUTOSAVE_STEPS[7] = {0, 1, 2, 3, 5, 10, 20};

// "Autosave  [-]  every 5 turns  [+]" row, 40 px tall
void GameUI::autosaveControl(int x, int y, int w) {
    int i = 0;
    while (i < 6 && AUTOSAVE_STEPS[i] < autosaveEvery) i++;
    cv->fillRectA(x, y, w, 40, rgb(20, 24, 30), 215);
    cv->text(x + 12, y + 11, "Autosave", 15, C_TEXT);
    std::string tip = "How often the game saves itself (the three newest autosaves are kept, in Load Game)";
    button(x + w - 200, y + 5, 30, 30, "-", i > 0, [this, i] { autosaveEvery = AUTOSAVE_STEPS[i - 1]; }, tip, C_PANEL2, 18);
    std::string v = autosaveEvery == 0 ? "Off" : autosaveEvery == 1 ? "Every turn" : "Every " + std::to_string(autosaveEvery) + " turns";
    cv->text(x + w - 102, y + 11, v, 15, C_GOLD, AL_CENTER, true);
    button(x + w - 34, y + 5, 30, 30, "+", i < 6, [this, i] { autosaveEvery = AUTOSAVE_STEPS[i + 1]; }, tip, C_PANEL2, 18);
}

// "Interface size  [-]  100%  [+]" row, 40 px tall
void GameUI::uiScaleControl(int x, int y, int w) {
    cv->fillRectA(x, y, w, 40, rgb(20, 24, 30), 215);
    cv->text(x + 12, y + 11, "Interface size", 15, C_TEXT);
    std::string tip = "Make text, buttons and the map bigger or smaller (Ctrl + / Ctrl - / Ctrl 0)";
    button(x + w - 128, y + 5, 30, 30, "-", uiScalePct > UI_SCALE_MIN, [this] { adjustUiScale(-1); }, tip, C_PANEL2, 18);
    cv->text(x + w - 64, y + 11, std::to_string(uiScalePct) + "%", 15, C_GOLD, AL_CENTER, true);
    button(x + w - 34, y + 5, 30, 30, "+", uiScalePct < UI_SCALE_MAX, [this] { adjustUiScale(1); }, tip, C_PANEL2, 18);
}

void GameUI::renderMenu() {
    // two columns: the game on the left, the settings on the right
    int cw = 300, gap = 24, pw = 30 + cw + gap + cw + 30, ph = 60 + 5 * 44 + 8 + 4 * 48 + 20;
    int px = (W - pw) / 2, py = std::max(TOP + 4, (H - ph) / 2);
    hot(0, 0, W, H, [this] { overlay = OV_NONE; });
    panel(px, py, pw, ph);
    cv->text(px + pw / 2, py + 16, "Menu", 24, C_TEXT, AL_CENTER, true);
    int lx = px + 30, rx = lx + cw + gap;
    int y = py + 60;
    auto b = [&](const std::string& l, std::function<void()> fn) { button(lx, y, cw, 40, l, true, fn, "", C_PANEL2, 16); y += 48; };
    b("Resume", [this] { overlay = OV_NONE; });
    b("Save Game (Ctrl+S)", [this] { saveGame(); });
    b("Load Game (Ctrl+L)", [this] { loadGame(); });
    b("How to Play (F1)", [this] { overlay = OV_HELP; helpScroll = 0; });
    b("Achievements", [this] { overlay = OV_ACHIEVEMENTS; achScroll = 0; });
    if (game && game->gameOver) b("Timeline", [this] { openTimeline(); });
    y = std::max(y + 8, py + ph - 16 - 2 * 48);
    b("Main Menu", [this] { overlay = OV_NONE; screen = SCR_TITLE; });
    b("Exit Game", [this] { quit = true; });
    // settings
    y = py + 60;
    uiScaleControl(rx, y, cw);
    y += 44;
    volumeControl(rx, y, cw, "Music", musicVol);
    y += 44;
    volumeControl(rx, y, cw, "Sound effects", sfxVol);
    y += 44;
    volumeControl(rx, y, cw, "Ambience", ambVol);
    y += 44;
    autosaveControl(rx, y, cw);
    y += 52;
    button(rx, y, cw, 40, std::string("Animations: ") + (animOn ? "On" : "Off"), true, [this] { animOn = !animOn; resetMotion(); },
           "Moving water, units gliding between tiles and combat effects. Turn off on slow computers.", C_PANEL2, 16);
    y += 48;
    button(rx, y, cw, 40, std::string("Fullscreen: ") + (fullscreen ? "On" : "Off"), true, [this] { fullscreen = !fullscreen; },
           "Fill the whole screen without a window frame (F11)", C_PANEL2, 16);
    y += 48;
    button(rx, y, cw, 40, std::string("Painted units: ") + (painted ? "On" : "Off"), !sprites.empty(), [this] { painted = !painted; },
           sprites.empty() ? std::string("The pictures (assets\\sprites, next to the game) are missing")
                           : std::string("Painted sprites instead of the drawn figures, with every people and tribe shown as its own species"), C_PANEL2, 16);
    y += 48;
    button(rx, y, cw, 40, std::string("Colour-blind colours: ") + (colourblind ? "On" : "Off"), true, [this] { colourblind = !colourblind; },
           "Give the peoples colours that stay distinct with every common kind of colour-blindness (and patterned lines on the Timeline graphs)", C_PANEL2, 16);
}

const char* GameUI::helpText() {
    return
        "THE STORY  The game begins in 2032, shortly before humanity wipes itself out in a global nuclear war in August 2034. "
        "You lead a band of primates. Survive the Fall, then build a new civilisation from the ashes.\n"
        "WINNING  Rebirth victory: research Rebirth and complete the Rebirth Project. Domination: control every original primate capital. "
        "Cultural: adopt 16 Traditions. Otherwise the highest score wins when time runs out.\n"
        "EVOLUTION  Your species starts unable to learn deliberately: it earns no science until it evolves an Enlarged Neocortex. Four kinds of "
        "evolutionary pressure fill four pools each turn: Social (cities, population, culture), Ecological (survival, territory, harsh lands, the "
        "nuclear winter), Conflict (war, battles, predators) and Mutation (fallout). On the Evolution screen (V) you choose which trait to evolve "
        "towards; it appears once your pools can pay for it. The language trunk (Neocortex, Gestures, Proto-Speech, Speech, Advanced Speech, "
        "Abstract Thought) is needed for science: Speech for Tribal technologies, Advanced Speech for Ancient ones, Abstract Thought for the rest. "
        "Four strands - Tool Brain, Social Brain, Predator Brain and the Mutant Line - each need their own kind of pressure, so a peaceful species "
        "will struggle to become predators. A species may commit to only two strands, and can only ever have one final adaptation.\n"
        "NOMADS  Your people begin as Roaming Bands. A band forages the land around it (one tile per member, plus one); foraged land is picked "
        "over and recovers slowly, so keep the band moving to fresh forest, jungle and grassland. A well-fed band grows to at most 8 members. Split "
        "a big band in two (G), or turn members into a War Party (R) or a Scout to guard and explore (you start with one, and can have only one at a time - the other species are far away, and meeting them takes a while). A band that "
        "walks into land nobody has seen finds it unpicked: it gains food for every new tile it sees, and wanderers who find a natural wonder "
        "before they settle make twice as much of it. Bands that go hungry lose members. Only once "
        "your species has evolved Speech and discovered Cultivation can a band settle (B) and found a city - the end of the wandering age.\n"
        "DIPLOMACY  Every civilisation has a personality and an opinion of you, built from visible reasons (borders, wars, gifts, treaties, "
        "the company you keep) - see them on the Diplomacy screen (D). Negotiate deals of gold, gold per turn, resources (shared for 30 turns), "
        "open borders, research pacts (+15% science each), declarations of friendship, defensive pacts (an attack on one brings in the other) "
        "and joining wars; the trade screen shows live whether they would accept, and 'What would it take?' adds the gold they want. "
        "Once a civilisation discovers Tribal Law its borders close: in peacetime other armies may not enter unless it opens its "
        "borders to them in a deal (each side opens its own). With Tribal Law you can also embargo a civilisation from the Diplomacy screen: "
        "no gold, resources or research pacts pass between you until you lift it. Making peace brings a treaty that forbids "
        "war for a while. Breaking a friendship by war is a betrayal everyone remembers. Rivals send you proposals - and demands - of their own.\n"
        "TRADE  With Currency your cities can train Caravans. Move one into a city of yours and choose Trade Route: it sets off for a city "
        "of yours or of another species you have met - overland up to 15 tiles, or by boat between ports - cities on the coast, a lake or a "
        "river - along coasts, lakes and rivers (Rafts), or across the ocean (Navigation). A route lasts 30 turns (longer at slower speeds), then the caravan comes home to be sent out again. Foreign routes earn gold (and "
        "science if they know things you don't) and give them a share; routes between your own cities bring food and production. Roads along "
        "the way make a route richer, the sea pays a bonus too, and trading partners like each other more. The number of routes is limited: one "
        "with Currency, one more each with Navigation, Banking, Industrialisation and Computing, and one for every two Markets. "
        "Caravans may cross closed borders. An embargo or a war ends every route between the two sides at once, and an enemy army or warship "
        "standing on a route plunders it.\n"
        "ROADS  Caravans wear a Worn Track along their routes. Gatherers build roads on your land or unclaimed land and upgrade them a level at a "
        "time: Worn Track, Dirt Road (Bartering), Cobblestone Road (Construction), Paved Road (Industrialisation) and Tarmac Road (Combustion). "
        "Moving between two road tiles costs two-thirds of the usual on a track, then a half, a third, a quarter and a sixth of a move. "
        "Cities count as roads. Roads serve everyone - including invaders.\n"
        "CANALS  From Mechanics on, a city can dig a canal: choose Build Canal in its list, then the tile on the map. It is dug one tile at a time, within three "
        "tiles of the city and inside your borders, starting at water, a river, a city or another canal; click several tiles to queue them. Every ship can use "
        "it, not only river boats, and a city it joins to the sea becomes a port. Each canal tile a city works gives +1 production and +1 gold. An ordinary canal cannot climb hills: Steam Power brings the Canal Lock (Build Lock), "
        "which carries a canal over a hill tile for about twice the work. In peacetime other peoples' "
        "warships need open borders to pass.\n"
        "RIVERS  Rivers run from the hills down to the sea and to lakes, and they are navigable. Dugout Canoes, War Galleys, Archer Galleys, "
        "Ironclads and River Gunboats (Steam Power, Coal) can sail up and down them; downstream, riding the current, costs two-thirds of a "
        "move. Ocean-going ships are too big for rivers. A city on a river is a port for river boats even far inland: it can build them and "
        "trade by water, and a river boat can carry troops deep inland. Waterfalls block the way. Land units fording a river - entering a "
        "river tile from the side - lose half a move, unless a road crosses it (a bridge). River tiles give +1 gold, and a city on or beside "
        "a river, lake or oasis has fresh water: +1 food. Rivers sometimes flood the cities on their banks.\n"
        "TERRAIN FEATURES  Floodplains (+2 food, +1 more when farmed) line rivers through dry land. Marshes are slow going and poor until a "
        "farm drains them. Oases give food and gold in the desert. Reefs feed coastal cities. The ash of a volcano makes the land around it "
        "fertile (+1 food, +1 production), but now and then it erupts, wrecking improvements and hurting anything nearby. Lakes are fresh "
        "water that coastal boats can sail. Each map also holds a few natural wonders: the first species to find one is inspired (culture "
        "and science), later finders less so, and a city that works one gets rich yields. Cities cannot be founded on them.\n"
        "NAVAL WARFARE  Coastal cities build ships: Dugout Canoes (Rafts), War Galleys (Bronze Working, needs Copper) and Archer Galleys "
        "(Archery) keep to coastal waters; Caravels (Navigation), Frigates (Gunpowder), Ironclads (Steam Power, Coal), Salvaged Destroyers "
        "(Combustion, Oil) and Salvaged Battleships (Motorised Warfare, Oil) cross the ocean. Ships move on water and dock in your own "
        "coastal cities, where they can share the tile with a land garrison. Melee ships ram ships and embarked units and can storm a "
        "coastal city; ranged ships bombard anything in range, including the shore. Land units at sea cannot fight, and are "
        "nearly helpless: a ship of their own age sinks them at a blow or two - escort them. "
        "Some coastal military-base ruins hold a warship that can be raised from the harbour.\n"
        "TRANSPORTS  Canoes and War Galleys carry 1 land unit, Caravels 2, Frigates 1 and Salvaged Freighters (Steam Power) 4. Move a land unit "
        "onto your ship's tile to board it (or press K in a harbour city); it sails with the ship and lands by moving onto an adjacent land tile. "
        "Units aboard cannot fight, and if the ship sinks they are lost.\n"
        "WALLS AND SIEGES  A city's Palisade (100), Stone Walls (+150), Castle (+120) and Bastion (+200) give it walls. While they stand, the city itself "
        "cannot be hurt or taken: siege engines, warships and bombers break walls at full strength, archers at a third, and foot and horse "
        "soldiers barely scratch them - and storming standing walls costs them dearly. Once breached, attacks strike the city's HP, and a "
        "melee unit takes it at 0. Broken walls stay broken until the city works on the Repair Walls project: like healing, each turn's production goes straight into the walls until they are whole - but rebuilding fallen walls costs three quarters of their building cost, and at most an eighth of them rises in a turn. It cannot be started while the city is under attack (it must go 3 turns without being hit, at normal speed), pauses if the city is hit again, and cannot be bought. The city banner shows walls (grey) above HP.\n"
        "CITY STRIKES  A city with standing walls can strike once a turn at an enemy soldier within 2 tiles that it can see. A red target "
        "appears above the banner (and the end-turn button reads City Can Strike): click it, then the enemy. Esc or right-click holds fire. "
        "A city without walls, or with its walls breached, cannot strike. It fires with the ranged strength of the best archers its people "
        "can train, plus a little for each wall (Palisade +2, Stone Walls +4, Castle +3, Bastion +7).\n"
        "SPOTTERS AND HILLS  Support units - the Spotter Tower (Construction), Observation Balloon (Chemistry) and Spotter Drone "
        "(Computing) - let archers, guns and siege engines on their tile or next to it fire 1 tile further. A spotter shares a tile with "
        "one soldier, never fights, and is captured if an enemy catches it alone. Archers and siege engines firing from hills onto lower "
        "ground (not hills or mountains) also reach 1 tile further; both bonuses add up. When you select one, its reach is shaded: red for "
        "its own range, gold for the extra.\n"
        "JUST WARS AND WAR CONDUCT  Every people has a war conduct score from -100 (peacekeeper) to +100 (warmonger), shown on the "
        "Diplomacy screen, and every other people's opinion of it follows. A war has a just cause if the enemy holds a city you founded "
        "(reclaim), holds a city taken from another living people (liberation), is at war with your friend or pact partner, is under World "
        "Council sanctions, or has gravely wronged you (retaliation) - the Declare War button shows which, if any. Wars without a just cause "
        "push you towards warmonger (+12, more for betraying a friend); reclaiming, liberating and defending count for peace. Taking back your own "
        "cities (-8) and handing others' back to them (-15) make you a peacekeeper. The score drifts back towards zero over time.\n"
        "THE MARCH TO WAR  Other species do not attack on a whim: they pick a city their army can reach, gather outside your borders, and declare "
        "war when they stand ready. Watch for troops massing nearby - your lookouts report those they can see. A war that nobody is fighting soon "
        "wearies both sides, and they will offer peace.\n"
        "THE AGES  Every technology belongs to an era, and none can be studied until every technology of the era two before it is known: no "
        "Kingdoms before all of the Ancient era is mastered. A research goal counts these in.\n"
        "THE ROUND WORLD  The map has no eastern or western edge: sail far enough and you come home from the other side. Take one unit all the "
        "way round - an ocean-going ship is best - and you have circumnavigated the world; the first people to do so are remembered for it. "
        "A ship under way shows how much of the circle it has completed.\n"
        "CONQUERED CITIES  When you take a city, choose its people's fate. Occupy: a third are lost; for 25 turns -30% Production and +1 "
        "unhappy (conduct +4). Enslave: most are kept; for 40 turns +20% Production, -25% Science and Culture and +3 or more unhappy - and "
        "while they are unhappy they may rise up and return to their old masters, far less often with military units in or beside the city "
        "(conduct +12). Genocide: four in five are killed; no unrest follows, but the world never forgets (conduct +35, lasting hatred). "
        "Liberate: a city first founded by another living people can be handed back to them. A city you founded is simply welcomed home.\n"
        "CITIES IN PEACE TREATIES  At war, the trade screen lists cities each side could cede (never a capital); a city can only "
        "change hands together with peace. Handing a city back to the people it was taken from counts as peacekeeping; taking land "
        "by treaty counts a little towards warmongering. Computer players ask for cities when they are winning, give back what they "
        "took when they are losing, and settle their own wars the same way.\n"
        "THE TREASURY AND UPKEEP  Before Currency your treasury is food. From your first city on, your people keep a small larder: 1 food a turn "
        "from each city, up to 15 and 5 more for each city - enough for a small army. Build a Food Cache anywhere and the limit is gone: "
        "from then on every city stores 1 food a turn, and 1 more for every 3 citizens (3% of the stores spoil each turn); Storehouses add 3 more. The stores pay your army and can be offered in any deal - above all to buy peace - and with "
        "Currency they become your first gold. Soldiers, ships, aircraft and spotters cost upkeep: 2 units, and 2 more per city, are free; "
        "each one beyond costs 1 a turn (more for the dearer units of later ages), from your first city on. If the treasury runs dry, the "
        "costliest units go home. Once you have money, buildings cost upkeep too: nothing for the simplest and for those that earn gold "
        "themselves, 1 a turn for most early ones, and more in every later age. A city with nothing left worth building can work on a never-ending project, turning a fifth of its production "
        "into treasury (Prosperity), Science (Scholarship, from Writing), Culture (Festivities, from Storytelling) or Faith (Offerings, from Symbols). "
        "With Currency, gold can also fund research (Tech screen): 5 gold for each point of science, up to a fifth of your own science a turn.\n"
        "SLAVES  Any deal can include a citizen of one of your cities (size 2 or more), who goes to work in the other side's capital - one "
        "citizen per city in a deal. It can buy peace when you have nothing else to give. Bonobos will have no part in it, and once the "
        "World Council passes the Abolition of Slavery, no one may trade in slaves again: slave-holders' freed slaves (up to 3) leave their "
        "capitals, and every people thinks less of those who traded in them.\n"
        "TRADING LAND  Where you share a border with another people, single tiles can change hands in any deal, for good - in war, only as part "
        "of a peace treaty. On the trade screen, use Choose on the map and click the tiles. A tile must touch the other side's land, lie within "
        "5 tiles of one of their cities, and not be right next to one of its owner's cities. Whatever stands on it goes with it, and so does its "
        "resource: strategic resources are worth the most, then luxuries, then crops and other bonus resources - and most of all to a people that "
        "has none of its own. Peoples with a strong sense of territory ask more for their land, and nobody sells land to an enemy in peacetime.\n"
        "AIR WARFARE  Flight brings Salvaged Fighters and Salvaged Bombers; Jet Engines brings Jet Fighters and Jet Bombers (both need Oil). "
        "Aircraft are based in your cities, up to 4 in each, and fly one mission a turn: select one and click an enemy within its range to strike "
        "it, or one of your cities within twice its range to rebase there. Bombers hit hardest, above all against cities. Fighters strike more "
        "weakly but rise to meet enemy air strikes within their range - one interception each per turn - and bombers caught by them suffer badly. "
        "Defended cities and modern troops and ships fire flak back at any aircraft that attacks them. Aircraft cannot be attacked on the ground, "
        "but if their city falls they are lost with it.\n"
        "UPGRADES  Inside your own territory, a unit can be refitted (U) as the best unit of its line you can train - for example "
        "Warband > Spear Troop > Iron Blades > Rifles > Infantry. With Currency it costs gold; before that, the refit is done in one of your "
        "cities and paid for from that city's stored production. Upgraded units keep their health.\n"
        "NUCLEAR WEAPONS  Nuclear Fission lets a city build a Nuclear Warhead (needs Uranium). Warheads wait in your silos: click the warhead "
        "count on the top bar, pick a tile within 12 of one of your cities and confirm. Everything next to the blast is destroyed, cities are "
        "wrecked, fallout spreads, your victims declare war and others who know you may join them.\n"
        "SHORTCUTS FOR LONG GAMES  Production queues: in the city screen, Shift+click an item (or press its + button) to add it to the "
        "queue; the city moves on to it when the current item is done, and clicking an item under Then: takes it out. Automate (J): a "
        "Gatherer digs ruins, improves the land your cities work and builds roads between them on its own. Roads (Y): it sees to the roads only, joining up your cities and upgrading every old road. "
        "Road to...: pick a city (or any place on the map) and it builds a road all the way there. Explore (Q): a scout or "
        "warship charts unknown lands and seas until nothing is left within reach. Any order you give takes the unit back. F11 (or the "
        "Menu) switches to fullscreen. Colour-blind colours (Menu, or the new-game screen) give every species a colour that stays "
        "distinct with each common kind of colour-blindness, and patterned lines on the Timeline graphs.\n"
        "NEW GAME OPTIONS  Besides map size, type, sea level, difficulty and speed you can choose how many rival species (up to 8 species "
        "in all) and minor tribes there are, and which victories count: Rebirth, Domination, Cultural, and the time limit (off: the game "
        "goes on as long as you like). The last species standing always wins.\n"
        "DIFFICULTY  Eight levels, from Newborn to Apex. On Newborn, Youngster and Forager rivals grow more slowly and seldom or never plan war on you, and your people work, "
        "learn, fight and smile more easily. Climber is an even footing against careless rivals; from there up only their skill grows: Pathfinder, Elder (the standard), "
        "Silverback and Apex. No level gives rivals anything for free.\n"
        "THE PALACE  Your people honour you by adding to your palace: for your first city, each new era, each wonder, each new height of "
        "population and your first victories in battle. Open it from the Empire screen, click a part - the Great Hall, towers, wings, "
        "gardens, courtyard or outer wall - and build or rebuild it in the style of any era your people have reached. It is purely for show.\n"
        "THE TIMELINE  When a game ends, the Timeline (from the victory screen or the Menu) replays the whole history of the world: the map "
        "turn by turn as borders spread and cities rise, change hands and fall, with the great events of each age - and graphs of every "
        "people's score, cities, population, land, gold, science, culture, faith, military strength, technologies and wonders. Space plays "
        "and pauses; the arrow keys step a turn.\n"
        "ACHIEVEMENTS  Earned across all your games and kept in your profile - see Achievements on the title screen or in the menu.\n"
                "DISASTERS  Wildfires, droughts, floods, epidemics, earthquakes, harsh winters, reactor leaks and predator migrations strike at random - "
        "but which ones depends on where you live: forests burn, coasts flood, crowded cities catch disease, ruined reactors leak. Each one hurts, "
        "and each one adds evolutionary pressure - a burst of points plus lingering pressure for a few turns.\n"
        "TIME  The calendar follows progress: while species are still evolving each turn spans thousands of years; once the leading species "
        "masters Advanced Speech, turns shrink era by era from about 50 years to 1. Hover over the date to see the current pace.\n"
        "THE RUINS  The Fall leaves ruined cities, towns, bases, labs and power plants. Each holds up to four layers of salvage - Scrap, Books, "
        "Machines and Data - that only become usable once you research Salvaging, Deciphering, Reverse Engineering and Computing. Move a Gatherer "
        "onto a ruin and press Excavate. Orange dots under a ruin are layers you can dig now. Ruins inside your borders also add Production and Science.\n"
        "FALLOUT  Radioactive tiles (yellow symbols) damage units and produce nothing. Fallout fades with time; Radiology lets Gatherers clean it.\n"
        "RESOURCES  Technologies reveal resources on the map: Copper (Digging), Tin (Bronze Working), Horses (Animal Taming), Iron (Smelting), "
        "Coal (Steam Power), Oil (Petrochemistry), Uranium (Radiology) and Gold Ore (Currency). A resource gives nothing until a Gatherer builds the improvement "
        "it needs, inside your borders: a Farm for Wheat, Rice and Maize; a Plantation for Wild Fruit, Cacao, Spices and Grapes; a Camp for Game, Furs and Honey; "
        "a Pasture for Horses; Fishing Boats for Fish and Pearls (send the Gatherer out onto the water); a Quarry for Stone; an Oil Well for Oil; and a Mine for "
        "metals, Coal, Salt, Gems and Uranium. An orange mark shows a resource of yours that lies idle. A city built on a resource uses it at once, and wandering "
        "bands eat wild food as they find it. If the improvement is destroyed, the resource is lost until it is rebuilt. Strategic resources in use unlock units and "
        "buildings - Copper plus Tin for the Bronze Phalanx, Horses for riders, Iron (or salvaged Scrap Metal) for Iron Blades, Coal for Factories, "
        "Oil for tanks. Farmed crops give extra food.\n"
        "GOLD  Your people only learn the value of money with the Currency technology. From then on cities earn Gold, used to buy items.\n"
        "CITIES  Your first cities are founded by bands; after that, cities train Elder Troops to found more. Click a city to choose what it builds. Cities grow with surplus food and claim land with culture.\n"
        "GREAT PRIMATES  Science, Production, Gold (and trade routes), Culture and battles won build up points towards Great Thinkers, "
        "Artisans, Merchants, Storytellers and Warleaders; when there are enough, one is born in your capital (the Advisors screen shows "
        "progress; each takes more points than the last). Select one to use their gift at once - Share Insight (Science), Masterwork "
        "(Production in the city they stand in; not the Rebirth Project), Trade Mission (Gold and goodwill in another people's city, +60 "
        "influence with a tribe), Great Tale (Culture and +2 Happiness in every city for a while) or Rally Troops (nearby troops heal and "
        "fight at +20%) - or Settle in City for a lasting +3 Science, Production or Culture or +4 Gold there. Great Primates can share a "
        "tile with any of your units. Patronage (on the Advisors screen): with Banking, gold can sponsor a Thinker, Artisan, Merchant or "
        "Storyteller; with Theology and a state religion, faith can call an Artisan, Storyteller or Warleader. The price rises with the era "
        "and with each one sponsored the same way, and does not touch the points towards the next birth.\n"
        "WORLD COUNCIL (N)  Called together by a people that knows Philosophy and has met every other living species - or, failing that, by the first with Mass Media; meets every 45 turns (standard speed). Each people has a "
        "delegate, plus one per allied tribe. Each session votes on two resolutions (the chair proposes one) - treaties, sanctions, calls for "
        "peace, and the Abolition of Slavery, which holds for ever - and every second session elects a chair. Being chair never wins the game, but gives 2 more delegates, a place on the agenda, "
        "+10% Culture and +1 Happiness everywhere, and four powers (each once a term): Mediate Peace, Council Levy, Emergency Sanctions, "
        "Censure. Self-serving use - and declaring war on a member or using a nuclear weapon while chair - is abuse of power; at 3 the chair "
        "may not stand for re-election. Vote and choose your chair on the Council screen before the session.\n"
        "RELIGION (H)  Shrines (+2 Faith), Temples (+4), Cathedrals (+6), natural wonders your cities work and holy cities give Faith. With "
        "Symbols and enough Faith you may found one of a few religions (the world has room for about half as many as there are peoples), "
        "choosing a follower belief for every city that follows it and a founder belief for your people; with Theology, enhance it with "
        "two more. Religions spread from city to city (within 10 tiles, stronger from holy cities, Temples and Cathedrals) and along trade "
        "routes; Missionaries, bought with Faith, preach in a city to win many followers at once. Faith also buys holy festivals (+2 "
        "Happiness everywhere) and can finish buildings - and units too, for a people whose zeal is 40 or more. But beware ZEAL: a people devoted too heavily to its faith resists ideas that "
        "contradict it, as religion has resisted science through history and still does. Zeal is the share of Faith in your Faith and "
        "Science (Faith counted double), plus the zeal of your faith's beliefs (Devout Masses, Holy Warriors, Orthodoxy, Inquisition add to it; "
        "Monastic Scribes and Natural Philosophy take from it), less 10 for Free Thought. Above 25, each point costs 3/4 of a percent of "
        "your Science, up to half.\n"
        "TUTORIAL AND ADVISORS  Choose Tutorial on the title screen (or switch it on when setting up a game) for a guided first game; "
        "it points at what to do and moves on when you have done it, and Skip tutorial turns it off. Your four advisors (Advisors, or A) "
        "suggest what to do next, most urgent first, with a button that takes you there; with advisor tips on they also speak up at the "
        "start of a turn when something needs you.\n"
        "MINOR TRIBES  Small one-city peoples of other primate species - lemurs, mandrills, tarsiers, howlers and more - live among the "
        "great powers (4, 6 or 8 by map size). They do not expand or seek victory; they defend their home and keep up with the technology "
        "most species know. Each is Cultured (Culture), Learned (Science), Mercantile (Gold), Maritime (Food) or Militant (gifts of troops). "
        "Every species has an influence with each tribe it has met: the first to meet them starts with 15; gifts of gold, trade routes to "
        "their home (+2 a turn) and doing what they ask - sending a trade route, or destroying beasts that trouble them (+40) - raise it; "
        "killing beasts near their home helps a little. Influence fades by 1 a turn. Friends (30+) receive the tribe's gift every turn. "
        "The species with the most influence, at least 60, is their ally: a double gift, the use of the tribe's luxuries and strategic "
        "resources, open passage, and the tribe's warriors join every war its ally fights. Declaring war on a tribe sets your influence "
        "there to -60 and makes the other tribes warier; conquering one alarms them more. Tribes talk peace after 10 turns unless their "
        "ally is at war with you. Manage them on the Tribes screen (I); a diamond beside a tribe's city name shows its kind, and a stripe "
        "beneath shows its ally's colour.\n"
        "HAPPINESS AND LUXURIES  Each city has a mood. Its first 5 citizens are content with nothing; every citizen beyond that is "
        "unhappy, as are the people of a large empire (1 more in every city per 4 cities beyond the first) and a people weary of war "
        "(fighting and losses build weariness; peace lets it fade). Luxuries make them happy: each kind you have - Honey, Cacao, Spices, "
        "Grapes, Salt, Pearls, Furs, Gems or Gold Ore, improved inside your borders or lent to you in a deal - adds 1 happiness in every city, so "
        "a second source of the same luxury adds nothing: trade it for another. Totems, Shrines, Markets, Temples, Arenas, Hospitals, "
        "Stadiums and Broadcast Towers make their city happier, the Festival Grounds wonder cheers every city, and so do the Mutual Grooming "
        "and Public Festivals traditions and any natural wonder in a city's lands. A city grows only while it has at least 1 happiness to spare. With 3 "
        "or more to spare (size 3+) it celebrates: +10% Food and Gold. Below 0 it is unhappy and stops growing; 3 or more short, "
        "it falls into unrest: no growth and -25% Production, Science, Culture and Gold. The face beside a city's name shows its mood.\n"
        "TRADITIONS AND BUILDINGS IN LINES  Traditions stand in five lines, and each asks for the one above it. Buildings of one kind follow on from "
        "each other in the same way: a Barracks needs a Training Ground in that city, a University a Knowledge Hut, a Bank a Counting House. The next "
        "step shows in the city's list as soon as you know how to build it, and can be queued behind the one it needs.\n"
        "COMBAT  Move a military unit onto an enemy to attack. Ranged units attack from a distance. Hills, forest, jungle and fortifying help defence. "
        "Capture cities by reducing their HP to zero with a melee unit. Beware the feral packs that roam the wastelands. Battles give units experience; each level brings a promotion of your choice (Z, or the Promote button) - a gold ring around a unit means one is waiting.\n"
        "CONTROLS  Left-click: select.  Right-click: move / attack.  Drag or arrow keys: scroll.  Wheel or +/-: zoom.  Enter: end turn.  "
        "Space: skip unit.  Tab: next unit.  B: settle / found city.  G: split band.  R: war party.  F: fortify.  S: sleep.  E: excavate.  X: decontaminate.  M: move mode.  C: centre on unit.  Z: promote.  "
        "T: technologies.  V: evolution.  P: traditions.  D: diplomacy.  I: tribes.  H: religion.  N: World Council.  O: empire overview.  A: advisors.  L: log (filter messages by kind there).  Ctrl+S / Ctrl+L: save / load (as many named saves as you like; three autosaves rotate, every 5 turns unless changed in the Menu).  F5 / F9: quicksave / quickload.  Ctrl + / Ctrl - / Ctrl 0: interface size.  Esc: menu / close.";
}

// Open How to Play at a section (its heading in capitals, e.g. "WALLS AND SIEGES")
void GameUI::openHelpAt(const std::string& heading) {
    overlay = OV_HELP;
    std::string t = helpText();
    size_t at = t.find(heading);
    helpScroll = 0;
    if (at == std::string::npos) return;
    int pw = std::min(1000, W - 40), y = 0;
    size_t st = 0;  // the same layout as renderHelp: a heading line, the wrapped text, a gap
    while (st < at) {
        size_t nl = t.find('\n', st);
        std::string para = t.substr(st, nl == std::string::npos ? std::string::npos : nl - st);
        st = nl == std::string::npos ? t.size() : nl + 1;
        size_t cut = para.find("  ");
        if (cut != std::string::npos) y += 22;
        y += (int)wrap(cut == std::string::npos ? para : para.substr(cut + 2), pw - 50, 14).size() * 19 + 10;
    }
    helpScroll = y;
}

void GameUI::renderHelp() {
    int top0 = screen == SCR_GAME ? TOP + 8 : 20;
    int pw = std::min(1000, W - 40), ph = H - top0 - 20;
    int px = (W - pw) / 2, py = top0;
    hot(0, 0, W, H, nullptr);
    panel(px, py, pw, ph, rgb(24, 28, 36));
    cv->text(px + 20, py + 14, "How to Play", 26, C_GOLD, AL_LEFT, true);
    button(px + pw - 40, py + 12, 28, 28, "X", true, [this] { overlay = OV_NONE; });
    int top = py + 56, viewH = ph - 70;
    Hot area{px, top, pw, viewH, nullptr, "", true};
    hots.push_back(area);
    // each section: its heading in gold, then its text
    std::string all = helpText();
    int y = 0;
    cv->clip(px + 1, top, pw - 2, viewH);
    size_t st = 0;
    while (st < all.size()) {
        size_t nl = all.find('\n', st);
        std::string para = all.substr(st, nl == std::string::npos ? std::string::npos : nl - st);
        st = nl == std::string::npos ? all.size() : nl + 1;
        size_t cut = para.find("  ");
        std::string head = cut == std::string::npos ? "" : para.substr(0, cut), rest = cut == std::string::npos ? para : para.substr(cut + 2);
        while (!head.empty() && head[0] == ' ') head.erase(0, 1);
        if (!head.empty()) {
            int hy = top - helpScroll + y;
            if (hy > top - 30 && hy < top + viewH) cv->text(px + 20, hy, head, 15, C_GOLD, AL_LEFT, true);
            y += 22;
        }
        for (auto& l : wrap(rest, pw - 50, 14)) {
            int ly = top - helpScroll + y;
            if (ly > top - 30 && ly < top + viewH) cv->text(px + 20, ly, l, 14, C_TEXT);
            y += 19;
        }
        y += 10;
    }
    cv->unclip();
    int total = y;
    helpScroll = std::clamp(helpScroll, 0, std::max(0, total - viewH + 10));
    if (total > viewH) {  // scroll bar
        int th = std::max(30, viewH * viewH / total);
        int ty = top + (viewH - th) * helpScroll / std::max(1, total - viewH + 10);
        cv->fillRect(px + pw - 14, top, 6, viewH, rgb(40, 46, 58));
        cv->fillRect(px + pw - 14, ty, 6, th, rgb(120, 136, 160));
        if (helpScroll < total - viewH) cv->text(px + pw / 2, py + ph - 20, "Scroll for more", 12, C_DIM, AL_CENTER);
    }
}

void GameUI::renderLog() {
    Game& g = *game;
    int pw = std::min(820, W - 40), ph = H - TOP - 40;
    int px = (W - pw) / 2, py = TOP + 14;
    panel(px, py, pw, ph);
    cv->text(px + 20, py + 14, "Event Log", 24, C_TEXT, AL_LEFT, true);
    button(px + pw - 40, py + 12, 28, 28, "X", true, [this] { overlay = OV_NONE; });
    Hot area{px, py, pw, ph, nullptr, "", true};
    hots.push_back(area);
    // category filters: what the log lists, and what pops up on the map
    auto chips = [&](int y, const char* label, int& mask, const char* tipVerb) {
        cv->text(px + 20, y + 5, label, 13, C_DIM);
        int x = px + 130;
        for (int c = 0; c < NC_COUNT; c++) {
            bool on = mask & (1 << c);
            int w = cv->textWidth(noteCatName(c), 12, true) + 30;
            { Color bc = on ? darken(noteCatColor(c), 0.45f) : C_PANEL2; cv->fillRoundRectGrad(x, y, w, 24, 6, bc, bc, on ? 255 : 180); }
            cv->fillRect(x + 6, y + 8, 8, 8, on ? noteCatColor(c) : darken(noteCatColor(c), 0.5f));
            cv->text(x + 19, y + 5, noteCatName(c), 12, on ? C_TEXT : C_DIM, AL_LEFT, true);
            int bit = 1 << c;
            int* m = &mask;
            hot(x, y, w, 24, [m, bit] { *m ^= bit; }, std::string(on ? "Hide " : "Show ") + noteCatName(c) + " messages " + tipVerb);
            x += w + 6;
        }
    };
    chips(py + 50, "Show in log:", logMask, "in this log");
    chips(py + 80, "Pop up on map:", noteMask, "as messages on the map");
    std::vector<int> rows;
    for (int i = (int)g.log.size() - 1; i >= 0; i--)
        if (logMask & (1 << g.log[i].cat)) rows.push_back(i);
    int y = py + 116;
    int maxLines = (ph - 130) / 18;
    logScroll = std::clamp(logScroll, 0, std::max(0, (int)rows.size() - maxLines));
    if (rows.empty()) cv->text(px + pw / 2, y + 20, "No messages in the chosen categories.", 13, C_DIM, AL_CENTER);
    for (int r = logScroll, n = 0; r < (int)rows.size() && n < maxLines; r++, n++) {
        const Notification& no = g.log[rows[r]];
        cv->fillRect(px + 20, y + 3, 4, 12, noteCatColor(no.cat));
        std::string s = "T" + std::to_string(no.turn) + ": " + no.text;
        while (s.size() > 4 && cv->textWidth(s, 13) > pw - 50) s = s.substr(0, s.size() - 4) + "..";
        cv->text(px + 30, y, s, 13, no.turn == g.turn ? C_TEXT : C_DIM);
        int nx = no.x, ny = no.y;
        if (nx >= 0) hot(px + 20, y, pw - 40, 18, [this, nx, ny] { centerOn(nx, ny); overlay = OV_NONE; });
        y += 18;
    }
}

// ============================================================ popups & the Fall
void GameUI::closePopup() {
    if (game && !game->popups.empty() && game->popups.front().kind == POP_DEAL) game->answerOffer(game->popups.front().deal, false);  // no answer = no
    if (game && !game->popups.empty() && game->popups.front().kind == POP_CAPTURE) {  // no answer = occupy
        int cid = game->popups.front().city;
        if (cid >= 0 && cid < (int)game->cities.size()) game->cities[cid].fateOpen = false;
    }
    if (game && !game->popups.empty()) game->popups.erase(game->popups.begin());
    if (game && !game->popups.empty()) {
        const Popup& p = game->popups.front();
        if (p.x >= 0) centerOn(p.x, p.y);
    }
}

void GameUI::renderPopup() {
    Game& g = *game;
    const Popup& p = g.popups.front();
    hot(0, 0, W, H, nullptr);
    bool big = p.kind == POP_NUKE || p.kind == POP_INTRO || p.kind == POP_VICTORY || p.kind == POP_DEFEAT;
    int pw = big ? std::min(760, W - 40) : std::min(560, W - 40);
    int textW = pw - 40 - (p.kind == POP_NUKE ? 170 : 0);
    auto lines = wrap(p.body, textW, 15);
    int ph = 132 + (int)lines.size() * 21;
    if (p.kind == POP_VICTORY || p.kind == POP_DEFEAT) ph += 30 + g.numMajors() * 20;
    if (p.kind == POP_NUKE) ph = std::max(ph, 330);
    int px = (W - pw) / 2, py = std::max(TOP + 10, (H - ph) / 2);
    Color head = p.kind == POP_NUKE ? rgb(150, 50, 30) : p.kind == POP_WAR ? rgb(140, 40, 40) : p.kind == POP_VICTORY ? rgb(150, 120, 40) :
                 p.kind == POP_DEFEAT ? rgb(80, 40, 40) : p.kind == POP_RUIN ? rgb(130, 84, 40) : p.kind == POP_TECH ? rgb(40, 80, 130) : p.kind == POP_EVOLUTION ? rgb(40, 110, 70) : p.kind == POP_DISASTER ? rgb(150, 70, 20) : p.kind == POP_SETTLE ? rgb(150, 112, 40) : p.kind == POP_DEAL ? rgb(60, 90, 120) : p.kind == POP_NATURAL ? rgb(40, 104, 96) : p.kind == POP_GREAT ? rgb(120, 92, 30) : p.kind == POP_CAPTURE ? rgb(120, 60, 40) : p.kind == POP_ERA ? rgb(130, 100, 30) : rgb(56, 70, 92);
    cv->fillRectA(0, TOP, W, H - TOP, rgb(0, 0, 0), 70);  // dim the world behind
    if (p.kind == POP_DEAL && p.deal >= 0 && p.deal < (int)g.offers.size())
        for (auto& it : g.offers[p.deal].items) if (it.kind == DI_TILE) outlineTile(it.value, rgb(255, 220, 90), 80, 4);  // the land in question
    for (int k = 4; k >= 1; k--) cv->fillRoundRectGrad(px - k * 2 + 3, py - k * 2 + 6, pw + k * 4, ph + k * 4, 10 + k * 2, rgb(0, 0, 0), rgb(0, 0, 0), 30);
    cv->fillRoundRectGrad(px, py, pw, ph, 10, rgb(36, 41, 52), rgb(16, 19, 25));
    cv->fillRoundRectGrad(px, py, pw, 46, 10, lighten(head, 0.22f), darken(head, 0.7f));
    cv->fillRectGrad(px, py + 36, pw, 10, darken(head, 0.78f), darken(head, 0.7f));  // square the header's lower corners
    cv->lineA(px + 10, py + 1, px + pw - 11, py + 1, rgb(255, 255, 255), 1, 70);
    cv->roundRect(px, py, pw, ph, 10, lighten(head, 0.3f), 2);
    cv->text(px + 20, py + 11, p.title, 22, rgb(255, 245, 230), AL_LEFT, true);
    int tx = px + 20;
    if (p.kind == POP_NUKE) {
        // mushroom cloud illustration
        int mx = px + 95, my = py + 250;
        cv->fillRect(mx - 70, my, 140, 30, rgb(60, 40, 30));
        cv->fillRect(mx - 14, my - 120, 28, 120, rgb(170, 110, 80));
        for (int k = 0; k < 6; k++) cv->fillCircle(mx - 50 + k * 20, my - 130 - (k % 2) * 10, 30, rgb(190, 120, 80));
        cv->fillCircle(mx, my - 150, 36, rgb(230, 160, 90));
        cv->fillCircle(mx, my - 150, 18, rgb(255, 220, 140));
        cv->fillRect(mx - 60, my - 70, 120, 14, rgb(200, 130, 90));
        tx = px + 190;
    }
    int y = py + 62;
    for (auto& l : lines) { cv->text(tx, y, l, 15, C_TEXT); y += 21; }
    if (p.kind == POP_VICTORY || p.kind == POP_DEFEAT) {
        y += 10;
        std::vector<int> order;
        for (int c = FIRST_PRIMATE_CIV; c < (int)g.civs.size(); c++) if (!g.civs[c].minor) order.push_back(c);
        std::sort(order.begin(), order.end(), [&](int a, int b) { return g.score(a) > g.score(b); });
        for (int c : order) {
            cv->fillCircle(tx + 8, y + 8, 7, civColor(c));
            cv->text(tx + 24, y, g.civs[c].name + (g.civs[c].alive ? "" : " (destroyed)"), 14, c == g.player ? C_GOLD : C_TEXT, AL_LEFT, c == g.player);
            cv->text(tx + 330, y, std::to_string(g.score(c)), 14, C_TEXT, AL_RIGHT, true);
            y += 20;
        }
        button(px + pw - 540, py + ph - 52, 150, 38, "Timeline", true, [this] { closePopup(); openTimeline(); }, "Replay the whole game and see how every people fared",
               rgb(110, 90, 40), 15);
        button(px + pw - 380, py + ph - 52, 170, 38, "Continue Playing", true, [this] { closePopup(); }, "", rgb(50, 90, 60), 15);
        button(px + pw - 200, py + ph - 52, 180, 38, "Main Menu", true, [this] { closePopup(); screen = SCR_TITLE; }, "", C_PANEL2, 15);
        return;
    }
    if (p.kind == POP_CAPTURE) {
        int cid = p.city;
        const City* cp = cid >= 0 && cid < (int)g.cities.size() ? &g.cities[cid] : nullptr;
        bool open = cp && cp->alive && cp->fateOpen && cp->owner == g.player;
        bool lib = open && g.canLiberate(*cp);
        int n = lib ? 4 : 3, bw = (pw - 40 - (n - 1) * 10) / n;
        int pop0 = cp ? std::max(1, cp->capturedPop) : 1;
        struct Choice { int fate; const char* label; std::string tip; Color col; };
        std::vector<Choice> ch = {
            {FATE_OCCUPY, "Occupy", "Keep " + std::to_string(std::max(1, pop0 - (pop0 + 2) / 3)) + " of " + std::to_string(pop0) +
                                        " citizens. For 25 turns: -30% Production and +1 unhappy. War conduct +4.", rgb(70, 90, 120)},
            {FATE_ENSLAVE, "Enslave", "Keep " + std::to_string(std::max(1, pop0 - (pop0 + 5) / 6)) + " of " + std::to_string(pop0) +
                                          " as slaves. For 40 turns: +20% Production, -25% Science and Culture, +3 or more unhappy - and they may rise up "
                                          "unless you keep a strong garrison. War conduct +12; their people and others resent it.", rgb(120, 80, 40)},
            {FATE_GENOCIDE, "Genocide", "Kill all but " + std::to_string(std::max(1, pop0 / 5)) + " of " + std::to_string(pop0) +
                                            ". No unrest follows, but every people who knows of it will hate you for generations, and your own people "
                                            "are sickened. War conduct +35.", rgb(110, 30, 30)},
        };
        if (lib) {
            int to = cp->origOwner;
            ch.push_back({FATE_LIBERATE, "Liberate", "Return " + cp->name + " to " + (g.civs[to].minor ? g.tribeTitle(to) : "the " + g.civs[to].name) +
                                                         ", who founded it. They will be grateful, and the world will see you as a peacekeeper. War conduct -15.",
                          rgb(50, 110, 70)});
        }
        int bx2 = px + 20;
        for (auto& c2 : ch) {
            int f = c2.fate;
            button(bx2, py + ph - 52, bw, 38, c2.label, open, [this, cid, f] {
                Game& gg = *game;
                if (cid >= 0 && cid < (int)gg.cities.size()) gg.chooseCityFate(gg.cities[cid], f);
                closePopup();
            }, c2.tip, c2.col, 15);
            bx2 += bw + 10;
        }
        return;
    }
    if (p.kind == POP_DEAL) {
        int di = p.deal, land = -1;
        if (di >= 0 && di < (int)g.offers.size()) for (auto& it : g.offers[di].items) if (it.kind == DI_TILE) land = it.value;
        if (land >= 0)
            button(px + 20, py + ph - 52, 150, 38, "Show the Land", true, [this, land, py] {
                centerOn(land % game->W, land / game->W);
                camY += H / 2 - (TOP + py) / 2;  // above this window
                clampCamera();
            }, "See the land in question on the map, above this window", C_PANEL2, 15);
        button(px + pw - 300, py + ph - 52, 130, 38, "Accept", true, [this, di] { game->answerOffer(di, true); closePopup(); }, "", rgb(50, 100, 60), 16);
        button(px + pw - 160, py + ph - 52, 140, 38, "Decline", true, [this] { closePopup(); }, "(Esc)", rgb(110, 50, 44), 16);
        return;
    }
    if (p.x >= 0) {
        int gx = p.x, gy = p.y;
        button(px + pw - 260, py + ph - 52, 110, 38, "Go There", true, [this, gx, gy] { closePopup(); centerOn(gx, gy); }, "", C_PANEL2, 15);
    }
    button(px + pw - 140, py + ph - 52, 120, 38, "Continue", true, [this] { closePopup(); }, "(Enter)", rgb(60, 80, 110), 16);
}

void GameUI::renderNuke() {
    Game& g = *game;
    int t = nukeT;
    int fade = t <= NUKE_LEN - NUKE_FADE ? 255 : std::max(0, 255 * (NUKE_LEN - t) / NUKE_FADE);  // fades out to the world beneath
    // screen flashes, then fireballs on every human site that is on screen
    for (auto& s : g.sites) {
        int sx, sy;
        tileCenter(s.x, s.y, sx, sy);
        if (sx < -300 || sy < -300 || sx > W + 300 || sy > H + 300) continue;
        int delay = (int)((s.x * 37 + s.y * 91) % 900);
        int lt = t - delay;
        if (lt < 0) continue;
        double k = std::min(1.0, lt / 1600.0);
        int big = s.type == RUIN_CITY ? hs * 3 : hs * 2;
        int r = (int)(big * (0.3 + k));
        drawFireball(sx, sy, r, k, fade);
        if (lt > 600) drawMushroom(sx, sy, big, std::min(lt - 600, 2400) * big / 1600, lt, fade);  // rising mushroom
    }
    if (t < 350) cv->fillRect(0, 0, W, H, blend(rgb(255, 255, 255), rgb(255, 230, 200), t / 350.0f));
    int ts = std::min(64, W / 16);
    cv->textA(W / 2 + 3, H / 3 + 3, "AUGUST 2034", ts, rgb(0, 0, 0), AL_CENTER, true, fade);
    cv->textA(W / 2, H / 3, "AUGUST 2034", ts, rgb(255, 220, 180), AL_CENTER, true, fade);
    if (t > 800) cv->textA(W / 2, H - 40, "Click to skip", 14, rgb(255, 236, 214), AL_CENTER, false, fade * 2 / 3);
    hot(0, 0, W, H, [this] { skipNuke(); }, "");
}

// ============================================================ actions
int GameUI::nextUnitNeedingOrders(int after) const {
    const Game& g = *game;
    int n = (int)g.units.size();
    for (int k = 1; k <= n; k++) {
        int i = ((after < 0 ? -1 : after) + k) % n;
        if (i < 0) i += n;
        const Unit& u = g.units[i];
        if (u.alive && u.owner == g.player && g.unitNeedsOrders(u)) return i;
    }
    return -1;
}

void GameUI::selectUnit(int id, bool center) {
    selUnit = id;
    moveMode = false;
    disbandArm = -1;
    if (id < 0 || !game) return;
    const Unit& u = game->units[id];
    if (u.owner == game->player) selectSound(u);
    int sx, sy;
    tileCenter(u.x, u.y, sx, sy);
    if (center || sx < 80 || sy < TOP + 60 || sx > W - 330 || sy > H - 200) centerOn(u.x, u.y);
}

void GameUI::afterUnitAction() {
    Unit* u = sel();
    moveMode = false;
    disbandArm = -1;
    if (!u || u->moves <= 0 || u->order != ORD_NONE) {
        int n = nextUnitNeedingOrders(selUnit);
        if (n >= 0) selectUnit(n, false);
        else if (u && !u->alive) selUnit = -1;
    }
}

void GameUI::unitCommand(char cmd) {
    Unit* up = sel();
    if (!up || up->owner != game->player) return;
    Unit& u = *up;
    Game& g = *game;
    if (cmd == 'J' || cmd == 'Q' || cmd == 'Y') {  // standing orders: switch on (and act at once), or off
        int mode = cmd == 'J' ? 1 : cmd == 'Y' ? 3 : 2;
        const UnitDef& d = g_units[u.type];
        if (mode != 2 && d.cls != UnitClass::Worker) return;
        if (mode == 2 && !(d.cls == UnitClass::Recon || (d.naval() && d.military()))) return;
        if (u.autoMode == mode) { u.autoMode = 0; u.order = ORD_NONE; return; }
        u.autoMode = (uint8_t)mode;
        u.order = ORD_NONE;
        g.autoUnits(g.player);
        g.updateVisibility(g.player);
        afterUnitAction();
        return;
    }
    if (cmd != 'C') u.autoMode = 0;  // any other order takes the unit back
    switch (cmd) {
        case 'B':
            if (g_units[u.type].cls == UnitClass::Band) {
                int cid = g.settleBand(u);
                if (cid < 0) return;
                g.updateVisibility(g.player);
                selUnit = -1;
                openCity(cid);
                return;
            }
            if (g_units[u.type].cls == UnitClass::Settler && u.moves > 0 && g.canFoundAt(u.owner, u.x, u.y)) {
                int cid = g.foundCity(u.owner, u.x, u.y);
                g.killUnit(g.units[selUnit]);
                g.updateVisibility(g.player);
                selUnit = -1;
                openCity(cid);
                return;
            }
            return;
        case 'G': if (!g.splitBand(u)) return; break;
        case 'U': if (!g.upgradeUnit(u)) return; break;
        case 'K':
            if (u.carrier >= 0) { if (!g.leaveShip(u)) { toast = "There is no room ashore here"; toastMs = 2000; return; } }
            else if (!g.boardShip(u)) return;
            break;
        case 'R': if (!g.raiseWarParty(u)) return; break;
        case 'F': if (g_units[u.type].military() && !g_units[u.type].air()) { u.order = ORD_FORTIFY; } break;
        case 'S': u.order = ORD_SLEEP; break;
        case 'W': u.order = ORD_NONE; return;
        case ' ': u.order = ORD_SKIP; break;
        case 'E': if (g.excavateTier(u) >= 0 && u.moves > 0) g.startExcavate(u); else return; break;
        case 'X': if (g.canDecon(u) && u.moves > 0) g.startDecon(u); else return; break;
        case 'D': g.killUnit(u); selUnit = -1; break;
    }
    afterUnitAction();
}

void GameUI::clickMap(int tx, int ty) {
    Game& g = *game;
    if (strikeCity >= 0) {
        City& sc = g.cities[strikeCity];
        std::string why;
        if (g.cityStrikeTarget(sc, tx, ty, &why)) {
            g.cityStrike(sc, tx, ty);
            g.updateVisibility(g.player);
            strikeCity = -1;
        } else if (tx == sc.x && ty == sc.y) cancelStrike();
        else { toast = why; toastMs = 2200; }
        return;
    }
    if (nukeMode) {
        std::string why;
        if (g.canNukeAt(g.player, tx, ty, &why)) { nukeArmX = tx; nukeArmY = ty; nukeMode = false; }
        else { toast = why; toastMs = 2500; }
        return;
    }
    if (roadFor >= 0 && roadFor == selUnit && sel() && game->civs[game->player].explored[game->idx(tx, ty)] && !game->isWater(tx, ty) && !game->at(tx, ty).mountain) {
        orderRoadTo(tx, ty);
        return;
    }
    if (moveMode && sel()) {
        Unit& u = *sel();
        u.autoMode = 0;
        g.orderMoveOrAttack(u, tx, ty);
        g.updateVisibility(g.player);
        moveMode = false;
        if (u.alive && u.moves <= 0) afterUnitAction();
        return;
    }
    if (!g.civs[g.player].explored[g.idx(tx, ty)]) { selUnit = -1; return; }
    std::vector<int> mine;
    for (auto& u : g.units)
        if (u.alive && u.owner == g.player && u.x == tx && u.y == ty) mine.push_back(u.id);
    City* c = g.cityAt(tx, ty);
    if (!mine.empty()) {
        Unit* cur = sel();
        if (cur && cur->x == tx && cur->y == ty) {
            if (mine.size() > 1) {
                int next = mine[0] == selUnit ? mine[1] : mine[0];
                selectUnit(next, false);
                return;
            }
            if (c && c->owner == g.player) { openCity(c->id); return; }
            return;
        }
        // prefer a unit that needs orders
        int pick = mine[0];
        for (int id : mine) if (g.unitNeedsOrders(g.units[id])) { pick = id; break; }
        selectUnit(pick, false);
        return;
    }
    if (c && c->owner == g.player) { openCity(c->id); return; }
    selUnit = -1;
}

void GameUI::rightClickMap(int tx, int ty) {
    Game& g = *game;
    if (strikeCity >= 0) { cancelStrike(); return; }
    Unit* u = sel();
    if (!u || u->owner != g.player) return;
    u->autoMode = 0;
    g.orderMoveOrAttack(*u, tx, ty);
    g.updateVisibility(g.player);
    moveMode = false;
    if (!u->alive || u->moves <= 0) afterUnitAction();
}

void GameUI::endTurnNow() {
    Game& g = *game;
    if (g.gameOver && g.winner < 0) return;  // defeated
    overlay = overlay == OV_CITY ? OV_NONE : overlay;
    // hotseat: each human takes a turn in civ order; after the last, the world moves on
    bool hotseat = hotseatGame();
    if (hotseat) rememberView();
    int next = hotseat ? g.nextHuman(g.player) : -1;
    if (next >= 0) {
        g.switchPlayer(next);
        strikeCity = -1;
        moveMode = false;
        disbandArm = -1;
        nukeMode = false;
        beginHandover();
        return;
    }
    g.endTurn();
    if (hotseat) {
        int first = g.nextHuman(FIRST_PRIMATE_CIV - 1);
        if (first >= 0 && g.numHumans() > 1) {
            g.switchPlayer(first);
            beginHandover();
        }
    }
    moveMode = false;
    disbandArm = -1;
    nukeMode = false;
    nukeArmX = nukeArmY = -1;
    strikeCity = -1;
    for (auto& b : g.blasts)
        if (g.civs[g.player].explored[g.idx(b.x, b.y)]) { startBlast(b.x, b.y); break; }
    g.blasts.clear();
    pollAchievements();
    if (g.nukeAnimPending) {
        g.nukeAnimPending = false;
        nukeT = 0;
        // look at the human city nearest to our people
        int ax = -1, ay = -1;
        for (auto& c : g.cities) if (c.alive && c.owner == g.player) { ax = c.x; ay = c.y; break; }
        if (ax < 0) for (auto& u : g.units) if (u.alive && u.owner == g.player) { ax = u.x; ay = u.y; break; }
        const HumanSite* best = nullptr;
        for (auto& s : g.sites)
            if (s.type == RUIN_CITY && (!best || g.dist(s.x, s.y, ax, ay) < g.dist(best->x, best->y, ax, ay))) best = &s;
        if (best) {
            int midX = g.wrapX(best->x + (ax >= 0 ? g.wrapDx(best->x, ax) / 2 : 0)), midY = ay >= 0 ? (best->y + ay) / 2 : best->y;
            hs = std::max(22, hs - 8);
            centerOn(midX, midY);
        }
    }
    selUnit = -1;
    int n = nextUnitNeedingOrders(-1);
    if (n >= 0) selectUnit(n, false);
    if (autosaveEvery > 0 && g.turn % autosaveEvery == 0) autosave();
    if (!g.popups.empty() && g.popups.front().x >= 0 && nukeT < 0) centerOn(g.popups.front().x, g.popups.front().y);
}

void GameUI::saveGame() {
    if (!game) return;
    openSaveLoad(1);
}

void GameUI::loadGame() { openSaveLoad(0); }

bool GameUI::loadFrom(const std::string& path) {
    boxT = -1;
    std::unique_ptr<Game> g(new Game());
    if (!g->load(path)) {
        toast = "Could not load that saved game";
        toastMs = 2500;
        return false;
    }
    game = std::move(g);
    boxPlayed = game->cassandraTurn >= 0;  // already seen before it was saved
    resetMotion();
    screen = SCR_GAME;
    overlay = OV_NONE;
    selUnit = selCity = -1;
    nukeT = -1;
    game->updateAllVisibility();
    Civ& me = game->civs[game->player];
    if (me.capital >= 0) centerOn(game->cities[me.capital].x, game->cities[me.capital].y);
    int n = nextUnitNeedingOrders(-1);
    if (n >= 0) selectUnit(n, me.capital < 0);
    handover = false;
    views.clear();
    seenLog.clear();
    turnMsLeft = -1;
    if (game->numHumans() > 1) beginHandover();
    toast = "Game loaded";
    toastMs = 2000;
    return true;
}

// ============================================================ input
void GameUI::mouseDown(int x, int y, int button) {
    mouseX = x; mouseY = y;
    if (button == MOUSE_LEFT) {
        dragging = true;
        dragMoved = false;
        dragSX = x; dragSY = y;
        dragCamX = overlay == OV_TECH ? techScroll : camX;
        dragCamY = camY;
        minimapDrag = screen == SCR_GAME && game && x >= mmX && y >= mmY && x < mmX + mmW && y < mmY + mmH && overlay != OV_TECH;
    }
}

void GameUI::mouseMove(int x, int y) {
    mouseX = x; mouseY = y;
    if (screen != SCR_GAME || !game) return;
    if (dragging) {
        if (std::abs(x - dragSX) + std::abs(y - dragSY) > 6) dragMoved = true;
        if (dragMoved) {
            if (minimapDrag) {
                int tx = (int)((x - mmX) / mmScale), ty = (int)((y - mmY) / mmScale);
                centerOn(std::clamp(tx, 0, game->W - 1), std::clamp(ty, 0, game->H - 1));
            } else if (overlay == OV_TECH) {
                techScroll = (int)dragCamX - (x - dragSX);
            } else if (overlay == OV_NONE || overlay == OV_CITY || overlay == OV_LAND || overlay == OV_CANAL) {
                camX = dragCamX - (x - dragSX);
                camY = dragCamY - (y - dragSY);
                clampCamera();
            }
        }
    }
    int tx, ty;
    if (pickTile(x, y, tx, ty)) { hoverX = tx; hoverY = ty; }
    else hoverX = hoverY = -1;
}

void GameUI::mouseUp(int x, int y, int button) {
    mouseX = x; mouseY = y;
    bool wasDrag = dragging && dragMoved;
    dragging = false;
    if (splashOn()) { skipSplash(); return; }
    if (button == MOUSE_LEFT && wasDrag) return;
    if (screen == SCR_GAME && game && handover) {
        for (int i = (int)hots.size() - 1; i >= 0; i--)  // the handover screen's own buttons (save, menu)
            if (hots[i].fn && x >= hots[i].x && y >= hots[i].y && x < hots[i].x + hots[i].w && y < hots[i].y + hots[i].h) {
                auto fn = hots[i].fn;
                fn();
                return;
            }
        return;
    }
    if (screen == SCR_GAME && game && nukeT >= 0) {
        skipNuke();
        return;
    }
    if (screen == SCR_GAME && game && boxT >= 0) {  // a click skips the blue box
        boxT = -1;
        return;
    }
    if (screen == SCR_SETUP && button == MOUSE_LEFT) nameEditing = -1;  // a click elsewhere ends typing (the name box sets it again)
    // UI hotspots, top-most first
    for (int i = (int)hots.size() - 1; i >= 0; i--) {
        const Hot& h = hots[i];
        if (h.wheelArea) continue;
        if (x >= h.x && y >= h.y && x < h.x + h.w && y < h.y + h.h) {
            if (button == MOUSE_LEFT && h.fn) {
                auto fn = h.fn;  // copy: the callback may rebuild state
                if (!h.silent) sfx(Sfx::Click, 0.45f, x);
                fn();
            }
            return;
        }
    }
    if (screen != SCR_GAME || !game || !game->popups.empty()) return;
    int tx, ty;
    if (!pickTile(x, y, tx, ty)) return;
    if (overlay == OV_CITY) {
        if (button == MOUSE_LEFT) overlay = OV_NONE;
        return;
    }
    if (overlay == OV_CANAL) {
        if (button == MOUSE_LEFT) pickCanal(game->idx(tx, ty));
        else if (button == MOUSE_RIGHT) openCity(canalCity);
        return;
    }
    if (overlay == OV_LAND) {
        if (button == MOUSE_LEFT) toggleLand(game->idx(tx, ty));
        else if (button == MOUSE_RIGHT) overlay = OV_TRADE;
        return;
    }
    if (overlay != OV_NONE) return;
    if (button == MOUSE_LEFT) clickMap(tx, ty);
    else if (button == MOUSE_RIGHT) rightClickMap(tx, ty);
}

void GameUI::wheel(int x, int y, int delta) {
    mouseX = x; mouseY = y;
    auto inside = [&](const Hot& h) { return x >= h.x && y >= h.y && x < h.x + h.w && y < h.y + h.h; };
    for (int i = (int)hots.size() - 1; i >= 0; i--) {
        if (!hots[i].wheelArea || !inside(hots[i])) continue;
        if (overlay == OV_TECH) techScroll -= delta * 120;
        else if (overlay == OV_LOG) logScroll -= delta * 3;
        else if (overlay == OV_HELP) helpScroll -= delta * 60;
        else if (overlay == OV_SAVELOAD) slScroll = std::max(0, slScroll - delta);
        else if (overlay == OV_ACHIEVEMENTS) achScroll -= delta * 60;
        else if (overlay == OV_TRIBES) tribeScroll -= delta * 60;
        else if (overlay == OV_EMPIRE) empireScroll -= delta * 48;
        else if (overlay == OV_ROUTES) routeScroll -= delta;
        else listScroll -= delta * 60;
        return;
    }
    for (auto& h : hots) if (inside(h)) return;  // over some UI element
    if (screen != SCR_GAME || !game) return;
    if (overlay != OV_NONE && overlay != OV_CITY && overlay != OV_LAND && overlay != OV_CANAL) return;
    int old = hs;
    hs = std::clamp(hs + delta * 4, minZoom(), 64);
    if (hs == old) return;
    double wx = (x + camX) / old, wy = (y + camY) / old;
    camX = wx * hs - x;
    camY = wy * hs - y;
    clampCamera();
}

void GameUI::adjustUiScale(int dir) {
    if (dir == 0) uiScalePct = 100;
    else uiScalePct = std::max(UI_SCALE_MIN, std::min(UI_SCALE_MAX, uiScalePct + dir * UI_SCALE_STEP));
    toast = "Interface size " + std::to_string(uiScalePct) + "%";
    toastMs = 1500;
}

void GameUI::charInput(unsigned ch) {
    if (overlay == OV_SAVELOAD && slMode == 1) {  // naming a save
        if (ch >= 32 && ch < 127 && slName.size() < 40 && std::string("\\/:*?\"<>|").find((char)ch) == std::string::npos) slName += (char)ch;
        slConfirm.clear();
        return;
    }
    if (screen != SCR_SETUP || nameEditing < 0 || nameEditing >= 4) return;
    std::string& n = setupNames[nameEditing];
    if (ch >= 32 && ch < 127 && n.size() < 16) n += (char)ch;
}

void GameUI::key(int k, bool shift, bool ctrl) {
    (void)shift;
    if (splashOn()) { skipSplash(); return; }
    if (overlay == OV_SAVELOAD) {  // the save and load screen takes the keyboard while open
        if (k == KEY_ESC) { overlay = (decltype(overlay))slBack; return; }
        if (slMode == 1 && k == KEY_BACK && !slName.empty()) { slName.pop_back(); slConfirm.clear(); return; }
        if (slMode == 1 && k == KEY_ENTER) { saveAs(slName); return; }
        if (k == KEY_DOWN || k == KEY_PGDN) slScroll += k == KEY_DOWN ? 1 : 6;
        if (k == KEY_UP || k == KEY_PGUP) slScroll = std::max(0, slScroll - (k == KEY_UP ? 1 : 6));
        return;
    }
    if (screen == SCR_SETUP && nameEditing >= 0) {  // typing a name: the keys are letters, not commands
        if (k == KEY_BACK && !setupNames[nameEditing].empty()) setupNames[nameEditing].pop_back();
        if (k == KEY_ENTER || k == KEY_ESC || k == KEY_TAB) {
            nameEditing = -1;
            if (k == KEY_TAB && setupPlayers > 1) { setupEditing = (setupEditing + 1) % setupPlayers; nameEditing = setupEditing; }
        }
        return;
    }
    if (screen == SCR_GAME && game && handover) {
        if (k == KEY_ENTER || k == ' ') endHandover();
        return;
    }
    if (ctrl && (k == KEY_PLUS || k == KEY_MINUS || k == '0')) {
        adjustUiScale(k == KEY_PLUS ? 1 : k == KEY_MINUS ? -1 : 0);
        return;
    }
    if (overlay == OV_HELP && (k == KEY_DOWN || k == KEY_UP || k == KEY_PGDN || k == KEY_PGUP)) {
        helpScroll += k == KEY_DOWN ? 40 : k == KEY_UP ? -40 : k == KEY_PGDN ? 400 : -400;
        return;
    }
    if (screen == SCR_TITLE) {
        if ((overlay == OV_HELP || overlay == OV_ACHIEVEMENTS) && (k == KEY_ESC || k == KEY_ENTER)) { overlay = OV_NONE; return; }
        if (k == KEY_ENTER || k == 'N') screen = SCR_SETUP;
        if (k == 'L') loadGame();
        return;
    }
    if (screen == SCR_SETUP) {
        if (k == KEY_ESC) screen = SCR_TITLE;
        if (k == KEY_LEFT) setupPrimate = (setupPrimate + (int)g_primates.size() - 1) % (int)g_primates.size();
        if (k == KEY_RIGHT) setupPrimate = (setupPrimate + 1) % (int)g_primates.size();
        if (k == KEY_ENTER) {
            GameSettings s;
            s.primate = setupPrimate; s.mapSize = setupSize; s.difficulty = setupDiff; s.speed = setupSpeed;
            s.seed = (uint64_t)std::time(nullptr);
            startGame(s);
        }
        return;
    }
    if (!game) return;
    Game& g = *game;
    if (nukeT >= 0) {
        skipNuke();
        return;
    }
    if (!g.popups.empty()) {
        if (k == KEY_ENTER || k == KEY_ESC || k == KEY_SPACE) closePopup();
        return;
    }
    if (ctrl && k == 'S') { saveGame(); return; }
    if (ctrl && k == 'L') { loadGame(); return; }
    if (k == KEY_ESC) {
        if (moveMode) moveMode = false;
        else if (strikeCity >= 0) cancelStrike();
        else if (nukeMode || nukeArmX >= 0) { nukeMode = false; nukeArmX = nukeArmY = -1; }
        else if (overlay == OV_LAND) overlay = OV_TRADE;
        else if (overlay == OV_CANAL) openCity(canalCity);
        else if (overlay != OV_NONE) overlay = OV_NONE;
        else overlay = OV_MENU;
        return;
    }
    double pan = 60;
    if (overlay == OV_TIMELINE) {  // space plays, arrows step
        int n = (int)game->history.size();
        if (k == KEY_SPACE) { if (!tlPlay && tlIdx >= n - 1) tlSeek(0); tlPlay = !tlPlay; }
        if (k == KEY_LEFT) { tlPlay = false; tlSeek(tlIdx - 1); }
        if (k == KEY_RIGHT) { tlPlay = false; tlSeek(tlIdx + 1); }
        return;
    }
    if (overlay == OV_TECH) {
        if (k == KEY_LEFT) techScroll -= 200;
        if (k == KEY_RIGHT) techScroll += 200;
        if (k == 'T') overlay = OV_NONE;
        return;
    }
    switch (k) {
        case KEY_LEFT: camX -= pan; clampCamera(); return;
        case KEY_RIGHT: camX += pan; clampCamera(); return;
        case KEY_UP: camY -= pan; clampCamera(); return;
        case KEY_DOWN: camY += pan; clampCamera(); return;
        case KEY_PLUS: wheel(W / 2, H / 2, 1); return;
        case KEY_MINUS: wheel(W / 2, H / 2, -1); return;
        case KEY_F1: overlay = OV_HELP; helpScroll = 0; return;
        case KEY_F11: fullscreen = !fullscreen; return;
        case KEY_F5: if (screen == SCR_GAME && game) quickSave(); return;
        case KEY_F9: quickLoad(); return;
        case KEY_ENTER: if (overlay == OV_LAND) overlay = OV_TRADE; else if (overlay == OV_CANAL) openCity(canalCity); else endTurnNow(); return;
        default: break;
    }
    if (overlay == OV_CITY && (k == 'T' || k == 'P' || k == 'D' || k == 'L' || k == 'V' || k == 'I' || k == 'A')) overlay = OV_NONE;
    if (overlay != OV_NONE && overlay != OV_CITY) {
        if ((k == 'T' && overlay == OV_TECH) || (k == 'P' && overlay == OV_POLICY) || (k == 'D' && overlay == OV_DIPLO) || (k == 'L' && overlay == OV_LOG) ||
            (k == 'V' && overlay == OV_EVO) || (k == 'I' && overlay == OV_TRIBES) || (k == 'O' && overlay == OV_EMPIRE) || (k == 'H' && overlay == OV_RELIGION) || (k == 'N' && overlay == OV_COUNCIL) || (k == 'A' && overlay == OV_ADVISORS))
            overlay = OV_NONE;
        return;
    }
    switch (k) {
        case 'T': overlay = OV_TECH; return;
        case 'P': overlay = OV_POLICY; return;
        case 'D': overlay = OV_DIPLO; return;
        case 'L': overlay = OV_LOG; logScroll = 0; return;
        case 'V': overlay = OV_EVO; return;
        case 'I': overlay = OV_TRIBES; tribeWarArm = -1; return;
        case 'O': overlay = OV_EMPIRE; empireScroll = 0; return;
        case 'H': overlay = OV_RELIGION; return;
        case 'N': if (g.council.formed) overlay = OV_COUNCIL; return;
        case 'A': overlay = OV_ADVISORS; return;
        case KEY_TAB: { int n = nextUnitNeedingOrders(selUnit); if (n >= 0) selectUnit(n, true); return; }
        case 'C': if (sel()) centerOn(sel()->x, sel()->y); return;
        case 'M': if (sel()) moveMode = !moveMode; return;
        case 'B': case 'F': case 'S': case 'W': case 'E': case 'X': case 'G': case 'R': case 'U': case 'K': case 'J': case 'Q': case 'Y': case KEY_SPACE: unitCommand((char)k); return;
        case 'Z':
            if (sel() && sel()->owner == game->player && game->canPromote(*sel())) promoteFor = promoteFor == selUnit ? -1 : selUnit;
            return;
        case KEY_DELETE: if (sel()) { if (disbandArm == selUnit) unitCommand('D'); else disbandArm = selUnit; } return;
        default: return;
    }
}

// ============================================================ achievements
void GameUI::pollAchievements() {
    if (!game) return;
    size_t won = ach.primatesWon.size();
    std::vector<std::string> got = checkAchievements(*game, ach);
    if (!got.empty() || ach.primatesWon.size() != won) ach.save(achievementsPath);
    for (auto& id : got) {
        achBanners.push_back(id);
        if (achBannerMs <= 0) achBannerMs = 4500;
    }
}

void GameUI::drawTrophy(int x, int y, int s, bool lit) {
    Color c = lit ? rgb(240, 196, 70) : rgb(78, 84, 96), d = lit ? rgb(176, 130, 30) : rgb(58, 62, 72);
    int r = s * 2 / 5;
    // handles
    cv->fillCircle(x - r, y - s / 6, s / 5, d);
    cv->fillCircle(x + r, y - s / 6, s / 5, d);
    cv->fillCircle(x - r, y - s / 6, s / 9, lit ? rgb(30, 26, 20) : rgb(28, 30, 36));
    cv->fillCircle(x + r, y - s / 6, s / 9, lit ? rgb(30, 26, 20) : rgb(28, 30, 36));
    // bowl
    cv->fillRect(x - r, y - s / 2, r * 2, s / 3, c);
    cv->fillCircle(x, y - s / 6, r, c);
    // stem and base
    cv->fillRect(x - s / 14, y + s / 5, s / 7 + 1, s / 6, d);
    cv->fillRect(x - s / 4, y + s / 3, s / 2, s / 8 + 1, c);
    if (lit) cv->fillCircle(x - r / 3, y - s / 3, s / 12, rgb(255, 240, 190));
}

void GameUI::renderAchBanner() {
    if (achBannerMs <= 0 || achBanners.empty()) return;
    const AchievementDef* a = findAchievement(achBanners.front());
    if (!a) return;
    int bw = std::min(400, W - 40), bh = 74;
    int shown = 4500 - achBannerMs;
    int slide = shown < 250 ? (250 - shown) * (bw + 20) / 250 : achBannerMs < 250 ? (250 - achBannerMs) * (bw + 20) / 250 : 0;
    int x = W - bw - 14 + slide, y = (screen == SCR_GAME ? TOP : 0) + 14;
    cv->fillRectA(x + 4, y + 4, bw, bh, rgb(0, 0, 0), 120);
    cv->fillRect(x, y, bw, bh, rgb(26, 30, 38));
    cv->rect(x, y, bw, bh, C_GOLD, 2);
    drawTrophy(x + 38, y + bh / 2, 40, true);
    cv->text(x + 72, y + 9, "ACHIEVEMENT UNLOCKED", 11, C_GOLD, AL_LEFT, true);
    cv->text(x + 72, y + 24, a->name, 18, C_TEXT, AL_LEFT, true);
    cv->text(x + 72, y + 48, a->desc, 13, C_DIM);
}

void GameUI::renderAchievements() {
    int top0 = screen == SCR_GAME ? TOP + 8 : 20;
    int pw = std::min(1000, W - 40), ph = H - top0 - 20;
    int px = (W - pw) / 2, py = top0;
    hot(0, 0, W, H, nullptr);
    panel(px, py, pw, ph, rgb(24, 28, 36));
    cv->text(px + 20, py + 14, "Achievements", 26, C_GOLD, AL_LEFT, true);
    std::string count = std::to_string(ach.unlocked.size()) + " of " + std::to_string(g_achievements.size()) + " unlocked";
    cv->text(px + 220, py + 22, count, 15, C_DIM);
    button(px + pw - 40, py + 12, 28, 28, "X", true, [this] { overlay = OV_NONE; });
    int top = py + 56, viewH = ph - 66;
    hots.push_back(Hot{px, top, pw, viewH, nullptr, "", true});
    int cols = pw >= 760 ? 2 : 1, colW = (pw - 40 - (cols - 1) * 16) / cols, rowH = 62;
    // lay out: group headings span the row, entries flow in columns
    int y = 0, total = 0;
    std::string group;
    int col = 0;
    std::vector<std::function<void(int)>> draws;  // draw at scrolled offset
    for (auto& a : g_achievements) {
        if (group != a.group) {
            if (col) { y += rowH; col = 0; }
            group = a.group;
            int gy = y;
            std::string gname = group;
            draws.push_back([this, px, gy, gname](int off) { cv->text(px + 20, gy - off + 8, gname, 16, C_GOLD, AL_LEFT, true); });
            y += 34;
        }
        int ex = px + 20 + col * (colW + 16), ey = y;
        const AchievementDef* ap = &a;
        draws.push_back([this, ex, ey, colW, rowH, ap](int off) {
            int yy = ey - off;
            bool lit = ach.has(ap->id);
            cv->fillRect(ex, yy, colW, rowH - 8, lit ? rgb(40, 44, 34) : rgb(32, 36, 44));
            if (lit) cv->rect(ex, yy, colW, rowH - 8, rgb(120, 100, 40), 1);
            drawTrophy(ex + 28, yy + (rowH - 8) / 2, 32, lit);
            bool hide = ap->secret && !lit;  // a secret stays one until it is found
            cv->text(ex + 54, yy + 7, hide ? "???" : ap->name, 15, lit ? C_TEXT : rgb(170, 176, 186), AL_LEFT, true);
            std::string desc = hide ? "A secret. Keep playing..." : ap->desc;
            if (std::string(ap->id) == "FULL_TROOP")
                desc += "  (" + std::to_string(ach.primatesWon.size()) + "/" + std::to_string(g_primates.size()) + ")";
            cv->text(ex + 54, yy + 29, desc, 12, C_DIM);
            if (lit) {
                std::string when = ach.unlocked.at(ap->id);
                cv->text(ex + colW - 10, yy + 8, when == "yes" ? "Unlocked" : when, 11, C_GOLD, AL_RIGHT);
            }
        });
        if (++col >= cols) { col = 0; y += rowH; }
    }
    if (col) y += rowH;
    total = y;
    achScroll = std::clamp(achScroll, 0, std::max(0, total - viewH + 10));
    cv->clip(px + 1, top, pw - 2, viewH);
    for (auto& d : draws) d(achScroll - top);
    cv->unclip();
    if (total > viewH) {
        int th = std::max(30, viewH * viewH / total);
        int ty = top + (viewH - th) * achScroll / std::max(1, total - viewH + 10);
        cv->fillRect(px + pw - 14, top, 6, viewH, rgb(40, 46, 58));
        cv->fillRect(px + pw - 14, ty, 6, th, rgb(120, 136, 160));
    }
}

// ============================================================ nuclear weapons
void GameUI::launchPlayerNuke() {
    Game& g = *game;
    int x = nukeArmX, y = nukeArmY;
    nukeArmX = nukeArmY = -1;
    nukeMode = false;
    if (!g.launchNuke(g.player, x, y)) return;
    g.blasts.clear();
    g.updateVisibility(g.player);
    startBlast(x, y);
    pollAchievements();
}

void GameUI::startBlast(int x, int y) {
    blastT = 0;
    blastX = x;
    blastY = y;
    centerOn(x, y);
}

// ============================================================ city strikes
void GameUI::beginStrike(int cityId) {
    Game& g = *game;
    if (cityId < 0 || cityId >= (int)g.cities.size() || g.cities[cityId].owner != g.player || !g.canCityStrike(g.cities[cityId])) return;
    strikeCity = cityId;
    selUnit = -1;
    moveMode = false;
    overlay = OV_NONE;
    centerOn(g.cities[cityId].x, g.cities[cityId].y);
}

void GameUI::cancelStrike() {  // hold fire: the end-turn button stops asking about this city until next turn
    if (strikeCity < 0) return;
    if (strikeSkipTurn != game->turn) { strikeSkipped.clear(); strikeSkipTurn = game->turn; }
    strikeSkipped.push_back(strikeCity);
    strikeCity = -1;
}

int GameUI::cityReadyToStrike() const {
    const Game& g = *game;
    for (auto& c : g.cities) {
        if (!c.alive || c.owner != g.player) continue;
        if (strikeSkipTurn == g.turn && std::find(strikeSkipped.begin(), strikeSkipped.end(), c.id) != strikeSkipped.end()) continue;
        if (g.cityHasStrikeTarget(c)) return c.id;
    }
    return -1;
}

void GameUI::renderStrikeTargeting() {
    Game& g = *game;
    if (strikeCity >= (int)g.cities.size() || !g.canCityStrike(g.cities[strikeCity]) || g.cities[strikeCity].owner != g.player) { strikeCity = -1; return; }
    City& c = g.cities[strikeCity];
    for (auto& p : g.ring(c.x, c.y, Game::CITY_STRIKE_RANGE)) {
        if (p.x == c.x && p.y == c.y) continue;
        int sx, sy, xy[12];
        tileCenter(p.x, p.y, sx, sy);
        hexCorners(sx, sy, hs - 2, xy);
        bool tgt = g.cityStrikeTarget(c, p.x, p.y);
        bool hv = p.x == hoverX && p.y == hoverY;
        cv->fillPolyA(xy, 6, tgt ? rgb(230, 50, 40) : rgb(255, 230, 160), tgt ? (hv ? 130 : 80) : 28);
        if (tgt) cv->polylineA(xy, 6, rgb(255, 120, 100), 2, 220, true);
    }
    std::string msg = "Choose a target for " + c.name + "'s strike  (Esc or right-click: hold fire)";
    int tw = cv->textWidth(msg, 16, true) + 40;
    cv->fillRectA((W - tw) / 2, TOP + 10, tw, 34, rgb(60, 20, 14), 230);
    cv->text(W / 2, TOP + 18, msg, 16, rgb(255, 225, 200), AL_CENTER, true);
    if (g.inMap(hoverX, hoverY) && !(hoverX == c.x && hoverY == c.y)) {
        std::string why, line;
        if (g.cityStrikeTarget(c, hoverX, hoverY, &why)) {
            Unit* u = g.cityStrikeVictim(c, hoverX, hoverY);
            int d = g.cityStrikeDamage(c, *u);
            line = "Strike the " + g.civs[u->owner].adjective + " " + g_units[u->type].name + ": about -" + std::to_string(d) + " (it has " + std::to_string(u->hp) + ")" +
                   (d >= u->hp ? " - likely destroyed" : "");
        } else line = why;
        int lw = cv->textWidth(line, 13, true) + 16;
        cv->fillRectA(mouseX + 10, mouseY + 8, lw, 24, rgb(20, 14, 12), 220);
        cv->text(mouseX + 18, mouseY + 13, line, 13, rgb(255, 210, 190), AL_LEFT, true);
    }
}

void GameUI::renderNukeTargeting() {
    Game& g = *game;
    // the area that would be hit around the hovered (or chosen) tile
    int tx = nukeArmX >= 0 ? nukeArmX : hoverX, ty = nukeArmX >= 0 ? nukeArmY : hoverY;
    if (!g.inMap(tx, ty)) tx = ty = -1;
    std::string why;
    bool ok = tx >= 0 && g.canNukeAt(g.player, tx, ty, &why);
    if (tx >= 0) {
        for (auto& p : g.ring(tx, ty, 2)) {
            int sx, sy, xy[12];
            tileCenter(p.x, p.y, sx, sy);
            hexCorners(sx, sy, hs - 2, xy);
            int d = g.dist(tx, ty, p.x, p.y);
            if (ok) cv->fillPolyA(xy, 6, d <= 1 ? rgb(255, 60, 30) : rgb(255, 150, 40), d <= 1 ? 120 : 70);
            else cv->fillPolyA(xy, 6, rgb(120, 120, 120), 60);
        }
    }
    if (nukeMode) {
        std::string msg = "Choose a target for your nuclear warhead  (Esc to cancel)";
        int tw = cv->textWidth(msg, 16, true) + 40;
        cv->fillRectA((W - tw) / 2, TOP + 10, tw, 34, rgb(60, 14, 10), 230);
        cv->text(W / 2, TOP + 18, msg, 16, rgb(255, 220, 200), AL_CENTER, true);
        if (tx >= 0 && !ok) cv->text(mouseX + 18, mouseY + 14, why, 13, rgb(255, 180, 160), AL_LEFT, true);
        return;
    }
    // confirmation
    std::vector<std::string> lines;
    for (auto& ci : g.cities)
        if (ci.alive && g.dist(ci.x, ci.y, tx, ty) <= 2 && g.civs[g.player].explored[g.idx(ci.x, ci.y)])
            lines.push_back((ci.owner == g.player ? "YOUR city " : "") + ci.name + (g.dist(ci.x, ci.y, tx, ty) == 0 ? " (direct hit)" : " (blast edge)"));
    int own = 0;
    for (auto& u : g.units) if (u.alive && u.owner == g.player && g.dist(u.x, u.y, tx, ty) <= 2) own++;
    if (own) lines.push_back(std::to_string(own) + " of your own units are in the blast area!");
    int pw = 440, ph = 150 + (int)lines.size() * 20, px = (W - pw) / 2, py = H / 2 + 40;
    hot(0, 0, W, H, nullptr);
    panel(px, py, pw, ph, rgb(40, 18, 16));
    cv->text(px + pw / 2, py + 14, "Launch a nuclear warhead?", 20, rgb(255, 200, 170), AL_CENTER, true);
    int yy = py + 48;
    if (lines.empty()) lines.push_back("No cities in the blast area.");
    for (auto& l : lines) { cv->text(px + 24, yy, l, 14, C_TEXT); yy += 20; }
    cv->text(px + 24, yy + 2, "Everyone who knows you will remember this.", 13, C_DIM);
    button(px + 24, py + ph - 52, 180, 38, "Launch", true, [this] { launchPlayerNuke(); }, "", rgb(150, 40, 30), 16);
    button(px + pw - 204, py + ph - 52, 180, 38, "Cancel", true, [this] { nukeArmX = nukeArmY = -1; }, "", C_PANEL2, 16);
}

void GameUI::renderBlast() {
    int t = blastT, sx, sy;
    tileCenter(blastX, blastY, sx, sy);
    int big = hs * 3;
    double k = std::min(1.0, t / 1400.0);
    int r = (int)(big * (0.3 + k));
    if (t < 2600) {
        drawFireball(sx, sy, r, k);
        if (t > 500) drawMushroom(sx, sy, big, std::min(t - 500, 2000) * big / 1300, t);
    } else {
        cv->glowEllipse(sx, sy - big / 2, big * 3 / 2, big, rgb(150, 100, 80), (int)(230 * (3400 - t) / 800.0));  // the cloud drifts apart
    }
    if (t < 300) cv->fillRectA(0, 0, W, H, rgb(255, 255, 255), 255 - t * 255 / 300);
    hot(0, 0, W, H, [this] { if (blastT > 900) blastT = -1; }, "");
}

// ============================================================ happiness
Color GameUI::moodColor(int mood) const {
    switch (mood) {
        case MOOD_UNREST: return rgb(240, 90, 80);
        case MOOD_UNHAPPY: return rgb(240, 170, 90);
        case MOOD_CELEBRATING: return rgb(140, 230, 120);
        default: return rgb(200, 210, 170);
    }
}

// A little face: a smile, a straight mouth, a frown, or an angry red frown.
void GameUI::drawMoodFace(int x, int y, int r, int mood) {
    Color c = moodColor(mood);
    cv->fillCircle(x, y, r, c);
    cv->circle(x, y, r, darken(c, 0.5f), 1);
    Color ink = rgb(40, 30, 20);
    int e = std::max(1, r / 4);
    cv->fillCircle(x - r / 3, y - r / 4, e, ink);
    cv->fillCircle(x + r / 3, y - r / 4, e, ink);
    int lw = std::max(1, r / 5);
    if (mood == MOOD_CELEBRATING) {
        int p[6] = {x - r / 2, y + r / 5, x, y + r / 2, x + r / 2, y + r / 5};
        cv->polylineA(p, 3, ink, lw, 255);
    } else if (mood == MOOD_CONTENT) {
        cv->lineA(x - r / 2, y + r / 3, x + r / 2, y + r / 3, ink, lw, 255);
    } else {
        int p[6] = {x - r / 2, y + r / 2, x, y + r / 4, x + r / 2, y + r / 2};
        cv->polylineA(p, 3, ink, lw, 255);
    }
}

std::string GameUI::moodTip(const City& c) const {
    const Game& g = *game;
    MoodParts m = g.moodParts(c);
    auto line = [](const char* what, int n) { return n ? std::string("\n  ") + what + ": " + std::to_string(n) : std::string(); };
    std::string lux;
    for (int r : g.luxuriesOf(c.owner)) lux += (lux.empty() ? "" : ", ") + g_resources[r].name;
    std::string s = "Happy " + std::to_string(m.happy()) + line("luxuries", m.luxuries) + line("buildings", m.buildings) + line("wonders", m.wonders) +
                    line("natural wonders in its lands", m.naturals) + line("traditions", m.traditions) +
                    line("festivals", m.festival) + line("its faith", m.faith) + line("chairing the World Council", m.council) + line("the level of difficulty", m.level);
    s += "\nUnhappy " + std::to_string(m.unhappy()) + line("citizens beyond the first 5", m.crowding) + line("size of your empire", m.empire) +
         line("war weariness", m.war) + line(c.rule == RULE_ENSLAVED ? "enslaved" : "occupied", m.conquest);
    s += "\nLuxuries: " + (lux.empty() ? std::string("none - find them, settle near them or trade for them") : lux) + ".";
    s += "\nA city grows only while it has at least 1 happiness to spare. 3 or more to spare (size 3+): celebrating, +10% Food and "
         "Gold. Below 0: unhappy, no growth. 3 or more short: unrest, no growth and -25% Production, Science, Culture and Gold.";
    return s;
}

// ============================================================ minor tribes
void GameUI::drawTribeBadge(int x, int y, int r, int t) {
    const Game& g = *game;
    static const char* LETTER[TK_COUNT] = {"C", "S", "G", "F", "M"};
    static const Color KC[TK_COUNT] = {{200, 120, 230}, {110, 170, 250}, {240, 200, 80}, {90, 200, 220}, {230, 100, 80}};
    int k = g_tribes[g.civs[t].tribe].kind;
    int d[8] = {x, y - r, x + r, y, x, y + r, x - r, y};
    cv->fillPoly(d, 4, darken(KC[k], 0.55f));
    int d2[8] = {x, y - r + 2, x + r - 2, y, x, y + r - 2, x - r + 2, y};
    cv->fillPoly(d2, 4, KC[k]);
    cv->text(x, y - r / 2 - 2, LETTER[k], std::max(8, r), rgb(20, 20, 30), AL_CENTER, true);
}

void GameUI::renderTribes() {
    Game& g = *game;
    int p = g.player;
    int pw = std::min(1180, W - 30), ph = H - TOP - 20;
    int px = (W - pw) / 2, py = TOP + 8;
    panel(px, py, pw, ph);
    cv->text(px + 20, py + 12, "Minor Tribes", 24, C_TEXT, AL_LEFT, true);
    button(px + pw - 40, py + 10, 28, 28, "X", true, [this] { overlay = OV_NONE; });
    textBlock(px + 20, py + 44, pw - 80,
              "Small peoples of other primate species. Raise your influence with gifts of gold, trade routes to their home (+2 a turn) and by "
              "helping with what they ask (+40). It fades by 1 a turn. Friends (30+) receive the tribe's gift every turn; the civ with the most "
              "influence (60+) is their ally: a double gift, the use of their luxuries and strategic resources, and their warriors join its wars. "
              "Attacking a tribe makes every tribe wary of you.",
              12, C_DIM, 3);
    std::vector<int> tribes;
    for (int t = FIRST_PRIMATE_CIV; t < (int)g.civs.size(); t++) if (g.isMinor(t)) tribes.push_back(t);
    int cols = 2, gap = 12, top = py + 96;
    int cw = (pw - 40 - gap) / cols;
    int rows = ((int)tribes.size() + cols - 1) / cols;
    int ch = std::clamp((ph - (top - py) - 14 - gap * (rows - 1)) / std::max(1, rows), 118, 168);
    int listH = ph - (top - py) - 10;
    int maxScroll = std::max(0, rows * (ch + gap) - gap - listH);
    tribeScroll = std::clamp(tribeScroll, 0, maxScroll);
    cv->clip(px, top, pw, listH);
    Hot area{px, top, pw, listH, nullptr, "", true};
    hots.push_back(area);
    for (size_t i = 0; i < tribes.size(); i++) {
        int t = tribes[i];
        const Civ& tv = g.civs[t];
        int x = px + 20 + (int)(i % cols) * (cw + gap), y = top + (int)(i / cols) * (ch + gap) - tribeScroll;
        if (y + ch < top || y > top + listH) continue;
        bool met = g.civs[p].met[t];
        cv->fillRoundRectGrad(x, y, cw, ch, 6, rgb(38, 44, 58), rgb(28, 32, 42));
        cv->roundRect(x, y, cw, ch, 6, met && tv.alive ? darken(civColor(tv.id), 0.8f) : rgb(60, 62, 72), 1);
        if (!met) {
            cv->text(x + 16, y + 14, "An unknown tribe", 15, C_DIM, AL_LEFT, true);
            cv->text(x + 16, y + 38, "Explore to find them.", 12, C_DIM);
            continue;
        }
        const TribeDef& td = g_tribes[tv.tribe];
        cv->fillCircle(x + 26, y + 26, 15, civColor(tv.id));
        cv->circle(x + 26, y + 26, 15, rgb(10, 10, 10), 1);
        drawTribeBadge(x + 38, y + 38, 8, t);
        cv->text(x + 50, y + 8, tv.name + " of " + td.city, 15, tv.alive ? C_TEXT : C_DIM, AL_LEFT, true);
        cv->text(x + 50, y + 28, std::string(TRIBE_KIND_NAMES[td.kind]) + " tribe - " + TRIBE_KIND_GIFTS[td.kind] + ".  Elder: " + td.elder, 12, C_DIM);
        if (!tv.alive) {
            cv->text(x + 16, y + 54, "Conquered: this tribe is no more.", 13, C_RED, AL_LEFT, true);
            continue;
        }
        int st = g.tribeStatus(p, t), inf = g.influenceFor(p, t);
        static const char* SN[] = {"AT WAR", "Neutral", "Friends", "Allies"};
        static const Color SC[] = {{230, 80, 70}, {200, 200, 200}, {130, 220, 120}, {90, 230, 200}};
        cv->text(x + cw - 14, y + 8, SN[st + 1], 14, SC[st + 1], AL_RIGHT, true);
        std::string al = tv.ally < 0 ? "No ally" : tv.ally == p ? "Allied with you" : "Ally: the " + g.civs[tv.ally].name + " (" + std::to_string(g.influenceFor(tv.ally, t)) + ")";
        cv->text(x + cw - 14, y + 28, al, 12, tv.ally == p ? SC[3] : C_DIM, AL_RIGHT);
        // influence bar, -60 .. 120, with the friend and ally marks
        int bx = x + 16, by = y + 52, bw = cw - 32;
        auto pos = [&](int v) { return bx + (std::clamp(v, -60, 120) + 60) * bw / 180; };
        cv->fillRect(bx, by, bw, 8, rgb(24, 26, 34));
        int z = pos(0), v = pos(inf);
        cv->fillRect(std::min(z, v), by, std::abs(v - z), 8, inf < 0 ? rgb(200, 80, 70) : st == TS_ALLY ? SC[3] : st == TS_FRIEND ? SC[2] : rgb(170, 170, 190));
        for (int mk : {0, TRIBE_FRIEND, TRIBE_ALLY}) cv->fillRect(pos(mk), by - 3, 1, 14, rgb(230, 230, 230));
        if (tv.ally >= 0 && tv.ally != p) {
            int ax = pos(g.influenceFor(tv.ally, t));
            int tri[6] = {ax - 5, by - 7, ax + 5, by - 7, ax, by - 1};
            cv->fillPoly(tri, 3, civColor(tv.ally));
        }
        cv->text(bx, by + 11, "Your influence " + std::to_string(inf) + "   (friends at " + std::to_string(TRIBE_FRIEND) + ", allies at " + std::to_string(TRIBE_ALLY) + "+ and the most)", 11, C_DIM);
        int ly = by + 28;
        cv->text(bx, ly, g.tribeBonusText(t) + ".", 12, rgb(220, 210, 170));
        ly += 17;
        if (tv.questKind != TQ_NONE && !(p < (int)tv.questDone.size() && tv.questDone[p]) && st != TS_WAR) {
            cv->text(bx, ly, "They ask: " + g.questText(t) + ". Reward +40.", 12, rgb(255, 200, 120), AL_LEFT, true);
            ly += 17;
        }
        // actions
        int ay = y + ch - 34, ax = bx;
        if (st != TS_WAR) {
            for (int gold : {50, 100, 250}) {
                bool ok = g.hasGold(p) && g.civs[p].gold >= gold;
                std::string tip = g.hasGold(p) ? "Give " + std::to_string(gold) + " gold: +" + std::to_string(g.giftInfluence(p, t, gold)) + " influence"
                                               : "Research Currency to give gold";
                button(ax, ay, 74, 26, std::to_string(gold) + "g", ok, [this, t, gold] { game->giftGold(game->player, t, gold); }, tip, rgb(110, 90, 30), 12);
                ax += 80;
            }
            std::string why;
            bool can = g.canDeclareWar(p, t, &why);
            bool armed = tribeWarArm == t;
            button(ax, ay, 116, 26, armed ? "Confirm war!" : "Declare war", can, [this, t] {
                if (tribeWarArm != t) { tribeWarArm = t; return; }
                tribeWarArm = -1;
                game->declareWar(game->player, t);
            }, can ? "Attack this tribe. Every tribe will trust you less." : why, armed ? rgb(150, 40, 30) : C_PANEL2, 12);
            ax += 122;
        } else {
            std::string why;
            bool can = g.tribePeaceOk(p, t, &why);
            button(ax, ay, 120, 26, "Make peace", can, [this, t] { game->proposePeace(game->player, t); }, can ? "They will accept." : why, rgb(50, 90, 60), 12);
            ax += 126;
        }
        if (tv.capital >= 0 && g.cities[tv.capital].alive)
            button(ax, ay, 70, 26, "Show", true, [this, t] { const City& ci = game->cities[game->civs[t].capital]; centerOn(ci.x, ci.y); overlay = OV_NONE; }, "Show their home on the map", C_PANEL2, 12);
    }
    cv->unclip();
}
