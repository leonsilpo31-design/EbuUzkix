#include "Hook_Present.hpp"

#include <AndromedaClient/CAndromedaGUI.hpp>

auto Hook_Present( IDXGISwapChain* pSwapChain , UINT SyncInterval , UINT Flags ) -> HRESULT
{
	// DEV_LOG( "[debug] Hook_Present: Entry\n" );
	GetAndromedaGUI()->OnPresent( pSwapChain );

	return Present_o( pSwapChain , SyncInterval , Flags );
}
