// Lot M1 (instrumentation mémoire, unreal/docs/livraison/memoire-semaine1.md) : vérifications dans le moteur.
//  - Strides.Mesure.MemoryProbe : la sonde lit Content/Data/mesure/memoire.json, écrit l'en-tête attendu, une ligne par
//    repère et par échantillon, avec phys_footprint (task_vm_info) et les statistiques de l'allocateur renseignés.
//  - Strides.Mesure.TerrainCollisionDiag : sans option, le mode du relief est Normal (cuisson unique, correction finale 1) ; les
//    interrupteurs de DIAGNOSTIC font ce qu'ils disent sur un vrai UProceduralMeshComponent dans un monde : Normal et
//    PerTile (ancienne cuisson tuile par tuile) donnent la même collision (traces verticales qui touchent chaque tuile, aucune sur la section lointaine),
//    Off n'en donne aucune.
// Ce ne sont pas des mesures : les mesures sont faites dans le paquet Development (rapport du lot M1).
#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"
#include "StridesDisplayDiag.h"
#include "StridesLancementDiag.h"
#include "StridesMemoryProbe.h"
#include "StridesScenery.h"
#include "StridesParisVenue.h"
#include "StridesFence.h"
#include "StridesDataSubsystem.h"
#include "StridesCore/Paris.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/UObjectIterator.h"

