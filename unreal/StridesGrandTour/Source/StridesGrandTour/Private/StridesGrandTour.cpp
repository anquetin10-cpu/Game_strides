#include "StridesGrandTour.h"
#include "Modules/ModuleManager.h"
#include "StridesDisplayDiag.h"
#include "StridesLancementDiag.h"
#include "StridesMemoryProbe.h"

// Module du jeu : en plus du module par défaut, démarre la sonde mémoire du lot M1 (hors Shipping, inerte en Shipping ;
// StridesMemoryProbe.h) et le diagnostic de présentation Metal du lot S2 (Mac hors Shipping, inerte sans
// -StridesDisplayDiag ; StridesDisplayDiag.h). Lot S4 : bilan de l'interrupteur de diagnostic du plantage au lancement
// (Mac hors Shipping, inerte sans -StridesCourseLLM ; StridesLancementDiag.h).
class FStridesGrandTourModule : public FDefaultGameModuleImpl
{
public:
	virtual void StartupModule() override { StridesMemoryProbe::Startup(); StridesDisplayDiag::Startup(); StridesLancementDiag::Rapport(); }
	virtual void ShutdownModule() override { StridesDisplayDiag::Shutdown(); StridesMemoryProbe::Shutdown(); }
};

IMPLEMENT_PRIMARY_GAME_MODULE(FStridesGrandTourModule, StridesGrandTour, "StridesGrandTour");
