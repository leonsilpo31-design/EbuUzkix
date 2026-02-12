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

// Ray_t for Source 2 Deadlock
// Must include valid shape data for vphysics2
struct alignas( 16 ) Ray_t
{
	Vector3 m_Mins;
	float m_Pad0 = 0.f;
	Vector3 m_Maxs;
	float m_Pad1 = 0.f;
	std::uintptr_t m_pShapeAttributes = 0;   // 0x20 - shape attributes pointer
	std::uint32_t m_nShapeAttributeCount = 0; // 0x28 - number of shape attributes
	float m_flUnk = 0.f;                     // 0x2C
	std::uint32_t m_nUnkType = 0;            // 0x30 - must be 0 for point ray

	Ray_t()
	{
		memset( this, 0, sizeof( Ray_t ) );
	}

	// Initialize as a simple point ray (line trace)
	void Init( const Vector3& start, const Vector3& end )
	{
		m_Mins = { 0.f, 0.f, 0.f };
		m_Maxs = { 0.f, 0.f, 0.f };
		m_pShapeAttributes = 0;
		m_nShapeAttributeCount = 0;
		m_flUnk = 0.f;
		m_nUnkType = 0;
	}
};

// GameTrace_t for Source 2 Deadlock
// Using a large opaque buffer + accessors to safely read results at runtime-verified offsets
struct GameTrace_t
{
	std::uint8_t m_Data[0x180]; // Large enough buffer

	// Primary accessors using Source 2 Deadlock offsets
	C_BaseEntity* GetHitEntity() const
	{
		// m_pSurfaceProperties at 0x00, m_pHitEntity at 0x10
		return *reinterpret_cast<C_BaseEntity* const*>( m_Data + 0x10 );
	}

	Vector3 GetEndPos() const
	{
		// m_vEndPos at offset 0x30
		return *reinterpret_cast<const Vector3*>( m_Data + 0x30 );
	}

	float GetFraction() const
	{
		// m_flFraction at offset 0x3C
		return *reinterpret_cast<const float*>( m_Data + 0x3C );
	}

	Vector3 GetNormal() const
	{
		// m_vHitNormal at offset 0x40
		return *reinterpret_cast<const Vector3*>( m_Data + 0x40 );
	}

	// Read a float at a specific offset (for scanning)
	float ReadFloat( int offset ) const
	{
		return *reinterpret_cast<const float*>( m_Data + offset );
	}

	// Read a pointer at a specific offset
	void* ReadPtr( int offset ) const
	{
		return *reinterpret_cast<void* const*>( m_Data + offset );
	}

