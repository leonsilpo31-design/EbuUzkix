#pragma once

#include <cstdint>
#include <DeadLock/SDK/Interface/CGameTraceManager.hpp>

// Runtime offset scanner for GameTrace_t structure
class CGameTraceOffsetScanner
{
public:
	static bool ScanOffsets();
	static bool IsScanned() { return s_bScanned; }
	
	// Scanned offsets (will be filled by ScanOffsets)
	static int s_offsetFraction;
	static int s_offsetEndPos;
	static int s_offsetNormal;
	
private:
	static bool s_bScanned;
	
	// Helper to dump memory
	static void DumpMemory(const void* ptr, size_t size, const char* label);
	
	// Helper to find float value in memory
	static int FindFloatOffset(const uint8_t* data, size_t size, float value, int startOffset = 0);
	
	// Helper to find Vector3 in memory
	static int FindVector3Offset(const uint8_t* data, size_t size, const Vector3& vec, int startOffset = 0);
};
