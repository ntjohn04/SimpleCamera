#include "CameraLag.h"

#include "LagFilter.h"
#include "Settings.h"
#include "ShoulderOffsets.h"

namespace SimpleCamera::CameraLag
{
	namespace
	{
		// Longest trail, as a share of the camera's distance to the player. Towards the player it is shorter, so
		// that the camera can't end up inside them.
		constexpr float kMaxTrail = 150.0f;
		constexpr float kMaxTrailShare = 1.0f;
		constexpr float kMaxTrailShareTowardsPlayer = 0.4f;

		// Furthest the camera swings behind when turning. Keeps the player in the picture on a quick flick.
		constexpr float kMaxSwing = 25.0f * kPi / 180.0f;

		// A bigger turn than this in one frame is a camera cut, not the mouse.
		constexpr float kCutAngle = 60.0f * kPi / 180.0f;

		// Trails shorter than this are invisible. Below it the camera isn't touched at all.
		constexpr float kNegligible = 0.01f;
		constexpr float kNegligibleAngle = 0.0001f;

		// If the third-person camera hasn't run for this long and the player moved meanwhile, they were in
		// another view. (If they didn't move, the game was just paused.)
		constexpr std::uint32_t kAwayMilliseconds = 500;

		bool          standDown = false;
		LagFilter     movement;  // follows the player's eye point
		LagFilter     look;      // follows the view angles (x = yaw, y = pitch)
		std::uint32_t lastUpdate = 0;

		Vec3         ToVec(const RE::NiPoint3& a) { return { a.x, a.y, a.z }; }
		RE::NiPoint3 ToPoint(const Vec3& a) { return { a.x, a.y, a.z }; }

		// True while the player is in ordinary control of an ordinary third-person (or horse) camera.
		// Everything else has its own camera state that is never hooked: first person, furniture, kill
		// cameras, bleedout, dragon riding, free camera, menus, vanity.
		bool ShouldFollow(const RE::ThirdPersonState* a_state)
		{
			// Scripted animation cameras share the third-person class, under their own id.
			if (a_state->id != RE::CameraState::kThirdPerson && a_state->id != RE::CameraState::kMount) {
				return false;
			}
			const auto ui = RE::UI::GetSingleton();
			return Settings::enabled && !standDown && ui && !ui->IsMenuOpen(RE::DialogueMenu::MENU_NAME);
		}

		// How fast the lag fades when aiming starts: gone by the time a bow is drawn.
		constexpr float kAimFade = 0.1f;

		bool IsAimingBow(RE::Actor* a_target)
		{
			const auto state = a_target->AsActorState()->GetAttackState();
			return state >= RE::ATTACK_STATE_ENUM::kBowDraw && state <= RE::ATTACK_STATE_ENUM::kBowFollowThrough;
		}

		// From pressing the button until the spell (or staff) has been let go, in either hand.
		bool IsCasting(RE::Actor* a_target)
		{
			using Source = RE::MagicSystem::CastingSource;
			using State = RE::MagicCaster::State;
			for (const auto hand : { Source::kLeftHand, Source::kRightHand }) {
				const auto caster = a_target->GetMagicCaster(hand);
				if (caster && caster->state.get() > State::kNone && caster->state.get() <= State::kCasting) {
					return true;
				}
			}
			return false;
		}

		bool IsAiming(RE::Actor* a_target)
		{
			return (Settings::noLagAimingBow && IsAimingBow(a_target)) || (Settings::noLagCasting && IsCasting(a_target));
		}

		// Where Skyrim itself looks from when it checks the camera for walls.
		Vec3 EyePoint(RE::PlayerCamera* a_camera, RE::Actor* a_target, const Vec3& a_feet)
		{
			float height = 0.0f;
			if (a_target->IsPlayerRef()) {
				const auto onFoot = static_cast<RE::ThirdPersonState*>(a_camera->GetRuntimeData().cameraStates[RE::CameraState::kThirdPerson].get());
				if (onFoot && onFoot->thirdPersonCameraObj) {
					height = onFoot->thirdPersonCameraObj->local.translate.z;
				}
			}
			if (height <= 0.0f) {
				height = a_target->GetHeight();
			}
			return a_feet + Vec3{ 0.0f, 0.0f, height };
		}

