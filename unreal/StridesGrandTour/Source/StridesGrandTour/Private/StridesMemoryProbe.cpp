#include "StridesMemoryProbe.h"

// Étiquettes LLM du jeu : définies dans toutes les configurations (macros vides sans LLM).
LLM_DEFINE_TAG(Strides_Terrain);
LLM_DEFINE_TAG(Strides_Collision);
LLM_DEFINE_TAG(Strides_Monde);
LLM_DEFINE_TAG(Strides_Cheval);

#if STRIDES_MEMORY_PROBE
#include "Containers/Ticker.h"
#include "Dom/JsonObject.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMemory.h"
#include "HAL/PlatformTime.h"
#include "HAL/MemoryMisc.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/DateTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "RenderTimer.h"
#include "DynamicRHI.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/UObjectGlobals.h"
#include "UnrealClient.h"
#if PLATFORM_MAC || PLATFORM_IOS
#include <mach/mach.h>
#endif
#if PLATFORM_IOS
#include <os/proc.h>
#endif

namespace StridesMemoryProbe
{
namespace
{
	constexpr double Mo = 1024.0 * 1024.0;

	struct FProbe
	{
		bool bActive = false;
		FString Path;
		TUniquePtr<FArchive> Out;
		double Start = 0;
		double Interval = 1.0;
		TArray<FString> EngineTags;       // étiquettes LLM du moteur lues dans memoire.json
		TArray<FString> AllocKeys;        // clés de GMalloc->GetAllocatorStats, figées au premier échantillon
		FTSTicker::FDelegateHandle Ticker;
		FDelegateHandle GcHandle, MapHandle, EngineHandle, ResizeHandle;
		int64 GcCount = 0;
		// Images de l'intervalle en cours.
		double Accum = 0, FrameSum = 0, FrameMax = 0;
		int32 Frames = 0;
		bool bTerrainDiagParsed = false;
		EStridesTerrainCollisionDiag TerrainDiag = EStridesTerrainCollisionDiag::Normal;
		TOptional<EStridesTerrainCollisionDiag> TerrainDiagForTest;
	};

	FProbe& P()
	{
		static FProbe Probe;
		return Probe;
	}

