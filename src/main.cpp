#include "CameraLag.h"
#include "Menu.h"
#include "Settings.h"
#include "ShoulderOffsets.h"

namespace
{
	const char* conflict = nullptr;

	// Mods that take over the whole third-person camera. Two of them at once would smooth it twice.
	const char* FindConflict()
	{
		for (const auto& [dll, name] : { std::pair{ L"SmoothCam.dll", "SmoothCam" }, std::pair{ L"Cinemacam.dll", "Cinemacam" } }) {
			if (REX::W32::GetModuleHandleW(dll)) {
				return name;
			}
		}
		return nullptr;
	}

	void OnMessage(SKSE::MessagingInterface::Message* a_message)
	{
		using namespace SimpleCamera;

		switch (a_message->type) {
		case SKSE::MessagingInterface::kPostLoad:
			conflict = FindConflict();
			if (conflict) {
				CameraLag::StandDown();
				logger::warn("{} is loaded and controls the same camera: Simple Camera is switched off", conflict);
			}
			Menu::Register(conflict);
			break;
		case SKSE::MessagingInterface::kDataLoaded:
		case SKSE::MessagingInterface::kPostLoadGame:  // a save can hold the offsets it was made with
		case SKSE::MessagingInterface::kNewGame:
			if (!conflict) {
				ShoulderOffsets::Apply(Settings::enabled);
			}
			break;
		default:
			break;
		}
	}
}

SKSEPluginLoad(const SKSE::LoadInterface* a_skse)
{
	SKSE::Init(a_skse);

	SimpleCamera::Settings::Load();

	// As early as possible, so that mods hooking the same function later run after this one and have the
	// last word on the camera.
	SimpleCamera::CameraLag::Install();

	return SKSE::GetMessagingInterface()->RegisterListener(OnMessage);
}
