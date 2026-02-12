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

// Ray_t for Source 2 - based on CS2 structure
struct Ray_t
{
	Vector3 m_vecStart;      // 0x00
	Vector3 m_vecEnd;        // 0x0C
	Vector3 m_vecMins;       // 0x18
	Vector3 m_vecMaxs;       // 0x24
	std::uint8_t m_Pad[0x4]; // 0x30
	std::uint8_t m_nUnkType; // 0x34

	Ray_t()
	{
		memset( this, 0, sizeof( Ray_t ) );
	}
};

// GameTrace_t for Source 2 Deadlock/CS2
// Based on CS2 reversed structure
struct GameTrace_t
{
	void* m_pSurface;                    // 0x00
	C_BaseEntity* m_pHitEntity;          // 0x08
	void* m_pHitboxData;                 // 0x10
	std::uint8_t m_Pad1[0x38];           // 0x18
	std::uint32_t m_uContents;           // 0x50
	std::uint8_t m_Pad2[0x24];           // 0x54
	Vector3 m_vecStartPos;               // 0x78
	Vector3 m_vecEndPos;                 // 0x84
	Vector3 m_vecNormal;                 // 0x90
	Vector3 m_vecPosition;               // 0x9C
	std::uint8_t m_Pad3[0x4];            // 0xA8
	float m_flFraction;                  // 0xAC
	std::uint8_t m_Pad4[0x6];            // 0xB0
	bool m_bAllSolid;                    // 0xB6
	std::uint8_t m_Pad5[0x1];            // 0xB7 - pad to 0xB8

	C_BaseEntity* GetHitEntity() const { return m_pHitEntity; }
	Vector3 GetEndPos() const { return m_vecEndPos; }
	Vector3 GetStartPos() const { return m_vecStartPos; }
	float GetFraction() const { return m_flFraction; }
	
	bool DidHit() const { return m_flFraction < 1.0f; }
	bool IsVisible() const { return m_flFraction > 0.97f; }

	void Clear()
	{
		memset( this, 0, sizeof( GameTrace_t ) );
	}

	// Debug: dump memory to find correct offsets
	void DumpHex( int bytes = 0xC0 ) const
	{
		const std::uint8_t* data = reinterpret_cast<const std::uint8_t*>( this );
		for ( int i = 0; i < bytes; i += 16 )
		{
			DEV_LOG( "  [0x%02X] ", i );
			for ( int j = 0; j < 16 && ( i + j ) < bytes; j++ )
			{
				DEV_LOG( "%02X ", data[i + j] );
			}
			DEV_LOG( " | " );
			for ( int j = 0; j < 16 && ( i + j + 3 ) < bytes; j += 4 )
			{
				float f = *reinterpret_cast<const float*>( data + i + j );
				if ( f > -100000.f && f < 100000.f )
					DEV_LOG( "%.2f ", f );
				else
					DEV_LOG( "---- " );
			}
			DEV_LOG( "\n" );
		}
	}

	// Scan for fraction value
	float ScanForFraction( int* pOutOffset = nullptr ) const
	{
		const std::uint8_t* data = reinterpret_cast<const std::uint8_t*>( this );
		for ( int i = 0x08; i < 0xC0; i += 4 )
		{
			float val = *reinterpret_cast<const float*>( data + i );
			if ( val > 0.0f && val <= 1.0f )
			{
				if ( pOutOffset )
					*pOutOffset = i;
				return val;
			}
		}
		if ( pOutOffset )
			*pOutOffset = -1;
		return 0.0f;
	}
};
static_assert( sizeof( GameTrace_t ) == 0xB8, "GameTrace_t size mismatch" );

// TraceFilter_t for Source 2 Deadlock/CS2
struct TraceFilter_t
{
	std::uint8_t m_Pad0[0x8];                  // 0x00
	std::uint64_t m_uTraceMask;                // 0x08
	std::array<std::uint64_t, 2> m_arrV1;      // 0x10
	std::array<std::uint32_t, 4> m_arrSkipHandles; // 0x20
	std::array<std::uint16_t, 2> m_arrCollisions;  // 0x30
	std::uint16_t m_nV2;                       // 0x34
	std::uint8_t m_nV3;                        // 0x36
	std::uint8_t m_nV4;                        // 0x37
	std::uint8_t m_nV5;                        // 0x38
	std::uint8_t m_Pad1[0x7];                  // 0x39 - pad to 0x40

	TraceFilter_t()
	{
		memset( this, 0, sizeof( TraceFilter_t ) );
		m_arrSkipHandles[0] = 0xFFFFFFFF;
		m_arrSkipHandles[1] = 0xFFFFFFFF;
		m_arrSkipHandles[2] = 0xFFFFFFFF;
		m_arrSkipHandles[3] = 0xFFFFFFFF;
	}

	// Simple constructor: mask + layer
	TraceFilter_t( std::uint64_t uMask, std::uint8_t nLayer )
	{
		memset( this, 0, sizeof( TraceFilter_t ) );
		m_uTraceMask = uMask;
		m_nV3 = nLayer;
		m_arrSkipHandles[0] = 0xFFFFFFFF;
		m_arrSkipHandles[1] = 0xFFFFFFFF;
		m_arrSkipHandles[2] = 0xFFFFFFFF;
		m_arrSkipHandles[3] = 0xFFFFFFFF;
	}

	// Full constructor with skip entity
	TraceFilter_t( std::uint64_t uMask, C_BaseEntity* pSkip1, std::uint8_t nLayer = 4 )
	{
		memset( this, 0, sizeof( TraceFilter_t ) );
		m_uTraceMask = uMask;
		m_nV3 = nLayer;
		m_arrSkipHandles[0] = 0xFFFFFFFF;
		m_arrSkipHandles[1] = 0xFFFFFFFF;
		m_arrSkipHandles[2] = 0xFFFFFFFF;
		m_arrSkipHandles[3] = 0xFFFFFFFF;

		if ( pSkip1 )
		{
			CEntityInstance* pInstance = reinterpret_cast<CEntityInstance*>( pSkip1 );
			CHandle h1 = pInstance->GetRefEHandle();
			m_arrSkipHandles[0] = h1.m_Index;
		}
	}
};
static_assert( sizeof( TraceFilter_t ) == 0x40, "TraceFilter_t size mismatch" );

using CTraceFilter = TraceFilter_t;

class CGameTraceManager
{
public:
	// TraceShape wrapper - uses direct function call
	bool TraceShape( Ray_t* ray, const Vector3& start, const Vector3& end, TraceFilter_t* filter, GameTrace_t* trace );
};
