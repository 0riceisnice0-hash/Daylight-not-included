// The Hollow (Beta 2 cave) anchors, Unreal cm: X forward, Y right, Z up. Owner: WORLD. Mirrors Art/cave3/layout.py (the Blender build reads the
// same numbers) and docs/design/WORLD.md. Version 1 (greybox), 15 Dec 2026. Numbers may move a little between versions: use the names.
//
// Picture (plan view, +X to the right of the page, +Y up the page):
//   +Y wall  ......................................................................
//            [ ramp y 1850..2450, climbs towards -X ]  [Sunspot]   [ HOME ZONE ]
//   y 1700 ................ farm floor ......................... ramp foot   spring/hut/lift/chute
//            farm floor A (x -6500..1200)                     strip B       strip C (x 2300..3300)
//   -Y wall  ......................................................................
//   -X wall x -6600                                                         +X wall x 3300
// The slope tunnel leaves the hall at x -1200 (high on the ramp) and runs on at 30 degrees to the surface plateau at x -9881, where the
// Perfect Mirror stands outside in daylight. The beam runs down the tunnel axis, 200 cm above the ramp, and lands as the Sunspot.
#pragma once

#include "CoreMinimal.h"

namespace DNIHollow
{
	// ---------------------------------------------------------------- grid: 100 x 100 cm cells and 100 cm levels, origin at world (0,0,0)
	inline constexpr float CellSize = 100.f;
	inline const FVector GridOrigin(0.f, 0.f, 0.f);   // cell (i,j) covers x i*100..i*100+100, y j*100..j*100+100. Level 0 is z 0.
	inline FIntPoint CellOf(const FVector& P) { return FIntPoint(FMath::FloorToInt(P.X / CellSize), FMath::FloorToInt(P.Y / CellSize)); }
	inline FVector CellCentre(const FIntPoint& C, float Z = 0.f) { return FVector((C.X + 0.5f) * CellSize, (C.Y + 0.5f) * CellSize, Z); }

	// ---------------------------------------------------------------- the beam (the Perfect Mirror's one steady stream)
	inline constexpr float SlopeDegrees = 30.f;
	inline constexpr float SlopeTan = 0.57735027f;     // tan 30
	inline constexpr float BeamRadius = 45.f;
	inline constexpr float BeamHeightAboveRamp = 200.f; // vertical gap between the ramp surface and the beam axis
	inline const FVector SunDirection(0.8660254f, 0.f, -0.5f);               // direction the light travels (unit): down the tunnel, towards +X
	inline const FVector SunspotCentre(1550.f, 2150.f, 0.f);                 // where the axis meets the floor: oval 90 wide (Y) x 180 long (X)
	inline const FVector PerfectMirror(-3080.f, 2150.f, 2673.2f);             // centre of the glass, just outside the daylight mouth; beam starts here
	inline const FVector SlopePortal(-1200.f, 2150.f, 1587.7f);              // beam axis where the tunnel mouth opens into the hall
	inline const FVector MirrorTop = PerfectMirror;                          // alias used by older notes
	inline constexpr float BeamClearRadius = 142.f;                          // nothing solid within this of the axis, mirror to Sunspot (checked)

	// ---------------------------------------------------------------- the slope and the ramp (surface plane: z = (RampFootX - x) * SlopeTan)
	inline constexpr float RampFootX = 1203.6f;        // ramp meets the floor here
	inline const FVector RampFoot(1203.6f, 2150.f, 0.f);
	inline const FVector RampTop(-1200.f, 2150.f, 1387.7f); // ramp becomes the tunnel floor here
	inline constexpr float RampYMin = 1850.f, RampYMax = 2450.f;  // walkable width 600; the +Y wall is at 2450
	inline constexpr float TunnelHeight = 550.f;       // clear height measured square to the floor plane
	inline constexpr float TunnelMouthX = -2607.f;     // tunnel floor meets the surface plateau (daylight end)
	inline constexpr float SurfaceZ = 2200.f;          // the ground outside the daylight mouth (the lift shaft still rises to ShaftTopZ for the town)
	inline float RampSurfaceZ(float X) { return (RampFootX - X) * SlopeTan; }

	// ---------------------------------------------------------------- player start (LEAD decision, Beta 3): at the TOP of the entrance
	// slope, just inside the daylight mouth, looking DOWN into the cave so the first thing a new game shows is the reveal. Off the beam
	// axis (y 2150, 200 cm above the ramp, clear radius 142): y 2330 keeps the body out of the Perfect Mirror's beam.
	inline const FVector PlayerStart(-2350.f, 2330.f, 2052.f);   // feet, on the slope plane: RampSurfaceZ(-2350) = 2051.6. Eye is at +165.
	inline constexpr float PlayerStartYaw = 0.f;            // facing +X: down the slope into the hall
	inline constexpr float PlayerStartPitch = -10.f;        // a little down: the tunnel floor leads the eye to the opening

	// ---------------------------------------------------------------- the hall
	inline const FVector HallMin(-6600.f, -3400.f, 0.f);    // floor rectangle of the whole hall (walls stand just outside it)
	inline const FVector HallMax(3300.f, 2450.f, 3400.f);   // z = lowest roof
	inline constexpr float RoofZ = 3400.f;

