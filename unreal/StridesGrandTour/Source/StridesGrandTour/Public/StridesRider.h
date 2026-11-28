// Cavalier à pied (Character : déplacement, collisions) : monte sur le cheval (côté montoir, à gauche), descend.
// Forme provisoire (capsule et cylindre) tant que les personnages réalistes ne sont pas importés.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "StridesRider.generated.h"

class AStridesHorse;

UCLASS()
class STRIDESGRANDTOUR_API AStridesRider : public ACharacter
{
	GENERATED_BODY()
public:
	AStridesRider();
	virtual void Tick(float Dt) override;
	virtual void BeginPlay() override;
	// Jalon J3b : caméra posée derrière le cavalier à la prise de contrôle (descente de cheval ou de voiture, reprise).
	virtual void PossessedBy(AController* NewController) override;
	// Monte si un cheval est à moins de 3 m : rejoint le siège en 0,8 s (transition provisoire, voir relais), puis le
	// contrôleur prend le cheval.
	bool TryMount(class APlayerController* PC);
	// Un cheval visible est à moins de 3 m (TryMount réussirait).
	bool HorseInReach() const;
	// Descend du côté montoir (gauche du cheval), 0,9 m du flanc ; pendant l'épreuve, le parcours le lit à l'image
	// suivante (cavalier à pied) et élimine, avant le départ compris (règle de courses.js).
	void Dismount(class APlayerController* PC);
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Strides") TObjectPtr<AStridesHorse> MountedOn;
	// Essai de monte, voie A, étape 6 : cavalière montée par les règles du web (-StridesRider=regles, appelé au BeginPlay ;
	// les tests l'appellent directement). Crée un maillage posé (UPoseableMeshComponent, mêmes vêtements) et le composant
	// UStridesRiderRig ; en selle sur un cheval dont la sellerie est prête, les clips cuits sont coupés et la règle pose
	// la cavalière au siège S. Sans cet appel, rien n'est créé et le comportement est celui d'avant.
	bool EnableRulesRig(FString* Err = nullptr);
	class UStridesRiderRig* RulesRig() const { return Rules; }
	class UPoseableMeshComponent* RulesMesh() const { return RulesBody; }
	// En selle, posée par la règle (étape S1 : la sellerie affichée lit ses orteils et ses poings).
	bool RulesActive() const { return bRulesActive; }
	// Étape A : à pied, posée par la marche du web (StridesCore/HumanLocomotion) sur le même maillage posé ; vrai dès que la
	// règle est prête (BeginPlay avec la monte du web, ou EnableRulesRig appelé par un test), faux en selle.
	bool FootRulesActive() const { return bFootRules; }
	// Vêtements, yeux, sourcils, cils et queue de cheval (suiveurs du maillage meneur) : lus par Strides.Monte.EnJeu.
	const TArray<TObjectPtr<class USkeletalMeshComponent>>& Parts() const { return MeshParts; }

private:
	UPROPERTY(VisibleAnywhere) TObjectPtr<class UStaticMeshComponent> Body;
	UPROPERTY(VisibleAnywhere) TArray<TObjectPtr<class USkeletalMeshComponent>> MeshParts;
	UPROPERTY(VisibleAnywhere) TObjectPtr<class USpringArmComponent> Boom;
	UPROPERTY(VisibleAnywhere) TObjectPtr<class UCameraComponent> Camera;
	float MountT = -1.f;
	FTransform MountFrom;
	void UpdateMountedAnimation();
	UPROPERTY() TArray<TObjectPtr<class UAnimationAsset>> GaitAnimations;
	UPROPERTY() TObjectPtr<class UAnimationAsset> JumpCanterAnimation;
	UPROPERTY() TObjectPtr<class UAnimationAsset> JumpGallopAnimation;
	int32 LastAnimationGait = INDEX_NONE;
	bool bLastAnimationJumping = false;
	UPROPERTY(Transient) TObjectPtr<class UStridesRiderRig> Rules;
	UPROPERTY(Transient) TObjectPtr<class UPoseableMeshComponent> RulesBody;
	bool bRulesActive = false;  // en selle, pose par la règle
	void SetRulesActive(bool bOn);
	bool RulesReady() const;
	bool bFootRules = false;  // à pied, pose par la marche du web
	void SetFootRules(bool bOn);
	void AttachPartsTo(class USkinnedMeshComponent* Leader, bool bLeaderBounds);
	void StepFoot(float Dt);
	double WalkClock = 0, WalkTurnRate = 0, LastWalkHeading = 0;
	bool bHasWalkHeading = false;
#if !UE_BUILD_SHIPPING
	// Relevé image par image des os du maillage (-StridesAnimLog=<fichier.csv>), hors Shipping : mesures de l'étape A.
	TUniquePtr<class FArchive> AnimLog;
	double AnimLogT = 0;
	void WriteAnimLog(float Dt);
#endif
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
};
