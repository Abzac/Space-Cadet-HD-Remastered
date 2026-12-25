#pragma once

// Field guide. Coordinates are centres and spans on the 1095 x 1248
// playfield, excluding the message panel. Mission IDs match control.cpp.
namespace flightGuide
{
	struct Region { const char* name; int x, y, w, h; int angle=0; };
	constexpr Region regions[] = {
		{"plunger", 985, 1192, 57, 98},
		{"rampArrows", 454, 630, 44, 99, -18},
		{"bar1", 930, 727, 81, 65},
		{"bar2", 910, 565, 84, 57},
		{"bar3", 893, 419, 79, 56},
		{"bar4", 870, 298, 78, 56},
		{"bar5", 832, 208, 74, 55},
		{"bar6", 753, 136, 68, 56},
		{"flipL", 440, 1180, 151, 108},
		{"flipR", 658, 1180, 151, 108},
		{"extraL", 162, 854, 39, 35},
		{"extraR", 875, 854, 39, 35},
		{"outL", 154, 913, 47, 83},
		{"outR", 875, 913, 44, 83},
		{"returnL", 283, 913, 43, 83},
		{"returnR", 809, 913, 44, 83},
		{"bonus", 220, 914, 48, 90},
		{"kickL", 118, 1128, 63, 64},
		{"kickR", 901, 1128, 63, 64},
		{"post", 549, 1220, 49, 55},
		{"replay", 350, 1156, 48, 48},
		{"again", 747, 1156, 48, 48},
		{"reboL", 338, 939, 111, 209},
		{"reboR", 759, 939, 111, 209},
		{"reboUL", 347, 396, 130, 26, 21},
		{"reboUR", 714, 363, 34, 111, 24},
		{"tilt", 346, 798, 55, 55},
		{"select", 304, 694, 31, 119},
		{"selA", 311, 668, 46, 36},
		{"selB", 308, 700, 46, 36},
		{"selC", 302, 730, 31, 39},
		{"ramp", 429, 549, 106, 52, -18},
		{"rampL", 216, 587, 134, 66},
		{"attack", 489, 288, 81, 82},
		{"attack", 609, 269, 81, 86},
		{"attack", 548, 362, 82, 58},
		{"remote", 308, 129, 79, 80},
		{"launch", 156, 653, 67, 61},
		{"launch", 254, 675, 66, 68},
		{"launch", 188, 721, 70, 62},
		{"reentry", 549, 186, 139, 48},
		{"hazL", 283, 334, 39, 101},
		{"hazR", 710, 275, 36, 98, -19},
		{"fuelspots", 242, 130, 29, 46},
		{"fuelspots", 322, 74, 44, 34},
		{"fuelspots", 381, 94, 29, 45, -19},
		{"fuel", 336, 589, 89, 39, -23},
		{"fuel", 306, 546, 77, 34, -23},
		{"fuel", 279, 506, 69, 33, -22},
		{"fuelMid", 255, 466, 58, 31, -22},
		{"fuelTop", 233, 393, 58, 34, -13},
		{"flagL", 223, 328, 72, 50},
		{"flagR", 766, 415, 86, 73},
		{"boost", 760, 597, 39, 117},
		{"medal", 531, 419, 109, 40, 15},
		{"mult", 438, 211, 96, 37, -24},
		{"warp", 329, 262, 68, 55},
		{"space", 697, 427, 43, 44},
		{"hole", 355, 516, 55, 55},
		{"hyper", 693, 512, 97, 106},
		{"hypExit", 678, 192, 52, 48},
		{"yellow", 805, 647, 75, 95},
		{"red", 659, 182, 87, 107},
		{"green", 424, 157, 83, 59},
		{"well", 549, 805, 58, 58},
		{"rank", 549, 805, 348, 282},
	};

	// Same order as the localised articles in FlightGuideText.inc.
	constexpr const char* parts[] = {
		"selC ramp attack remote", // First mission
		"rank flagR hyper yellow red green", // Mission awards
		"plunger bar1 bar2 bar3 bar4 bar5 bar6", // Plunger and skill shot
		"flipL flipR", // Flippers and nudging
		"select", // Mission targets
		"ramp rampArrows", // Launch ramp
		"rank", // Rank and progress
		"fuel fuelMid fuelTop", // Fuel chute
		"fuelspots", // Fuel targets
		"reentry", // Re-entry lanes
		"rampL", // Launch lanes
		"attack remote", // Attack bumpers
		"launch", // Launch bumpers
		"reboL reboR reboUL reboUR", // Rebounds
		"hazL hazR", // Hazard targets
		"outL outR kickL kickR extraL extraR", // Outlanes and kickbacks
		"returnL returnR", // Return lanes
		"bonus", // Bonus lane
		"flagL flagR", // Flags and spinners
		"warp", // Space Warp rollover
		"space", // Space Warp target
		"yellow red green", // Wormholes
		"flagR hyper hypExit", // Hyperspace chute
		"hole", // Black Hole kickout
		"well", // Gravity Well
		"boost", // Booster targets
		"medal", // Medal targets
		"mult", // Field multiplier
		"post", // Centre post
		"replay again", // Replay, Shoot Again and extra balls
		"tilt post", // Tilt and drains
	};

	struct Mission { const char *name, *zones; int lights, award; };
	constexpr Mission missions[] = {
		{"Target Practice", "attack remote", 6, 500000},
		{"Launch Training", "ramp", 6, 500000},
		{"Re-entry Training", "reentry", 6, 500000},
		{"Science Mission", "mult medal boost", 9, 750000},
		{"Stray Comet", "hazR flagR hyper hypExit", 8, 1000000},
		{"Black Hole Threat", "rampL hole", 8, 1000000},
		{"Space Radiation", "hazL yellow red green", 8, 1000000},
		{"Bug Hunt", "select hazL hazR fuelspots space mult medal boost", 7, 750000},
		{"Alien Menace", "reentry attack remote", 7, 750000},
		{"Rescue Mission", "boost flagR hyper hypExit", 7, 750000},
		{"Satellite Retrieval", "remote", 9, 1250000},
		{"Recon Mission", "reentry rampL returnL returnR bonus outL outR", 9, 1250000},
		{"Doomsday Machine", "outL outR", 9, 1250000},
		{"Cosmic Plague", "flagL flagR warp", 11, 1750000},
		{"Secret Mission", "yellow red green", 10, 1500000},
		{"Time Warp", "reboL reboR reboUL reboUR ramp flagR hyper hypExit", 12, 2000000},
		{"Maelstrom", "mult medal boost", 18, 5000000},
	};
	constexpr int slots[][4] = {{3, 4, 2, 5}, {9, 11, 10, 16}, {6, 8, 7, 15}, {12, 13, 14, 17}, {15, 16, 17, 18}};
	constexpr const char* stages[] = {
		"mult medal boost", // Drop three targets
		"select hazL hazR fuelspots space", // Hit three fixed targets
		"reentry rampL outL bonus returnL returnR outR", // Pass through five lanes
		"fuelTop", // Top up the fuel chute
		"ramp", // Shoot the launch ramp
		"flagL flagR", // Turn a flag
		"yellow red green", // Enter a wormhole
		"flagR hyper hypExit", // Shoot Hyperspace
	};
}