#if WITH_DEV_AUTOMATION_TESTS && STRIDES_MEMORY_PROBE

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStridesMesureProbeTest, "Strides.Mesure.MemoryProbe", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FStridesMesureProbeTest::RunTest(const FString&)
{
	TestEqual(TEXT("intervalle lu dans memoire.json"), StridesMemoryProbe::IntervalSeconds(), 1.0);
	const TArray<FString> Tags = StridesMemoryProbe::EngineLlmTags();
	TestTrue(TEXT("étiquettes LLM du moteur lues (ChaosTrimesh, LoadMapMisc)"), Tags.Contains(TEXT("ChaosTrimesh")) && Tags.Contains(TEXT("LoadMapMisc")));
	TestFalse(TEXT("sonde inactive dans l'éditeur sans test"), StridesMemoryProbe::IsActive());
	// Semaine 2, lot S1 : sonde inerte par défaut, démarrée seulement par le drapeau -StridesMemProbe.
	TestFalse(TEXT("sans drapeau : pas de sonde"), StridesMemoryProbe::ShouldStart(TEXT("-windowed -ResX=1280")));
	TestFalse(TEXT("dossier seul : pas de sonde"), StridesMemoryProbe::ShouldStart(TEXT("-StridesMemProbeDir=/tmp/x")));
	TestFalse(TEXT("=0 : pas de sonde"), StridesMemoryProbe::ShouldStart(TEXT("-StridesMemProbe=0 -StridesMemProbeDir=/tmp/x")));
	TestFalse(TEXT("ligne vide : pas de sonde"), StridesMemoryProbe::ShouldStart(TEXT("")));
	TestTrue(TEXT("drapeau : sonde"), StridesMemoryProbe::ShouldStart(TEXT("-windowed -StridesMemProbe")));
	TestTrue(TEXT("=1 : sonde"), StridesMemoryProbe::ShouldStart(TEXT("-StridesMemProbeDir=/tmp/x -StridesMemProbe=1")));
	const FString Dir = FPaths::AutomationTransientDir() / TEXT("StridesMesure");
	if (!TestTrue(TEXT("sonde démarrée pour le test"), StridesMemoryProbe::StartForTest(Dir))) return false;
	const FString Path = StridesMemoryProbe::CsvPath();
	StridesMemoryProbe::Mark(TEXT("test_repere"), 7);
	StridesMemoryProbe::SampleNowForTest();
	StridesMemoryProbe::Shutdown();
	TArray<FString> Lines;
	if (!TestTrue(TEXT("CSV relu"), FFileHelper::LoadFileToStringArray(Lines, *Path))) return false;
	if (!TestTrue(TEXT("commentaire, en-tête et au moins 3 lignes"), Lines.Num() >= 5)) return false;
	TestTrue(TEXT("commentaire de version"), Lines[0].StartsWith(TEXT("# strides-memoire v1")));
	TArray<FString> Cols;
	Lines[1].ParseIntoArray(Cols, TEXT(","));
	for (const TCHAR* C : {TEXT("t_s"), TEXT("phase"), TEXT("phys_footprint_mb"), TEXT("gc_count"), TEXT("frame_ms_mean"), TEXT("llm_strides_terrain_mb"), TEXT("llm_strides_collision_mb"), TEXT("llm_chaostrimesh_mb"), TEXT("terrain_collision")})
		TestTrue(FString::Printf(TEXT("colonne %s"), C), Cols.Contains(C));
	bool bAlloc = false;
	for (const FString& C : Cols) bAlloc |= C.StartsWith(TEXT("alloc_"));
	TestTrue(TEXT("au moins une colonne de l'allocateur"), bAlloc);
	TArray<FString> Row;
	Lines[2].ParseIntoArray(Row, TEXT(","), false);
	TestEqual(TEXT("autant de champs que de colonnes"), Row.Num(), Cols.Num());
	TestEqual(TEXT("repère de phase écrit"), Row[Cols.IndexOfByKey(TEXT("phase"))], FString(TEXT("test_repere")));
	TestEqual(TEXT("indice du repère"), Row[Cols.IndexOfByKey(TEXT("index"))], FString(TEXT("7")));
	TestEqual(TEXT("mode du relief : normal"), Row[Cols.IndexOfByKey(TEXT("terrain_collision"))], FString(TEXT("normal")));
#if PLATFORM_MAC || PLATFORM_IOS
	TestTrue(TEXT("phys_footprint renseigné (> 100 Mo dans l'éditeur)"), FCString::Atod(*Row[Cols.IndexOfByKey(TEXT("phys_footprint_mb"))]) > 100.0);
#endif
	TestTrue(TEXT("dernière ligne : arrêt"), Lines.Last().Contains(TEXT(",arret,")));
	IFileManager::Get().Delete(*Path);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStridesMesureTerrainDiagTest, "Strides.Mesure.TerrainCollisionDiag", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FStridesMesureTerrainDiagTest::RunTest(const FString&)
{
	using M = EStridesTerrainCollisionDiag;
	TestTrue(TEXT("sans option : Normal"), StridesMemoryProbe::ParseTerrainCollisionDiag(TEXT("-unattended -nullrhi")) == M::Normal);
	TestTrue(TEXT("off"), StridesMemoryProbe::ParseTerrainCollisionDiag(TEXT("-StridesTerrainCollision=off")) == M::Off);
	TestTrue(TEXT("pertile"), StridesMemoryProbe::ParseTerrainCollisionDiag(TEXT("-StridesTerrainCollision=PerTile")) == M::PerTile);
	TestTrue(TEXT("deferred (nom du lot M1) : comportement du jeu"), StridesMemoryProbe::ParseTerrainCollisionDiag(TEXT("-StridesTerrainCollision=deferred")) == M::Normal);
	TestTrue(TEXT("valeur inconnue : Normal"), StridesMemoryProbe::ParseTerrainCollisionDiag(TEXT("-StridesTerrainCollision=autre")) == M::Normal);
	TestTrue(TEXT("ligne de commande de la matrice : Normal"), StridesMemoryProbe::TerrainCollisionDiag() == M::Normal);

	UGameInstance* GI = NewObject<UGameInstance>(GEngine);
	GI->AddToRoot();
	GI->InitializeStandalone(TEXT("StridesMesureTerrain"));
	UWorld* World = GI->GetWorld();
	auto Build = [&](M Mode, int32& OutHits, int32& OutFarHits, int32& OutSectionsWithCollision)
	{
		AActor* A = World->SpawnActor<AActor>();
		UProceduralMeshComponent* C = NewObject<UProceduralMeshComponent>(A);
		C->bUseAsyncCooking = false;  // comme le relief du jeu
		A->SetRootComponent(C);
		C->RegisterComponent();
		TArray<int32> Deferred;
		// 2 × 2 tuiles de 10 m à collision (comme les tuiles du carré du monde), puis une section lointaine sans.
		const double Tile = 1000.0;
		int32 Section = 0;
		for (int32 Ty = 0; Ty < 3; Ty++)
			for (int32 Tx = 0; Tx < 2; Tx++)
			{
				if (Ty == 2 && Tx == 1) continue;
				const bool bFar = Ty == 2;
				const FVector O(Tx * Tile, Ty * Tile, 0);
				TArray<FVector> V = {O, O + FVector(Tile, 0, 0), O + FVector(0, Tile, 0), O + FVector(Tile, Tile, 0)};
				TArray<int32> T = {0, 2, 1, 1, 2, 3};
				TArray<FVector> N = {FVector::UpVector, FVector::UpVector, FVector::UpVector, FVector::UpVector};
				TArray<FVector2D> UV = {FVector2D(0, 0), FVector2D(1, 0), FVector2D(0, 1), FVector2D(1, 1)};
				TArray<FProcMeshTangent> Tan = {FProcMeshTangent(1, 0, 0), FProcMeshTangent(1, 0, 0), FProcMeshTangent(1, 0, 0), FProcMeshTangent(1, 0, 0)};
				AStridesScenery::AddTerrainSection(C, Section++, V, T, N, UV, UV, Tan, !bFar, Mode, Deferred);
			}
		AStridesScenery::FinishTerrainCollision(C, Mode, Deferred);
		C->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		OutSectionsWithCollision = 0;
		for (int32 S = 0; S < C->GetNumSections(); S++) OutSectionsWithCollision += C->GetProcMeshSection(S)->bEnableCollision ? 1 : 0;
		OutHits = OutFarHits = 0;
		FCollisionQueryParams Q;
		Q.bTraceComplex = true;
		for (int32 Ty = 0; Ty < 3; Ty++)
			for (int32 Tx = 0; Tx < 2; Tx++)
			{
				if (Ty == 2 && Tx == 1) continue;
				const FVector P(Tx * Tile + Tile * 0.5, Ty * Tile + Tile * 0.5, 0);
				FHitResult H;
				const bool bHit = World->LineTraceSingleByChannel(H, P + FVector(0, 0, 500), P - FVector(0, 0, 500), ECC_WorldStatic, Q) && H.GetComponent() == C;
				(Ty == 2 ? OutFarHits : OutHits) += bHit ? 1 : 0;
			}
		A->Destroy();
	};
	int32 Hits = 0, Far = 0, Sec = 0;
	Build(M::Normal, Hits, Far, Sec);
	TestEqual(TEXT("Normal : 4 tuiles touchées"), Hits, 4);
	TestEqual(TEXT("Normal : section lointaine sans collision"), Far, 0);
	TestEqual(TEXT("Normal : 4 sections à collision"), Sec, 4);
	Build(M::PerTile, Hits, Far, Sec);
	TestEqual(TEXT("PerTile (ancien) : 4 tuiles touchées (même collision que Normal)"), Hits, 4);
	TestEqual(TEXT("PerTile (ancien) : section lointaine sans collision"), Far, 0);
	TestEqual(TEXT("PerTile (ancien) : 4 sections à collision"), Sec, 4);
	Build(M::Off, Hits, Far, Sec);
	TestEqual(TEXT("Off : aucune tuile touchée"), Hits, 0);
	TestEqual(TEXT("Off : aucune section à collision"), Sec, 0);
	GI->Shutdown();
	if (World)
	{
		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);
	}
	GI->RemoveFromRoot();
	return true;
}

