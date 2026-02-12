#include "SDK.hpp"

#include <DllLauncher.hpp>
#include <Common/MemoryEngine.hpp>

#include <DeadLock/SDK/Interface/Interface.hpp>
#include <DeadLock/SDK/Interface/CShemaSystemSDK.hpp>
#include <DeadLock/SDK/Interface/IEngineToClient.hpp>
#include <DeadLock/SDK/Interface/CInputSystem.hpp>
#include <DeadLock/SDK/Interface/CSoundOpSystem.hpp>
#include <DeadLock/SDK/Interface/CGameTraceManager.hpp>
#include <DeadLock/SDK/CGameTraceOffsetScanner.hpp>

#define INCLUDE_DEADLOCK_SEARCH_FUNCTION(Interface,FuncName)\
if ( !##Interface##_Search::##FuncName##Fn.Search() )\
	bIsReady = false;

namespace SDK
{
	CSchemaSystem* Interfaces::g_pSchemaSystem = nullptr;
	IVEngineToClient* Interfaces::g_pEngineToClient = nullptr;
	CGameEntitySystem* Interfaces::g_pGameEntitySystem = nullptr;
	CInputSystem* Interfaces::g_pInputSystem = nullptr;
	CSoundOpSystem* Interfaces::g_pSoundOpSystem = nullptr;
	CGameTraceManager* Interfaces::g_pGameTraceManager = nullptr;

	CUserCmd** Pointers::g_ppCUserCmd = nullptr;
	void* Pointers::g_pTraceShape = nullptr;

	// Second function address from pattern (E8 at offset+17)
	static void* s_pTraceShapeFunc2 = nullptr;

	auto Interfaces::SchemaSystem() -> CSchemaSystem*
	{
		if ( !g_pSchemaSystem )
		{
			CreateInterfaceFn pfnFactory = CaptureFactory( SCHEMASYSTEM_DLL );
			g_pSchemaSystem = CaptureInterface<CSchemaSystem>( pfnFactory , XorStr( SCHEMA_SYSTEM_INTERFACE_VERSION ) );

			bool bIsReady = true;

			INCLUDE_DEADLOCK_SEARCH_FUNCTION( CSchemaSystem , GetAllTypeScope );

			if ( !bIsReady )
				return nullptr;
		}

		return g_pSchemaSystem;
	}

	auto Interfaces::EngineToClient() -> IVEngineToClient*
	{
		if ( !g_pEngineToClient )
		{
			CreateInterfaceFn pfnFactory = CaptureFactory( ENGINE2_DLL );
			g_pEngineToClient = CaptureInterface<IVEngineToClient>( pfnFactory , XorStr( IVENGINE_TO_CLIENT_INTERFACE_VERSION ) );

			bool bIsReady = true;

			INCLUDE_DEADLOCK_SEARCH_FUNCTION( IVEngineToClient , IsInGame );
			INCLUDE_DEADLOCK_SEARCH_FUNCTION( IVEngineToClient , ExecuteClientCmd );

			if ( !bIsReady )
				return nullptr;
		}

		return g_pEngineToClient;
	}

	auto Interfaces::GameEntitySystem() -> CGameEntitySystem*
	{
		if ( !g_pGameEntitySystem )
		{
			/*
			00007FFA820122D | lea rcx,qword ptr ds:[0x7FFA834FEE50]                 | 00007FFA834FEE50:"target"
			00007FFA820122D | mov r8d,0xFFFFFFFF                                    |
			00007FFA820122D | mov qword ptr ss:[rsp+0x28],rcx                       |
			00007FFA820122E | lea rdx,qword ptr ss:[rsp+0x20]                       |
			00007FFA820122E | mov rcx,rax                                           |
			00007FFA820122E | call client.7FFA8334FA90                              |
			00007FFA820122E | mov rcx,qword ptr ds:[0x7FFA84492FA0]                 | ppGameEntitySystem
			00007FFA820122F | mov edx,eax                                           |
			00007FFA820122F | call client.7FFA82A05750                              | GetBaseEntity
			*/

			auto ppGameEntitySystem = reinterpret_cast<uintptr_t>( FindPattern( CLIENT_DLL , XorStr( "48 8B 0D ? ? ? ? 8B D0 E8 ? ? ? ? 44 8B 87" ) ) );

			if ( !ppGameEntitySystem )
				return nullptr;

			auto StartTime = GetTickCount64();

			do 
			{
				g_pGameEntitySystem = *GetPtrAddress<CGameEntitySystem**>( ppGameEntitySystem );

				if ( g_pGameEntitySystem )
					break;

				Sleep( 100 );

			} while ( GetTickCount64() - StartTime < 10000 );

			if ( !g_pGameEntitySystem )
			{
				DEV_LOG( "[error] Interfaces::GameEntitySystem: Timed out waiting for pointer\n" );
				return nullptr;
			}
		}

		return g_pGameEntitySystem;
	}

	auto Interfaces::InputSystem() -> CInputSystem*
	{
		if ( !g_pInputSystem )
		{
			CreateInterfaceFn pfnFactory = CaptureFactory( INPUTSYSTEM_DLL );
			g_pInputSystem = CaptureInterface<CInputSystem>( pfnFactory , XorStr( INPUT_SYSTEM_INTERFACE_VERSION ) );
		}

		return g_pInputSystem;
	}

	auto Interfaces::SoundOpSystem() -> CSoundOpSystem*
	{
		if ( !g_pSoundOpSystem )
		{
			CreateInterfaceFn pfnFactory = CaptureFactory( SOUNDSYSTEM_DLL );
			g_pSoundOpSystem = CaptureInterface<CSoundOpSystem>( pfnFactory , XorStr( INTERFACE_SOUNDOPSYSTEM ) );
		}

		return g_pSoundOpSystem;
	}

	auto Interfaces::GameTraceManager() -> CGameTraceManager*
	{
		if ( !g_pGameTraceManager )
		{
			// Pattern: 48 8B 0D ?? ?? ?? ?? 4C 8D 44 24 ?? E8 ?? ?? ?? ?? E8
			// +0:  mov rcx, [rip+X]   — loads CGameTraceManager* into rcx (this)
			// +7:  lea r8, [rsp+X]    — loads stack local into r8 (3rd param)
			// +12: E8 call func1      — first direct call
			// +17: E8 call func2      — second direct call
			auto ppGameTraceManager = reinterpret_cast<uintptr_t>( FindPattern( CLIENT_DLL , XorStr( "48 8B 0D ? ? ? ? 4C 8D 44 24 ? E8 ? ? ? ? E8" ) ) );

			if ( ppGameTraceManager )
			{
				g_pGameTraceManager = *GetPtrAddress<CGameTraceManager**>( ppGameTraceManager );

				// Extract both call addresses
				void* pFunc1 = GetCallAddress( static_cast<intptr_t>( ppGameTraceManager + 12 ) );
				void* pFunc2 = GetCallAddress( static_cast<intptr_t>( ppGameTraceManager + 17 ) );
				Pointers::g_pTraceShape = pFunc1;

				DEV_LOG( "GameTraceManager found via Pattern 1!\n" );
				DEV_LOG( "  pGameTraceManager: %p\n", g_pGameTraceManager );
				DEV_LOG( "  Func1 (E8 at +12): %p\n", pFunc1 );
				DEV_LOG( "  Func2 (E8 at +17): %p\n", pFunc2 );

				// Store func2 for variant testing
				s_pTraceShapeFunc2 = pFunc2;

				// Dump raw memory at the object address to understand its layout
				auto* pRaw = reinterpret_cast<std::uintptr_t*>( g_pGameTraceManager );
				for ( int i = 0; i < 8; i++ )
				{
					DEV_LOG( "  [obj+0x%02X] = %p\n", i * 8, reinterpret_cast<void*>( pRaw[i] ) );
				}
			}
			else
			{
				auto ppGameTraceManager2 = reinterpret_cast<uintptr_t>( FindPattern( CLIENT_DLL , XorStr( "48 8B 0D ? ? ? ? 48 85 C9 74 38" ) ) );
				if ( ppGameTraceManager2 )
				{
					g_pGameTraceManager = *GetPtrAddress<CGameTraceManager**>( ppGameTraceManager2 );
					DEV_LOG( "GameTraceManager found via Pattern 2!\n" );
				}
				else
				{
					DEV_LOG( "[error] Failed to find GameTraceManager pattern (both tried)\n" );
				}
			}
		}

		return g_pGameTraceManager;
	}

	/*
	00007FFA8708712 | mov rcx,qword ptr ds:[0x7FFA883A40A0]                 | CUserCmd**
	00007FFA8708712 | call client.7FFA86EDA670                              | GetCUserCmdArray
	00007FFA8708713 | mov rcx,r12                                           |
	00007FFA8708713 | mov r13,rax                                           |
	00007FFA8708713 | mov r15d,dword ptr ds:[rax+0x6318]                    | offset SequenceNumber
	00007FFA8708714 | mov edx,r15d                                          |
	00007FFA8708714 | call client.7FFA86EDA400                              | GetUserCmdBySequenceNumber
	*/
	// 48 8B ? ? ? ? ? E8 ? ? ? ? 48 8B CF 4C 8B E8 44 8B B8 ? ? ? ? 41 8B D7 E8
	auto Pointers::GetFirstCUserCmdArray() -> CUserCmd**
	{
		if ( !g_ppCUserCmd )
		{
			auto ppCUserCmd = reinterpret_cast<uintptr_t>( FindPattern( CLIENT_DLL , XorStr( "48 8B 0D ? ? ? ? E8 ? ? ? ? 48 8B CF 48 8B F0" ) ) );

			if ( !ppCUserCmd )
				return nullptr;

			g_ppCUserCmd = *GetPtrAddress<CUserCmd***>( ppCUserCmd );
		}

		return g_ppCUserCmd;
	}

	// TraceShape — standard Source 2 calling convention: fn(this, ray, start, end, filter, trace)
	// Pattern gives us two functions: Func1 (E8 at +12) and Func2 (E8 at +17).
	// From the disasm: Func1 may be a helper/setup, Func2 is likely the actual TraceShape.
	// We try both with proper this-call, prefer the one that writes data.
	auto Pointers::TraceShape( void* thisptr , const Ray_t* ray , const Vector3& start , const Vector3& end , CTraceFilter* filter , GameTrace_t* trace ) -> void
	{
		if ( !thisptr || !g_pTraceShape )
			return;

		using TraceShapeFn = void( __fastcall* )( void*, const Ray_t*, const Vector3*, const Vector3*, CTraceFilter*, GameTrace_t* );

		static void* s_pChosenFunc = nullptr;
		static bool s_bFailed = false;
		static int s_nInitAttempts = 0;

		if ( s_bFailed )
			return;

		if ( s_pChosenFunc )
		{
			// Normal path — direct call
			reinterpret_cast<TraceShapeFn>( s_pChosenFunc )( thisptr, ray, &start, &end, filter, trace );
			return;
		}

		// Init: try both functions with standard this-call convention.
		// Prefer Func2 first (more likely to be the actual TraceShape based on pattern analysis:
		//   mov rcx, [g_ptr]; lea r8, [rsp+xx]; call Func1; call Func2
		//   Func1 may consume/transform rcx, Func2 does the real work).
		// If neither produces data after a few attempts, accept the first non-crashing one.
		s_nInitAttempts++;

		DEV_LOG( "[TraceShape] Init attempt %d: Func1=%p, Func2=%p, this=%p\n", s_nInitAttempts, g_pTraceShape, s_pTraceShapeFunc2, thisptr );

		void* funcsToTry[] = { s_pTraceShapeFunc2, g_pTraceShape };
		const char* funcNames[] = { "Func2", "Func1" };
		int funcCount = s_pTraceShapeFunc2 ? 2 : 1;

		// If only Func1 available, adjust array
		if ( !s_pTraceShapeFunc2 )
		{
			funcsToTry[0] = g_pTraceShape;
			funcNames[0] = "Func1";
		}

		void* pFallback = nullptr; // First non-crashing func (even if no data)

		for ( int i = 0; i < funcCount; i++ )
		{
			if ( !funcsToTry[i] )
				continue;

			GameTrace_t testTrace;
			testTrace.Clear();

			bool bCallOk = false;
			__try
			{
				reinterpret_cast<TraceShapeFn>( funcsToTry[i] )( thisptr, ray, &start, &end, filter, &testTrace );
				bCallOk = true;
			}
			__except( EXCEPTION_EXECUTE_HANDLER )
			{
				DEV_LOG( "[TraceShape] %s (%p) -> EXCEPTION\n", funcNames[i], funcsToTry[i] );
			}

			if ( !bCallOk )
				continue;

			bool hasData = testTrace.HasData();
			float frac = testTrace.GetFraction();

			DEV_LOG( "[TraceShape] %s (%p) -> OK, HasData=%s, Fraction=%.6f\n",
				funcNames[i], funcsToTry[i], hasData ? "YES" : "NO", frac );

			if ( !pFallback )
				pFallback = funcsToTry[i];

			if ( hasData )
			{
				// This function produced real data — use it
				s_pChosenFunc = funcsToTry[i];
				DEV_LOG( "[TraceShape] Selected %s (%p) — produced data\n", funcNames[i], funcsToTry[i] );
				testTrace.DumpHex( 0x60 );
				memcpy( trace->m_Data, testTrace.m_Data, sizeof( trace->m_Data ) );
				return;
			}
		}

		// No function produced data yet. After enough attempts, use fallback.
		// (First calls may trace through empty space legitimately.)
		if ( s_nInitAttempts >= 5 && pFallback )
		{
			s_pChosenFunc = pFallback;
			DEV_LOG( "[TraceShape] No data after %d attempts, using fallback %p\n", s_nInitAttempts, pFallback );
			// Call it for real this time
			reinterpret_cast<TraceShapeFn>( s_pChosenFunc )( thisptr, ray, &start, &end, filter, trace );
			return;
		}

		if ( s_nInitAttempts >= 10 )
		{
			DEV_LOG( "[TraceShape] All functions failed after %d attempts, disabling trace\n", s_nInitAttempts );
			s_bFailed = true;
		}
	}
}

// CGameTraceManager methods (Outside SDK namespace)
void CGameTraceManager::TraceShape( const Ray_t* ray , const Vector3& start , const Vector3& end , CTraceFilter* filter , GameTrace_t* trace )
{
	// g_pGameTraceManager is a wrapper struct. [this+0x00] is a pointer to the
	// actual physics world / trace interface that the trace functions expect as 'this'.
	void* pWorld = *reinterpret_cast<void**>( this );
	if ( !pWorld || reinterpret_cast<std::uintptr_t>( pWorld ) < 0x10000 )
	{
		// Fallback: try with the wrapper itself (in case layout is different)
		SDK::Pointers::TraceShape( this , ray , start , end , filter , trace );
		return;
	}

	SDK::Pointers::TraceShape( pWorld , ray , start , end , filter , trace );
}

// ===== CGameTraceOffsetScanner Implementation =====

#include <cstring>
#include <cmath>

// Static members
bool CGameTraceOffsetScanner::s_bScanned = false;
int CGameTraceOffsetScanner::s_offsetFraction = 0x3C;
int CGameTraceOffsetScanner::s_offsetEndPos = 0x30;
int CGameTraceOffsetScanner::s_offsetNormal = 0x40;

void CGameTraceOffsetScanner::DumpMemory(const void* ptr, size_t size, const char* label)
{
	DEV_LOG("[OffsetScanner] %s - Dumping %zu bytes from 0x%p:\n", label, size, ptr);
	
	const uint8_t* data = static_cast<const uint8_t*>(ptr);
	for (size_t i = 0; i < size; i += 16)
	{
		DEV_LOG("  [0x%04X] ", i);
		
		for (size_t j = 0; j < 16 && (i + j) < size; j++)
		{
			DEV_LOG("%02X ", data[i + j]);
		}
		
		DEV_LOG("\n");
	}
}

int CGameTraceOffsetScanner::FindFloatOffset(const uint8_t* data, size_t size, float value, int startOffset)
{
	for (size_t i = startOffset; i < size - sizeof(float); i++)
	{
		float* pFloat = (float*)(data + i);
		if (std::abs(*pFloat - value) < 0.001f)
		{
			return static_cast<int>(i);
		}
	}
	return -1;
}

int CGameTraceOffsetScanner::FindVector3Offset(const uint8_t* data, size_t size, const Vector3& vec, int startOffset)
{
	for (size_t i = startOffset; i < size - sizeof(Vector3); i++)
	{
		Vector3* pVec = (Vector3*)(data + i);
		float dist = pVec->Distance(vec);
		if (dist < 0.1f)
		{
			return static_cast<int>(i);
		}
	}
	return -1;
}

bool CGameTraceOffsetScanner::ScanOffsets()
{
	DEV_LOG("\n[OffsetScanner] Starting GameTrace_t offset scan...\n");
	
	auto* pTraceManager = SDK::Interfaces::GameTraceManager();
	if (!pTraceManager)
	{
		DEV_LOG("[OffsetScanner] ERROR: GameTraceManager is null!\n");
		return false;
	}
	
	Vector3 vStart(0.0f, 0.0f, 1000.0f);
	Vector3 vEnd(0.0f, 0.0f, -1000.0f);
	
	// Use point ray for scanning
	Ray_t ray;
	ray.Init( vStart, vEnd );
	
	GameTrace_t trace;
	trace.Clear();
	
	uint64_t uMask = 0x1C1003; // MASK_PLAYER_VISIBLE
	CTraceFilter filter( uMask, nullptr );
	
	DEV_LOG("[OffsetScanner] Calling TraceShape (vtable)...\n");
	DEV_LOG("[OffsetScanner] Start: (%.1f, %.1f, %.1f)\n", vStart.m_x, vStart.m_y, vStart.m_z);
	DEV_LOG("[OffsetScanner] End: (%.1f, %.1f, %.1f)\n", vEnd.m_x, vEnd.m_y, vEnd.m_z);
	
	pTraceManager->TraceShape( &ray, vStart, vEnd, &filter, &trace );
	
	DEV_LOG("[OffsetScanner] TraceShape returned.\n");
	
	DumpMemory( trace.m_Data, 256, "GameTrace_t" );
	
	// Read results using new accessors
	float fraction = trace.GetFraction();
	Vector3 endPos = trace.GetEndPos();
	C_BaseEntity* hitEnt = trace.GetHitEntity();
	
	DEV_LOG("[OffsetScanner] Fraction (0x50): %.6f\n", fraction);
	DEV_LOG("[OffsetScanner] EndPos (0x44): (%.1f, %.1f, %.1f)\n", endPos.m_x, endPos.m_y, endPos.m_z);
	DEV_LOG("[OffsetScanner] HitEntity (0x10): %p\n", hitEnt);
	
	// Scan for fraction candidates in case our offsets are wrong
	DEV_LOG("\n[OffsetScanner] Scanning for fraction candidates...\n");
	for (int offset = 0x18; offset < 0x100; offset += 4)
	{
		float* pFloat = reinterpret_cast<float*>(trace.m_Data + offset);
		if (*pFloat >= 0.0f && *pFloat <= 1.0f && *pFloat != 0.0f)
		{
			DEV_LOG("[OffsetScanner] Candidate fraction at 0x%02X = %.6f\n", offset, *pFloat);
		}
	}
	
	DEV_LOG("\n[OffsetScanner] Scan complete.\n");
	
	s_bScanned = true;
	return true;
}
