// Lot M4 (semaine 1, « mesurer avant de corriger ») : reproduction dans le moteur de deux P1, SANS correction.
// Ces tests caractérisent l'état actuel du jeu ; la correction de la semaine 2 devra inverser leurs attentes
// (rapport unreal/docs/livraison/p1-semaine1.md).
//  - Strides.Mesure.SeaMobility : la marée (AStridesWorldClock::Apply) déplace la mer à chaque image. Correction finale 2 :
//    la mer du JEU est construite par AStridesScenery::BuildWater lui-même (Movable) et doit suivre la marée du web dans un
//    monde de jeu commencé. Témoin conservé : une mer Static (l'ancienne construction) que le moteur refuse de déplacer.
//  - Strides.Mesure.VehicleSens : P3008 conduite au clavier (FeedKey, chemin du jeu) ; marche arrière tenue jusqu'à
//    ~50 km/h, choc arrière (impact(-0,25), celui que la collision du monde applique au-delà de 2,5 m/s), puis AUCUNE
//    touche : la voiture repart vers l'avant, rapport R affiché, et accélère seule (frein moteur signé par le rapport ;
//    même comportement que le web, ctest vehicules_sens).
#include "Misc/AutomationTest.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/Engine.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/GameInstance.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "StridesCore/WorldClock.h"
#include "StridesCourse.h"
#include "StridesDataSubsystem.h"
#include "StridesHorse.h"
#include "StridesPlayerController.h"
#include "StridesRider.h"
#include "StridesScenery.h"
#include "StridesUnits.h"
#include "StridesVehicle.h"
#include "StridesWorldClock.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace StridesMesureM4
{
struct FTestWorld
{
	UGameInstance* GI = nullptr;
	UWorld* World = nullptr;
	FTestWorld(const TCHAR* Name)
	{
		GI = NewObject<UGameInstance>(GEngine);
		GI->AddToRoot();
		GI->InitializeStandalone(Name);
		World = GI->GetWorld();
	}
	// Partie commencée (BeginPlay des acteurs), comme dans le paquet : le moteur ne refuse de déplacer un composant
	// Static qu'une fois son acteur commencé (constaté : sans BeginPlay, la mer Static suit la marée).
	bool Begin()
	{
		World->InitializeActorsForPlay(FURL());
		World->GetWorldSettings()->NotifyBeginPlay();
		return World->GetBegunPlay();
	}
	~FTestWorld()
	{
		if (World && World->GetBegunPlay()) World->EndPlay(EEndPlayReason::Quit);
		GI->Shutdown();
		if (World)
		{
			GEngine->DestroyWorldContext(World);
			World->DestroyWorld(false);
		}
		GI->RemoveFromRoot();
	}
};
}  // namespace StridesMesureM4

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStridesMesureSeaMobilityTest, "Strides.Mesure.SeaMobility", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FStridesMesureSeaMobilityTest::RunTest(const FString&)
{
	using namespace StridesMesureM4;
	namespace C = strides::clock;
	FTestWorld W(TEXT("StridesMesureSeaMobility"));
	if (!TestNotNull(TEXT("monde de test"), W.World)) return false;
	AddInfo(FString::Printf(TEXT("monde de type %s"), W.World->IsGameWorld() ? TEXT("jeu") : TEXT("éditeur")));
	TestTrue(TEXT("monde de jeu (comme le paquet)"), W.World->IsGameWorld());
	if (!TestTrue(TEXT("partie commencée (BeginPlay)"), W.Begin())) return false;
	AStridesWorldClock* Clock = W.World->SpawnActor<AStridesWorldClock>();
	Clock->Sun = W.World->SpawnActor<ADirectionalLight>();
	Clock->Sky = W.World->SpawnActor<ASkyLight>();
	Clock->Fog = W.World->SpawnActor<AExponentialHeightFog>();
	UStaticMesh* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
	// Témoin : mer Static sous une racine Static (construction d'avant la correction finale 2).
	const auto MakeStaticSea = [&]() -> UStaticMeshComponent*
	{
		AActor* Holder = W.World->SpawnActor<AActor>();
		USceneComponent* Root = NewObject<USceneComponent>(Holder);
		Root->SetMobility(EComponentMobility::Static);
		Holder->SetRootComponent(Root);
		Root->RegisterComponent();
		UStaticMeshComponent* Sea = NewObject<UStaticMeshComponent>(Holder);
		Sea->SetMobility(EComponentMobility::Static);
		Sea->SetStaticMesh(Plane);
		Sea->SetupAttachment(Root);
		Sea->RegisterComponent();
		Sea->SetRelativeLocation(StridesUnits::WebToUE(0, 0, -2600));
		return Sea;
	};
	// Mer du jeu : construite par le décor lui-même (AStridesScenery::BuildWater, chemin du paquet).
	const UStridesDataSubsystem* Data = W.GI->GetSubsystem<UStridesDataSubsystem>();
	if (!TestNotNull(TEXT("données du web"), Data)) return false;
	AStridesScenery* Scenery = W.World->SpawnActor<AStridesScenery>();
	if (!TestNotNull(TEXT("décor"), Scenery)) return false;
	Scenery->BuildWater(*Data, nullptr);
	if (!TestNotNull(TEXT("mer du décor"), Scenery->SeaMesh.Get())) return false;
	TestTrue(TEXT("mer du décor Movable"), Scenery->SeaMesh->Mobility == EComponentMobility::Movable);
	double Z[2][2] = {};
	for (int32 M = 0; M < 2; ++M)
	{
		UStaticMeshComponent* Sea = M == 0 ? MakeStaticSea() : Scenery->SeaMesh.Get();
		Clock->Sea = Sea;
		const double Z0 = Sea->GetRelativeLocation().Z;
		// Jour 0 : pleine mer vers 4,2 h, basse mer vers 10,4 h (weather.js tideLevel).
		Clock->Apply(4.2 * 3600);
		Z[M][0] = Sea->GetRelativeLocation().Z;
		Clock->Apply(10.4 * 3600);
		Z[M][1] = Sea->GetRelativeLocation().Z;
		AddInfo(FString::Printf(TEXT("mer %s : départ %.1f cm ; marée %.2f m → relue %.1f cm ; marée %.2f m → relue %.1f cm"), M == 0 ? TEXT("témoin Static") : TEXT("du jeu (BuildWater)"), Z0,
			C::tideLevel(4.2), Z[M][0], C::tideLevel(10.4), Z[M][1]));
		if (M == 0)
		{
			// Mécanisme de l'ancien P1 : le moteur refuse de déplacer un composant Static d'un acteur commencé.
			TestTrue(TEXT("témoin Static : le moteur refuse le déplacement"), FMath::IsNearlyEqual(Z[M][0], Z0, 0.01) && FMath::IsNearlyEqual(Z[M][1], Z0, 0.01));
		}
		else
		{
			TestTrue(TEXT("mer du jeu : elle suit la marée du web"), FMath::IsNearlyEqual(Z[M][0], C::tideLevel(4.2) * 100.0, 0.01) && FMath::IsNearlyEqual(Z[M][1], C::tideLevel(10.4) * 100.0, 0.01));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStridesMesureVehicleSensTest, "Strides.Mesure.VehicleSens", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FStridesMesureVehicleSensTest::RunTest(const FString&)
{
	using namespace StridesMesureM4;
	FTestWorld W(TEXT("StridesMesureVehicleSens"));
	if (!TestNotNull(TEXT("monde de test"), W.World)) return false;
	const UStridesDataSubsystem* Data = W.GI->GetSubsystem<UStridesDataSubsystem>();
	if (!TestNotNull(TEXT("véhicules du web"), Data ? Data->Vehicles() : nullptr)) return false;
	int32 Idx = INDEX_NONE;
	// P3008 de l'incident du 28/11 : la plus proche de (100 ; -170).
	for (int32 I = 0; I < Data->Parked.Num(); ++I)
		if (Data->Parked[I].Kind == TEXT("p3008") && (Idx == INDEX_NONE || FVector2D::Distance(FVector2D(Data->Parked[I].X, Data->Parked[I].Z), FVector2D(100, -170)) < FVector2D::Distance(FVector2D(Data->Parked[Idx].X, Data->Parked[Idx].Z), FVector2D(100, -170)))) Idx = I;
	if (!TestTrue(TEXT("P3008 garée dans les données du web"), Idx != INDEX_NONE)) return false;
	// Monde minimal du test Strides.World.Vehicles : épreuve du Pôle (colliders du monde), cheval, cavalier à pied.
	AStridesCourse* Course = W.World->SpawnActor<AStridesCourse>();
	strides::CourseDesign D = Data->PoleCourse();
	D.x += Data->PoleArena.X;
	D.z += Data->PoleArena.Y;
	Course->Build(D, *Data);
	AStridesHorse* Horse = W.World->SpawnActor<AStridesHorse>();
	Horse->Course = Course;
	Horse->PlaceAt(-104, 168, 0, 0);
	AStridesPlayerController* PC = W.World->SpawnActor<AStridesPlayerController>();
	AStridesRider* Rider = W.World->SpawnActor<AStridesRider>(StridesUnits::WebToUE(-74, Data->TerrainHeight(-74, 168) + 1, 168), FRotator::ZeroRotator);
	if (!TestTrue(TEXT("cavalier possédé"), PC && Rider)) return false;
	PC->Possess(Rider);
	const FStridesParked& P = Data->Parked[Idx];
	AStridesVehicle* V = W.World->SpawnActor<AStridesVehicle>();
	if (!TestTrue(TEXT("P3008 posée"), V && V->Init(*Data, P.Kind, P.X, P.Z, P.Heading, FLinearColor::White, Idx))) return false;
	// Route de l'incident du 28/11 (journal de l'étape P : P3008 de (100 ; -170) à (559 ; -170), cap 1,571, vers l'est) :
	// départ en (300 ; -169,8) ; la marche arrière recule vers l'ouest, l'emballement repart vers l'est sur la même route.
	V->PlaceAt(300, P.Z, P.Heading);
	const FVector2D Door = V->DoorWeb();
	Rider->SetActorLocation(StridesUnits::WebToUE(Door.X + 0.5, Data->TerrainHeight(Door.X + 0.5, Door.Y), Door.Y) + FVector(0, 0, 95));
	const double Dt = 1.0 / 30;
	const auto Frame = [&]() { PC->StepCommands(Dt); V->Tick(Dt); };
	PC->FeedKey(TEXT("KeyE"), true, false);
	Frame();
	PC->FeedKey(TEXT("KeyE"), false, false);
	Frame();
	if (!TestTrue(TEXT("E : au volant"), PC->GetPawn() == V && V->IsDriven())) return false;
	const FVector2D Fwd(FMath::Sin(P.Heading), FMath::Cos(P.Heading));
	AddInfo(FString::Printf(TEXT("P3008 garée du web : (%.1f ; %.1f), cap %.3f ; départ (%.1f ; %.1f), pente %.3f"), P.X, P.Z, P.Heading, V->WebPos().X, V->WebPos().Y, V->Sim.slope));
	// S tenue 6 s : arrêt, passage en R, marche arrière jusqu'à ~50 km/h.
	PC->FeedKey(TEXT("KeyS"), true, false);
	for (int32 F = 0; F < 180; ++F) Frame();
	PC->FeedKey(TEXT("KeyS"), false, false);
	const double Rev = V->SpeedMS();
	AddInfo(FString::Printf(TEXT("S tenue 6 s : %.2f m/s, %s"), Rev, *V->DriveText()));
	TestTrue(TEXT("marche arrière (R, vitesse négative)"), Rev < -8.0 && V->DriveText().StartsWith(TEXT("R")));
	// Choc arrière : même effet que la collision du monde au-delà de 2,5 m/s (StridesVehicle.cpp, vehicle.js:368).
	V->Sim.impact(-0.25);
	const double After = V->SpeedMS();
	const FVector2D P0 = V->WebPos();
	double At5 = 0, VMax = After, TMax = 0;
	int32 Chocs = V->BumpCount;
	for (int32 F = 0; F < 600; ++F)
	{
		Frame();
		if (F == 149) At5 = V->SpeedMS();
		// Vitesse maximale vers l'avant, rapport R, avant tout choc (un choc renvoie la voiture : relevé arrêté).
		if (V->BumpCount == Chocs && V->SpeedMS() > VMax && V->DriveText().StartsWith(TEXT("R"))) { VMax = V->SpeedMS(); TMax = (F + 1) * Dt; }
	}
	const double At20 = V->SpeedMS();
	const double Gone = FVector2D::DotProduct(V->WebPos() - P0, Fwd);
	AddInfo(FString::Printf(TEXT("après le choc, aucune touche : %.2f m/s, puis %.2f m/s à 5 s, maximum %.2f m/s (%.0f km/h) en R à %.1f s, %.2f m/s à 20 s, %s, %.0f m vers l'avant, %d choc(s) ensuite"),
		After, At5, VMax, VMax * 3.6, TMax, At20, *V->DriveText(), Gone, V->BumpCount - Chocs));
	// État actuel mesuré : la voiture accélère seule vers l'avant, R affiché (à inverser avec la correction).
	TestTrue(TEXT("rebond vers l'avant après le choc"), After > 2.75);
	TestTrue(TEXT("sans touche, en R, la vitesse vers l'avant CROÎT (état actuel)"), VMax > After + 2.0 && At5 > After);
	return true;
}

#endif  // WITH_DEV_AUTOMATION_TESTS
