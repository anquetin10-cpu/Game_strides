#include "StridesWorldDirector.h"
#include "StridesVehicle.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "StridesAmbientLife.h"
#include "StridesCollectibles.h"
#include "StridesCourse.h"
#include "StridesHorse.h"
#include "StridesParisVenue.h"
#include "StridesCore/CsoEntry.h"
#include "StridesDataSubsystem.h"
#include "StridesProgressionSubsystem.h"
#include "StridesCore/SaveGame.h"
#include "StridesSaveSubsystem.h"
#include "StridesScenery.h"
#include "StridesMemoryProbe.h"
#include "StridesPlayerController.h"
#include "EngineUtils.h"
#include "StridesUnits.h"
#include "Kismet/GameplayStatics.h"

AStridesWorldDirector::AStridesWorldDirector() { PrimaryActorTick.bCanEverTick = true; PrimaryActorTick.TickInterval = .25f; }

AStaticMeshActor* AStridesWorldDirector::SpawnBlock(const FVector& Location, const FVector& Size, const FRotator& Rotation, const FLinearColor& Color)
{
	AStaticMeshActor* A = GetWorld()->SpawnActor<AStaticMeshActor>(Location, Rotation);
	A->SetMobility(EComponentMobility::Movable);
	A->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
	{
		UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(Base, A);
		Material->SetVectorParameterValue(TEXT("Color"), Color);
		A->GetStaticMeshComponent()->SetMaterial(0, Material);
	}
	A->SetActorScale3D(Size / 100.f);
	return A;
}

void AStridesWorldDirector::BuildWorld()
{
	const UStridesDataSubsystem* Data = GetGameInstance()->GetSubsystem<UStridesDataSubsystem>();
	if (!Data) return;
	LLM_SCOPE_BYTAG(Strides_Monde);
	StridesMemoryProbe::Mark(TEXT("monde_debut"));
	// Décor complet exporté du jeu web (relief, routes, mer, architecture, haies, arbres), habillé de matériaux photo.
	Scenery = GetWorld()->SpawnActor<AStridesScenery>();
	Scenery->Build(*Data);
	// Jalon J3 : circulation, passants et spectateurs du web (src/gameplay/npcs.js Ambient), silhouettes provisoires.
	Ambient = GetWorld()->SpawnActor<AStridesAmbientLife>();
	if (Ambient) Ambient->bParkedAsVehicles = Data->Vehicles() != nullptr;
	if (Ambient && !Ambient->Build(*Data)) UE_LOG(LogTemp, Warning, TEXT("Strides vie ambiante : données absentes"));
	// Jalon J3-D : fers d'or du web (collectibles.js).
	Collectibles = GetWorld()->SpawnActor<AStridesCollectibles>();
	if (Collectibles) Collectibles->Build();
	MissionBeacon = SpawnBlock(FVector(0, 0, -5000), FVector(120.f, 120.f, 1800.f), FRotator::ZeroRotator, FLinearColor(1.f, .63f, .05f));
	MissionBeacon->SetActorHiddenInGame(true);
	MissionBeacon->SetActorEnableCollision(false);
	PoleCourse = GetWorld()->SpawnActor<AStridesCourse>();
	// Le tracé est donné dans le repère de la carrière du Pôle (centre de la piste, cso_course_pole.json : arena).
	strides::CourseDesign PoleDesign = Data->PoleCourse();
	PoleDesign.x += Data->PoleArena.X;
	PoleDesign.z += Data->PoleArena.Y;
	PoleCourse->Build(PoleDesign, *Data);
	// Jalon J4 (correction) : arène couverte du Grand Prix de Paris Indoor (région de Paris, 4 km à l'est).
	// Semaine 2, lot S5 (mesure du pilote de streaming de Paris) : repères de la sonde (inertes sans -StridesMemProbe, vides
	// en Shipping) autour de la construction de l'arène.
	if (Data->Paris())
	{
		StridesMemoryProbe::Mark(TEXT("paris_arene_debut"));
		if (AStridesParisVenue* PV = GetWorld()->SpawnActor<AStridesParisVenue>()) PV->Build(*Data);
		StridesMemoryProbe::Mark(TEXT("paris_arene_fin"));
	}
	// Jalon J3b : véhicules conduisibles du web (world.js parkedVehicles, Truck du Val) ; boîtes de collision du Pôle
	// déplacées avec eux.
	if (Data->Vehicles())
	{
		for (int32 I = 0; I < Data->Parked.Num(); ++I)
		{
			const FStridesParked& P = Data->Parked[I];
			AStridesVehicle* V = GetWorld()->SpawnActor<AStridesVehicle>();
			if (V && V->Init(*Data, P.Kind, P.X, P.Z, P.Heading, FLinearColor::FromSRGBColor(FColor::FromHex(P.Color)), I)) Vehicles.Add(V);
			else if (V) V->Destroy();
		}
		const strides::VehicleData* VD = Data->Vehicles();
		AStridesVehicle* T = GetWorld()->SpawnActor<AStridesVehicle>();
		if (T && T->Init(*Data, TEXT("truck"), VD->truckX, VD->truckZ, VD->truckHeading, FLinearColor(.12f, .16f, .3f), -1)) Vehicles.Add(T);
		else if (T) T->Destroy();
		UE_LOG(LogTemp, Display, TEXT("Strides véhicules : %d conduisibles"), Vehicles.Num());
	}
	if (const strides::CsoActivity* A = Data->CsoActivity())
	{
		// Colonne de 1 m × 30 m, sans collision, à côté du poteau (hors du chemin du cheval : 1,5 m à l'est).
		PoleBeacon = SpawnBlock(StridesUnits::WebToUE(A->startX + 1.5, Data->TerrainHeight(A->startX + 1.5, A->startZ) + 15.0, A->startZ), FVector(100.f, 100.f, 3000.f),
			FRotator::ZeroRotator, FLinearColor(.49f, 1.f, .77f));
		PoleBeacon->SetActorEnableCollision(false);
		PoleBeacon->GetStaticMeshComponent()->SetCastShadow(false);
	}
	StridesMemoryProbe::Mark(TEXT("monde_fin"));
}

