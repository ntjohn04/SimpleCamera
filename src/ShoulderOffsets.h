#pragma once

namespace SimpleCamera::ShoulderOffsets
{
	// Gives Skyrim's over-the-shoulder settings this mod's position, or puts back the values the game started
	// with when the mod is off. Call on the game's thread, after data has loaded.
	void Apply(bool a_active);

	// Call every frame while the mod is active: applies again when another kind of weapon comes into play.
	void Update();
}
