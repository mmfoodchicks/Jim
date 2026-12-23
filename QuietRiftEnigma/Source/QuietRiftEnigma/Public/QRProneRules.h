#pragma once

// Lying flat (Z). Numbers only; the character does it (QRCharacterMotion.cpp).
// Engine-free; tested by Tools/Tests/aim_rules.cpp and noise_rules.cpp.

namespace QRProne
{
	constexpr float HalfHeightCm   = 34.0f;    // the body's capsule; a crouch keeps 40
	constexpr float CrouchHalfCm   = 40.0f;
	constexpr float EyeOverGround  = 28.0f;
	constexpr float SpeedCm        = 90.0f;    // on the elbows
	constexpr float ShiftSeconds   = 0.9f;     // down or up; nobody runs or jumps before it is over
	constexpr float ShiftSpeed     = 0.35f;    // share of the pace meanwhile
	constexpr float KickShare      = 0.55f;    // what is left of a gun's climb on both elbows
	constexpr float BodyOverGround = 14.0f;    // the lying figure other players see
	constexpr float BodyBehindCm   = 88.0f;    // its feet, behind the middle

	// Where the eye sits against the middle of the capsule.
	constexpr float EyeHeight() { return EyeOverGround - HalfHeightCm; }
}
