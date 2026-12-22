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
        bool tried = false;
    };
    // Reads the list of sprites; false if there are none. The pictures are read when first needed.
    bool open(const std::string& dir);
    bool empty() const { return byUnit.empty(); }
    int count() const { return (int)byUnit.size(); }
    Sprite* find(int unitType);      // nullptr: this unit has no sprite (or its file is missing or damaged)

    struct Image { int w = 0, h = 0; std::vector<uint32_t> argb; };  // premultiplied
    // The sprite with its cloth in the owner's colour, w x h pixels. Kept, so asking again is cheap.
    const Image& painted(int unitType, Color cloth, int w, int h, uint64_t& key);

    static bool decodeQoi(const std::vector<uint8_t>& data, int& w, int& h, std::vector<uint8_t>& rgba);

private:
    std::string dir;
    std::unordered_map<int, Sprite> byUnit;
    std::unordered_map<uint64_t, Image> cache;
};
