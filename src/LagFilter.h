#pragma once

#include <cmath>

// The smoothing maths. No game types, so it can be tested without Skyrim (see tests/).
namespace SimpleCamera
{
	struct Vec3
	{
		float x{ 0.0f };
		float y{ 0.0f };
		float z{ 0.0f };

		friend Vec3 operator+(const Vec3& a, const Vec3& b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
		friend Vec3 operator-(const Vec3& a, const Vec3& b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
		friend Vec3 operator*(const Vec3& a, float s) { return { a.x * s, a.y * s, a.z * s }; }

		[[nodiscard]] float Dot(const Vec3& o) const { return x * o.x + y * o.y + z * o.z; }
		[[nodiscard]] float Length() const { return std::sqrt(Dot(*this)); }
	};

	// Exponential follow. Stores only how far the camera currently trails behind where the game put it.
	//
	// There is one rule for every "the mod should not act now" case: stop feeding movement in. What is
	// left of the trail then fades out by itself, so there is never a pop and nothing to reset.
	class LagFilter
	{
	public:
		// A bigger step than this in one frame is a teleport or a load, not movement.
		static constexpr float kTeleportDistance = 400.0f;

		// a_lagTime: time constant in seconds. The trail at a constant speed is speed * a_lagTime.
		// a_follow:  false = take no movement in, only let the existing trail fade.
		void Advance(const Vec3& a_anchor, float a_dt, float a_lagTime, bool a_follow)
		{
			if (a_dt <= 0.0f) {
				return;  // time is stopped: hold still
			}

			const Vec3 step = a_anchor - anchor;
			anchor = a_anchor;

			if (a_lagTime < 0.001f) {
				offset = {};
				return;
			}

			// Exact solution for movement at constant speed during the frame. This is what makes the
			// result the same at any frame rate, not just "multiplied by delta time".
			const float decay = std::exp(-a_dt / a_lagTime);
			offset = offset * decay;
			if (a_follow && step.Length() < kTeleportDistance) {
				offset = offset - step * ((1.0f - decay) * a_lagTime / a_dt);
			}
		}

		// The trail to show: never longer than a_maxLength, but approaching it gradually. A hard cut-off would
		// lock the camera at a fixed distance, which looks exactly like having no lag.
		[[nodiscard]] Vec3 Limited(float a_maxLength) const
		{
			const float length = offset.Length();
			if (length < 0.001f || a_maxLength <= 0.0f) {
				return {};
			}
			return offset * (a_maxLength * std::tanh(length / a_maxLength) / length);
		}

		Vec3 offset;  // trail, relative to what is followed
		Vec3 anchor;  // what is followed (a position, or the view angles in radians), last frame
	};

	inline constexpr float kPi = 3.14159265f;

	// The same angle within half a turn of a_near, so that passing north isn't seen as a full turn.
	inline float AngleNear(float a_angle, float a_near)
	{
		return a_near + std::remainder(a_angle - a_near, 2.0f * kPi);
	}

	// Moves the camera around the player. a_arm: from the player's eyes to the camera. a_yaw: where the
	// camera looks (counterclockwise). a_turn: how far to go around, x = yaw, y = pitch (up).
	inline Vec3 Orbit(const Vec3& a_arm, float a_yaw, const Vec3& a_turn)
	{
		// Pitch, around the camera's sideways axis.
		const Vec3  right{ std::cos(a_yaw), std::sin(a_yaw), 0.0f };
		const Vec3  cross{ right.y * a_arm.z, -right.x * a_arm.z, right.x * a_arm.y - right.y * a_arm.x };
		const float cosPitch = std::cos(a_turn.y);
		const Vec3  pitched = a_arm * cosPitch + cross * std::sin(a_turn.y) + right * (right.Dot(a_arm) * (1.0f - cosPitch));

		// Yaw, around the vertical.
		const float c = std::cos(a_turn.x);
		const float s = std::sin(a_turn.x);
		return { pitched.x * c - pitched.y * s, pitched.x * s + pitched.y * c, pitched.z };
	}
}