		float MaxTrail(const Vec3& a_trail, const Vec3& a_toEye)
		{
			const float distance = a_toEye.Length();
			const float scale = distance * a_trail.Length();
			const float towards = scale > 0.0f ? std::max(0.0f, a_trail.Dot(a_toEye) / scale) : 0.0f;
			return std::min(kMaxTrail, distance * std::lerp(kMaxTrailShare, kMaxTrailShareTowardsPlayer, towards));
		}

		// Shortens the trail if it would put the camera in or behind a wall, using the same sphere sweep as
		// Skyrim's camera. Returns nothing if the trail has to be given up.
		std::optional<Vec3> KeepOutOfWalls(RE::PlayerCamera* a_camera, RE::Actor* a_target, const Vec3& a_eye, const Vec3& a_gamePosition, const Vec3& a_trail)
		{
			const auto cell = a_target->GetParentCell();
			const auto world = cell ? cell->GetbhkWorld() : nullptr;
			const auto casters = a_camera->GetRuntimeData().unk120;
			if (!world || !casters) {
				return std::nullopt;
			}

			static const auto radiusSetting = RE::INISettingCollection::GetSingleton()->GetSetting("fCameraCasterSize:Camera");
			const float       radius = radiusSetting ? radiusSetting->GetFloat() : 15.0f;

			const Vec3        wanted = a_gamePosition + a_trail;
			alignas(16) float from[4]{ a_eye.x, a_eye.y, a_eye.z, 0.0f };
			alignas(16) float to[4]{ wanted.x, wanted.y, wanted.z, 0.0f };
			alignas(16) float contact[16]{};
			RE::TESObjectREFR* actorInTheWay = nullptr;

			// CommonLib types the first parameter as the phantom, but the game passes the camera's pair of them.
			RE::TESHavokUtilities::LinearCastPhantom(reinterpret_cast<RE::bhkSimpleShapePhantom*>(casters), world, from, to, contact, &actorInTheWay, radius);

			// "to" is only changed on a hit, into the point that was touched.
			const Vec3 touched{ to[0], to[1], to[2] };
			if ((touched - wanted).Length() < kNegligible) {
				return a_trail;
			}

			const Vec3  back = a_eye - wanted;
			const float length = back.Length();
			if (length < 1.0f) {
				return std::nullopt;
			}
			const Vec3 direction = back * (1.0f / length);
			const Vec3 allowed = wanted + direction * (touched - wanted).Dot(direction) - a_gamePosition;

			// Something thin in between (a pillar) would pull the camera right up to the player. Then the game's
			// own position, which is known to be clear, is the smaller jump.
			const float jump = std::min(allowed.Length(), (allowed - a_trail).Length());
			return jump <= a_trail.Length() ? std::optional(allowed) : std::nullopt;
		}

