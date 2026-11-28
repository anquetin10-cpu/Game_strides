#include "StridesGrandTour.h"
#include "Modules/ModuleManager.h"
#include "StridesMemoryProbe.h"

// Module du jeu : en plus du module par défaut, démarre la sonde mémoire du lot M1 (hors Shipping, inerte en Shipping ;
// StridesMemoryProbe.h).
class FStridesGrandTourModule : public FDefaultGameModuleImpl
{
public:
	virtual void StartupModule() override { StridesMemoryProbe::Startup(); }
	virtual void ShutdownModule() override { StridesMemoryProbe::Shutdown(); }
};

IMPLEMENT_PRIMARY_GAME_MODULE(FStridesGrandTourModule, StridesGrandTour, "StridesGrandTour");
