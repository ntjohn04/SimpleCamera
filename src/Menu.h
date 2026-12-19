#pragma once

namespace SimpleCamera::Menu
{
	// Adds the settings page to SKSE Menu Framework. Does nothing if that isn't installed.
	// a_conflict: name of the camera mod this one stands down for, or nullptr.
	void Register(const char* a_conflict);
}
