// Checks the smoothing maths without Skyrim. Built and run by build.ps1.
#include "../src/LagFilter.h"

#include <cstdio>
#include <initializer_list>

using SimpleCamera::AngleNear;
using SimpleCamera::kPi;
using SimpleCamera::LagFilter;
using SimpleCamera::Orbit;
using SimpleCamera::Vec3;

namespace
{
	constexpr float kLag = 0.07f;
	int             failures = 0;

	void Check(bool a_ok, const char* a_what)
	{
		std::printf("%s  %s\n", a_ok ? "ok  " : "FAIL", a_what);
		failures += a_ok ? 0 : 1;
	}

	bool Near(float a, float b, float a_tolerance) { return std::abs(a - b) <= a_tolerance; }

	// Runs at 500 units/s for a_seconds, then returns the filter.
	LagFilter Run(int a_fps, float a_seconds)
	{
		LagFilter   filter;
		const float dt = 1.0f / static_cast<float>(a_fps);
		const int   frames = static_cast<int>(a_seconds * static_cast<float>(a_fps) + 0.5f);
		for (int i = 1; i <= frames; ++i) {
			filter.Advance({ 500.0f * dt * static_cast<float>(i), 0.0f, 0.0f }, dt, kLag, true);
		}
		return filter;
	}
}

int main()
{
	// Frame rate independence, while still speeding up and once settled.
	for (const float seconds : { 0.1f, 2.0f }) {
		const float reference = Run(240, seconds).offset.x;
		for (const int fps : { 20, 30, 60, 120 }) {
			Check(Near(Run(fps, seconds).offset.x, reference, 0.1f), "same trail at every frame rate");
		}
	}
	Check(Near(Run(60, 2.0f).offset.x, -500.0f * kLag, 0.05f), "settles at speed * lag, behind the movement");

	// A single step never moves the camera further than the step: no overshoot even on a long hitch.
	{
		LagFilter filter;
		filter.Advance({ 100.0f, 0.0f, 0.0f }, 0.5f, kLag, true);
		Check(filter.offset.x <= 0.0f && filter.offset.x >= -100.0f, "no overshoot on a long frame");
	}

	// Entering dialogue while running: the trail fades smoothly to nothing and takes no movement in.
	{
		LagFilter filter = Run(60, 2.0f);
		const float start = filter.offset.x;
		float       previous = start;
		bool        smooth = true;
		for (int i = 1; i <= 60; ++i) {
			filter.Advance(filter.anchor + Vec3{ 8.0f, 0.0f, 0.0f }, 1.0f / 60.0f, kLag, false);
			smooth &= filter.offset.x >= previous && filter.offset.x <= 0.0f;
			previous = filter.offset.x;
		}
		Check(smooth, "fades without reversing when not following");
		Check(Near(filter.offset.x, 0.0f, 0.01f), "fades out completely when not following");
	}

	// A teleport neither throws the camera nor cuts the trail that was there.
	{
		LagFilter   filter = Run(60, 2.0f);
		const float before = filter.offset.x;
		filter.Advance(filter.anchor + Vec3{ 10000.0f, 0.0f, 0.0f }, 1.0f / 60.0f, kLag, true);
		Check(filter.offset.x > before && filter.offset.x < 0.0f, "teleport adds no trail");
	}

	// Paused time holds still; the movement is picked up afterwards.
	{
		LagFilter   filter = Run(60, 2.0f);
		const float before = filter.offset.x;
		filter.Advance(filter.anchor + Vec3{ 5.0f, 0.0f, 0.0f }, 0.0f, kLag, true);
		Check(filter.offset.x == before, "holds still while time is stopped");
	}

	// Lag 0 is exactly vanilla.
	{
		LagFilter filter = Run(60, 2.0f);
		filter.Advance(filter.anchor + Vec3{ 8.0f, 0.0f, 0.0f }, 1.0f / 60.0f, 0.0f, true);
		Check(filter.offset.Length() == 0.0f, "lag 0 leaves the camera alone");
	}

	// The limit keeps the direction, holds, barely touches a normal trail, and never goes rigid.
	{
		LagFilter filter;
		filter.offset = { 300.0f, 400.0f, 0.0f };
		const Vec3 shown = filter.Limited(75.0f);
		Check(Near(shown.x, 45.0f, 0.01f) && Near(shown.y, 60.0f, 0.01f), "limit keeps direction and holds");
		filter.offset = { 25.0f, 0.0f, 0.0f };
		Check(Near(filter.Limited(142.0f).x, 25.0f, 0.5f), "normal trail is practically unchanged");
		filter.offset = { 90.0f, 0.0f, 0.0f };
		const float longer = filter.Limited(142.0f).x;
		filter.offset = { 80.0f, 0.0f, 0.0f };
		Check(longer - filter.Limited(142.0f).x > 5.0f, "a long trail still reacts to movement");
	}

	// Mouse lag: the camera goes around the player at the same distance, and the right way.
	{
		const Vec3 arm{ 30.0f, -140.0f, 10.0f };  // looking along +y, camera behind
		const Vec3 turned = Orbit(arm, 0.0f, { 0.3f, 0.2f, 0.0f });
		Check(Near(turned.Length(), arm.Length(), 0.01f), "swinging keeps the distance");
		const Vec3 left = Orbit({ 0.0f, -100.0f, 0.0f }, 0.0f, { kPi / 2.0f, 0.0f, 0.0f });
		Check(Near(left.x, 100.0f, 0.01f) && Near(left.y, 0.0f, 0.01f), "yaw goes counterclockwise");
		const Vec3 up = Orbit({ 0.0f, -100.0f, 0.0f }, 0.0f, { 0.0f, 0.5f, 0.0f });
		Check(up.z < -40.0f, "looking up puts the camera lower");
		const Vec3 east = Orbit({ -100.0f, 0.0f, 0.0f }, -kPi / 2.0f, { 0.0f, 0.5f, 0.0f });
		Check(east.z < -40.0f && Near(east.y, 0.0f, 0.01f), "pitch follows the view direction");
		// Full game case: the lagged position must equal the camera of the lagged view.
		const Vec3 view{ 0.6f, 0.1f, 0.0f };
		const Vec3 lag{ -0.25f, 0.15f, 0.0f };
		const Vec3 now = Orbit(arm, 0.0f, view);
		const Vec3 lagged = Orbit(now, view.x, lag);
		const Vec3 expected = Orbit(arm, 0.0f, view + lag);
		Check((lagged - expected).Length() < 0.01f, "the camera is where the lagged view would have it");
		Check(Near(AngleNear(-3.1f, 3.1f), 3.1832f, 0.001f), "turning past half a turn is a small step");
	}

	// Turning at a steady speed lags by the same angle at any frame rate.
	{
		for (const int fps : { 30, 144 }) {
			LagFilter   look;
			const float dt = 1.0f / static_cast<float>(fps);
			for (int i = 1; i <= fps * 2; ++i) {
				look.Advance({ AngleNear(1.5f * dt * static_cast<float>(i), look.anchor.x), 0.0f, 0.0f }, dt, 0.08f, true);
			}
			Check(Near(look.offset.x, -0.12f, 0.001f), "steady turn lags by speed * lag");
		}
	}

	return failures;
}