	void LoadSettings(FProbe& Pr)
	{
		Pr.Interval = 1.0;
		Pr.EngineTags = {TEXT("Total"), TEXT("TrackedTotal"), TEXT("Untracked"), TEXT("FMalloc"), TEXT("FMallocUnused")};
		FString Text;
		if (!FFileHelper::LoadFileToString(Text, *(FPaths::ProjectContentDir() / TEXT("Data/mesure/memoire.json")))) return;
		TSharedPtr<FJsonObject> J;
		if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), J) || !J.IsValid()) return;
		const TSharedPtr<FJsonObject>* Sonde = nullptr;
		if (!J->TryGetObjectField(TEXT("sonde"), Sonde)) return;
		double I = 0;
		if ((*Sonde)->TryGetNumberField(TEXT("intervalle_s"), I) && I >= 0.1) Pr.Interval = I;
		const TArray<TSharedPtr<FJsonValue>>* Tags = nullptr;
		if ((*Sonde)->TryGetArrayField(TEXT("llm_etiquettes_moteur"), Tags))
		{
			Pr.EngineTags.Reset();
			for (const TSharedPtr<FJsonValue>& V : *Tags) Pr.EngineTags.Add(V->AsString());
		}
	}

	struct FProcessMem
	{
		double Footprint = -1, Resident = -1, IosAvailable = -1;
	};

	FProcessMem ReadProcess()
	{
		FProcessMem M;
#if PLATFORM_MAC || PLATFORM_IOS
		task_vm_info_data_t Info;
		mach_msg_type_number_t Count = TASK_VM_INFO_COUNT;
		if (task_info(mach_task_self(), TASK_VM_INFO, (task_info_t)&Info, &Count) == KERN_SUCCESS)
		{
			M.Footprint = double(Info.phys_footprint) / Mo;
			M.Resident = double(Info.resident_size) / Mo;
		}
#endif
#if PLATFORM_IOS
		if (__builtin_available(iOS 13.0, *)) M.IosAvailable = double(os_proc_available_memory()) / Mo;
#endif
		return M;
	}

	TArray<FName> StridesTagNames()
	{
#if ENABLE_LOW_LEVEL_MEM_TRACKER
		return {LLM_TAG_NAME(Strides_Terrain), LLM_TAG_NAME(Strides_Collision), LLM_TAG_NAME(Strides_Monde), LLM_TAG_NAME(Strides_Cheval)};
#else
		return {};
#endif
	}

	const TCHAR* const StridesTagColumns[] = {TEXT("llm_strides_terrain_mb"), TEXT("llm_strides_collision_mb"), TEXT("llm_strides_monde_mb"), TEXT("llm_strides_cheval_mb")};

	bool LlmActive()
	{
#if ENABLE_LOW_LEVEL_MEM_TRACKER
		return FLowLevelMemTracker::IsEnabled();
#else
		return false;
#endif
	}

	double LlmAmount(FName Tag)
	{
#if ENABLE_LOW_LEVEL_MEM_TRACKER
		if (LlmActive()) return double(FLowLevelMemTracker::Get().GetTagAmountForTracker(ELLMTracker::Default, Tag, ELLMTagSet::None)) / Mo;
#endif
		return -1;
	}

	FString CsvField(const FString& S)
	{
		FString Clean = S.Replace(TEXT(","), TEXT(";")).Replace(TEXT("\n"), TEXT(" "));
		return Clean;
	}

	void WriteLine(FProbe& Pr, const FString& Line)
	{
		if (!Pr.Out) return;
		const FTCHARToUTF8 U(*(Line + TEXT("\n")));
		Pr.Out->Serialize((void*)U.Get(), U.Length());
		Pr.Out->Flush();
	}

	void WriteHeader(FProbe& Pr)
	{
		FGenericMemoryStats Stats;
		if (GMalloc) GMalloc->GetAllocatorStats(Stats);
		Pr.AllocKeys.Reset();
		for (const auto& KV : Stats) Pr.AllocKeys.Add(FString(KV.Key));
		Pr.AllocKeys.Sort();
		FString H = TEXT("t_s,phase,index,terrain_collision,llm_active,frames,frame_ms_mean,frame_ms_max,game_ms,render_ms,gpu_ms,gc_count,"
			"phys_footprint_mb,resident_mb,ios_available_mb,used_physical_mb,peak_used_physical_mb,used_virtual_mb,available_physical_mb");
		for (const TCHAR* C : StridesTagColumns) H += FString(TEXT(",")) + C;
		for (const FString& T : Pr.EngineTags) H += TEXT(",llm_") + T.ToLower() + TEXT("_mb");
		for (const FString& K : Pr.AllocKeys) H += TEXT(",alloc_") + CsvField(K).Replace(TEXT(" "), TEXT("_")) + TEXT("_mb");
		// Ligne de commentaire : allocateur et réglages, pour l'analyse (scripts/unreal/memoire/analyse.py).
		WriteLine(Pr, FString::Printf(TEXT("# strides-memoire v1, allocateur %s, intervalle %.2f s, configuration %s, plateforme %s"),
			GMalloc ? GMalloc->GetDescriptiveName() : TEXT("?"), Pr.Interval, LexToString(FApp::GetBuildConfiguration()), ANSI_TO_TCHAR(FPlatformProperties::IniPlatformName())));
		WriteLine(Pr, H);
	}

	void Sample(FProbe& Pr, const TCHAR* Phase, int32 Index, bool bRefreshLlm)
	{
		if (!Pr.bActive || !Pr.Out) return;
#if ENABLE_LOW_LEVEL_MEM_TRACKER
		// Pendant une construction synchrone (aucune image), les montants LLM ne seraient pas à jour.
		if (bRefreshLlm && LlmActive() && IsInGameThread()) FLowLevelMemTracker::Get().UpdateStatsPerFrame();
#endif
		const FProcessMem M = ReadProcess();
		const FPlatformMemoryStats S = FPlatformMemory::GetStats();
		const double Mean = Pr.Frames ? Pr.FrameSum / Pr.Frames * 1000.0 : -1;
		FString L = FString::Printf(TEXT("%.3f,%s,%d,%s,%d,%d,%.2f,%.2f,%.2f,%.2f,%.2f,%lld,%.1f,%.1f,%.1f,%.1f,%.1f,%.1f,%.1f"),
			FPlatformTime::Seconds() - Pr.Start, *CsvField(Phase), Index, TerrainCollisionDiagName(TerrainCollisionDiag()), LlmActive() ? 1 : 0,
			Pr.Frames, Mean, Pr.Frames ? Pr.FrameMax * 1000.0 : -1.0,
			FPlatformTime::ToMilliseconds(GGameThreadTime), FPlatformTime::ToMilliseconds(GRenderThreadTime),
			GDynamicRHI ? FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()) : -1.0, Pr.GcCount,
			M.Footprint, M.Resident, M.IosAvailable, S.UsedPhysical / Mo, S.PeakUsedPhysical / Mo, S.UsedVirtual / Mo, S.AvailablePhysical / Mo);
		for (const FName& T : StridesTagNames()) L += FString::Printf(TEXT(",%.2f"), LlmAmount(T));
		if (StridesTagNames().Num() == 0) for (int32 I = 0; I < UE_ARRAY_COUNT(StridesTagColumns); I++) L += TEXT(",-1");
		for (const FString& T : Pr.EngineTags) L += FString::Printf(TEXT(",%.2f"), LlmAmount(FName(*T)));
		FGenericMemoryStats Stats;
		if (GMalloc) GMalloc->GetAllocatorStats(Stats);
		for (const FString& K : Pr.AllocKeys)
		{
			const SIZE_T* V = Stats.Find(FStringView(K));
			L += V ? FString::Printf(TEXT(",%.2f"), double(*V) / Mo) : FString(TEXT(",-1"));
		}
		WriteLine(Pr, L);
	}

	bool Tick(float Dt)
	{
		FProbe& Pr = P();
		Pr.Frames++;
		Pr.FrameSum += Dt;
		Pr.FrameMax = FMath::Max<double>(Pr.FrameMax, Dt);
		Pr.Accum += Dt;
		if (Pr.Accum >= Pr.Interval)
		{
			Sample(Pr, TEXT("echantillon"), -1, false);
			Pr.Accum = 0;
			Pr.Frames = 0;
			Pr.FrameSum = Pr.FrameMax = 0;
		}
		return true;
	}

	bool Open(FProbe& Pr, const FString& Dir)
	{
		IFileManager::Get().MakeDirectory(*Dir, true);
		Pr.Path = Dir / FString::Printf(TEXT("memoire-%s.csv"), *FDateTime::Now().ToString(TEXT("%Y%m%d-%H%M%S")));
		Pr.Out.Reset(IFileManager::Get().CreateFileWriter(*Pr.Path, FILEWRITE_AllowRead));
		if (!Pr.Out)
		{
			UE_LOG(LogTemp, Warning, TEXT("Strides sonde mémoire : impossible d'écrire %s"), *Pr.Path);
			return false;
		}
		Pr.Start = FPlatformTime::Seconds();
		Pr.bActive = true;
		LoadSettings(Pr);
		WriteHeader(Pr);
		Pr.Ticker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateStatic(&Tick), 0.0f);
		Pr.GcHandle = FCoreUObjectDelegates::GetPostGarbageCollect().AddLambda([] { P().GcCount++; });
		UE_LOG(LogTemp, Display, TEXT("Strides sonde mémoire : %s (LLM %s, relief %s)"), *Pr.Path, LlmActive() ? TEXT("actif") : TEXT("inactif"), TerrainCollisionDiagName(TerrainCollisionDiag()));
		return true;
	}
}