void AStridesWorldDirector::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	MissionCheckTimer += DeltaSeconds;
	if (MissionCheckTimer < .25f) return;
	const double MissionDt = MissionCheckTimer;  // compte à rebours des missions (temps réel écoulé depuis la dernière vérification)
	MissionCheckTimer = 0.f;
	UStridesProgressionSubsystem* Progress = GetGameInstance()->GetSubsystem<UStridesProgressionSubsystem>();
	APawn* Pawn = UGameplayStatics::GetPlayerPawn(GetWorld(), 0);
	// Monde de test (contrôleur créé sans joueur local) : le pion du contrôleur du jeu.
	if (!Pawn) for (TActorIterator<AStridesPlayerController> It(GetWorld()); It && !Pawn; ++It) Pawn = It->GetPawn();
	if (PoleBeacon)
	{
		// Visible sans mission de carrière ni épreuve, et seulement de loin (à moins de 12 m, l'invite « E · Chrono » prend le relais).
		bool bShow = Pawn && !(Progress && (Progress->HasActiveTarget() || Progress->HasGps())) && !(PoleCourse && PoleCourse->MissionActive());
		if (bShow)
		{
			double X, Y, Z;
			StridesUnits::UEToWeb(Pawn->GetActorLocation(), X, Y, Z);
			double BX, BY, BZ;
			StridesUnits::UEToWeb(PoleBeacon->GetActorLocation(), BX, BY, BZ);
			bShow = FVector2D::Distance(FVector2D(X, Z), FVector2D(BX, BZ)) > 12.0;
		}
		PoleBeacon->SetActorHiddenInGame(!bShow);
	}
	// Jalon J4 : étape « event » de la mission en cours (cross, derby) : épreuve lancée sur l'acteur du parcours, état
	// recopié dans la progression (objectif, GPS, issue, montant) ; épreuve retirée quand l'étape n'en est plus une.
	if (Progress && PoleCourse)
	{
		const FString Ev = Progress->CurrentEventId();
		if (Ev == TEXT("gpparis"))
		{
			// Jalon J4 (correction) : Grand Prix de Paris Indoor (StridesCore/Paris) ; déroulé tenu à chaque image par
			// l'acteur du parcours, état recopié ici dans la progression (objectif, GPS, issue, montant).
			if (!PoleCourse->Paris())
			{
				const UStridesSaveSubsystem* Sv = GetGameInstance()->GetSubsystem<UStridesSaveSubsystem>();
				const UStridesDataSubsystem* D = GetGameInstance()->GetSubsystem<UStridesDataSubsystem>();
				TActorIterator<AStridesHorse> HIt(GetWorld());
				AStridesHorse* Hs = HIt ? *HIt : nullptr;
				const FStridesHorseProfile* Pr = Hs && D ? D->FindHorse(Hs->ProfileId) : nullptr;
				PoleCourse->StartParis(Sv ? Sv->PlayerName : FString(TEXT("Alex")), Pr ? Pr->Name : FString(TEXT("ton cheval")), Hs ? Hs->JumpPower() : 1.35);
			}
			if (const strides::ParisRun* R = PoleCourse->Paris())
			{
				Progress->EventText = UTF8_TO_TCHAR(R->text().c_str());
				double TX = 0, TZ = 0;
				Progress->bEventHasTarget = R->target(TX, TZ);
				Progress->EventTargetPos = FVector2D(TX, TZ);
				Progress->bEventDone = R->finished();
				Progress->bEventFailed = false;
				Progress->EventFailText.Empty();
				Progress->EventPay = R->finished() ? R->pay() : -1;
				FString Res = UTF8_TO_TCHAR(R->resultTitle().c_str());
				if (!R->resultBody().empty()) Res += TEXT(" · ") + FString(UTF8_TO_TCHAR(R->resultBody().c_str()));
				if (R->stars() > 0) Res += FString::Printf(TEXT(" · %d★"), R->stars());
				Progress->EventResultText = Res;
				if (R->finished())
				{
					UE_LOG(LogTemp, Display, TEXT("Strides Grand Prix de Paris : fin « %s » (%d €, %d★, Sprint %d, départ %d, place %d)"), *Res, R->pay(), R->stars(), R->sprintRank(), R->order(), R->finalRank());
					const FString Before = Progress->ActiveMissionId;
					Progress->TickMission(FVector2D::ZeroVector, false, false, MissionDt);
					if (Progress->ActiveMissionId.IsEmpty() && !Before.IsEmpty())
					{
						// def.after : message de fin de l'histoire (l'écran de fin du web n'est pas porté, choix n° 35).
						Progress->LastMessage = TEXT("Grand Prix de Paris Indoor · Merci pour ce Grand Prix ! Pour rentrer : charge ton cheval dans le camion, puis roule jusqu’à l’autoroute A13, à l’ouest du parking.");
						if (UStridesSaveSubsystem* Save = GetGameInstance()->GetSubsystem<UStridesSaveSubsystem>())
							if (Save->bAutoSave && Pawn) Save->SaveNow(Cast<APlayerController>(Pawn->GetController()));
					}
					PoleCourse->ClearParis();
				}
			}
		}
		else if (!Ev.IsEmpty())
		{
			if (!PoleCourse->Event() || PoleCourse->EventId() != Ev)
			{
				const UStridesSaveSubsystem* Sv = GetGameInstance()->GetSubsystem<UStridesSaveSubsystem>();
				PoleCourse->StartEvent(Ev, Sv ? Sv->PlayerName : FString(TEXT("Alex")));
			}
			if (const strides::EventRun* E = PoleCourse->Event())
			{
				Progress->EventText = UTF8_TO_TCHAR(E->text().c_str());
				double TX = 0, TZ = 0;
				Progress->bEventHasTarget = E->target(TX, TZ);
				Progress->EventTargetPos = FVector2D(TX, TZ);
				Progress->bEventDone = E->completed();
				Progress->bEventFailed = E->failed();
				Progress->EventFailText = UTF8_TO_TCHAR(E->failReason().c_str());
				Progress->EventPay = E->completed() ? E->pay() : -1;
				FString R = UTF8_TO_TCHAR(E->resultTitle().c_str());
				if (!E->resultBody().empty()) R += TEXT(" · ") + FString(UTF8_TO_TCHAR(E->resultBody().c_str()));
				if (E->stars() > 0) R += FString::Printf(TEXT(" · %d★"), E->stars());
				Progress->EventResultText = R;
				if (E->finished())
				{
					const FString Before = Progress->ActiveMissionId;
					Progress->TickMission(FVector2D::ZeroVector, false, false, MissionDt);
					if (Progress->ActiveMissionId.IsEmpty() && !Before.IsEmpty())
					{
						if (UStridesSaveSubsystem* Save = GetGameInstance()->GetSubsystem<UStridesSaveSubsystem>())
							if (Save->bAutoSave && Pawn) Save->SaveNow(Cast<APlayerController>(Pawn->GetController()));
					}
					PoleCourse->ClearEvent();
				}
			}
		}
		else if (PoleCourse->Event()) PoleCourse->ClearEvent();
		if (Ev != TEXT("gpparis") && PoleCourse->Paris()) PoleCourse->ClearParis();
	}
	// Balise du GPS (gps.js marker) : cible de la mission en cours, sinon le GPS posé à la main (app Activités, J3).
	FVector2D Target;
	FString Label;
	if (!Progress || !Pawn || !Progress->GuideTarget(Target, Label))
	{
		if (MissionBeacon) MissionBeacon->SetActorHiddenInGame(true);
		return;
	}
	if (MissionBeacon)
	{
		MissionBeacon->SetActorHiddenInGame(false);
		MissionBeacon->SetActorLocation(StridesUnits::WebToUE(Target.X, GetGameInstance()->GetSubsystem<UStridesDataSubsystem>()->TerrainHeight(Target.X, Target.Y) + 9., Target.Y));
		MissionBeacon->AddActorLocalRotation(FRotator(0, 20.f, 0));
	}
	double X, Y, Z;
	StridesUnits::UEToWeb(Pawn->GetActorLocation(), X, Y, Z);
	const double D = FVector2D::Distance(FVector2D(X, Z), Target);
	if (Progress->HasActiveTarget())
	{
		// Jalon J3 (correction) : itinéraire de la mission du web, étape par étape (StridesCore/Career) ; étape « épreuve »
		// franchie quand un parcours du Pôle commencé pendant l'étape est terminé.
		const strides::CsoRun* Run = PoleCourse ? PoleCourse->Run() : nullptr;
		const bool bRunning = Run && !Run->finished();
		const bool bFinished = Run && Run->finished();
		const FString Before = Progress->ActiveMissionId;
		const int32 Pen = Run ? Run->points() : 0;
		const double CourseT = Run ? Run->state().t : 0.0;
		const bool bElim = Run && Run->state().eliminated;
		if (Progress->TickMission(FVector2D(X, Z), bRunning, bFinished, MissionDt, Pen, CourseT, bElim) && Progress->ActiveMissionId.IsEmpty() && !Before.IsEmpty())
		{
			// missions.complete : sauvegarde tout de suite (saveNow), comme à l'acceptation.
			if (UStridesSaveSubsystem* Save = GetGameInstance()->GetSubsystem<UStridesSaveSubsystem>())
				if (Save->bAutoSave) Save->SaveNow(Cast<APlayerController>(Pawn->GetController()));
		}
	}
	else if (D <= 6.0)
	{
		UE_LOG(LogTemp, Display, TEXT("Strides GPS : arrivé à %s"), *Label);
		Progress->ClearGps();
	}
}
