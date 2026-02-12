#include "CAimbot.hpp"

#include <DeadLock/SDK/SDK.hpp>
#include <DeadLock/SDK/Math/Math.hpp>
#include <DeadLock/SDK/Types/CEntityData.hpp>
#include <DeadLock/SDK/Update/CUserCmd.hpp>
#include <DeadLock/SDK/Interface/CGameEntitySystem.hpp>
#include <DeadLock/SDK/Interface/CGameTraceManager.hpp>

#include <GameClient/CL_CitadelPlayerController.hpp>
#include <GameClient/CL_Bones.hpp>
#include <GameClient/CL_CitadelPlayerPawn.hpp>

#include <AndromedaClient/Settings/Settings.hpp>
#include <ImGui/imgui.h>
#include <Common/DevLog.hpp>

#include <Windows.h>
#include <cmath>
#include <random>

static CAimbot g_CAimbot{};

// Trace mask for visibility checks (Source 2)
constexpr uint64_t MASK_VISIBLE = 0x1C1003;

auto CAimbot::OnCreateMove( CCitadelInput* pCitadelInput , CUserCmd* pUserCmd ) -> void
{
	m_pCurrentTarget = nullptr;

	if ( !Settings::Aimbot::Active )
		return;

	// Check if hotkey is pressed
	if ( !( GetAsyncKeyState( Settings::Aimbot::Hotkey ) & 0x8000 ) )
		return;

	auto* pLocalController = GetCL_CitadelPlayerController()->GetLocal();
	if ( !pLocalController )
		return;

	auto* pLocalPawn = pLocalController->m_hHeroPawn().Get<C_CitadelPlayerPawn>();
	if ( !pLocalPawn )
		return;

	// Get local camera position
	Vector3 vEyePos = { 0, 0, 0 };

	// 1. Try UserCmd camera position (best source)
	if ( pUserCmd->cmd.has_vec_camera_position() )
	{
		auto* pCamPos = pUserCmd->cmd.mutable_vec_camera_position();
		vEyePos = Vector3( pCamPos->x(), pCamPos->y(), pCamPos->z() );
	}

	// 2. Fallback to head bone
	if ( vEyePos.IsZero() )
	{
		auto* pSceneNode = pLocalPawn->m_pGameSceneNode();
		if ( pSceneNode )
		{
			int headBoneId = pLocalPawn->GetBoneIdByName( XorStr( "head" ) );
			if ( headBoneId != -1 )
				pSceneNode->GetBonePosition( headBoneId, vEyePos );
		}
	}

	// 3. Fallback to origin + eye offset
	if ( vEyePos.IsZero() )
	{
		auto* pSceneNode = pLocalPawn->m_pGameSceneNode();
		if ( pSceneNode )
		{
			vEyePos = pSceneNode->m_vecAbsOrigin();
			vEyePos.m_z += 65.f;
		}
	}

	if ( vEyePos.IsZero() )
		return;

	// Get base command for view angles
	if ( !pUserCmd->cmd.has_base() )
		return;

	auto* pBase = pUserCmd->cmd.mutable_base();
	if ( !pBase->has_viewangles() )
	{
		pBase->mutable_viewangles()->set_x( 0.f );
		pBase->mutable_viewangles()->set_y( 0.f );
		pBase->mutable_viewangles()->set_z( 0.f );
	}

	auto* pViewAngles = pBase->mutable_viewangles();
	QAngle currentAngles( pViewAngles->x(), pViewAngles->y(), pViewAngles->z() );

	auto* pTarget = GetBestTarget( vEyePos, currentAngles );
	m_pCurrentTarget = pTarget;

	if ( !pTarget )
		return;

	auto* pTargetPawn = pTarget->m_hHeroPawn().Get<C_CitadelPlayerPawn>();
	if ( !pTargetPawn )
		return;

	// Get target bone position
	auto vTargetPos = GetTargetBone( pTargetPawn );
	if ( vTargetPos.IsZero() )
		return;

	// Final visible check before aiming
	if ( Settings::Aimbot::VisibleCheck )
	{
		if ( !IsVisible( vEyePos, pLocalPawn, pTargetPawn, vTargetPos ) )
			return;
	}

	// Calculate aim angles
	auto aimAngles = CalcAngle( vEyePos, vTargetPos );

	// Calculate delta
	QAngle delta = aimAngles - currentAngles;
	NormalizeAngle( delta );

	// Check FOV
	if ( !IsInFov( currentAngles, aimAngles, Settings::Aimbot::Fov ) )
		return;

	// Apply smoothing
	auto smoothedAngles = SmoothAngle( currentAngles, aimAngles, Settings::Aimbot::Smooth );
	NormalizeAngle( smoothedAngles );

	// Set base viewangles
	pViewAngles->set_x( smoothedAngles.m_x );
	pViewAngles->set_y( smoothedAngles.m_y );
	pViewAngles->set_z( smoothedAngles.m_z );

	// Set camera angles
	auto* pCameraAngles = pUserCmd->cmd.mutable_ang_camera_angles();
	pCameraAngles->set_x( smoothedAngles.m_x );
	pCameraAngles->set_y( smoothedAngles.m_y );
	pCameraAngles->set_z( smoothedAngles.m_z );
}