// Semaine 2, lot S5 (pilote de streaming de Paris, unreal/docs/livraison/streaming-paris.md) : inventaire et preuve de
// libération de ce que le jeu construit pour Paris. Ce n'est pas un chargement : l'arène et ses 18 obstacles sont des
// boîtes du cube du moteur (aucune ressource propre à Paris) construites à chaque partie. Le test compte les objets créés
// (composants, matériaux dynamiques, lumières, obstacles), mesure le temps de construction et la mémoire des objets
// (GetResourceSizeBytes, exclusif), puis détruit le tout, passe le ramasse-miettes et vérifie que plus aucun de ces objets
// n'existe ; trois cycles, pour voir qu'une reconstruction ne retient rien. Mémoire du processus (-nullrhi : sans GPU)
// relevée à titre indicatif ; la mesure qui fait foi est faite dans le paquet (repères paris_* de la sonde).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStridesMesureParisTest, "Strides.Mesure.ParisInventaire", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FStridesMesureParisTest::RunTest(const FString&)
{
	UGameInstance* GI = NewObject<UGameInstance>(GEngine);
	GI->AddToRoot();
	GI->InitializeStandalone(TEXT("StridesMesureParis"));
	UWorld* World = GI->GetWorld();
	const UStridesDataSubsystem* Data = GI->GetSubsystem<UStridesDataSubsystem>();
	const strides::ParisGpData* PD = Data ? Data->Paris() : nullptr;
	TestNotNull(TEXT("données de Paris (paris_gp.json)"), PD);
	auto Footprint = [] { return double(FPlatformMemory::GetStats().UsedPhysical) / (1024.0 * 1024.0); };
	auto Count = [](UClass* C) { int32 N = 0; for (FThreadSafeObjectIterator It(C); It; ++It) if (!It->HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject)) N++; return N; };
	double Base = 0;
	for (int32 Cycle = 0; PD && Cycle < 3; Cycle++)
	{
		CollectGarbage(GARBAGE_COLLECTION_KEEPFLAGS, true);
		const int32 Smc0 = Count(UStaticMeshComponent::StaticClass()), Mid0 = Count(UMaterialInstanceDynamic::StaticClass());
		const int32 Light0 = Count(UPointLightComponent::StaticClass()), Fence0 = Count(AStridesFence::StaticClass());
		const double Before = Footprint();
		if (Cycle == 0) Base = Before;
		const double T0 = FPlatformTime::Seconds();
		AStridesParisVenue* PV = World->SpawnActor<AStridesParisVenue>();
		PV->Build(*Data);
		const double TVenue = FPlatformTime::Seconds();
		TArray<AStridesFence*> Fences;
		auto Add = [&](const strides::ParisFenceData& F, double W)
		{
			AStridesFence* Fe = World->SpawnActor<AStridesFence>();
			Fe->Setup(UTF8_TO_TCHAR(F.label.c_str()), UTF8_TO_TCHAR(F.kind.c_str()), F.h, F.spread, F.x, F.z, F.rot, F.num, W);
			Fences.Add(Fe);
		};
		for (const strides::ParisFenceData& F : PD->sprint.fences) Add(F, 3.8);
		for (const strides::ParisFenceData& F : PD->gp.fences) Add(F, 3.8);
		for (const strides::ParisFenceData& F : PD->warm) Add(F, 3.4);
		const double T1 = FPlatformTime::Seconds();
		const double After = Footprint();
		// Objets créés pour Paris et leur taille (exclusive : le cube et le matériau du moteur, partagés, ne sont pas comptés).
		TArray<TWeakObjectPtr<UObject>> Made;
		int64 Bytes = 0;
		auto Collect = [&](AActor* A)
		{
			Made.Add(A);
			Bytes += A->GetResourceSizeBytes(EResourceSizeMode::Exclusive);
			ForEachObjectWithOuter(A, [&](UObject* O) { Made.Add(O); Bytes += O->GetResourceSizeBytes(EResourceSizeMode::Exclusive); }, true);
		};
		Collect(PV);
		for (AStridesFence* Fe : Fences) Collect(Fe);
		const int32 Smc = Count(UStaticMeshComponent::StaticClass()) - Smc0, Mid = Count(UMaterialInstanceDynamic::StaticClass()) - Mid0;
		const int32 Lights = Count(UPointLightComponent::StaticClass()) - Light0, NFences = Count(AStridesFence::StaticClass()) - Fence0;
		AddInfo(FString::Printf(TEXT("Paris cycle %d : arène %d blocs en %.1f ms, 18 obstacles en %.1f ms ; %d composants de maillage, %d matériaux dynamiques, %d lumières, %d obstacles, %d objets, %.2f Mo d'objets (exclusif) ; mémoire du processus %+.1f Mo"),
			Cycle + 1, PV->PartCount(), (TVenue - T0) * 1000.0, (T1 - TVenue) * 1000.0, Smc, Mid, Lights, NFences, Made.Num(), double(Bytes) / (1024.0 * 1024.0), After - Before));
		TestEqual(TEXT("arène : 76 blocs (paris.js aux cotes de sites.js)"), PV->PartCount(), 76);
		TestEqual(TEXT("arène : 8 projecteurs"), Lights, 8);
		TestEqual(TEXT("18 obstacles (Sprint 7, Grand Prix 9, paddock 2)"), NFences, 18);
		TestTrue(TEXT("au moins un matériau dynamique par bloc"), Mid >= 76);
		// Libération : destruction, ramasse-miettes, plus aucun objet de Paris.
		PV->Destroy();
		for (AStridesFence* Fe : Fences) Fe->Destroy();
		Fences.Reset();
		CollectGarbage(GARBAGE_COLLECTION_KEEPFLAGS, true);
		int32 Alive = 0;
		for (const TWeakObjectPtr<UObject>& W : Made) Alive += W.IsValid() ? 1 : 0;
		TestEqual(FString::Printf(TEXT("cycle %d : aucun objet de Paris après destruction et ramasse-miettes"), Cycle + 1), Alive, 0);
		TestEqual(TEXT("composants de maillage revenus au compte de départ"), Count(UStaticMeshComponent::StaticClass()), Smc0);
		TestEqual(TEXT("matériaux dynamiques revenus au compte de départ"), Count(UMaterialInstanceDynamic::StaticClass()), Mid0);
		const double Released = Footprint();
		AddInfo(FString::Printf(TEXT("Paris cycle %d : après destruction %+.1f Mo par rapport à avant la construction, %+.1f Mo depuis le premier cycle"), Cycle + 1, Released - Before, Released - Base));
	}
	GI->Shutdown();
	if (World)
	{
		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);
	}
	GI->RemoveFromRoot();
	return true;
}

