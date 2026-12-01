// Lot M1 (semaine 1, « mesurer avant de corriger », unreal/docs/livraison/memoire-semaine1.md) : sonde mémoire du jeu.
// Outil de mesure, hors logique de jeu : ne change ni l'état du jeu ni ses règles.
//
// Une ligne CSV par seconde (intervalle lu dans Content/Data/mesure/memoire.json) et une ligne à chaque repère de phase
// (StridesMemoryProbe::Mark : démarrage, carte chargée, construction du relief tuile par tuile, début de jeu…) :
//   - phys_footprint et resident_size du processus (task_vm_info, Mac et iOS), mémoire disponible iOS
//     (os_proc_available_memory) ;
//   - FPlatformMemory::GetStats (UsedPhysical, PeakUsedPhysical, UsedVirtual, AvailablePhysical) ;
//   - montants LLM par étiquette quand le jeu est lancé avec -llm : étiquettes Strides (Strides_Terrain,
//     Strides_Collision, Strides_Monde, Strides_Cheval) et étiquettes du moteur listées dans memoire.json ;
//   - statistiques de l'allocateur (GMalloc->GetAllocatorStats : octets utilisés et réservés, d'où la fragmentation) ;
//   - nombre de ramasse-miettes (GC) depuis le lancement ; temps d'image (moyenne et maximum sur l'intervalle, temps
//     du jeu, du rendu et du GPU de la dernière image).
//
// Compilée hors Shipping (Debug, Development, Test) et INERTE par défaut (semaine 2, lot S1, consigne du directeur
// technique) : elle ne démarre que sur le drapeau -StridesMemProbe, jamais dans l'éditeur sauf par les tests. En Shipping
// tout est inerte (fonctions vides en ligne, aucune chaîne d'option dans le binaire) : la mesure iPhone se fait avec un
// paquet Development ou Test lancé avec -StridesMemProbe.
// Options (hors Shipping) :
//   -StridesMemProbe (ou =1)          démarre la sonde dans un paquet Development/Test ; =0 ou absent : aucune sonde ;
//   -StridesMemProbeDir=<dossier>     dossier du CSV (défaut : <Saved>/Mesure) ;
//   -StridesTerrainCollision=<mode>   DIAGNOSTIC seulement, pas un correctif : « off » (relief sans collision) ou
//                                     « deferred » (collision du relief cuite une seule fois après la dernière tuile).
//                                     Sans l'option (ou « normal »), la construction du relief est inchangée.
#pragma once
#include "CoreMinimal.h"
#include "HAL/LowLevelMemTracker.h"

#ifndef STRIDES_MEMORY_PROBE
#define STRIDES_MEMORY_PROBE (!UE_BUILD_SHIPPING)
#endif

// Étiquettes LLM du jeu (vides sans LLM, donc en Shipping).
LLM_DECLARE_TAG_API(Strides_Terrain, STRIDESGRANDTOUR_API);
LLM_DECLARE_TAG_API(Strides_Collision, STRIDESGRANDTOUR_API);
LLM_DECLARE_TAG_API(Strides_Monde, STRIDESGRANDTOUR_API);
LLM_DECLARE_TAG_API(Strides_Cheval, STRIDESGRANDTOUR_API);

// Interrupteur de diagnostic de la collision du relief (AStridesScenery::BuildTerrain).
enum class EStridesTerrainCollisionDiag : uint8
{
	// Correction finale 1 de la semaine 1 (P0 du lot M1, cause confirmée par la mesure) : le jeu cuit désormais la collision
	// du relief UNE seule fois, après la dernière tuile (ancien mode de diagnostic « deferred », même collision d'après
	// Strides.Mesure.TerrainCollisionDiag). L'ancienne cuisson tuile par tuile ne reste qu'en diagnostic (PerTile).
	Normal,    // comportement du jeu : tuiles créées sans collision, collision activée puis cuite une seule fois à la fin
	Off,       // diagnostic : aucune collision sur le relief
	PerTile,   // diagnostic : ancien comportement (chaque tuile créée avec sa collision, ~3,3 Go retenus, lot M1)
};

namespace StridesMemoryProbe
{
#if STRIDES_MEMORY_PROBE
	// Démarrage et arrêt (module du jeu). Startup ne fait rien dans l'éditeur ni sans le drapeau -StridesMemProbe.
	STRIDESGRANDTOUR_API bool ShouldStart(const TCHAR* CommandLine);
	STRIDESGRANDTOUR_API void Startup();
	STRIDESGRANDTOUR_API void Shutdown();
	// Repère de phase : écrit tout de suite une ligne (aussi pendant une construction synchrone, sans image).
	STRIDESGRANDTOUR_API void Mark(const TCHAR* Phase, int32 Index = -1);
	STRIDESGRANDTOUR_API bool IsActive();
	STRIDESGRANDTOUR_API FString CsvPath();
	// Interrupteur de diagnostic, lu une fois sur la ligne de commande.
	STRIDESGRANDTOUR_API EStridesTerrainCollisionDiag TerrainCollisionDiag();
	STRIDESGRANDTOUR_API EStridesTerrainCollisionDiag ParseTerrainCollisionDiag(const TCHAR* CommandLine);
	STRIDESGRANDTOUR_API const TCHAR* TerrainCollisionDiagName(EStridesTerrainCollisionDiag Mode);
	// Tests : démarre la sonde dans Dir (même dans l'éditeur), écrit un échantillon, force le mode du relief.
	STRIDESGRANDTOUR_API bool StartForTest(const FString& Dir);
	STRIDESGRANDTOUR_API void SampleNowForTest();
	STRIDESGRANDTOUR_API void SetTerrainCollisionDiagForTest(TOptional<EStridesTerrainCollisionDiag> Mode);
	// Réglages lus dans memoire.json (tests).
	STRIDESGRANDTOUR_API double IntervalSeconds();
	STRIDESGRANDTOUR_API TArray<FString> EngineLlmTags();
#else
	inline void Startup() {}
	inline void Shutdown() {}
	inline void Mark(const TCHAR*, int32 = -1) {}
	inline bool IsActive() { return false; }
	inline EStridesTerrainCollisionDiag TerrainCollisionDiag() { return EStridesTerrainCollisionDiag::Normal; }
#endif
}