	// Scan the buffer for the first float in [0.0, 1.0] that is nonzero
	// Helps discover the real fraction offset at runtime
	float ScanForFraction( int* pOutOffset = nullptr ) const
	{
		for ( int i = 0x08; i < 0x100; i += 4 )
		{
			float val = ReadFloat( i );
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

	bool DidHit() const
	{
		return GetFraction() < 1.0f;
	}

	bool IsVisible() const
	{
		return GetFraction() > 0.97f;
	}

	// Check if any data was written (not all zeros)
	bool HasData() const
	{
		for ( int i = 0; i < 0x80; i++ )
		{
			if ( m_Data[i] != 0 )
				return true;
		}
		return false;
	}

	void Clear()
	{
		memset( m_Data, 0, sizeof( m_Data ) );
	}

	// Debug: dump first N bytes as hex
	void DumpHex( int bytes = 0x80 ) const
	{
		for ( int i = 0; i < bytes; i += 16 )
		{
			DEV_LOG( "  [0x%02X] ", i );
			for ( int j = 0; j < 16 && ( i + j ) < bytes; j++ )
			{
				DEV_LOG( "%02X ", m_Data[i + j] );
			}
			// Also show as floats
			DEV_LOG( " | " );
			for ( int j = 0; j < 16 && ( i + j + 3 ) < bytes; j += 4 )
			{
				float f = *reinterpret_cast<const float*>( m_Data + i + j );
				DEV_LOG( "%.4f ", f );
			}
			DEV_LOG( "\n" );
		}
	}
};

// TraceFilter_t for Source 2 Deadlock
// Layout verified via vphysics2.dll reverse engineering
struct alignas( 16 ) TraceFilter_t
{
	std::uint8_t m_Data[0x68];

	TraceFilter_t()
	{
		memset( m_Data, 0, sizeof( m_Data ) );
		// Set all skip handles to invalid by default
		*reinterpret_cast<std::uint32_t*>( m_Data + 0x18 ) = 0xFFFFFFFF;
		*reinterpret_cast<std::uint32_t*>( m_Data + 0x1C ) = 0xFFFFFFFF;
		*reinterpret_cast<std::uint32_t*>( m_Data + 0x20 ) = 0xFFFFFFFF;
		*reinterpret_cast<std::uint32_t*>( m_Data + 0x24 ) = 0xFFFFFFFF;
	}

	TraceFilter_t( std::uint64_t uMask, C_BaseEntity* pSkip1, std::uint8_t nLayer = 6 )
	{
		memset( m_Data, 0, sizeof( m_Data ) );

		// Trace mask at offset 0x00 (uint64)
		*reinterpret_cast<std::uint64_t*>( m_Data + 0x00 ) = uMask;

		// IDs at offset 0x08 and 0x10 - must be zero
		*reinterpret_cast<std::uint64_t*>( m_Data + 0x08 ) = 0;
		*reinterpret_cast<std::uint64_t*>( m_Data + 0x10 ) = 0;

		// Skip entity handles at offset 0x18 (4 x uint32)
		*reinterpret_cast<std::uint32_t*>( m_Data + 0x18 ) = 0xFFFFFFFF;
		*reinterpret_cast<std::uint32_t*>( m_Data + 0x1C ) = 0xFFFFFFFF;
		*reinterpret_cast<std::uint32_t*>( m_Data + 0x20 ) = 0xFFFFFFFF;
		*reinterpret_cast<std::uint32_t*>( m_Data + 0x24 ) = 0xFFFFFFFF;

		if ( pSkip1 )
		{
			CEntityInstance* pInstance = reinterpret_cast<CEntityInstance*>( pSkip1 );
			CHandle h1 = pInstance->GetRefEHandle();
			*reinterpret_cast<std::uint32_t*>( m_Data + 0x18 ) = h1.m_Index;
		}

		// Collision pairs at offset 0x28
		*reinterpret_cast<std::uint16_t*>( m_Data + 0x28 ) = 0;
		*reinterpret_cast<std::uint16_t*>( m_Data + 0x2A ) = 0;

		// InteractsAs at offset 0x2C
		*reinterpret_cast<std::uint16_t*>( m_Data + 0x2C ) = 0x0002;
		// InteractsWith at offset 0x2E
		*reinterpret_cast<std::uint16_t*>( m_Data + 0x2E ) = 0x0002;

		// InteractsExclude at offset 0x30
		m_Data[0x30] = 0;
		// ObjectSetMask at offset 0x31
		m_Data[0x31] = 0;
		// Layer at offset 0x32 — use layer 6 (standard game trace layer)
		m_Data[0x32] = nLayer;
		// Hit type/flags at offset 0x33
		m_Data[0x33] = 0x49;
	}
};

using CTraceFilter = TraceFilter_t;

class CGameTraceManager
{
public:
	template <typename T>
	T GetVirtual( int index )
	{
		auto vtable = *reinterpret_cast<std::uintptr_t**>( this );
		return reinterpret_cast<T>( vtable[index] );
	}

	// TraceShape wrapper - calls SDK::Pointers::TraceShape or vtable
	void TraceShape( const Ray_t* ray, const Vector3& start, const Vector3& end, CTraceFilter* filter, GameTrace_t* trace );
};
