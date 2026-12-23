#pragma once

// Aiming: where each weapon sits while it is held up to the eye, how much the
// view drifts, and what a melee guard stops. No engine types, so
// Tools/Tests/aim_rules.cpp compiles this file alone.
//
// All lengths are centimetres. "Model" is the weapon's own space with the
// Grip socket at the origin (+X muzzle, +Z up); "eye" is camera space
// (+X forward, +Y right, +Z up).

#include <cmath>
#include <string_view>

namespace QRAimRules
{
	constexpr bool Has(std::string_view Text, std::string_view Token)
	{
		return Text.find(Token) != std::string_view::npos;
	}

	// ── Sights ───────────────────────────────────────────────────────

	// Two points on the model the eye lines up: over (or through) the rear
	// one onto the front one. A model with sockets named SightRear and
	// SightFront overrides these.
	struct FSight
	{
		float RearX = 0.0f, RearZ = 0.0f;
		float FrontX = 0.0f, FrontZ = 0.0f;
		float EyeBack = 28.0f;   // eye to the rear point
	};

	// Measured on the 2026-12-10 models. The rear sights are solid blocks, so
	// the eye passes 1 to 2 mm over them. Id in upper case.
	constexpr bool SightFor(std::string_view Id, FSight& Out)
	{
		if (Has(Id, "SMG"))       { Out = { -8.5f, 14.25f, 14.8f, 12.4f, 26.0f }; return true; }
		if (Has(Id, "CARBINE"))   { Out = { -6.0f, 13.25f, 38.0f, 12.6f, 28.0f }; return true; }
		if (Has(Id, "LONGRANGE")) { Out = { -8.0f, 15.60f, 34.0f, 15.6f, 16.0f }; return true; }
		if (Has(Id, "DMR"))       { Out = { -7.0f, 15.60f, 26.0f, 15.6f, 16.0f }; return true; }
		if (Has(Id, "PUMP") || Has(Id, "SHOTGUN")) { Out = { -4.0f, 12.10f, 65.0f, 11.0f, 28.0f }; return true; }
		if (Has(Id, "SNIPER"))    { Out = { 9.0f, 10.50f, 19.0f, 10.5f, 24.0f }; return true; }
		if (Has(Id, "PISTOL"))    { Out = { 1.0f, 10.05f, 17.6f, 10.0f, 44.0f }; return true; }
		if (Has(Id, "CROSSBOW"))  { Out = { 3.0f, 9.20f, 44.0f, 8.2f, 30.0f }; return true; }
		return false;
	}

	// Where the grip goes, in eye space, and how the weapon is turned.
	struct FHold
	{
		float X = 0.0f, Y = 0.0f, Z = 0.0f;
		float Pitch = 0.0f, Yaw = 0.0f, Roll = 0.0f;   // degrees, engine sense
	};

	constexpr float Pi = 3.14159265358979f;

	// Puts the sight line exactly on the middle of the view: the rear point
	// EyeBack in front of the eye, the front point behind it on the axis.
	inline FHold HoldFor(const FSight& Sight)
	{
		const float Rise = std::atan2(Sight.FrontZ - Sight.RearZ, Sight.FrontX - Sight.RearX);
		// Pitch by -Rise: a nose-up turn moves +X toward +Z.
		const float C = std::cos(-Rise), S = std::sin(-Rise);
		FHold Hold;
		Hold.Pitch = -Rise * 180.0f / Pi;
		Hold.X = Sight.EyeBack - (C * Sight.RearX - S * Sight.RearZ);
		Hold.Z = -(S * Sight.RearX + C * Sight.RearZ);
		return Hold;
	}

	// A model point in eye space, for the test and for the tuning of new models.
	inline void ToEye(const FHold& Hold, float ModelX, float ModelZ, float& OutX, float& OutZ)
	{
		const float A = Hold.Pitch * Pi / 180.0f;
		OutX = Hold.X + std::cos(A) * ModelX - std::sin(A) * ModelZ;
		OutZ = Hold.Z + std::sin(A) * ModelX + std::cos(A) * ModelZ;
	}

	// What a raised weapon without gun sights looks like. Top is the height of
	// the model above its grip.
	constexpr bool RaisedHoldFor(std::string_view Id, float Top, FHold& Out)
	{
		// Arrow 5 cm over the grip, just under the eye; the limbs lean out.
		if (Has(Id, "BOW") && !Has(Id, "CROSSBOW")) { Out = { 47.0f, -2.0f, -8.5f, 0.0f, 0.0f, 12.0f }; return true; }
		// In front of the chest, the rim just under the eyes, whatever its size.
		if (Has(Id, "SHIELD")) { Out = { 44.0f, -7.0f, -Top - 2.5f, 0.0f, -4.0f, 0.0f }; return true; }
		return false;
	}

