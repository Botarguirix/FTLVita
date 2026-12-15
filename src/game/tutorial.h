// The tutorial: our own step machine following the order and texts of the game's tutorial
// (data/tutorial.xml "PC" order, data/text_tutorial.xml). Steps that talk about mouse and keyboard
// use our own wording instead. Logic and drawing: main.cpp (tutUpdate / tutDraw).
#pragma once

namespace game {

enum TutStep {
    kTutShip1, kTutShip2, kTutShip3, kTutShip4, kTutShip5, kTutPower1, kTutPower2,
    kTutDamage1, kTutDamage2, kTutDamage3, kTutDamage4, kTutDamage5, kTutDamage55,
    kTutFire, kTutFireEnd, kTutDamage6, kTutDamage7, kTutStarMap,
    kTutCombat0, kTutCombat1, kTutCombat2, kTutCombat3, kTutCombat4, kTutCombat45, kTutCombat46,
    kTutInventory1, kTutInventory2, kTutCombat5,
    kTutUpgrades1, kTutUpgrades12, kTutUpgrades2, kTutUpgrades3, kTutDone, kTutCount
};

struct TutText {
    const char* id;    // text_tutorial.xml id, nullptr = `own`
    const char* own;   // our wording (controls differ from the original's)
    const char* keys;  // button hint line, nullptr = none
    bool wait;         // false = the player reads it and presses X
};

inline const TutText& tutText(int step) {
    static const TutText k[kTutCount] = {
        {"tutorial_SHIP_INTRO_1", nullptr, nullptr, false},
        {"tutorial_SHIP_INTRO_2", nullptr, nullptr, false},
        {"tutorial_SHIP_INTRO_3", nullptr, nullptr, false},
        {nullptr, "Point at a room to see which system it holds: its power column lights up.", nullptr, false},
        {"tutorial_SHIP_INTRO_5", nullptr, nullptr, false},
        {"tutorial_POWER_SYSTEM_1", nullptr, nullptr, false},
        {nullptr, "Power your engines: move power from the reactor into them.", "{TRI} on the engine room", true},
        {"tutorial_DAMAGE_SYSTEM_1", nullptr, nullptr, false},
        {nullptr, "Your crew cannot repair the hull, but they can fix the engines. Select some crew.", "L + START: all crew", true},
        {nullptr, "With crew selected, send them to the engine room.", "{X} on the engine room", true},
        {"tutorial_DAMAGE_SYSTEM_4", nullptr, nullptr, true},
        {"tutorial_DAMAGE_SYSTEM_5", nullptr, nullptr, false},
        {"tutorial_DAMAGE_SYSTEM_5_5", nullptr, nullptr, false},
        {nullptr, "A fire has broken out by an airlock! Open the airlock door and let space put it out.", "L: doors mode, {X} on the door", true},
        {"tutorial_FIRE_END", nullptr, "L + R + {O}: close all doors", true},
        {"tutorial_DAMAGE_SYSTEM_6", nullptr, "{X} on the helm room with crew selected", true},
        {nullptr, "Each jump uses 1 fuel and needs a pilot and powered engines. Open the star map.", "L + R + {X}, or the JUMP button", true},
        {nullptr, "This is the beacon map. The ship marks where you are. Jump to a connected beacon.", "D-pad choose, {X} jump", true},
        {nullptr, "Combat! You can pause at any time to plan and give orders. Pause the game now.", "START: pause", true},
        {nullptr, "Power your weapon to fight. The squares in its box show the power it needs.", "R + {X}: weapon 1", true},
        {nullptr, "Aim at a room of the enemy ship. The weapon fires when charged, if the game is not paused.", "R + {X}, then {X} on a room", true},
        {"tutorial_COMBAT_3", nullptr, nullptr, false},
        {nullptr, "You got an Artemis missile. Missiles go through shields: hit the enemy SHIELDS with it, then your lasers get through.", "R + {O}, then {X} on shields", true},
        {"tutorial_COMBAT_4_5", nullptr, nullptr, false},
        {nullptr, "Weapons and shields are often good targets. Now defeat the pirate!", nullptr, true},
        {nullptr, "A new weapon went to your cargo, as your weapon slots are full. Open the ship screen.", "R + START", true},
        {nullptr, "On the equipment tab, swap the Halberd Beam with the Artemis. Then close the screen.", "R: tab, {X} pick up and drop, {O} close", true},
        {nullptr, "Your weapon system is not upgraded enough for the new weapon. Open the ship screen again.", "R + START", true},
        {"tutorial_UPGRADES_1", nullptr, nullptr, false},
        {nullptr, "Upgrade your weapon system, accept, and close the screen.", "L: upgrades tab, {X} on weapons, ACCEPT, {O}", true},
        {nullptr, "Now power your new weapon. You may need to power down the other one.", "R + {O}: weapon 2. Same key twice: off", true},
        {nullptr, "If the weapon system is damaged, weapons lose power from right to left.", nullptr, false},
        {nullptr, "That's it for the basics. Good luck out there.", nullptr, false},
    };
    return k[step];
}

}  // namespace game
