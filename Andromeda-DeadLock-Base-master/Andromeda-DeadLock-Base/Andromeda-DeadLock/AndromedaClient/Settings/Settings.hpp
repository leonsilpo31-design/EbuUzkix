#pragma once

#include <Common/Common.hpp>

namespace Settings
{
	namespace Visual
	{
		inline auto Active = true;

		inline auto SoundStepEsp = true;
		inline auto SkeletonEsp = true;
		inline auto BoxEsp = true;
		inline auto HealthEsp = true;
		inline auto TargetEsp = true;
	}
	namespace Aimbot
	{
		inline auto Active = false;
		inline auto Hotkey = 0x02; // VK_RBUTTON
		inline auto Fov = 90.f;
		inline auto Smooth = 10.f;
		inline auto TargetBone = 0; // 0=head, 1=neck, 2=chest, 3=pelvis
		inline auto AntiFrog = false;

		inline auto AntiFrogChance = 30; // 30% to aim at body
		inline auto DrawFov = true;
		inline auto TargetSelection = 0; // 0 = Crosshair (FOV), 1 = Distance
		inline auto VisibleCheck = true; // Enable for testing
		inline auto TraceMask = 0; // 0=Visible, 1=Hull, 2=Solid, 3=Orig
	}
	namespace Misc
	{
		inline auto MenuAlpha = 200;
		inline auto MenuStyle = 0;
		inline auto MenuSounds = false;
	}
	namespace Colors
	{
		namespace Visual
		{
			inline float SoundStepEsp[3] = { 1.f , 1.f , 0.f };
		}
	}
}
