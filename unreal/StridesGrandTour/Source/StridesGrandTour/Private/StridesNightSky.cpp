#include "StridesNightSky.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "StridesCore/NightSky.h"
#include "StridesDataSubsystem.h"
#include "StridesUnits.h"
#include "StridesWorldClock.h"

namespace
{
constexpr double kDomeCm = 90000.0;  // 900 m : en deçà du brouillard le plus dense, au-delà du décor
const TCHAR* const kUnlit = TEXT("/Game/World/Cso/Materials/M_CsoAidTwoSided.M_CsoAidTwoSided");
// Jalon J5 (correction) : matériaux du ciel (scripts/unreal/j5-ciel-architecture.py).
const TCHAR* const kGlow = TEXT("/Game/World/Ciel/M_StridesCielLueur.M_StridesCielLueur");
const TCHAR* const kClouds = TEXT("/Game/World/Ciel/M_StridesNuages.M_StridesNuages");
const TCHAR* const kPool = TEXT("/Game/World/Ciel/M_StridesFlaqueLampe.M_StridesFlaqueLampe");
constexpr int32 kDrops = 900;
constexpr double kCloudLayerCm = 160000.0;  // sky.js : couche à 1 600 m au-dessus de la caméra
constexpr double kCloudSizeCm = 4000000.0;  // 40 km de côté, estompée vers l'horizon par le matériau
constexpr double kStarBand[3] = {.35, .55, .75};  // éclat moyen des trois classes d'étoiles
// Vent du web par défaut (sky.js windVec { x: 3,8, y: 1,4 }) : le portage n'a pas encore le vent du jour.
constexpr double kWindX = 3.8, kWindZ = 1.4;
}

AStridesNightSky::AStridesNightSky()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Movable);
}

void AStridesNightSky::BeginPlay()
{
	Super::BeginPlay();
	Build();
}

void AStridesNightSky::Build()
{
	if (bBuilt) return;
	bBuilt = true;
	UStaticMesh* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, kUnlit);
	UMaterialInterface* Glow = LoadObject<UMaterialInterface>(nullptr, kGlow);
	if (!Glow) Glow = Base;
	auto MakeIsm = [&](const TCHAR* Name, UStaticMesh* Mesh) {
		UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(this, Name);
		C->SetStaticMesh(Mesh);
		C->SetMobility(EComponentMobility::Movable);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(false);
		C->SetupAttachment(RootComponent);
		C->RegisterComponent();
		return C;
	};
	// Étoiles : trois classes d'éclat (0,25 à 0,45 ; 0,45 à 0,65 ; 0,65 à 0,85), carrés de 3,5 m tournés vers la caméra
	// (une cellule de sky.js : 1/300 rad à 900 m ≈ 3 m).
	const std::vector<strides::sky::Star> Stars = strides::sky::stars();
	for (int32 B = 0; B < 3; ++B)
	{
		UInstancedStaticMeshComponent* C = MakeIsm(*FString::Printf(TEXT("Etoiles_%d"), B), Plane);
		if (Glow)
		{
			UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Glow, this);
			M->SetVectorParameterValue(TEXT("Color"), FLinearColor::Black);
			M->SetScalarParameterValue(TEXT("Opacity"), 1.f);
			C->SetMaterial(0, M);
			StarMats.Add(M);
		}
		TArray<FTransform> Xf;
		for (const strides::sky::Star& S : Stars)
		{
			const int32 Band = S.bright < .45f ? 0 : S.bright < .65f ? 1 : 2;
			if (Band != B) continue;
			const FVector Dir = StridesUnits::WebToUE(S.x, S.y, S.z).GetSafeNormal();
			Xf.Add(FTransform(FRotationMatrix::MakeFromZ(-Dir).Rotator(), Dir * kDomeCm, FVector(3.5)));
		}
		C->AddInstances(Xf, false);
		C->SetVisibility(false);
		StarBands.Add(C);
	}
	// Lune : disque (carré) de 12 m à 900 m, ≈ 0,8° (sky.js : smoothstep(0,99965 ; 0,9998) ≈ 1,4° de rayon flou).
	Moon = NewObject<UStaticMeshComponent>(this, TEXT("Lune"));
	Moon->SetStaticMesh(Plane);
	Moon->SetMobility(EComponentMobility::Movable);
	Moon->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Moon->SetCastShadow(false);
	Moon->SetupAttachment(RootComponent);
	Moon->SetRelativeScale3D(FVector(14.0));
	if (Glow)
	{
		MoonMat = UMaterialInstanceDynamic::Create(Glow, this);
		MoonMat->SetVectorParameterValue(TEXT("Color"), FLinearColor::Black);
		MoonMat->SetScalarParameterValue(TEXT("Opacity"), 1.f);
		Moon->SetMaterial(0, MoonMat);
	}
	Moon->RegisterComponent();
	Moon->SetVisibility(false);
	// Pluie : traînées de 2 × 2 cm sur 60 cm (rain.js : extrémité haute 0,55 à 0,8 m au-dessus), teinte du web.
	Drops = MakeIsm(TEXT("Pluie"), Cube);
	Drops->SetAbsolute(true, true, true);
	if (Base)
	{
		UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Base, this);
		M->SetVectorParameterValue(TEXT("Color"), FLinearColor(.59f, .62f, .67f));
		M->SetScalarParameterValue(TEXT("Opacity"), .3f);
		Drops->SetMaterial(0, M);
	}
	const auto Base0 = strides::sky::rainDrops(kDrops);
	for (const auto& D : Base0)
	{
		DropX.Add(D.x); DropY.Add(D.y); DropZ.Add(D.z); DropSeed.Add(D.seed);
	}
	Drops->SetVisibility(false);
	// Jalon J5 (correction) : nuages, un plan de 40 km qui suit la caméra 1 600 m plus haut (sky.js : t = 1600 / d.y).
	Clouds = NewObject<UStaticMeshComponent>(this, TEXT("Nuages"));
	Clouds->SetStaticMesh(Plane);
	Clouds->SetMobility(EComponentMobility::Movable);
	Clouds->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Clouds->SetCastShadow(false);
	Clouds->SetupAttachment(RootComponent);
	Clouds->SetRelativeLocation(FVector(0, 0, kCloudLayerCm));
	Clouds->SetRelativeScale3D(FVector(kCloudSizeCm / 100.0));
	if (UMaterialInterface* CM = LoadObject<UMaterialInterface>(nullptr, kClouds))
	{
		CloudMat = UMaterialInstanceDynamic::Create(CM, this);
		Clouds->SetMaterial(0, CloudMat);
	}
	Clouds->RegisterComponent();
	Clouds->SetVisibility(false);
	// Flaques de lumière des lampadaires (world.js _buildLampPools : disques de 11 m posés 0,16 m au-dessus du sol).
	LampPools = MakeIsm(TEXT("FlaquesLampadaires"), Plane);
	LampPools->SetAbsolute(true, true, true);
	if (UMaterialInterface* PM = LoadObject<UMaterialInterface>(nullptr, kPool))
	{
		LampMat = UMaterialInstanceDynamic::Create(PM, this);
		LampPools->SetMaterial(0, LampMat);
	}
	if (const UStridesDataSubsystem* D = GetGameInstance() ? GetGameInstance()->GetSubsystem<UStridesDataSubsystem>() : nullptr)
	{
		TArray<FTransform> Xf;
		for (const FVector& P : D->LampPools)
			Xf.Add(FTransform(FRotator::ZeroRotator, StridesUnits::WebToUE(P.X, P.Y, P.Z), FVector(D->LampPoolSize)));
		LampPools->AddInstances(Xf, false, true);
	}
	LampPools->SetVisibility(false);
}

