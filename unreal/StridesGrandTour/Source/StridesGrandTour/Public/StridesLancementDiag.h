// Semaine 2, lot S4 (« mesurer avant de corriger », unreal/docs/livraison/p1-semaine2.md § S4) : interrupteur de
// diagnostic du plantage rare au lancement (FMallocBinned3 → FLLMTracker::PopTag sur le fil principal Cocoa pendant que
// le fil de jeu vide le traceur LLM, FLLMGlobals::Clear, quand -llm est absent ; rapport du 28/11/2026).
// Outil de mesure, hors logique de jeu : ne change ni l'état du jeu ni ses règles.
//
// Compilé sur Mac hors Shipping (l'initialiseur statique n'existe pas dans l'éditeur) ; INERTE par défaut : rien ne démarre sans le drapeau
// -StridesCourseLLM (lu dans argv brut, avant le moteur, par un initialiseur statique du module de jeu).
// Avec le drapeau, le fil principal alloue puis libère sans arrêt des blocs par FMemory::Malloc (plusieurs tailles, pour
// forcer FMallocBinned3 à ouvrir de nouveaux bassins, donc des portées LLM) tant que le traceur LLM est actif :
//   - juste après -[UEAppDelegate applicationDidFinishLaunching:] (méthode enveloppée), qui démarre le fil de jeu, encore
//     dans -[NSApplication _sendFinishLaunchingNotification] (l'endroit de la pile du 28/11), en boucle, 3 s au plus ;
//   - puis par une minuterie de la boucle d'événements, 20 s au plus.
// La fenêtre de la course, de quelques millisecondes quand seul AppKit alloue, couvre alors tout le pré-démarrage du fil
// de jeu jusqu'au vidage du traceur. Mode 2 (-StridesCourseLLM=2) : en plus, une portée LLM tenue sur le fil principal
// de l'avant-démarrage du fil de jeu jusqu'à 50 ms après la désactivation du traceur (reproduction certaine du mécanisme ;
// avec -llm, témoin sans vidage). Bilan au journal au démarrage du module (s'il n'a pas planté).
#pragma once
#include "CoreMinimal.h"
#include "StridesMemoryProbe.h"

#ifndef STRIDES_LANCEMENT_DIAG
#define STRIDES_LANCEMENT_DIAG (STRIDES_MEMORY_PROBE && PLATFORM_MAC)
#endif

namespace StridesLancementDiag
{
#if STRIDES_LANCEMENT_DIAG
	// Mode lu dans argv (dernier gagne ; fonction pure, testée) : 0 sans drapeau ou -StridesCourseLLM=0 ; 1 pour
	// -StridesCourseLLM ou =1 (rafales d'allocations) ; 2 pour =2 ou plus (rafales et portée LLM tenue, voir le .mm).
	STRIDESGRANDTOUR_API int32 Mode(int Argc, const char* const* Argv);
	STRIDESGRANDTOUR_API bool ShouldStart(int Argc, const char* const* Argv);
	// Bilan au journal (une ligne) si l'interrupteur a tourné dans ce processus ; rien sinon.
	STRIDESGRANDTOUR_API void Rapport();
#else
	inline int32 Mode(int, const char* const*) { return 0; }
	inline bool ShouldStart(int, const char* const*) { return false; }
	inline void Rapport() {}
#endif
}
