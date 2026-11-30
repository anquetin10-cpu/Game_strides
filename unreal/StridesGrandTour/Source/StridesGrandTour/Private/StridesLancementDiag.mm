#include "StridesLancementDiag.h"

#if STRIDES_LANCEMENT_DIAG
#include "HAL/LowLevelMemTracker.h"
#include "HAL/UnrealMemory.h"
#include "Mac/MacSystemIncludes.h"  // Cocoa et CoreFoundation, avec le contournement du nom FVector de CarbonCore
#include <crt_externs.h>
#include <objc/runtime.h>
#include <unistd.h>
#include <cstring>
#include <cstdlib>

DEFINE_LOG_CATEGORY_STATIC(LogStridesLancement, Log, All);

namespace StridesLancementDiag
{
int32 Mode(int Argc, const char* const* Argv)
{
	int32 M = 0;
	for (int i = 1; Argv && i < Argc; ++i)
	{
		const char* A = Argv[i];
		if (!A) continue;
		if (std::strcmp(A, "-StridesCourseLLM") == 0) M = 1;
		else if (std::strncmp(A, "-StridesCourseLLM=", 18) == 0) M = std::atoi(A + 18) >= 2 ? 2 : (std::atoi(A + 18) != 0 ? 1 : 0);
	}
	return M;
}

bool ShouldStart(int Argc, const char* const* Argv) { return Mode(Argc, Argv) != 0; }

namespace
{
	// État écrit par le fil principal seulement, lu une fois par le fil de jeu au démarrage du module (diagnostic : une
	// lecture approximative si la minuterie tourne encore est sans conséquence).
	struct FEtat
	{
		bool bActif = false;
		int32 Mode = 0;
		double PorteeOuverte = -1, PorteeFermee = -1;
		CFRunLoopTimerRef Minuterie = nullptr;
		void (*FinLancementOrigine)(id, SEL, id) = nullptr;
		double Debut = 0, FinLLM = -1, FinMinuterie = -1, NotifDebut = -1, NotifFin = -1;
		uint64 Rafales = 0, Allocations = 0, RafalesNotif = 0;
	};
	FEtat GEtat;

	[[maybe_unused]] double Ecoule() { return CFAbsoluteTimeGetCurrent() - GEtat.Debut; }

	[[maybe_unused]] bool TraceurActif()
	{
#if ENABLE_LOW_LEVEL_MEM_TRACKER
		const bool bLLM = FLowLevelMemTracker::IsEnabled();
#else
		const bool bLLM = false;
#endif
		if (!bLLM && GEtat.FinLLM < 0) GEtat.FinLLM = Ecoule();
		return bLLM;
	}

	// Une rafale : 64 petites tailles × 64 blocs, puis 14 grandes tailles (2 à 28 Ko) × 32 blocs, alloués puis libérés.
	// Les grandes tailles remplissent un bassin en quelques blocs : chaque rafale ouvre donc beaucoup de bassins
	// (FMallocBinned3::PushNewPoolToFront, sous portée LLM : l'endroit du plantage du 28/11) ; les bassins vidés sont
	// rendus et la rafale suivante en rouvre.
	[[maybe_unused]] void Rafale()
	{
		static void* Blocs[64 * 64 + 14 * 32];
		int32 n = 0;
		for (int32 t = 1; t <= 64; ++t)
		{
			for (int32 k = 0; k < 64; ++k) Blocs[n++] = FMemory::Malloc(SIZE_T(t) * 16);
		}
		for (int32 t = 1; t <= 14; ++t)
		{
			for (int32 k = 0; k < 32; ++k) Blocs[n++] = FMemory::Malloc(SIZE_T(t) * 2048);
		}
		for (int32 i = 0; i < n; ++i) FMemory::Free(Blocs[i]);
		GEtat.Allocations += uint64(n);
		++GEtat.Rafales;
	}

	// Minuterie de la boucle d'événements du fil principal (quand elle tourne) : rafales tant que le traceur est actif,
	// 20 s au plus.
	[[maybe_unused]] void SurMinuterie(CFRunLoopTimerRef, void*)
	{
		if (!TraceurActif() || Ecoule() > 20.0)
		{
			CFRunLoopTimerInvalidate(GEtat.Minuterie);
			CFRelease(GEtat.Minuterie);
			GEtat.Minuterie = nullptr;
			GEtat.FinMinuterie = Ecoule();
			return;
		}
		Rafale();
	}

