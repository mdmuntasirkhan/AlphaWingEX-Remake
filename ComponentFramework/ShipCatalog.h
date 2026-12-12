#pragma once
#ifndef SHIP_CATALOG_H
#define SHIP_CATALOG_H

#include "SaveData.h"

// The ships of the Hangar (title menu). Ship 0 is Alpha Wing EX, the ship of the game.
// The other ships are shown in the Hangar as OUT OF STOCK: players can look at them, not fly them (a shop can sell them later).
//
// Playtests: in a Debug build a locked ship has a TEST FLY button (one click equips it, saved in settings.dat as "ship").
// A Release build never shows that button and always flies Alpha Wing EX, whatever settings.dat says.
namespace Ships {

#ifdef _DEBUG
	constexpr bool kTestBuild = true;
#else
	constexpr bool kTestBuild = false;
#endif

	struct Info {
		const char* name;
		const char* line1;   // two short lines about the ship
		const char* line2;
	};

	constexpr int kCount = 3;
	inline const Info& Get(int i) {
		static const Info ships[kCount] = {
			{ "ALPHA WING EX", "The original. Built by Muntasir Khan.", "Twin cannons, magnet, missile dock." },
			{ "EX-F FIGHTER",  "Strike build. Twin engines,",           "canards and wing missiles." },
			{ "EX-S STAR",     "Deep space build. Triple drive,",       "laser pods and heat radiators." },
		};
		return ships[(i < 0 || i >= kCount) ? 0 : i];
	}

	// Only Alpha Wing EX is owned. The others are out of stock (a shop can change this later).
	inline bool Owned(int i) { return i == 0; }
	// Can this ship be flown on this build: owned, or a Debug build (TEST FLY)
	inline bool Flyable(int i) { return Owned(i) || (kTestBuild && i > 0 && i < kCount); }

	// The ship the game flies right now
	inline int Equipped() {
		const int s = SaveData::current.equippedShip;
		return (s > 0 && s < kCount && Flyable(s)) ? s : 0;
	}
}

#endif // SHIP_CATALOG_H
