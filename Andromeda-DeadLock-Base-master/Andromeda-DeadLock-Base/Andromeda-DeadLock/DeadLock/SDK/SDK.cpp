#include "SDK.hpp"

#include <DllLauncher.hpp>
#include <Common/MemoryEngine.hpp>

#include <DeadLock/SDK/Interface/Interface.hpp>
#include <DeadLock/SDK/Interface/CShemaSystemSDK.hpp>
#include <DeadLock/SDK/Interface/IEngineToClient.hpp>
#include <DeadLock/SDK/Interface/CInputSystem.hpp>
#include <DeadLock/SDK/Interface/CSoundOpSystem.hpp>
#include <DeadLock/SDK/Interface/CGameTraceManager.hpp>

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
			// Pattern for GameTraceManager pointer with E8 call to TraceShape
			// 48 8B 0D ?? ?? ?? ?? 4C 8D 44 24 ?? E8 ?? ?? ?? ?? E8
			// +0:  mov rcx, [rip+X] - GameTraceManager pointer
			// +11: E8 call - first call (TraceShape)
			auto ppGameTraceManager = reinterpret_cast<uintptr_t>( FindPattern( CLIENT_DLL , XorStr( "48 8B 0D ? ? ? ? 4C 8D 44 24 ? E8 ? ? ? ? E8" ) ) );

			if ( ppGameTraceManager )
			{
				g_pGameTraceManager = *GetPtrAddress<CGameTraceManager**>( ppGameTraceManager );
				DEV_LOG( "[+] GameTraceManager found: %p\n", g_pGameTraceManager );

				// Extract TraceShape from E8 call at offset +11
				void* pTraceShape = GetCallAddress( static_cast<intptr_t>( ppGameTraceManager + 11 ) );
				if ( pTraceShape )
				{
					Pointers::g_pTraceShape = pTraceShape;
					DEV_LOG( "[+] TraceShape extracted from E8 call: %p\n", pTraceShape );
				}
				else
				{
					DEV_LOG( "[error] Failed to extract TraceShape from pattern\n" );
				}
			}
			else
			{
				// Try alternative pattern
				ppGameTraceManager = reinterpret_cast<uintptr_t>( FindPattern( CLIENT_DLL , XorStr( "48 8B 0D ? ? ? ? 48 8D 45 ? 48 89 44 24 ? 4C 8D 44 24 ? 4C 8B CF" ) ) );
				if ( ppGameTraceManager )
				{
					g_pGameTraceManager = *GetPtrAddress<CGameTraceManager**>( ppGameTraceManager );
					DEV_LOG( "[+] GameTraceManager found (alt): %p\n", g_pGameTraceManager );
				}
				else
				{
					DEV_LOG( "[error] Failed to find GameTraceManager pattern\n" );
				}
			}

			// If TraceShape not found yet, try direct pattern search
			if ( !Pointers::g_pTraceShape )
			{
				// Try multiple patterns for TraceShape
				const char* patterns[] = {
					"48 89 5C 24 ? 48 89 4C 24 ? 55 56 41 55",
					"48 89 5C 24 ? 48 89 74 24 ? 55 57 41 54",
					"48 89 5C 24 ? 48 89 6C 24 ? 48 89 74 24 ? 57 41 54 41 55 41 56 41 57 48 83 EC 60",
					"E8 ? ? ? ? 80 7D ? ? 75 ? F3 0F 10 45"
				};

				for ( int i = 0; i < 4; i++ )
				{
					auto pTraceShape = FindPattern( CLIENT_DLL , XorStr( patterns[i] ) );
					if ( pTraceShape )
					{
						// Pattern 4 is a call, need to resolve it
						if ( i == 3 )
						{
							pTraceShape = GetCallAddress( reinterpret_cast<intptr_t>( pTraceShape ) );
						}
						
						if ( pTraceShape )
						{
							Pointers::g_pTraceShape = pTraceShape;
							DEV_LOG( "[+] TraceShape found via pattern %d: %p\n", i + 1, pTraceShape );
							break;
						}
					}
				}

				if ( !Pointers::g_pTraceShape )
				{
					DEV_LOG( "[error] Failed to find TraceShape - all patterns failed\n" );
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

	// TraceShape function signature:
	// bool __fastcall TraceShape(void* pWorld, Ray_t* ray, Vector3* start, Vector3* end, TraceFilter_t* filter, GameTrace_t* trace)
	auto Pointers::TraceShape( void* thisptr , const Ray_t* ray , const Vector3& start , const Vector3& end , CTraceFilter* filter , GameTrace_t* trace ) -> void
	{
		if ( !thisptr || !g_pTraceShape )
			return;

		using TraceShapeFn = bool( __fastcall* )( void*, void*, const Vector3&, const Vector3&, void*, void* );
		reinterpret_cast<TraceShapeFn>( g_pTraceShape )( thisptr, const_cast<Ray_t*>( ray ), start, end, filter, trace );
	}
}

// CGameTraceManager::TraceShape implementation
bool CGameTraceManager::TraceShape( Ray_t* ray , const Vector3& start , const Vector3& end , TraceFilter_t* filter , GameTrace_t* trace )
{
	if ( !SDK::Pointers::g_pTraceShape )
		return false;

	// The GameTraceManager pointer stores CVPhys2World* at offset 0x00
	void* pWorld = *reinterpret_cast<void**>( this );
	if ( !pWorld )
		return false;

	using TraceShapeFn = bool( __fastcall* )( void*, void*, const Vector3&, const Vector3&, void*, void* );
	return reinterpret_cast<TraceShapeFn>( SDK::Pointers::g_pTraceShape )( pWorld, ray, start, end, filter, trace );
}


