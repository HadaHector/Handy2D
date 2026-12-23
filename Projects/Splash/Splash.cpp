
#include "Handy2D.h"
#include "SplashGame.h"

#include <Windows.h>

//#include "vld.h"



int __stdcall WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance,
	PSTR lpCmdLine, INT nCmdShow)
{

	SWindowParams Params;
	Params.nWidth = 800;
	Params.nHeight = 600;
	Params.sTitle = "Splash Tycoon";
	Params.bResizeAble = true;
	Params.bMaximized = true;
	
	CSplashGame* pGame = new CSplashGame();
	//Command line options, -test: starts the test map right away
	for (int i = 1; i < __argc; ++i)
	{
		if (_stricmp(__argv[i], "-test") == 0) pGame->SetStartTestMap(true);
	}
	SDLManager::Start(Params, pGame);

	return 0;
}