auto CAimbot::OnRender() -> void
{
	if ( !Settings::Aimbot::Active || !Settings::Aimbot::DrawFov )
		return;

	auto* pDrawList = ImGui::GetBackgroundDrawList();
	if ( !pDrawList )
		return;

	ImVec2 screenSize = ImGui::GetIO().DisplaySize;
	ImVec2 center = ImVec2( screenSize.x / 2.0f, screenSize.y / 2.0f );

	// Convert FOV degrees to screen pixels
	float fovRadius = ( Settings::Aimbot::Fov / 30.0f ) * ( screenSize.y / 2.0f );

	// Draw FOV circle
	ImColor circleColor = ImColor( 255, 255, 255, 100 );
	pDrawList->AddCircle( center, fovRadius, circleColor, 64, 2.0f );

	// Draw trace visualization
	if ( !m_vTraceStart.IsZero() && !m_vTraceEnd.IsZero() )
	{
		ImVec2 sStart, sEnd, sFwdHit;
		bool bStart = Math::WorldToScreen( m_vTraceStart, sStart );
		bool bEnd = Math::WorldToScreen( m_vTraceEnd, sEnd );
		bool bFwdHit = Math::WorldToScreen( m_vForwardHit, sFwdHit );

		if ( bStart && bFwdHit )
		{
			ImColor col = m_bVisibleResult ? ImColor( 0, 255, 0, 200 ) : ImColor( 255, 0, 0, 200 );
			pDrawList->AddLine( sStart, sFwdHit, col, 1.5f );
			pDrawList->AddCircleFilled( sFwdHit, 3.0f, col );
		}

		// Debug text
		char debugText[256];
		sprintf_s( debugText, "VIS: %s | Frac: %.2f", m_bVisibleResult ? "YES" : "NO", m_flLastFraction );
		pDrawList->AddText( ImVec2( center.x + 20, center.y + 20 ), ImColor( 255, 255, 255 ), debugText );
	}
}

