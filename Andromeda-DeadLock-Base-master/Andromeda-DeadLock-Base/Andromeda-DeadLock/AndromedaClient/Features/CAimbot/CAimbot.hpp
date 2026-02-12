#pragma once

#include <Common/Common.hpp>
#include <DeadLock/SDK/Math/Vector3.hpp>
#include <DeadLock/SDK/Math/QAngle.hpp>

class CCitadelInput;
class CUserCmd;
class CCitadelPlayerController;
class C_CitadelPlayerPawn;
class C_BaseEntity;

class CAimbot
{
public:
	auto OnCreateMove( CCitadelInput* pCitadelInput, CUserCmd* pUserCmd ) -> void;
	auto OnRender() -> void;
	auto GetCurrentTarget() -> CCitadelPlayerController* { return m_pCurrentTarget; }
	auto IsVisible( const Vector3& vStart, C_BaseEntity* pLocalPawn, C_CitadelPlayerPawn* pTargetPawn, const Vector3& vEnd ) -> bool;

private:
	auto GetBestTarget( const Vector3& vEyePos, const QAngle& viewAngles ) -> CCitadelPlayerController*;
	auto CalcAngle( const Vector3& src, const Vector3& dst ) -> QAngle;
	auto GetTargetBone( C_CitadelPlayerPawn* pPawn ) -> Vector3;
	auto IsInFov( const QAngle& viewAngles, const QAngle& aimAngles, float fov ) -> bool;
	auto SmoothAngle( const QAngle& current, const QAngle& target, float smooth ) -> QAngle;
	auto NormalizeAngle( QAngle& angle ) -> void;

private:
	CCitadelPlayerController* m_pCurrentTarget = nullptr;

public:
	// Debug visualization
	Vector3 m_vTraceStart;
	Vector3 m_vTraceEnd;
	Vector3 m_vForwardHit;
	Vector3 m_vReverseHit;
	void* m_pFwdHitEntity = nullptr;
	void* m_pRevHitEntity = nullptr;
	bool m_bVisibleResult = false;
	float m_flLastFraction = 0.f;
};

auto GetAimbot() -> CAimbot*;