		void Apply(RE::ThirdPersonState* a_state)
		{
			const auto camera = static_cast<RE::PlayerCamera*>(a_state->camera);
			const auto root = camera ? camera->cameraRoot.get() : nullptr;
			const auto target = camera ? camera->cameraTarget.get() : RE::ActorPtr{};
			if (!root || !target) {
				return;
			}

			// The same point Skyrim hangs its camera on: the actor's position, not an animated bone.
			const auto model = target->Get3D1(false);
			const Vec3 feet = ToVec(model ? model->world.translate : target->GetPosition());

			// Plus the height animations give it. Following that too turns a sudden change of height, as some
			// crouch animations have, into a glide.
			const Vec3 eye = EyePoint(camera, target.get(), feet);

			// The view direction itself is never changed; the angles only tell how the mouse moved.
			const auto& view = root->local.rotate;
			const float yaw = AngleNear(std::atan2(view.entry[1][0], view.entry[0][0]), look.anchor.x);
			const float pitch = std::asin(std::clamp(view.entry[2][1], -1.0f, 1.0f));
			const Vec3  angles{ yaw, pitch, 0.0f };

			// During a blend between two camera states the game updates both in one frame: advance once.
			const auto now = RE::GetDurationOfApplicationRunTime();
			if (now != lastUpdate) {
				if (now - lastUpdate > kAwayMilliseconds && (eye - movement.anchor).Length() > 1.0f) {
					movement = { .offset = {}, .anchor = eye };
					look = { .offset = {}, .anchor = angles };
				}
				lastUpdate = now;

				const float dt = RE::GetSecondsSinceLastFrame();
				const bool  active = ShouldFollow(a_state);
				const bool  aiming = IsAiming(target.get());
				const bool  cut = (angles - look.anchor).Length() > kCutAngle;
				const float longest = aiming ? kAimFade : Settings::movementLag.max;
				movement.Advance(eye, dt, std::min<float>(Settings::movementLag, longest), active && !aiming);
				look.Advance(angles, dt, std::min<float>(Settings::mouseLag, longest), active && !aiming && !cut);

				if (active) {
					ShoulderOffsets::Update();
				}
			}

			if (movement.offset.Length() < kNegligible && look.offset.Length() < kNegligibleAngle) {
				return;
			}

			const Vec3 gamePosition = ToVec(a_state->translation);
			const Vec3 arm = gamePosition - eye;
			const Vec3 swing = Orbit(arm, yaw, look.Limited(kMaxSwing)) - arm;
			Vec3       trail = movement.Limited(MaxTrail(movement.offset, eye - gamePosition)) + swing;

			// Skyrim doesn't check for walls while blending between two cameras, so there the position to compare
			// with could itself be behind one.
			if (camera->currentState && camera->currentState->id != RE::CameraState::kPCTransition) {
				const auto allowed = KeepOutOfWalls(camera, target.get(), eye, gamePosition, trail);
				if (!allowed) {
					movement.offset = {};
					look.offset = {};
					return;
				}
				if ((*allowed - trail).Length() > kNegligible) {
					// Continue from the shortened trail, so that it grows back smoothly.
					movement.offset = *allowed - swing;
					trail = *allowed;
				}
			}

			// Skyrim rebuilds both of these from nothing every frame, so there is nothing to undo later. It
			// reads the first when blending to another view, which therefore starts from the trailing camera.
			// Both are added to, never replaced, so whatever another mod did to them is kept.
			a_state->translation += ToPoint(trail);
			root->local.translate += ToPoint(trail);
			RE::NiUpdateData update{};
			root->Update(update);
		}

		// Animations zoom through a "Camera Control" bone: its z is added to the field of view, in degrees.
		// Skyrim reads it once per frame, in the update hooked below, and the animation sets it anew every frame.
		void SuppressAnimationZoom(RE::ThirdPersonState* a_state)
		{
			if (Settings::noAnimationZoom && a_state->thirdPersonFOVControl && ShouldFollow(a_state)) {
				a_state->thirdPersonFOVControl->local.translate.z = 0.0f;
			}
		}

		// Sprinting eases the camera 5 units to the left ("StartAnimatedCameraDelta" in the behavior files). With a
		// weapon drawn Skyrim never ends it, so every further sprint starts with a jump back to the right.
		// Such an offset starts at weight 0 and grows at a given rate. At rate 0 it never appears. The next start
		// or end sets a new rate, so there is nothing to undo. Animated cameras that cut in start at full weight
		// and are left alone.
		void SuppressAnimationOffset(RE::ThirdPersonState* a_state)
		{
			const bool  playing = a_state->unkA0 != 0;                                        // the bone it follows
			const float weight = std::bit_cast<std::array<float, 2>>(a_state->unkC8)[1];  // at 0xCC
			if (playing && weight == 0.0f && ShouldFollow(a_state)) {
				a_state->unkD0 = std::bit_cast<std::uint32_t>(0.0f);  // the rate
			}
		}

		// One hook, on the per-frame update shared by both states.
		template <int>
		struct UpdateHook
		{
			static void thunk(RE::ThirdPersonState* a_state, RE::BSTSmartPointer<RE::TESCameraState>& a_nextState)
			{
				SuppressAnimationZoom(a_state);
				SuppressAnimationOffset(a_state);
				original(a_state, a_nextState);
				Apply(a_state);
			}

			static void Install(REL::VariantID a_vtable)
			{
				REL::Relocation<std::uintptr_t> vtable{ a_vtable };
				original = vtable.write_vfunc(3, thunk);
			}

			static inline REL::Relocation<decltype(thunk)> original;
		};
	}

	void Install()
	{
		UpdateHook<0>::Install(RE::ThirdPersonState::VTABLE[0]);
		UpdateHook<1>::Install(RE::HorseCameraState::VTABLE[0]);
		logger::info("Camera hooks installed");
	}

	void StandDown()
	{
		standDown = true;
	}
}
