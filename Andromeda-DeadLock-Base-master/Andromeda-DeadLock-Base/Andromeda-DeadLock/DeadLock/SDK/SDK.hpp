#pragma once

#include <Common/Common.hpp>

class CSchemaSystem;
class IVEngineToClient;
class CGameEntitySystem;
class CInputSystem;
class CUserCmd;
class CSoundOpSystem;
class CGameTraceManager;
struct Ray_t;
// class CTraceFilter; 
struct TraceFilter_t;
using CTraceFilter = TraceFilter_t;
struct GameTrace_t;
class Vector3;

#define CLIENT_DLL				"client.dll"
#define ENGINE2_DLL				"engine2.dll"
#define NAVSYSTEM_DLL			"navsystem.dll"
#define GAMEOVERLAYRENDER64_DLL "gameoverlayrenderer64.dll"
#define SCHEMASYSTEM_DLL		"schemasystem.dll"
#define INPUTSYSTEM_DLL			"inputsystem.dll"
#define SOUNDSYSTEM_DLL			"soundsystem.dll"

namespace SDK
{
	class Interfaces
	{
	public:
		static auto SchemaSystem() -> CSchemaSystem*;
		static auto EngineToClient() -> IVEngineToClient*;
		static auto GameEntitySystem() -> CGameEntitySystem*;
		static auto InputSystem() -> CInputSystem*;
		static auto SoundOpSystem() -> CSoundOpSystem*;
		static auto GameTraceManager() -> CGameTraceManager*;

	private:
		static CSchemaSystem* g_pSchemaSystem;
		static IVEngineToClient* g_pEngineToClient;
		static CGameEntitySystem* g_pGameEntitySystem;
		static CInputSystem* g_pInputSystem;
		static CSoundOpSystem* g_pSoundOpSystem;
		static CGameTraceManager* g_pGameTraceManager;
	};

	class Pointers
	{
	public:
		static auto GetFirstCUserCmdArray() -> CUserCmd**;
		static auto TraceShape( void* thisptr , const Ray_t* ray , const Vector3& start , const Vector3& end , CTraceFilter* filter , GameTrace_t* trace ) -> void;

		static CUserCmd** g_ppCUserCmd;
		static void* g_pTraceShape;
	};
}
