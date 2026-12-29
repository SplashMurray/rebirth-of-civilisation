// Rebirth of Civilisation - painted unit sprites (assets/sprites, made by tools/sprites.py)
// SPDX-License-Identifier: MIT
#pragma once
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>
#include "../core/Data.h"

class Sprites {
public:
    struct Sprite {
        std::string file;
        double size = 1, base = 1;   // 1 = a standing chimpanzee; 1 = the usual ring at its feet
        int footX = 0, footY = 0;    // where it stands, in pixels of the picture
        int w = 0, h = 0;
        std::vector<uint8_t> px;     // RGBA, 2w x h: the picture, then how much of each pixel is cloth (in red)
        bool flagLeft = false;       // a ship's flag goes over its stern: its crew stands at the bow
        bool flagRight = false;      // its unit flag goes on the right: what identifies it is held up on the left
        bool tried = false;
    };
    // Reads the list of sprites; false if there are none. The pictures are read when first needed.
    bool open(const std::string& dir);
    bool empty() const { return byUnit.empty(); }
    int count() const { return (int)byUnit.size(); }
    // Whose sprites a civ uses: an index into g_primates, or for a minor tribe g_primates.size() + its index into g_tribes; -1 = neither
    static int peopleOf(int primate, int tribe) { return primate >= 0 ? primate : tribe >= 0 ? (int)g_primates.size() + tribe : -1; }
    static int peoples() { return (int)(g_primates.size() + g_tribes.size()); }
    // The sprite for a unit of this people (as above; -1 = no matter whose): their own if there is one, or the
    // one everybody shares. nullptr: the unit has no sprite (or its file is missing or damaged)
    Sprite* find(int unitType, int people = -1);
    bool has(int unitType, int people) const { return byUnit.count(id(unitType, people)) > 0; }  // is there one for just this people?

    struct Image { int w = 0, h = 0; std::vector<uint32_t> argb; };  // premultiplied
    // The sprite with its cloth in the owner's colour, w x h pixels. Kept, so asking again is cheap.
    const Image& painted(int unitType, int people, Color cloth, int w, int h, uint64_t& key);

    // The leader of a people (0..7) as a round picture d pixels across, dressed in this colour; empty if there is none
    static const int LEADER = 1000;  // listed like a unit called "Leader", one for each people
    const Image& portrait(int primate, Color cloth, int d, uint64_t& key);
    // The parts of the palace, one for each style (an era, 1..8, in place of the people): PALACE + 0..5 are the
    // hall, a tower, a wing, a garden, the courtyard's centrepiece and the outer wall
    static const int PALACE = 1001;
    // The grounds the palace stands in, filling w x h pixels; empty if there is no picture
    const Image& grounds(int w, int h) { return scene(groundsIm, groundsMissing, "palace_grounds.qoi", w, h); }
    // The painted title scene, filling w x h pixels (its edges cut to suit the shape); empty if there is none
    const Image& title(int w, int h) { return scene(titleIm, titleMissing, "title.qoi", w, h); }

    // The opening splash, a square d pixels across whose edges are black; empty if there is none
    const Image& splash(int d) { return scene(splashIm, splashMissing, "splash.qoi", d, d); }

    static bool decodeQoi(const std::vector<uint8_t>& data, int& w, int& h, std::vector<uint8_t>& rgba);

private:
    static int id(int unitType, int people) { return unitType | (people + 1) << 10; }
    Sprite* read(int id);
    std::string dir;
    std::unordered_map<int, Sprite> byUnit;  // by id()
    std::unordered_map<uint64_t, Image> cache;
    Image titleIm;
    bool titleMissing = false;
    Image groundsIm;
    bool groundsMissing = false;
    Image splashIm;
    bool splashMissing = false;
    const Image& scene(Image& im, bool& missing, const char* file, int w, int h);
};
