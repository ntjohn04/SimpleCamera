#pragma once

#include <atomic>

namespace SimpleCamera::Settings
{
	// Atomic because the menu may draw on a different thread than the camera updates on.
	struct Number
	{
		const char*        key;
		float              standard;
		float              min;
		float              max;
		std::atomic<float> value{ standard };

		operator float() const { return value; }
		void Set(float a_value) { value = std::clamp(a_value, min, max); }
	};

	struct Toggle
	{
		const char*       key;
		bool              standard;
		std::atomic<bool> value{ standard };

		operator bool() const { return value; }
	};

	inline Toggle enabled{ "bEnabled", true };

	// In seconds.
	inline Number movementLag{ "fCameraLag", 0.25f, 0.0f, 0.5f };
	inline Number mouseLag{ "fMouseLag", 0.15f, 0.0f, 0.5f };

	// Camera position, always.
	inline Number side{ "fSideOffset", 35.0f, -100.0f, 100.0f };
	inline Number height{ "fHeightOffset", -10.0f, -100.0f, 100.0f };

	// Added to the position while that kind of weapon is drawn.
	inline Number meleeSide{ "fMeleeSide", 0.0f, -50.0f, 50.0f };
	inline Number meleeHeight{ "fMeleeHeight", 0.0f, -50.0f, 50.0f };
	inline Number rangedSide{ "fRangedSide", 10.0f, -50.0f, 50.0f };
	inline Number rangedHeight{ "fRangedHeight", 5.0f, -50.0f, 50.0f };
	inline Number magicSide{ "fMagicSide", 0.0f, -50.0f, 50.0f };
	inline Number magicHeight{ "fMagicHeight", 0.0f, -50.0f, 50.0f };

	// Both lags move the player across the screen, which can put them in front of the crosshair.
	inline Toggle noLagAimingBow{ "bNoLagAimingBow", true };
	inline Toggle noLagCasting{ "bNoLagCasting", false };

	// Only the zoom built into animations. The game's and other mods' field of view stay as they are.
	inline Toggle noAnimationZoom{ "bNoAnimationZoom", true };

	inline const std::array<Toggle*, 4>  toggles{ &enabled, &noLagAimingBow, &noLagCasting, &noAnimationZoom };
	inline const std::array<Number*, 10> numbers{
		&movementLag, &mouseLag, &side, &height, &meleeSide, &meleeHeight, &rangedSide, &rangedHeight, &magicSide, &magicHeight
	};

	void Load();
	void Save();
	void ResetToDefaults();
}
