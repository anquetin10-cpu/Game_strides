// Jalon J3b (monde vivant) : ciel de nuit et pluie du web, posés autour de la caméra.
//  - étoiles de sky.js (strides::sky::stars : 1 693 directions, trois classes d'éclat), estompées par nightFactor ;
//  - lune (disque clair dans la direction de la lumière de lune de l'horloge du monde) ;
//  - pluie de rain.js (traînées dans une boîte de 46 × 26 × 46 m qui suit la caméra, nombre selon l'intensité de
//    weather.js rainTarget).
// Créé par l'horloge du monde (donc absent en mode capture -StridesShots et dans les tests qui ne le posent pas).
// Formes PROVISOIRES (actifs.md) : carrés et traînées non éclairés, pas le ciel physique de sky.js.
// Jalon J5 (correction après contrôle) : étoiles et lune additives et hors brouillard (M_StridesCielLueur ; avant :
// translucides, brouillées à 900 m, donc grises), nuages de sky.js (couche à 1 600 m au-dessus de la caméra,
// M_StridesNuages, bruit T_StridesNuagesBruit) et flaques de lumière des lampadaires du web (world_lamps.json,
// M_StridesFlaqueLampe) ; éclats en valeur d'écran compensés de l'exposition du portage (strides::sky).
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "StridesNightSky.generated.h"

UCLASS()
class STRIDESGRANDTOUR_API AStridesNightSky : public AActor
{
	GENERATED_BODY()
public:
	AStridesNightSky();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	// Pose le ciel pour une caméra, un facteur de nuit (0..1), une intensité de pluie (0..1) et une direction de lune
	// (unitaire, repère Unreal) ; Dt fait tomber la pluie. Appelé par le Tick (et les tests).
	void Apply(const FVector& Cam, double Night, double RainK, const FVector& MoonDir, double Dt);
	// Jalon J5 (correction) : nuages (couverture 0..1 de weather.js), flaques des lampadaires, jour (0..1) et biais
	// d'exposition du portage (IL) pour garder les lumières du ciel au même éclat à l'écran. Appelé par le Tick.
	void ApplyAtmosphere(const FVector& Cam, double Night, double Cover, double Daylight, double ExposureBias, double Dt);
	int32 StarCount() const;
	int32 LampPoolCount() const;
	bool LampPoolsVisible() const;
	bool CloudsVisible() const;
	// Émissif posé sur la classe d'étoiles la plus vive (canal vert), pour les tests.
	float BrightestStarEmissive() const;
	class UMaterialInterface* StarMaterial() const;
	class UMaterialInterface* CloudMaterial() const;
	class UMaterialInterface* LampPoolMaterial() const;
	int32 DropsShown() const { return Shown; }
	bool StarsVisible() const;
private:
	UPROPERTY() TArray<TObjectPtr<class UInstancedStaticMeshComponent>> StarBands;
	UPROPERTY() TObjectPtr<class UInstancedStaticMeshComponent> Drops;
	UPROPERTY() TObjectPtr<class UStaticMeshComponent> Moon;
	UPROPERTY() TArray<TObjectPtr<class UMaterialInstanceDynamic>> StarMats;
	UPROPERTY() TObjectPtr<class UMaterialInstanceDynamic> MoonMat;
	UPROPERTY() TObjectPtr<class UStaticMeshComponent> Clouds;
	UPROPERTY() TObjectPtr<class UMaterialInstanceDynamic> CloudMat;
	UPROPERTY() TObjectPtr<class UInstancedStaticMeshComponent> LampPools;
	UPROPERTY() TObjectPtr<class UMaterialInstanceDynamic> LampMat;
	double ExposureBias = 0;
	double WindX = 0, WindZ = 0;
	TArray<float> DropSeed, DropX, DropY, DropZ;
	double T = 0;
	int32 Shown = 0;
	bool bBuilt = false;
	void Build();
};