#endif

#if WITH_DEV_AUTOMATION_TESTS && STRIDES_DISPLAY_DIAG
// Semaine 2, lot S2 : le diagnostic de présentation Metal (et sa simulation de changement d'écran) est inerte sans le
// drapeau -StridesDisplayDiag, et ne démarre jamais dans l'éditeur.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStridesMesureDisplayDiagTest, "Strides.Mesure.DisplayDiag", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FStridesMesureDisplayDiagTest::RunTest(const FString&)
{
	TestFalse(TEXT("inactif dans l'éditeur"), StridesDisplayDiag::IsActive());
	TestFalse(TEXT("sans drapeau : rien"), StridesDisplayDiag::ShouldStart(TEXT("-windowed -StridesMemProbe")));
	TestFalse(TEXT("simulation seule : rien"), StridesDisplayDiag::ShouldStart(TEXT("-StridesSimEcran=60")));
	TestFalse(TEXT("=0 : rien"), StridesDisplayDiag::ShouldStart(TEXT("-StridesDisplayDiag=0 -StridesSimEcran=60")));
	TestFalse(TEXT("ligne vide : rien"), StridesDisplayDiag::ShouldStart(TEXT("")));
	TestTrue(TEXT("drapeau : actif"), StridesDisplayDiag::ShouldStart(TEXT("-StridesDisplayDiag -StridesSimEcran=60")));
	TestTrue(TEXT("=1 : actif"), StridesDisplayDiag::ShouldStart(TEXT("-StridesDisplayDiag=1")));
	return true;
}
#endif

