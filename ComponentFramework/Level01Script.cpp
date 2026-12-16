#include "Level01Script.h"
#include "EventType.h"
#include <Vector.h>

// ============================================================
//  LEVEL 01 — Opening zone
//
//  HOW TO ADD YOUR BLENDER MESH:
//    1. Export your mesh from Blender as OBJ → save to the meshes/ folder
//    2. Add a line here: { time, SPAWN_ENV_CHUNK, Vec3(x, y, -10), "meshes/yourfile.obj", color, scale, speed }
//    3. Build and run — the chunk will scroll into the scene at the time you specified.
//
//  COLUMNS:
//    time        — seconds from level start when the chunk spawns at X=15 (right edge)
//    position    — Vec3(15, Y, -10) : change Y to place it top/middle/bottom of screen
//    meshFile    — path to your .obj file (relative to the game exe)
//    color       — Vec3(R, G, B)  range 0.0–1.0
//    scale       — 1.0 = natural size; tweak until it looks right in game
//    scrollSpeed — 1.5 matches the asteroid field feel; lower = slower/bigger feeling
//
//  The placeholder events below use the asteroid mesh so you can see the system
//  working immediately. Replace them with your own Blender exports.
// ============================================================

std::vector<LevelEvent> Level01Script::GetEvents() const {
    // About 2:10 to the Spider boss. Few enemies, one moment at a time: never more than two bots on screen,
    // and every encounter gets 15 to 20 seconds, so there is time to see what each enemy does and to fight it.
    // The bots hover in front of the player at a distance and leave after about 10 seconds (Bot01.cpp, Bot03.cpp).
    //
    // Good to know when changing it:
    //  - A new Bot01 wave stops the Bot01 wave before it if that one is still spawning (same for Bot03).
    //  - SHIELDED, PINCER and Bot03 waves spawn right away. A STANDARD wave's first bot comes after one interval.
    //  - SPAWN_BOT03: phaseId = kind (0 dash, 1 shielded, 2 pincer pair, 3 standard).
    //  - Phase 3 (Bot02's moment) pauses new Bot01s, Bot03s and asteroids, phase 4 lets them come again.
    using E = EventType;
    return {
        // ---- 0:00  warp in. The first 15 seconds are only asteroids, a few more than usual: time to learn the HUD,
        //            aiming and shooting on rocks before anything shoots back
        {   0.0f, E::WARP_ENTER,           {}, nullptr, {}, 0.0f, 0.0f, 0 },
        {   0.0f, E::SET_ASTEROID_RATE,    {}, nullptr, {}, 2.4f, 1.5f, 0 },
        {   0.0f, E::MUSIC_PHASE,          {}, nullptr, {}, 0.0f, 0.0f, 1 },   // music: the build
        {   8.0f, E::MUSIC_PHASE,          {}, nullptr, {}, 0.0f, 0.0f, 2 },   // the riser, the beat drops as the first bots come (0:15)
        {  15.0f, E::SET_ASTEROID_RATE,    {}, nullptr, {}, 3.2f, 2.0f, 0 },   // back to the normal amount once the bots come

        // ---- 0:15  the first bots: two Bot01s, 3 seconds apart
        {  12.0f, E::SPAWN_BOT01_GROUP,    {}, nullptr, {}, 2.0f, 3.0f, 0 },   // the first one comes one interval later, at 0:15

        // ---- 0:30  Jacky's Bot03, the dasher, alone
        {  30.0f, E::SPAWN_BOT03,          {}, nullptr, {}, 1.0f, 0.0f, 0 },

        // ---- 0:47  a Bot01 pincer: one at the top, one at the bottom
        {  47.0f, E::SPAWN_BOT01_PINCER,   {}, nullptr, {}, 0.0f, 0.0f, 0 },

        // ---- 1:02  Bot03 with the electric shield (time the missiles around it)
        {  62.0f, E::SPAWN_BOT03,          {}, nullptr, {}, 1.0f, 0.0f, 1 },

        // ---- 1:10  music back to the build, then the riser: the beat drops again as Bot02 comes in
        {  70.0f, E::MUSIC_PHASE,          {}, nullptr, {}, 0.0f, 0.0f, 1 },
        {  74.0f, E::MUSIC_PHASE,          {}, nullptr, {}, 0.0f, 0.0f, 2 },

        // ---- 1:18  Bot02's moment: nothing else comes for 20 seconds
        {  78.0f, E::PHASE_CHANGE,         {}, nullptr, {}, 0.0f, 0.0f, 3 },
        {  78.0f, E::SPAWN_BOT02,          {}, nullptr, {}, 0.0f, 0.0f, 0 },
        {  98.0f, E::PHASE_CHANGE,         {}, nullptr, {}, 0.0f, 0.0f, 4 },

        // ---- 1:40  the last fight: a dasher, then a shielded Bot01 six seconds later
        { 100.0f, E::SPAWN_BOT03,          {}, nullptr, {}, 1.0f, 0.0f, 0 },
        { 106.0f, E::SPAWN_BOT01_SHIELDED, {}, nullptr, {}, 1.0f, 0.0f, 0 },

        // ---- 1:58  a breather: the rocks thin out before the boss
        { 118.0f, E::SET_ASTEROID_RATE,    {}, nullptr, {}, 4.5f, 3.0f, 0 },
        { 118.0f, E::MUSIC_PHASE,          {}, nullptr, {}, 0.0f, 0.0f, 1 },   // music: the build again before the boss

        // ---- 2:06  the Spider boss (it starts 4 seconds later, about 2:10)
        { 126.0f, E::BOSS_ENCOUNTER,       {}, nullptr, {}, 0.0f, 0.0f, 0 },
        { 136.0f, E::WARP_EXIT,            {}, nullptr, {}, 0.0f, 0.0f, 0 },
    };
}