	// Juste après -[UEAppDelegate applicationDidFinishLaunching:] (qui démarre le fil de jeu par RunGameThread, vérifié au
	// désassemblage), toujours dans -[NSApplication _sendFinishLaunchingNotification] pendant le traitement de l'événement
	// d'ouverture : là même où le fil principal allouait au plantage du 28/11 pendant que le fil de jeu vidait le traceur.
	// Rafales en boucle tant que le traceur LLM est actif, 3 s au plus (avec -llm il reste actif : 3 s de retard).
	// (Essai précédent, écarté : un observateur de NSApplicationDidFinishLaunchingNotification passe AVANT le délégué,
	// donc avant le démarrage du fil de jeu ; le traceur restait actif pendant les 3 s, aucune course possible.)
	[[maybe_unused]] void SurFinLancement()
	{
		GEtat.NotifDebut = Ecoule();
		while (TraceurActif() && Ecoule() - GEtat.NotifDebut < 3.0)
		{
			Rafale();
			++GEtat.RafalesNotif;
		}
		GEtat.NotifFin = Ecoule();
	}

	[[maybe_unused]] void FinLancementEnveloppe(id Self, SEL Cmd, id Notification)
	{
#if ENABLE_LOW_LEVEL_MEM_TRACKER
		// Mode 2 (mécanisme, déterministe) : une portée LLM est ouverte sur le fil principal AVANT le démarrage du fil de
		// jeu, tenue pendant les rafales jusqu'à la désactivation du traceur, puis 50 ms de plus (vidage terminé), et
		// refermée : c'est la situation de la pile du 28/11 (portée de PushNewPoolToFront ouverte avant le vidage, fermée
		// après), rendue certaine au lieu d'une coïncidence de quelques microsecondes. Avec -llm, pas de vidage : témoin.
		if (GEtat.Mode >= 2)
		{
			GEtat.PorteeOuverte = Ecoule();
			LLM_SCOPE(ELLMTag::EngineMisc);
			GEtat.FinLancementOrigine(Self, Cmd, Notification);
			SurFinLancement();
			usleep(50000);
			GEtat.PorteeFermee = Ecoule();
			return;  // fermeture de la portée ici (FLLMScope → FLLMTracker::PopTag)
		}
#endif
		GEtat.FinLancementOrigine(Self, Cmd, Notification);
		SurFinLancement();
	}

#if !WITH_EDITOR
	// Initialiseur statique (paquet de jeu seulement, jamais dans l'éditeur) : lit argv brut avant que le moteur ne
	// démarre, enveloppe -[UEAppDelegate applicationDidFinishLaunching:] et pose la minuterie sur la boucle du fil principal.
	struct FDemarrage
	{
		FDemarrage()
		{
			GEtat.Mode = Mode(*_NSGetArgc(), *_NSGetArgv());
			if (GEtat.Mode == 0) return;
			GEtat.bActif = true;
			GEtat.Debut = CFAbsoluteTimeGetCurrent();
			if (Class Delegue = NSClassFromString(@"UEAppDelegate"))
			{
				if (Method M = class_getInstanceMethod(Delegue, @selector(applicationDidFinishLaunching:)))
				{
					GEtat.FinLancementOrigine = reinterpret_cast<void (*)(id, SEL, id)>(method_getImplementation(M));
					method_setImplementation(M, reinterpret_cast<IMP>(&FinLancementEnveloppe));
				}
			}
			GEtat.Minuterie = CFRunLoopTimerCreate(kCFAllocatorDefault, GEtat.Debut, 0.0005, 0, 0, &SurMinuterie, nullptr);
			CFRunLoopAddTimer(CFRunLoopGetMain(), GEtat.Minuterie, kCFRunLoopCommonModes);
		}
	};
	FDemarrage GDemarrage;
#endif
}

void Rapport()
{
	if (!GEtat.bActif) return;
	UE_LOG(LogStridesLancement, Display,
		TEXT("Strides course LLM : interrupteur actif (diagnostic, hors Shipping), mode %d ; portée LLM tenue de %.3f à %.3f s (-1 = sans) ; %llu rafales (%llu après le démarrage du fil de jeu, de %.3f à %.3f s), %llu allocations sur le fil principal ; traceur LLM inactif vu à %.3f s ; minuterie arrêtée à %.3f s (-1 = encore active)"),
		GEtat.Mode, GEtat.PorteeOuverte, GEtat.PorteeFermee, GEtat.Rafales, GEtat.RafalesNotif, GEtat.NotifDebut, GEtat.NotifFin, GEtat.Allocations, GEtat.FinLLM, GEtat.FinMinuterie);
}
}
#endif
