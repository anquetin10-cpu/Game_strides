// Semaine 2, lot S2 (« mesurer avant de corriger », unreal/docs/livraison/p1-semaine2.md § S2) : diagnostic de la
// présentation Metal sur Mac, pour le P1 « chute à ~2 i/s après reconfiguration de l'écran HDMI ».
// Outil de mesure, hors logique de jeu : ne change ni l'état du jeu ni ses règles.
//
// Compilé hors Shipping et sur Mac seulement, INERTE par défaut : rien ne démarre sans le drapeau -StridesDisplayDiag.
// Avec le drapeau :
//   - durée de chaque -[CAMetalLayer nextDrawable] (méthode remplacée par une version chronométrée, même résultat),
//     bilan toutes les 5 s et ligne immédiate au-delà de 100 ms ;
//   - rappels de reconfiguration d'écran de CoreGraphics (écran, drapeaux), tels que le moteur les reçoit ;
//   - géométrie relevée sur le fil principal à chaque changement : cadre et style de la fenêtre, zone utile de l'écran,
//     limites de la vue, taille du drawable de la couche Metal, échelle, taille du viewport du moteur.
// Simulation (hors Shipping, seulement avec -StridesDisplayDiag) :
//   -StridesSimEcran=<s>          à <s> secondes du lancement, rejoue sur le fil principal le chemin de l'événement de
//                                 changement d'écran du moteur (FMacApplication::OnDisplayReconfiguration, début puis fin
//                                 de configuration, drapeaux de -StridesSimEcranFlags=, défaut SetMode | DesktopShapeChanged) ;
//   -StridesSimEcranMode=cadre    variante : ramène le cadre de la fenêtre à la zone utile de l'écran, comme AppKit.
//   -StridesEcranRemede=a+b+…     remèdes d'ESSAI appliqués un par un (30 s d'écart) quand la présentation reste bloquée
//                                 (au moins 3 nextDrawable > 100 ms sur 5 s pendant 20 s) : sync (bascule de
//                                 displaySyncEnabled), drawables (bascule de maximumDrawableCount), avant (fenêtre ramenée
//                                 au premier plan), rattache (couche Metal retirée puis remise dans sa couche parente), fin (fin de
//                                 reconfiguration d'écran livrée au moteur par FMacApplication::OnDisplayReconfiguration).
// La géométrie relevée comprend aussi l'occultation (fenêtre, application), l'écran de la fenêtre, l'état « reconfiguration
// d'écran en cours » du moteur, la synchro d'affichage et le nombre maximal de drawables de la couche.
#pragma once
#include "CoreMinimal.h"
#include "StridesMemoryProbe.h"

#ifndef STRIDES_DISPLAY_DIAG
#define STRIDES_DISPLAY_DIAG (STRIDES_MEMORY_PROBE && PLATFORM_MAC)
#endif

namespace StridesDisplayDiag
{
#if STRIDES_DISPLAY_DIAG
	STRIDESGRANDTOUR_API bool ShouldStart(const TCHAR* CommandLine);
	STRIDESGRANDTOUR_API void Startup();
	STRIDESGRANDTOUR_API void Shutdown();
	STRIDESGRANDTOUR_API bool IsActive();
#else
	inline bool ShouldStart(const TCHAR*) { return false; }
	inline void Startup() {}
	inline void Shutdown() {}
	inline bool IsActive() { return false; }
#endif
}
