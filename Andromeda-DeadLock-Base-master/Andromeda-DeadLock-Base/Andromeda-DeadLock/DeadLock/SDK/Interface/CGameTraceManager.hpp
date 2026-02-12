#pragma once

#include <cstdint>
#include <array>
#include <Common/Common.hpp>
#include <Common/DevLog.hpp>
#include <DeadLock/SDK/Math/Vector3.hpp>

// Forward declarations
class C_BaseEntity;
struct GameTrace_t;

#include <DeadLock/SDK/Types/CHandle.hpp>
#include <DeadLock/SDK/Types/CEntityData.hpp>

// Trace masks for Deadlock/Source 2
constexpr std::uint64_t TRACE_MASK_VISIBLE = 0x1C3003;   // Standard visibility mask
constexpr std::uint64_t TRACE_MASK_SHOT = 0x1C1003;      // Shot trace mask
constexpr std::uint64_t TRACE_MASK_SOLID = 0x400100B;    // Solid mask

// Ray_t for Source 2 Deadlock - simple point ray structure
struct Ray_t
{
	Vector3 m_Start;
	float m_Pad0 = 0.f;
	Vector3 m_End;
	float m_Pad1 = 0.f;
	Vector3 m_Mins;
	float m_Pad2 = 0.f;
	Vector3 m_Maxs;
	float m_Pad3 = 0.f;
	std::uint8_t m_Unk[0x10] = {};

	Ray_t()
	{
		memset( this, 0, sizeof( Ray_t ) );
	}
};
static_assert( sizeof( Ray_t ) == 0x50, "Ray_t size mismatch" );

// GameTrace_t for Source 2 Deadlock
// Verified offsets from UnKnoWnCheaTs community
struct GameTrace_t
{
	void* m_pSurfaceProperties;      // 0x00
	void* m_pUnk1;                   // 0x08
	C_BaseEntity* m_pHitEntity;      // 0x10
	void* m_pHitbox;                 // 0x18
	std::uint8_t m_Pad1[0x10];       // 0x20
	Vector3 m_vStartPos;             // 0x30
	float m_Pad2;                    // 0x3C
	Vector3 m_vEndPos;               // 0x40
	float m_Pad3;                    // 0x4C
	float m_flFraction;              // 0x50
	std::uint8_t m_Pad4[0x6C];       // 0x54 - pad to 0xC0

	C_BaseEntity* GetHitEntity() const { return m_pHitEntity; }
	Vector3 GetEndPos() const { return m_vEndPos; }
	Vector3 GetStartPos() const { return m_vStartPos; }
	float GetFraction() const { return m_flFraction; }
	
	bool DidHit() const { return m_flFraction < 1.0f; }
	bool IsVisible() const { return m_flFraction > 0.97f; }

	void Clear()
	{
		memset( this, 0, sizeof( GameTrace_t ) );
	}
};
static_assert( sizeof( GameTrace_t ) == 0xC0, "GameTrace_t size mismatch" );

// TraceFilter_t for Source 2 Deadlock
// Simple version that works with the TraceShape function
struct TraceFilter_t
{
	std::uint64_t m_uTraceMask;                 // 0x00
	std::uint64_t m_uInteractsWith;             // 0x08
	std::uint64_t m_uUnk;                       // 0x10
	std::uint32_t m_uSkipHandles[4];            // 0x18 - handles to skip
	std::uint16_t m_nCollisionGroup;            // 0x28
	std::uint16_t m_nUnk2;                      // 0x2A
	std::uint8_t m_nLayer;                      // 0x2C
	std::uint8_t m_Pad[0x3B];                   // 0x2D - pad to 0x68

	TraceFilter_t()
	{
		memset( this, 0, sizeof( TraceFilter_t ) );
		m_uSkipHandles[0] = 0xFFFFFFFF;
		m_uSkipHandles[1] = 0xFFFFFFFF;
		m_uSkipHandles[2] = 0xFFFFFFFF;
		m_uSkipHandles[3] = 0xFFFFFFFF;
	}

	// Simple constructor: mask + layer (no skip entity)
	TraceFilter_t( std::uint64_t uMask, std::uint8_t nLayer )
	{
		memset( this, 0, sizeof( TraceFilter_t ) );
		m_uTraceMask = uMask;
		m_nLayer = nLayer;
		m_uSkipHandles[0] = 0xFFFFFFFF;
		m_uSkipHandles[1] = 0xFFFFFFFF;
		m_uSkipHandles[2] = 0xFFFFFFFF;
		m_uSkipHandles[3] = 0xFFFFFFFF;
	}

	// Full constructor with skip entity
	TraceFilter_t( std::uint64_t uMask, C_BaseEntity* pSkip1, std::uint8_t nLayer = 4 )
	{
		memset( this, 0, sizeof( TraceFilter_t ) );
		m_uTraceMask = uMask;
		m_nLayer = nLayer;
		m_uSkipHandles[0] = 0xFFFFFFFF;
		m_uSkipHandles[1] = 0xFFFFFFFF;
		m_uSkipHandles[2] = 0xFFFFFFFF;
		m_uSkipHandles[3] = 0xFFFFFFFF;

		if ( pSkip1 )
		{
			CEntityInstance* pInstance = reinterpret_cast<CEntityInstance*>( pSkip1 );
			CHandle h1 = pInstance->GetRefEHandle();
			m_uSkipHandles[0] = h1.m_Index;
		}
	}
};
static_assert( sizeof( TraceFilter_t ) == 0x68, "TraceFilter_t size mismatch" );

using CTraceFilter = TraceFilter_t;

class CGameTraceManager
{
public:
	// TraceShape wrapper
	void TraceShape( Ray_t* ray, const Vector3& start, const Vector3& end, TraceFilter_t* filter, GameTrace_t* trace );
};