int32 AStridesNightSky::LampPoolCount() const { return LampPools ? LampPools->GetInstanceCount() : 0; }
bool AStridesNightSky::LampPoolsVisible() const { return LampPools && LampPools->IsVisible(); }
bool AStridesNightSky::CloudsVisible() const { return Clouds && Clouds->IsVisible(); }
UMaterialInterface* AStridesNightSky::StarMaterial() const { return StarMats.Num() && StarMats[0] ? StarMats[0]->Parent.Get() : nullptr; }
UMaterialInterface* AStridesNightSky::CloudMaterial() const { return CloudMat ? CloudMat->Parent.Get() : nullptr; }
UMaterialInterface* AStridesNightSky::LampPoolMaterial() const { return LampMat ? LampMat->Parent.Get() : nullptr; }
float AStridesNightSky::BrightestStarEmissive() const
{
	FLinearColor C = FLinearColor::Black;
	if (StarMats.Num() == 3 && StarMats[2]) StarMats[2]->GetVectorParameterValue(FHashedMaterialParameterInfo(TEXT("Color")), C);
	return C.G;
}

void AStridesNightSky::ApplyAtmosphere(const FVector& Cam, double Night, double Cover, double Daylight, double Bias, double Dt)
{
	Build();
	ExposureBias = Bias;
	SetActorLocation(Cam);
	// Nuages : seuils de couverture de sky.js ; masqués quand le bruit (0 à 0,84) ne peut pas franchir le seuil bas.
	double Lo, Hi;
	strides::sky::cloudCoverRange(Cover, Lo, Hi);
	strides::sky::cloudWindStep(Dt, kWindX, kWindZ, WindX, WindZ);
	const bool bClouds = Lo < .84 && CloudMat;
	Clouds->SetVisibility(bClouds);
	if (bClouds)
	{
		double Col[3];
		strides::sky::cloudColor(Daylight, Night, Col);
		const double K = strides::sky::exposureCompensation(Bias);
		CloudMat->SetVectorParameterValue(TEXT("Color"), FLinearColor((float)(Col[0] * K), (float)(Col[1] * K), (float)(Col[2] * K)));
		CloudMat->SetScalarParameterValue(TEXT("CoverLo"), (float)Lo);
		CloudMat->SetScalarParameterValue(TEXT("CoverHi"), (float)Hi);
		// Texture : 8 unités de p ; repère Unreal (x, y) = repère web (x, z).
		CloudMat->SetVectorParameterValue(TEXT("Wind"), FLinearColor((float)FMath::Frac(WindX / 8.0), (float)FMath::Frac(WindZ / 8.0), 0.f, 0.f));
		CloudMat->SetScalarParameterValue(TEXT("Opacity"), 1.f);
	}
	// Flaques des lampadaires : opacité = night au-dessus de 0,05 (world.js update).
	const double PoolK = strides::sky::lampPoolOpacity(Night);
	LampPools->SetVisibility(PoolK > 0 && LampPools->GetInstanceCount() > 0);
	if (LampMat && PoolK > 0)
	{
		double Lc[3];
		strides::sky::lampPoolColor(Bias, Lc);
		LampMat->SetVectorParameterValue(TEXT("Color"), FLinearColor((float)Lc[0], (float)Lc[1], (float)Lc[2]));
		LampMat->SetScalarParameterValue(TEXT("Opacity"), (float)PoolK);
	}
}