	// ---------------------------------------------------------------- the buildable floor: union of three rectangles, all z 0 and dead flat.
	// Each is { MinX, MinY, MaxX, MaxY }; edges lie on 100 cm lines, so they hold a whole number of cells.
	struct FRect2 { float MinX, MinY, MaxX, MaxY; };
	inline constexpr FRect2 FarmFloorA{ -6000.f, -3100.f, 1200.f, 1500.f };   // the big one: 72 m x 46 m; a rubble margin of 2-6 m lies between it and the walls
	inline constexpr FRect2 FloorStripB{ 1200.f, -3100.f, 2300.f, 2400.f };   // runs past the ramp foot; holds the Sunspot
	inline constexpr FRect2 FloorStripC{ 2300.f, -3100.f, 3200.f, 900.f };    // along the +X wall, south of the home zone
	inline constexpr int32 NumBuildableRects = 3;
	inline constexpr FRect2 BuildableRects[NumBuildableRects] = { FarmFloorA, FloorStripB, FloorStripC };
	// ---------------------------------------------------------------- the home zone: NO BUILD. The +X / +Y corner, straight ahead off the ramp.
	inline constexpr FRect2 HomeZone{ 2300.f, 900.f, 3300.f, 2400.f };       // 10 m (X) x 15 m (Y), floor z 0
	inline constexpr float HomeZoneHeight = 600.f;                           // volume used by the no-build test
	inline constexpr bool IsInHomeZone(float X, float Y) { return X >= HomeZone.MinX && X < HomeZone.MaxX && Y >= HomeZone.MinY && Y < HomeZone.MaxY; }
	inline bool IsBuildableXY(float X, float Y)
	{
		for (const FRect2& R : BuildableRects) if (X >= R.MinX && X < R.MaxX && Y >= R.MinY && Y < R.MaxY) return !IsInHomeZone(X, Y);
		return false;
	}

	// A hand-built no-build ring also covers the ramp's foot walkway (y 1700..1850) because the floor there is not in any buildable rectangle.

	// ---------------------------------------------------------------- home furniture (feet positions, z 0). All inside HomeZone.
	inline const FVector HutPos(2950.f, 1950.f, 0.f);          // hut centre; footprint about 6 m (X) x 8 m (Y), its door faces -X. Back to the +X wall.
	inline const FVector2D HutSize(600.f, 800.f);
	inline const FVector LiftPos(3000.f, 1200.f, 0.f);         // lift car centre; shaft 400 x 400 carved straight up from here to ShaftTopZ
	inline const FVector2D LiftShaftHalf(200.f, 200.f);        // shaft x 2800..3200, y 1000..1400
	inline constexpr float ShaftTopZ = 2200.f;                 // the lift comes up into the lift yard (ground level 2200); HOME builds the lift-house there
	inline constexpr FRect2 LiftYard{ 2450.f, 550.f, 3650.f, 1850.f };   // walled ground at the top of the shaft; the shaft hole is x 2800-3200, y 1000-1400
	inline const FVector SellChutePos(2300.f, 1250.f, 0.f);    // hopper mouth on the zone's -X edge; belts arrive from -X along y 1200..1300
	inline const FIntPoint SellChuteCell(22, 12);              // the last belt cell before the mouth (x 2200..2300, y 1200..1300)
	inline const FIntPoint SellChuteDir(1, 0);                 // items travel +X into the chute
	inline const FVector SellChuteFacing(-1.f, 0.f, 0.f);      // the mouth faces -X (towards the farm)
	inline const FVector SpringPos(2450.f, 2380.f, 0.f);       // basin at the foot of the +Y wall, in the zone's NW corner
	inline const FVector NoticeBoardPos(2400.f, 1700.f, 0.f);  // order board, by the hut door


	// ---------------------------------------------------------------- the slope tunnel: arched, 600 wide, 635 high (vertical), floor plane z = (RampFootX - x) * SlopeTan.
	// Old timber frames HOME can model: Pos is the middle of the floor, the frame spans y +-300 and stands square to the tunnel axis (pitch -30 degrees, yaw 180).
	struct FTimberFrame { FVector Pos; float Pitch; float Yaw; };
	inline const FTimberFrame TunnelFrames[] = {
		{ FVector(-1400.f, 2150.f, 1500.5f), -30.f, 180.f } };  // one frame only; HOME may skip it: the entrance is now a rough cave mouth
	inline constexpr float TunnelHalfWidth = 300.f;
	// Ramp: small stone treads (15 cm rise), low parapet with rounded posts along y 1850..1892; posts every 320 cm from x 1163.6 up the ramp.
	// Slope surface vertex colours on the floor: G = sun-bleached stone at the Sunspot, A = worn ring.

	// ---------------------------------------------------------------- the far end is darker: LOOK can use this as the dark centre
	inline const FVector FarEndCentre(-5800.f, -500.f, 300.f);
	inline constexpr float FarEndRadius = 2200.f;

	// ---------------------------------------------------------------- spots for HOME's wall dressing (centre of a 5 m patch of wall, facing into the room)
	// Yaw is the direction the wall faces (the way a prop should point).
	struct FDressSpot { FVector Pos; float Yaw; };
	inline const FDressSpot WallSpots[] = {
		{ FVector(3295.f, 1500.f, 150.f), 180.f }, { FVector(3295.f, 400.f, 150.f), 180.f }, { FVector(3295.f, -900.f, 150.f), 180.f }, { FVector(3295.f, -2200.f, 150.f), 180.f },
		{ FVector(-6595.f, 1000.f, 150.f), 0.f }, { FVector(-6595.f, -1200.f, 150.f), 0.f }, { FVector(-6595.f, -2600.f, 150.f), 0.f },
		{ FVector(-4000.f, -3395.f, 150.f), 90.f }, { FVector(-1500.f, -3395.f, 150.f), 90.f }, { FVector(1200.f, -3395.f, 150.f), 90.f }, { FVector(2900.f, -3395.f, 150.f), 90.f },
		{ FVector(-5500.f, 1695.f, 150.f), -90.f }, { FVector(-3800.f, 1695.f, 150.f), -90.f },
		{ FVector(2800.f, 2445.f, 200.f), -90.f }, { FVector(1900.f, 2445.f, 200.f), -90.f },
	};
}
