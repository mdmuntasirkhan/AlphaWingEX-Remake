#pragma once
#ifndef MESH_PATHS_H
#define MESH_PATHS_H

// Every .obj file the game loads, in one place.
// If a file moves in the meshes folder, change the line here and nothing else.
// The folders are one per thing: a model that has more than one mesh gets its own folder.
namespace MeshPath {

	// Alpha Wing (the player ship) and everything it owns
	constexpr const char* kPlayerShip       = "meshes/AlphaWingEX/Temp_AlphaWingEX.obj";
	constexpr const char* kPlayerCockpit    = "meshes/AlphaWingEX/Temp_AlphaWingEX_Cockpit.obj";
	constexpr const char* kPlayerAttachment = "meshes/AlphaWingEX/Temp_AlphaWingEX_Attachment01.obj";
	constexpr const char* kPlayerThrust     = "meshes/AlphaWingEX/Temp_AlphaWing_Thrust.obj";
	constexpr const char* kPlayerShield     = "meshes/AlphaWingEX/Temp_AlphaWing_Shield.obj";   // Bot01 uses this one too
	constexpr const char* kPlayerBullet     = "meshes/AlphaWingEX/Temp_AlphaWing_Bullet.obj";
	constexpr const char* kPlayerMissile    = "meshes/AlphaWingEX/Temp_AlphaWing_PlayerShip_Missile.obj";

	// The power cells you collect (PowerCells.h), and the counter icon on the HUD
	constexpr const char* kPowerCellBody    = "meshes/PowerCell/PowerCell_Body.obj";
	constexpr const char* kPowerCellCore    = "meshes/PowerCell/PowerCell_Core.obj";

	// The locked Hangar ships (ShipCatalog.h). One mesh with its colors inside, and its glowing parts on their own.
	constexpr const char* kShipFighter      = "meshes/AlphaWingEX/Options/AlphaWingEX_Fighter.obj";
	constexpr const char* kShipFighterGlow  = "meshes/AlphaWingEX/Options/AlphaWingEX_Fighter_Glow.obj";
	constexpr const char* kShipStar         = "meshes/AlphaWingEX/Options/AlphaWingEX_Star.obj";
	constexpr const char* kShipStarGlow     = "meshes/AlphaWingEX/Options/AlphaWingEX_Star_Glow.obj";

	// Asteroid (Bot01 also uses it as its debris)
	constexpr const char* kAsteroid         = "meshes/Asteroid/Temp_Asteroid.obj";      // rock variant A
	constexpr const char* kAsteroidB        = "meshes/Asteroid/Asteroid_B.obj";         // rock variant B
	constexpr const char* kAsteroidC        = "meshes/Asteroid/Asteroid_C.obj";         // rock variant C
	// the break pieces of each rock: "meshes/Asteroid/Asteroid_<A|B|C>_Piece<1..5>.obj" (Asteroid.cpp builds the names)
	constexpr const char* kAsteroidPieceDir = "meshes/Asteroid/";

	// Bot01
	constexpr const char* kBot01            = "meshes/Bot01/Temp_AlphaWing_Enemy_Bot01.obj";
	constexpr const char* kBot01Thrust      = "meshes/Bot01/Temp_AlphaWing_Enemy_Bot01_Thrust.obj";

	// Bot02
	constexpr const char* kBot02            = "meshes/Bot02/Temp_AlphaWingEX_Bot02.obj";
	constexpr const char* kBot02Cockpit     = "meshes/Bot02/Temp_AlphaWingEX_Bot02_Cockpit.obj";
	constexpr const char* kBot02Fin         = "meshes/Bot02/Temp_AlphaWingEX_Bot02_Fin.obj";
	constexpr const char* kBot02Thrust      = "meshes/Bot02/Temp_AlphaWingEX_Bot02_Thrust.obj";
	constexpr const char* kBot02Bullet      = "meshes/Bot02/Temp_AlphaWingEX_Bot02_Bullet.obj";

	// Satellite beacon (the folder keeps the old spelling, same as the file names)
	constexpr const char* kBeaconComputer   = "meshes/SataliteBeacon/Temp_AlphaWingEX_Satalite_Beacon_ComputerModule.obj";
	constexpr const char* kBeaconDish       = "meshes/SataliteBeacon/Temp_AlphaWingEX_Satalite_Beacon_DishModule.obj";
	constexpr const char* kBeaconSolar      = "meshes/SataliteBeacon/Temp_AlphaWingEX_Satalite_Beacon_SolarPowerModule.obj";

	// A flat square, used for the red damage flash
	constexpr const char* kQuad             = "meshes/quad.obj";
}

#endif // !MESH_PATHS_H
