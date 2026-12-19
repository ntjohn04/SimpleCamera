#include "Settings.h"

#include <charconv>
#include <fstream>

namespace SimpleCamera::Settings
{
	namespace
	{
		// Relative to the game folder. Mod Organizer 2 maps this to the mod's own folder.
		constexpr auto kPath = "Data/SKSE/Plugins/SimpleCamera.ini";

		std::string_view Trim(std::string_view a_text)
		{
			constexpr auto kBlank = " \t\r\n"sv;
			const auto     first = a_text.find_first_not_of(kBlank);
			if (first == std::string_view::npos) {
				return {};
			}
			return a_text.substr(first, a_text.find_last_not_of(kBlank) - first + 1);
		}

		void Read(Number& a_number, std::string_view a_text)
		{
			float value = 0.0f;
			if (std::from_chars(a_text.data(), a_text.data() + a_text.size(), value).ec != std::errc{} || !std::isfinite(value)) {
				logger::warn("{}: '{}' is not a number, keeping {}", a_number.key, a_text, a_number.value.load());
				return;
			}
			a_number.Set(value);
		}
	}

	void Load()
	{
		std::ifstream file(kPath);
		if (!file) {
			logger::info("{} not found, using defaults", kPath);
			return;
		}

		for (std::string line; std::getline(file, line);) {
			const auto text = Trim(std::string_view(line).substr(0, line.find(';')));
			const auto equals = text.find('=');
			if (equals == std::string_view::npos) {
				continue;
			}
			const auto key = Trim(text.substr(0, equals));
			const auto value = Trim(text.substr(equals + 1));

			for (auto* toggle : toggles) {
				if (key == toggle->key) {
					toggle->value = value != "0" && value != "false";
				}
			}
			for (auto* number : numbers) {
				if (key == number->key) {
					Read(*number, value);
				}
			}
		}

		logger::info("Settings:");
		for (const auto* toggle : toggles) {
			logger::info("  {} = {}", toggle->key, toggle->value.load());
		}
		for (const auto* number : numbers) {
			logger::info("  {} = {}", number->key, number->value.load());
		}
	}

	void Save()
	{
		// Rounded, so that a dragged slider doesn't leave a row of digits behind.
		const auto write = [](const Number& a_number) {
			return std::format("{} = {:g}\n", a_number.key, std::round(a_number * 1000.0f) / 1000.0f);
		};
		const auto writeToggle = [](const Toggle& a_toggle) {
			return std::format("{} = {}\n", a_toggle.key, a_toggle ? 1 : 0);
		};

		std::ofstream file(kPath, std::ios::trunc);
		file
			<< "[SimpleCamera]\n"
			<< "; 0 = off, the camera is exactly Skyrim's own.\n"
			<< writeToggle(enabled)
			<< "\n"
			<< "; How softly the camera follows you when you move, in seconds. 0 = rigid like vanilla, 0.5 = very loose.\n"
			<< write(movementLag)
			<< "; How softly the camera swings around you when you turn it, in seconds. 0 = rigid like vanilla, 0.5 = very loose.\n"
			<< "; Where you look and aim always responds at once.\n"
			<< write(mouseLag)
			<< "\n"
			<< "; Where the camera sits on foot. Vanilla (sheathed) is 30 and -10. Horses keep Skyrim's own position.\n"
			<< "; Side: positive = over the right shoulder, 0 = centered, negative = left.\n"
			<< write(side)
			<< "; Height: higher number = higher camera.\n"
			<< write(height)
			<< "\n"
			<< "; Added to the position above while that kind of weapon is drawn. 0 = no change.\n"
			<< write(meleeSide)
			<< write(meleeHeight)
			<< write(rangedSide)
			<< write(rangedHeight)
			<< write(magicSide)
			<< write(magicHeight)
			<< "\n"
			<< "; 1 = no lag while you do this, so that you stay clear of the crosshair.\n"
			<< writeToggle(noLagAimingBow)
			<< writeToggle(noLagCasting)
			<< "\n"
			<< "; 1 = ignore the zoom (field of view change) built into some animations, like sprinting.\n"
			<< writeToggle(noAnimationZoom);
		file.flush();
		if (!file) {
			logger::warn("Could not write {}", kPath);
		}
	}

	void ResetToDefaults()
	{
		for (auto* toggle : toggles) {
			toggle->value = toggle->standard;
		}
		for (auto* number : numbers) {
			number->value = number->standard;
		}
	}
}