auto CAimbot::GetBestTarget( const Vector3& vEyePos, const QAngle& viewAngles ) -> CCitadelPlayerController*
{
	auto* pLocalController = GetCL_CitadelPlayerController()->GetLocal();
	if ( !pLocalController )
		return nullptr;

	auto* pLocalPawn = pLocalController->m_hHeroPawn().Get<C_CitadelPlayerPawn>();
	if ( !pLocalPawn )
		return nullptr;

	CCitadelPlayerController* pBestTarget = nullptr;
	float flBestFov = Settings::Aimbot::Fov;
	float flBestDist = FLT_MAX;

	FOR_EACH_ENTITY( idx )
	{
		auto* pEntity = SDK::Interfaces::GameEntitySystem()->GetBaseEntity( idx );
		if ( !pEntity || !pEntity->IsCitadelPlayerController() )
			continue;

		auto* pController = reinterpret_cast<CCitadelPlayerController*>( pEntity );

		if ( pController == pLocalController )
			continue;

		if ( pController->m_iTeamNum() == pLocalController->m_iTeamNum() )
			continue;

		if ( !pController->m_PlayerDataGlobal().m_bAlive() )
			continue;

		auto* pPawn = pController->m_hHeroPawn().Get<C_CitadelPlayerPawn>();
		if ( !pPawn )
			continue;

		auto vTargetPos = GetTargetBone( pPawn );
		if ( vTargetPos.IsZero() )
			continue;

		auto aimAngles = CalcAngle( vEyePos, vTargetPos );

		auto delta = aimAngles - viewAngles;
		NormalizeAngle( delta );

		float fov2D = std::sqrt( delta.m_x * delta.m_x + delta.m_y * delta.m_y );

		if ( fov2D > Settings::Aimbot::Fov )
			continue;

		// Visible check during target selection
		if ( Settings::Aimbot::VisibleCheck )
		{
			if ( !IsVisible( vEyePos, pLocalPawn, pPawn, vTargetPos ) )
				continue;
		}

		float dist = vEyePos.Distance( vTargetPos );

		if ( Settings::Aimbot::TargetSelection == 0 ) // FOV Priority
		{
			if ( fov2D < flBestFov )
			{
				flBestFov = fov2D;
				pBestTarget = pController;
			}
		}
		else // Distance Priority
		{
			if ( dist < flBestDist )
			{
				flBestDist = dist;
				pBestTarget = pController;
			}
		}
	}

	return pBestTarget;
}

auto CAimbot::IsVisible( const Vector3& vStart, C_BaseEntity* pLocalPawn, C_CitadelPlayerPawn* pTargetPawn, const Vector3& vEnd ) -> bool
{
	if ( !pTargetPawn )
		return false;

	// Validate positions — zero/near-zero positions produce invalid traces
	if ( vStart.IsZero() || vEnd.IsZero() )
		return false;

	// Don't trace if start == end
	float dist = vStart.Distance( vEnd );
	if ( dist < 1.0f )
		return false;

	auto* pTraceManager = SDK::Interfaces::GameTraceManager();
	if ( !pTraceManager )
	{
		// No trace manager available — assume visible
		m_bVisibleResult = true;
		m_flLastFraction = 1.0f;
		return true;
	}

	// Setup point ray (line trace, no hull)
	Ray_t ray;
	ray.Init( vStart, vEnd );

	// Setup trace result
	GameTrace_t trace;
	trace.Clear();

	// Setup filter: skip local player, use visibility mask
	CTraceFilter filter( MASK_VISIBLE, reinterpret_cast<C_BaseEntity*>( pLocalPawn ) );

	// Perform trace
	pTraceManager->TraceShape( &ray, vStart, vEnd, &filter, &trace );

	// Read results
	float fraction = trace.GetFraction();
	C_BaseEntity* hitEntity = trace.GetHitEntity();
	bool hasData = trace.HasData();

	// Debug: log first trace result
	static bool s_bFirstDump = true;
	if ( s_bFirstDump )
	{
		s_bFirstDump = false;

		DEV_LOG( "\n[TraceDebug] === FIRST TRACE RESULT ===\n" );
		DEV_LOG( "[TraceDebug] Start: (%.1f, %.1f, %.1f)\n", vStart.m_x, vStart.m_y, vStart.m_z );
		DEV_LOG( "[TraceDebug] End: (%.1f, %.1f, %.1f)\n", vEnd.m_x, vEnd.m_y, vEnd.m_z );
		DEV_LOG( "[TraceDebug] Fraction@0x3C: %.6f\n", fraction );
		DEV_LOG( "[TraceDebug] HitEntity@0x10: %p\n", hitEntity );
		DEV_LOG( "[TraceDebug] HasData: %s\n", hasData ? "YES" : "NO" );
		trace.DumpHex( 0x80 );
		DEV_LOG( "[TraceDebug] === END ===\n\n" );
	}

	// Store for debug visualization
	m_vTraceStart = vStart;
	m_vTraceEnd = vEnd;
	m_vForwardHit = trace.GetEndPos().IsZero() ? vEnd : trace.GetEndPos();
	m_pFwdHitEntity = hitEntity;
	m_flLastFraction = fraction;

	// If trace produced no data at all, assume visible (trace system not working yet)
	if ( !hasData )
	{
		m_bVisibleResult = true;
		return true;
	}

	// Visibility logic:
	// 1. If fraction >= 0.97 — ray reached the target without hitting anything solid
	// 2. If hit entity is the target pawn — we can see them
	bool bVisible = false;

	if ( fraction >= 0.97f )
	{
		bVisible = true;
	}
	else if ( hitEntity != nullptr && hitEntity == reinterpret_cast<C_BaseEntity*>( pTargetPawn ) )
	{
		bVisible = true;
	}

	m_bVisibleResult = bVisible;
	return bVisible;
}