#if WITH_DEV_AUTOMATION_TESTS && STRIDES_LANCEMENT_DIAG
// Semaine 2, lot S4 : l'interrupteur de diagnostic du plantage au lancement (-StridesCourseLLM) est inerte sans son
// drapeau (lecture d'argv brut) et son initialiseur n'existe pas dans l'éditeur (aucun bilan au journal ici).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStridesMesureLancementDiagTest, "Strides.Mesure.LancementDiag", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FStridesMesureLancementDiagTest::RunTest(const FString&)
{
	const char* Rien[] = { "Jeu", "-windowed", "-llm", "-StridesMemProbe" };
	const char* Drapeau[] = { "Jeu", "-StridesCourseLLM" };
	const char* Un[] = { "Jeu", "-StridesCourseLLM=1" };
	const char* Zero[] = { "Jeu", "-StridesCourseLLM=0" };
	const char* DernierGagne[] = { "Jeu", "-StridesCourseLLM", "-StridesCourseLLM=0" };
	const char* Prefixe[] = { "Jeu", "-StridesCourseLLMx", "StridesCourseLLM" };
	const char* Programme[] = { "-StridesCourseLLM" };
	TestFalse(TEXT("sans drapeau : rien"), StridesLancementDiag::ShouldStart(4, Rien));
	TestFalse(TEXT("argv vide : rien"), StridesLancementDiag::ShouldStart(0, nullptr));
	TestTrue(TEXT("drapeau : actif"), StridesLancementDiag::ShouldStart(2, Drapeau));
	TestTrue(TEXT("=1 : actif"), StridesLancementDiag::ShouldStart(2, Un));
	TestFalse(TEXT("=0 : rien"), StridesLancementDiag::ShouldStart(2, Zero));
	TestFalse(TEXT("le dernier gagne"), StridesLancementDiag::ShouldStart(3, DernierGagne));
	TestFalse(TEXT("nom exact seulement"), StridesLancementDiag::ShouldStart(3, Prefixe));
	TestFalse(TEXT("argv[0] (programme) ignoré"), StridesLancementDiag::ShouldStart(1, Programme));
	const char* Deux[] = { "Jeu", "-StridesCourseLLM=2" };
	const char* Trois[] = { "Jeu", "-StridesCourseLLM=3" };
	TestEqual(TEXT("mode sans drapeau"), StridesLancementDiag::Mode(4, Rien), 0);
	TestEqual(TEXT("mode drapeau nu"), StridesLancementDiag::Mode(2, Drapeau), 1);
	TestEqual(TEXT("mode =2 : portée tenue"), StridesLancementDiag::Mode(2, Deux), 2);
	TestEqual(TEXT("mode =3 borné à 2"), StridesLancementDiag::Mode(2, Trois), 2);
	TestTrue(TEXT("=2 : actif"), StridesLancementDiag::ShouldStart(2, Deux));
	return true;
}
#endif