	// The same shield at rest: lower and further to the side.
	constexpr FHold ShieldAtRest(float Top) { return { 46.0f, -14.0f, -Top - 12.0f, 0.0f, -20.0f, 0.0f }; }

	// A blade or club held across the body.
	constexpr FHold GuardHold() { return { 40.0f, 13.0f, -20.0f, 38.0f, -58.0f, 0.0f }; }

	// ── Raising it ───────────────────────────────────────────────────

	// Shots count as aimed from here on; before that the gun is still moving.
	constexpr float AimedFrom = 0.8f;
	// The scope picture takes over from the model here.
	constexpr float ScopeFrom = 0.9f;

	// Down is a little faster than up.
	constexpr float StepAim(float Alpha, bool bAiming, float SecondsUp, float DeltaSeconds)
	{
		const float Up = SecondsUp > 0.02f ? SecondsUp : 0.02f;
		const float Next = Alpha + (bAiming ? DeltaSeconds / Up : -DeltaSeconds * 1.3f / Up);
		return Next < 0.0f ? 0.0f : (Next > 1.0f ? 1.0f : Next);
	}

	constexpr float Smooth(float X)
	{
		const float T = X < 0.0f ? 0.0f : (X > 1.0f ? 1.0f : X);
		return T * T * (3.0f - 2.0f * T);
	}

	// ── Sway ─────────────────────────────────────────────────────────

	// Degrees the point of aim drifts. Crouched and rested it is small; on
	// the move, winded, or behind a 16x scope (design: "increased sway") more.
	constexpr float SwayDegrees(float Zoom, bool bCrouched, float SpeedCmPerSec, float BreathLeft, bool bProne = false)
	{
		const float Breath = BreathLeft < 0.0f ? 0.0f : (BreathLeft > 1.0f ? 1.0f : BreathLeft);
		const float Walk = SpeedCmPerSec > 0.0f ? (SpeedCmPerSec < 600.0f ? SpeedCmPerSec : 600.0f) / 350.0f : 0.0f;
		float Sway = 0.11f;
		if (Zoom >= 16.0f) Sway *= 1.35f;
		if (bProne) Sway *= 0.3f;   // both elbows on the ground
		else if (bCrouched) Sway *= 0.6f;
		Sway *= (1.0f + 1.2f * Walk) * (1.0f + 1.5f * (1.0f - Breath));
		return Sway < 0.9f ? Sway : 0.9f;
	}

	// A slow figure of eight with the breath on top; both axes stay inside +-1.
	inline void SwayAt(float Seconds, float& OutYaw, float& OutPitch)
	{
		OutYaw   = 0.8f * std::sin(Seconds * 1.05f) + 0.2f * std::sin(Seconds * 2.73f + 1.0f);
		OutPitch = 0.6f * std::sin(Seconds * 2.10f) + 0.4f * std::sin(Seconds * 1.37f + 2.0f);
	}

	// Mouse speed that keeps the picture moving at one pace at any zoom.
	inline float LookScale(float FovDegrees, float BaseFovDegrees)
	{
		const float Now  = std::tan(FovDegrees * Pi / 360.0f);
		const float Base = std::tan(BaseFovDegrees * Pi / 360.0f);
		const float Scale = Base > 0.0f ? Now / Base : 1.0f;
		return Scale < 0.03f ? 0.03f : (Scale > 1.0f ? 1.0f : Scale);
	}

	// The view narrowed by Zoom, whatever field of view the player chose.
	inline float RaisedFov(float BaseFovDegrees, float Zoom)
	{
		return std::atan(std::tan(BaseFovDegrees * Pi / 360.0f) / (Zoom > 1.0f ? Zoom : 1.0f)) * 360.0f / Pi;
	}

	// The eye leaning in behind each kind of weapon; 0 = iron sights, which
	// the view component owns.
	constexpr float RaisedZoom(std::string_view Id)
	{
		if (Has(Id, "SHIELD")) return 1.0f;
		if (Has(Id, "BOW") && !Has(Id, "CROSSBOW")) return 1.35f;
		return 0.0f;
	}

	// ── Melee guard ──────────────────────────────────────────────────

	// Only a blow from close by can be turned aside, never a bullet.
	constexpr float GuardReachCm = 380.0f;

	// Share of a blow from the front that a raised blade or club stops.
	constexpr float GuardStops(std::string_view Id)
	{
		if (Has(Id, "KNIFE") || Has(Id, "DAGGER") || Has(Id, "SHIV")) return 0.20f;
		return 0.40f;
	}
}
