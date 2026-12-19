#include "ShoulderOffsets.h"

#include "Settings.h"

// No hook here. Skyrim already has everything: it reads these five settings whenever weapons are drawn or
// sheathed, glides the camera to them, collides it with walls and corrects arrow aim for them. Vanilla
// merely has very different values for the two stances, which is the camera jump this mod removes.
namespace SimpleCamera::ShoulderOffsets
{
	namespace
	{
		struct GameSetting
		{
			const char*  name;
			RE::Setting* setting{ nullptr };
			float        original{ 0.0f };

			void Find()
			{
				setting = RE::INISettingCollection::GetSingleton()->GetSetting(name);
				if (setting) {
					original = setting->GetFloat();
				} else {
					logger::warn("Game setting {} not found", name);
				}
			}

			// Changes the value in memory only; the game never writes these to Skyrim.ini.
			void Set(bool a_active, float a_value) const
			{
				if (setting) {
					setting->data.f = a_active ? a_value : original;
				}
			}
		};

		enum class Weapon
		{
			kMelee,
			kRanged,
			kMagic
		};

		struct Stance
		{
			Weapon weapon{ Weapon::kMelee };
			bool   drawn{ false };

			bool operator==(const Stance&) const = default;
		};

		Stance applied;

		// The right hand decides; the left only if the right is empty. Fists and claws are melee.
		Stance CurrentStance(const RE::PlayerCharacter* a_player)
		{
			Stance      stance{ .drawn = a_player->AsActorState()->IsWeaponDrawn() };
			const auto* right = a_player->GetEquippedObject(false);
			const auto* held = right ? right : a_player->GetEquippedObject(true);
			if (!held) {
				return stance;
			}
			if (const auto* weapon = held->As<RE::TESObjectWEAP>()) {
				if (weapon->IsBow() || weapon->IsCrossbow()) {
					stance.weapon = Weapon::kRanged;
				} else if (weapon->IsStaff()) {
					stance.weapon = Weapon::kMagic;
				}
			} else if (held->Is(RE::FormType::Spell, RE::FormType::Scroll)) {
				stance.weapon = Weapon::kMagic;
			}
			return stance;
		}

		std::pair<float, float> Adjustment(Weapon a_weapon)
		{
			switch (a_weapon) {
			case Weapon::kRanged:
				return { Settings::rangedSide, Settings::rangedHeight };
			case Weapon::kMagic:
				return { Settings::magicSide, Settings::magicHeight };
			default:
				return { Settings::meleeSide, Settings::meleeHeight };
			}
		}

		GameSetting side{ "fOverShoulderPosX:Camera" };
		GameSetting height{ "fOverShoulderPosZ:Camera" };
		GameSetting combatSide{ "fOverShoulderCombatPosX:Camera" };
		GameSetting combatHeight{ "fOverShoulderCombatPosZ:Camera" };
		GameSetting combatDistance{ "fOverShoulderCombatAddY:Camera" };
	}

	void Apply(bool a_active)
	{
		static std::once_flag once;
		std::call_once(once, [] {
			for (auto* setting : { &side, &height, &combatSide, &combatHeight, &combatDistance }) {
				setting->Find();
			}
		});

		const auto player = RE::PlayerCharacter::GetSingleton();
		if (player) {
			applied = CurrentStance(player);
		}
		const auto [moreSide, moreHeight] = Adjustment(applied.weapon);

		side.Set(a_active, Settings::side);
		height.Set(a_active, Settings::height);
		combatSide.Set(a_active, Settings::side + moreSide);
		combatHeight.Set(a_active, Settings::height + moreHeight);
		combatDistance.Set(a_active, 0.0f);

		// The game only re-reads them when weapons are drawn or sheathed, so ask it to do so now.
		const auto camera = RE::PlayerCamera::GetSingleton();
		if (!camera || !player) {
			return;
		}
		if (const auto state = static_cast<RE::ThirdPersonState*>(camera->GetRuntimeData().cameraStates[RE::CameraState::kThirdPerson].get())) {
			state->ProcessWeaponDrawnChange(applied.drawn);
		}
	}

	void Update()
	{
		if (const auto player = RE::PlayerCharacter::GetSingleton(); player && CurrentStance(player) != applied) {
			Apply(true);
		}
	}
}