EStridesTerrainCollisionDiag ParseTerrainCollisionDiag(const TCHAR* CommandLine)
{
	FString M;
	if (!CommandLine || !FParse::Value(CommandLine, TEXT("StridesTerrainCollision="), M)) return EStridesTerrainCollisionDiag::Normal;
	M = M.ToLower();
	if (M == TEXT("off")) return EStridesTerrainCollisionDiag::Off;
	if (M == TEXT("pertile")) return EStridesTerrainCollisionDiag::PerTile;
	// « deferred » (nom du lot M1) : c'est désormais le comportement du jeu.
	return EStridesTerrainCollisionDiag::Normal;
}

const TCHAR* TerrainCollisionDiagName(EStridesTerrainCollisionDiag Mode)
{
	switch (Mode)
	{
	case EStridesTerrainCollisionDiag::Off: return TEXT("off");
	case EStridesTerrainCollisionDiag::PerTile: return TEXT("pertile");
	default: return TEXT("normal");
	}
}

EStridesTerrainCollisionDiag TerrainCollisionDiag()
{
	FProbe& Pr = P();
	if (Pr.TerrainDiagForTest.IsSet()) return Pr.TerrainDiagForTest.GetValue();
	if (!Pr.bTerrainDiagParsed)
	{
		Pr.TerrainDiag = ParseTerrainCollisionDiag(FCommandLine::Get());
		Pr.bTerrainDiagParsed = true;
	}
	return Pr.TerrainDiag;
}