auto CAimbot::CalcAngle( const Vector3& src, const Vector3& dst ) -> QAngle
{
	Vector3 delta = dst - src;

	float hyp = std::sqrt( delta.m_x * delta.m_x + delta.m_y * delta.m_y );

	QAngle angles;
	angles.m_x = std::atan2( -delta.m_z, hyp ) * ( 180.0f / 3.14159265358979323846f );
	angles.m_y = std::atan2( delta.m_y, delta.m_x ) * ( 180.0f / 3.14159265358979323846f );
	angles.m_z = 0.0f;

	return angles;
}

auto CAimbot::GetTargetBone( C_CitadelPlayerPawn* pPawn ) -> Vector3
{
	if ( !pPawn )
		return Vector3();

	int targetBone = Settings::Aimbot::TargetBone;

	if ( Settings::Aimbot::AntiFrog )
	{
		static std::random_device rd;
		static std::mt19937 gen( rd() );
		static std::uniform_int_distribution<> dis( 0, 100 );

		if ( dis( gen ) < Settings::Aimbot::AntiFrogChance )
			targetBone = 2; // chest
	}

	const char* boneName = nullptr;
	switch ( targetBone )
	{
		case 0: boneName = XorStr( "head" ); break;
		case 1: boneName = XorStr( "neck_0" ); break;
		case 2: boneName = XorStr( "spine_2" ); break;
		case 3: boneName = XorStr( "pelvis" ); break;
		default: boneName = XorStr( "head" ); break;
	}

	return GetCL_Bones()->GetBonePositionByName( pPawn, boneName );
}

auto CAimbot::IsInFov( const QAngle& viewAngles, const QAngle& aimAngles, float fov ) -> bool
{
	auto delta = aimAngles - viewAngles;
	NormalizeAngle( delta );

	float distance = std::sqrt( delta.m_x * delta.m_x + delta.m_y * delta.m_y );
	return distance <= fov;
}

auto CAimbot::SmoothAngle( const QAngle& current, const QAngle& target, float smooth ) -> QAngle
{
	QAngle delta = target - current;

	while ( delta.m_y > 180.0f ) delta.m_y -= 360.0f;
	while ( delta.m_y < -180.0f ) delta.m_y += 360.0f;
	if ( delta.m_x > 89.0f ) delta.m_x = 89.0f;
	if ( delta.m_x < -89.0f ) delta.m_x = -89.0f;

	return current + ( delta / smooth );
}

auto CAimbot::NormalizeAngle( QAngle& angle ) -> void
{
	if ( angle.m_x > 89.0f ) angle.m_x = 89.0f;
	if ( angle.m_x < -89.0f ) angle.m_x = -89.0f;

	while ( angle.m_y > 180.0f ) angle.m_y -= 360.0f;
	while ( angle.m_y < -180.0f ) angle.m_y += 360.0f;

	angle.m_z = 0.0f;
}

auto GetAimbot() -> CAimbot*
{
	return &g_CAimbot;
}