int32 AStridesNightSky::StarCount() const
{
	int32 N = 0;
	for (const UInstancedStaticMeshComponent* C : StarBands) N += C ? C->GetInstanceCount() : 0;
	return N;
}

bool AStridesNightSky::StarsVisible() const { return StarBands.Num() && StarBands[0] && StarBands[0]->IsVisible(); }

void AStridesNightSky::Apply(const FVector& Cam, double Night, double RainK, const FVector& MoonDir, double Dt)
{
	Build();
	T += Dt;
	SetActorLocation(Cam);
	// sky.js : étoiles et lune × night ; masquées de jour (aucun coût de dessin).
	const bool bStars = Night > 0.02;
	for (int32 B = 0; B < StarBands.Num(); ++B)
	{
		StarBands[B]->SetVisibility(bStars);
		// Éclat du web × night × gain, compensé de l'exposition (blanches à l'écran, contrôle J5).
		const float E = (float)strides::sky::starEmissive(kStarBand[FMath::Min(B, 2)], Night, ExposureBias);
		if (StarMats.IsValidIndex(B)) StarMats[B]->SetVectorParameterValue(TEXT("Color"), FLinearColor(E, E, E * 1.05f));
	}
	Moon->SetVisibility(bStars);
	if (bStars)
	{
		Moon->SetRelativeLocationAndRotation(MoonDir.GetSafeNormal() * kDomeCm, FRotationMatrix::MakeFromZ(-MoonDir.GetSafeNormal()).Rotator());
		double Mc[3];
		strides::sky::moonEmissive(Night, ExposureBias, Mc);
		if (MoonMat) MoonMat->SetVectorParameterValue(TEXT("Color"), FLinearColor((float)Mc[0], (float)Mc[1], (float)Mc[2]));
	}
	// rain.js : une goutte gardée si sa graine < intensité ; visible au-dessus de 0,01.
	Shown = 0;
	if (RainK > 0.01)
	{
		double Wx, Wy, Wz;
		StridesUnits::UEToWeb(Cam, Wx, Wy, Wz);
		TArray<FTransform> Xf;
		Xf.Reserve(kDrops);
		for (int32 I = 0; I < kDrops; ++I)
		{
			const bool bKeep = DropSeed[I] < RainK;
			double X = 0, Y = -1000, Z = 0;
			if (bKeep)
			{
				strides::sky::RainDrop D{DropX[I], DropY[I], DropZ[I], DropSeed[I]};
				strides::sky::rainAt(D, T, Wx, Wy, Wz, X, Y, Z);
				++Shown;
			}
			Xf.Add(FTransform(FRotator::ZeroRotator, StridesUnits::WebToUE(X, Y + .3, Z), bKeep ? FVector(.02, .02, .6) : FVector::ZeroVector));
		}
		if (Drops->GetInstanceCount() != kDrops)
		{
			Drops->ClearInstances();
			Drops->AddInstances(Xf, false, true);
		}
		else Drops->BatchUpdateInstancesTransforms(0, Xf, true, true, true);
	}
	Drops->SetVisibility(Shown > 0);
}

void AStridesNightSky::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(GetWorld(), 0);
	const AStridesWorldClock* Clock = nullptr;
	for (TActorIterator<AStridesWorldClock> It(GetWorld()); It; ++It) Clock = *It;
	if (!Cam || !Clock) return;
	const double Night = strides::sky::nightFactor(FMath::Sin(FMath::DegreesToRadians(Clock->SunAltitude)));
	ApplyAtmosphere(Cam->GetCameraLocation(), Night, Clock->Cover, Clock->Daylight, Clock->ExposureBias, DeltaSeconds);
	Apply(Cam->GetCameraLocation(), Night, Clock->Rain, Clock->MoonDir, DeltaSeconds);
}
