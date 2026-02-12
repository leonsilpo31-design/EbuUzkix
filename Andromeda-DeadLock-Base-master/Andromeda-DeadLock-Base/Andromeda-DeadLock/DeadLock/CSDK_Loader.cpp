#include "CSDK_Loader.hpp"

#include <DeadLock/SDK/SDK.hpp>
#include <DeadLock/SDK/CSchemaOffset.hpp>
#include <DeadLock/SDK/SDL3/SDL3_Functions.hpp>
#include <DeadLock/SDK/Interface/CShemaSystemSDK.hpp>
#include <DeadLock/SDK/CGameTraceOffsetScanner.hpp>
#include <cstdio>

#include <Common/Helpers/ModuleLoaderHelper.hpp>

#define RETURN_FALSE_IF_INTERFACE_ERROR(Interface)\
if ( !Interface )\
{\
	DEV_LOG( "[error] Interface::%s\n" , #Interface );\
	return false;\
}

#define RETURN_FALSE_IF_POINTER_ERROR(Pointer)\
if ( !Pointer )\
{\
	DEV_LOG( "[error] Pointer::%s\n" , #Pointer );\
	return false;\
}

static CSDK_Loader g_SDK_Loader{};

auto CSDK_Loader::LoadSDK() -> bool
{
	// Wait for module load:
	if ( !IsModuleLoad( NAVSYSTEM_DLL ) )
		return false;

	// Log SDK:
#if LOG_SDK == 1
	DEV_LOG( "\n[+] CSDK_Loader::LoadSDK:\n\n" );
#endif

	// Interfaces:
	auto pSchemaSystem = SDK::Interfaces::SchemaSystem();
	auto pEngineToClient = SDK::Interfaces::EngineToClient();
	auto pGameEntitySystem = SDK::Interfaces::GameEntitySystem();
	auto pInputSystem = SDK::Interfaces::InputSystem();
	auto pSoundOpSystem = SDK::Interfaces::SoundOpSystem();

	// Pointers:
	auto pCUserCmdArray = SDK::Pointers::GetFirstCUserCmdArray();

    // TraceManager
    auto pGameTraceManager = SDK::Interfaces::GameTraceManager();
	
	// Return false if interface error
	RETURN_FALSE_IF_INTERFACE_ERROR( pSchemaSystem );
	RETURN_FALSE_IF_INTERFACE_ERROR( pEngineToClient );
	RETURN_FALSE_IF_INTERFACE_ERROR( pGameEntitySystem );
	RETURN_FALSE_IF_INTERFACE_ERROR( pInputSystem );
	RETURN_FALSE_IF_INTERFACE_ERROR( pSoundOpSystem );
    RETURN_FALSE_IF_INTERFACE_ERROR( pGameTraceManager );

	// Return false if pointer error
	RETURN_FALSE_IF_POINTER_ERROR( pCUserCmdArray );
	
	// Log:
#if LOG_SDK == 1
	DEV_LOG( "\n" );
#endif

	// Log:
#if LOG_SDK == 1

	// Interfaces:
	DEV_LOG( "[+] pSchemaSystem: %p\n" , pSchemaSystem );
	DEV_LOG( "[+] pEngineToClient: %p\n" , pEngineToClient );
	DEV_LOG( "[+] pGameEntitySystem: %p\n" , pGameEntitySystem );
	DEV_LOG( "[+] pInputSystem: %p\n" , pInputSystem );
	DEV_LOG( "[+] pSoundOpSystem: %p\n" , pSoundOpSystem );
    DEV_LOG( "[+] pGameTraceManager: %p\n" , pGameTraceManager );

	// Pointers:
	DEV_LOG( "[+] pCUserCmdArray: %p\n" , pCUserCmdArray );

#endif

#if LOG_SDK == 1
	DEV_LOG( "\n" );
#endif

	if ( !GetSDL3Functions()->OnInit() )
		return false;



	GetSchemaOffset()->Init();

	// Full Schema Dumper Implementation
	DEV_LOG("\n[+] Starting Full SDK Generator...\n");
	
	// Save to TEMP directory for reliable write access
	char dumpPath[512];
	char* tempDir = nullptr;
	size_t tempDirLen = 0;
	_dupenv_s(&tempDir, &tempDirLen, "TEMP");
	
	if (tempDir) {
		sprintf_s(dumpPath, "%s\\deadlock_sdk_dump.txt", tempDir);
		free(tempDir);
	} else {
		// Fallback to current directory
		strcpy_s(dumpPath, "deadlock_sdk_dump.txt");
	}
	
	FILE* pFile = nullptr;
	fopen_s(&pFile, dumpPath, "w");
	if (pFile) {
		auto* pSchemaSystem = SDK::Interfaces::SchemaSystem();
		
		int nScopes = pSchemaSystem->GetAllTypeScopeSize(); 
		auto** ppScopes = pSchemaSystem->GetAllTypeScope();

		fprintf(pFile, "=== DEADLOCK SDK DUMP ===\n");
		fprintf(pFile, "Total Scopes: %d\n\n", nScopes);
		DEV_LOG("[+] Found %d Scopes. Dumping...\n", nScopes);

		int totalClasses = 0;
		for (int i = 0; i < nScopes; i++) {
			auto* pTypeScope = ppScopes[i];
			if (!pTypeScope) continue;
            
			fprintf(pFile, "========================================\n");
			fprintf(pFile, "SCOPE [%d]\n", i);
			fprintf(pFile, "========================================\n\n");

			auto* pClassList = pTypeScope->GetClassContainer();
            if (!pClassList) continue;
            
            for (const auto& container : pClassList->GetBlockContainers()) {
                auto* pBlock = container.GetFirstBlock();
                while (pBlock) {
                    auto* pBinding = pBlock->GetBinding();
                    if (pBinding) {
						totalClasses++;
						const char* className = pBinding->m_bindingName();
                        fprintf(pFile, "CLASS: %s\n", className);
                         
                        // Check for Trace-related classes
                        if (strstr(className, "Trace") || strstr(className, "trace") || 
							strstr(className, "Ray") || strstr(className, "Hit")) {
                            DEV_LOG("[!] Found Potential Trace Class: %s (Scope %d)\n", className, i);
							fprintf(pFile, "  >>> [TRACE-RELATED CLASS] <<<\n");
                        }
						
						// Dump all fields
						int fieldCount = pBinding->m_DataArraySize();
						fprintf(pFile, "  Fields: %d\n", fieldCount);
						
						for (int j = 0; j < fieldCount; j++) {
							auto field = pBinding->m_DataArray()[j];
							fprintf(pFile, "    [0x%04X] %s\n", field.FieldOffset, field.FieldName);
						}
						fprintf(pFile, "\n");
                    }
                    pBlock = pBlock->Next();
                }
            }
		}
		
		fprintf(pFile, "\n=== DUMP COMPLETE ===\n");
		fprintf(pFile, "Total Classes: %d\n", totalClasses);
		
		fclose(pFile);
		DEV_LOG("[+] SDK Dump saved to: %s\n", dumpPath);
		DEV_LOG("[+] Total Classes Dumped: %d\n", totalClasses);
	} else {
		DEV_LOG("[-] Failed to create sdk_dump_full.txt at: %s\n", dumpPath);
	}

	return true;
}

auto GetSDK_Loader() -> CSDK_Loader*
{
	return &g_SDK_Loader;
}