void SetTerrainCollisionDiagForTest(TOptional<EStridesTerrainCollisionDiag> Mode) { P().TerrainDiagForTest = Mode; }

bool ShouldStart(const TCHAR* CommandLine)
{
	// Semaine 2, lot S1 (consigne du directeur technique) : la sonde est INERTE par défaut, même en Development ; elle ne
	// démarre que sur le drapeau explicite -StridesMemProbe (ou -StridesMemProbe=1). -StridesMemProbe=0 la coupe ;
	// -StridesMemProbeDir= seul ne la démarre pas.
	if (!CommandLine) return false;
	bool bOn = FParse::Param(CommandLine, TEXT("StridesMemProbe"));
	int32 V = 0;
	if (FParse::Value(CommandLine, TEXT("StridesMemProbe="), V)) bOn = V != 0;
	return bOn;
}

void Startup()
{
	if (GIsEditor || IsRunningCommandlet()) return;
	if (!ShouldStart(FCommandLine::Get())) return;
	FString Dir;
	if (!FParse::Value(FCommandLine::Get(), TEXT("StridesMemProbeDir="), Dir)) Dir = FPaths::ProjectSavedDir() / TEXT("Mesure");
	FProbe& Pr = P();
	if (!Open(Pr, Dir)) return;
	Sample(Pr, TEXT("demarrage"), -1, false);
	Pr.EngineHandle = FCoreDelegates::GetOnPostEngineInit().AddLambda([] { Mark(TEXT("moteur_pret")); });
	Pr.MapHandle = FCoreUObjectDelegates::PostLoadMapWithWorld.AddLambda([](UWorld*) { Mark(TEXT("carte_chargee")); });
	// Lot M4 (mesure) : chaque redimensionnement de la fenêtre de jeu (P1 « ~1,9 i/s après 1920 × 1050 ») est repéré dans
	// le CSV (phase « viewport », index = largeur × 10 000 + hauteur) et dans le journal, pour lire les temps d'image avant
	// et après.
	Pr.ResizeHandle = FViewport::ViewportResizedEvent.AddLambda([](FViewport* V, uint32)
	{
		if (!V) return;
		const FIntPoint S = V->GetSizeXY();
		UE_LOG(LogTemp, Display, TEXT("Strides mesure fenêtre : viewport %d x %d"), S.X, S.Y);
		Mark(TEXT("viewport"), S.X * 10000 + S.Y);
	});
}

bool StartForTest(const FString& Dir)
{
	FProbe& Pr = P();
	if (Pr.bActive) return true;
	return Open(Pr, Dir);
}

void SampleNowForTest() { Sample(P(), TEXT("echantillon"), -1, true); }

void Shutdown()
{
	FProbe& Pr = P();
	if (!Pr.bActive) return;
	Sample(Pr, TEXT("arret"), -1, false);
	FTSTicker::GetCoreTicker().RemoveTicker(Pr.Ticker);
	FCoreUObjectDelegates::GetPostGarbageCollect().Remove(Pr.GcHandle);
	FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(Pr.MapHandle);
	FCoreDelegates::GetOnPostEngineInit().Remove(Pr.EngineHandle);
	FViewport::ViewportResizedEvent.Remove(Pr.ResizeHandle);
	Pr.Out.Reset();
	Pr.bActive = false;
}

void Mark(const TCHAR* Phase, int32 Index) { Sample(P(), Phase, Index, true); }
bool IsActive() { return P().bActive; }
FString CsvPath() { return P().Path; }

double IntervalSeconds()
{
	FProbe Tmp;
	LoadSettings(Tmp);
	return Tmp.Interval;
}

TArray<FString> EngineLlmTags()
{
	FProbe Tmp;
	LoadSettings(Tmp);
	return Tmp.EngineTags;
}
}
#endif  // STRIDES_MEMORY_PROBE
