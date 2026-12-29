#pragma once
#include <cstdint>
struct State {
    uint64_t seat = 0;  // 0 on foot, 100 a car, 200 the race's drone, 201 one the plugin made
    float at[3] = {10, 20, -200}, v[3] = {}, rot[3] = {}, camAt[3] = {}, camRot[3] = {}, dt = 1 / 60.f;
    bool hidden = false, cam = false, unregistered = false;
    int natives = 0, moves = 0, bad = 0, holds = 0, destroyed = 0, attached = 0, rects = 0, panels = 0, blocks = 0, owner = 0,
        images = 0, textures = 0, fonts = 0;
    uint8_t* game = nullptr;  // a stand-in for the game's image, with its camera manager
    int count = 100, skip = 0;  // the game's frames; those that go by between two ticks
    uint16_t pad = 0;
    // the player on foot, and a drone the plugin made (seat 201)
    float me[3] = {10, 20, 30}, heading = 0;
    bool drone = false, dead = false, safe = false, unseen = false, frozen = false, plain = true, takes = true;
    float blastAt[3] = {}, wall = 1e9f;  // WALL: what is in the way, so high up
    int blasts = 0, spawns = 0, deletes = 0, controls = 0;
    uint32_t waited = 0, held = 0;
    char text[100] = {}, menu[100] = {};
};
