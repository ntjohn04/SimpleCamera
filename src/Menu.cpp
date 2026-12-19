#include "Menu.h"

#include "Settings.h"
#include "ShoulderOffsets.h"

#include <windows.h>
// The framework header passes wide strings to GetModuleHandle, and this project isn't built as UNICODE.
#undef GetModuleHandle
#define GetModuleHandle GetModuleHandleW
#include "SKSEMenuFramework.h"

namespace SimpleCamera::Menu
{
	namespace
	{
		const char* conflict = nullptr;

		void ApplyOffsets()
		{
			SKSE::GetTaskInterface()->AddTask([] { ShoulderOffsets::Apply(Settings::enabled); });
		}

		// Takes effect while dragging; the INI is written once, on release.
		bool Slider(const char* a_label, Settings::Number& a_setting, const char* a_format, const char* a_tooltip)
		{
			float      value = a_setting;
			const bool changed = ImGui::SliderFloat(a_label, &value, a_setting.min, a_setting.max, a_format);
			if (changed) {
				a_setting.Set(value);
			}
			if (ImGui::IsItemDeactivatedAfterEdit()) {
				Settings::Save();
			}
			ImGui::SetItemTooltip("%s", a_tooltip);
			return changed;
		}

		bool Checkbox(const char* a_label, Settings::Toggle& a_setting)
		{
			bool       on = a_setting;
			const bool changed = ImGui::Checkbox(a_label, &on);
			if (changed) {
				a_setting.value = on;
				Settings::Save();
			}
			return changed;
		}

		void __stdcall Render()
		{
			using namespace Settings;

			if (conflict) {
				ImGui::TextWrapped("%s is loaded and also controls the third-person camera, so Simple Camera is switched off. Disable one of the two mods.", conflict);
				return;
			}

			if (Checkbox("Enabled", enabled)) {
				ApplyOffsets();
			}

			Slider("Movement lag", movementLag, "%.2f s", "How softly the camera follows you when you move. 0 is rigid, like vanilla.");
			Slider("Mouse lag", mouseLag, "%.2f s", "How softly the camera swings around you when you turn it. Where you look and aim always responds at once. 0 is rigid, like vanilla.");

			constexpr auto kSideTip = "Right is positive, 0 is centered, left is negative. Horses keep Skyrim's own position.";
			constexpr auto kHeightTip = "Vanilla is -10. Horses keep Skyrim's own position.";
			constexpr auto kMoreTip = "Added to the position above while this is drawn. 0 is no change.";

			bool moved = Slider("Side", side, "%.0f", kSideTip);
			moved |= Slider("Height", height, "%.0f", kHeightTip);

			ImGui::Spacing();
			ImGui::Text("Adjust the position while drawn");
			moved |= Slider("Melee side", meleeSide, "%+.0f", kMoreTip);
			moved |= Slider("Melee height", meleeHeight, "%+.0f", kMoreTip);
			moved |= Slider("Ranged side", rangedSide, "%+.0f", kMoreTip);
			moved |= Slider("Ranged height", rangedHeight, "%+.0f", kMoreTip);
			moved |= Slider("Magic side", magicSide, "%+.0f", kMoreTip);
			moved |= Slider("Magic height", magicHeight, "%+.0f", kMoreTip);
			ImGui::Spacing();

			if (moved) {
				ApplyOffsets();
			}

			Checkbox("No lag while aiming a bow", noLagAimingBow);
			ImGui::SetItemTooltip("Keeps you clear of the crosshair. Crossbows too.");
			Checkbox("No lag while casting a spell", noLagCasting);
			ImGui::SetItemTooltip("Keeps you clear of the crosshair. Staves too.");
			Checkbox("No zoom from animations", noAnimationZoom);
			ImGui::SetItemTooltip("Ignores the zoom (field of view change) built into some animations, like sprinting. Your field of view and bow zoom stay as they are.");
			ImGui::Spacing();

			if (ImGui::Button("Restore defaults")) {
				ResetToDefaults();
				ApplyOffsets();
				Save();
			}
		}
	}

	void Register(const char* a_conflict)
	{
		conflict = a_conflict;

		// The header looks the framework up when this DLL loads, which can be before the framework has.
		menuFramework = GetModuleHandleW(L"SKSEMenuFramework");
		if (!menuFramework) {
			logger::info("SKSE Menu Framework not found, settings are INI only");
			return;
		}
		SKSEMenuFramework::SetSection("Simple Camera");
		SKSEMenuFramework::AddSectionItem("Settings", Render);
	}
}
