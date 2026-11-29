#include "StridesRider.h"
#include "StridesMonteOptions.h"
#include "Animation/AnimationAsset.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "EngineUtils.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "StridesCourse.h"
#include "StridesHorse.h"
#include "StridesHorseTack.h"
#include "StridesRiderRig.h"
#include "HAL/FileManager.h"
#include "Misc/ScopeExit.h"
#include "Misc/Paths.h"

AStridesRider::AStridesRider()
{
	PrimaryActorTick.bCanEverTick = true;
	GetCapsuleComponent()->InitCapsuleSize(25.f, 84.f);  // 1,68 m (cavalière du jeu web)
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(GetCapsuleComponent());
	Body->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));
	Body->SetRelativeScale3D(FVector(0.45, 0.3, 1.68));
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	// Maillages et clips issus d'un même GLB Blender (scripts/unreal/export-rider-animations.py puis
	// import-rider-animations.py) : une seule convention d'os, Root à l'échelle 1, bassin à 88 cm.
	const FString RiderRoot = TEXT("/Game/Characters/Riders/Female/rider_f_animated/rider_f_animated/SkeletalMeshes/");
	USkeletalMeshComponent* MainMesh = GetMesh();
	if (USkeletalMesh* RiderBody = LoadObject<USkeletalMesh>(nullptr, *(RiderRoot + TEXT("Body.Body"))))
	{
		MainMesh->SetSkeletalMesh(RiderBody);
		MainMesh->SetRelativeLocation(FVector(0, 0, -84));
		// Le GLB regarde vers +Y une fois importé ; l'acteur avance selon +X.
		MainMesh->SetRelativeRotation(FRotator(0, -90, 0));
		Body->SetVisibility(false);
	}
	for (const TCHAR* Part : {TEXT("Cloth_boots"), TEXT("Cloth_jacket"), TEXT("Cloth_jeans"), TEXT("Cloth_shirt"), TEXT("Eyebrows"), TEXT("Eyelashes"), TEXT("Eyes"), TEXT("Hair_ponytail01")})
	{
		USkeletalMeshComponent* PartMesh = CreateDefaultSubobject<USkeletalMeshComponent>(FName(FString(TEXT("Rider_")) + Part));
		PartMesh->SetupAttachment(MainMesh);
		PartMesh->SetSkeletalMesh(LoadObject<USkeletalMesh>(nullptr, *(RiderRoot + Part + TEXT(".") + Part)));
		PartMesh->SetLeaderPoseComponent(MainMesh);
		MeshParts.Add(PartMesh);
	}
	const FString AnimRoot = RiderRoot + TEXT("Rider_");
	for (const TCHAR* Name : {TEXT("idle"), TEXT("walk"), TEXT("trot"), TEXT("canter"), TEXT("gallop")})
		GaitAnimations.Add(LoadObject<UAnimationAsset>(nullptr, *(AnimRoot + Name + TEXT(".Rider_") + Name)));
	JumpCanterAnimation = LoadObject<UAnimationAsset>(nullptr, *(AnimRoot + TEXT("jump_canter.Rider_jump_canter")));
	JumpGallopAnimation = LoadObject<UAnimationAsset>(nullptr, *(AnimRoot + TEXT("jump_gallop.Rider_jump_gallop")));
	UCharacterMovementComponent* M = GetCharacterMovement();
	M->MaxWalkSpeed = 140.f;  // marche 1,4 m/s (anim.js, vitesse du joueur à pied ; course : tranche suivante)
	M->bOrientRotationToMovement = true;
	M->RotationRate = FRotator(0, 540, 0);
	bUseControllerRotationYaw = false;
	Boom = CreateDefaultSubobject<USpringArmComponent>(TEXT("Boom"));
	Boom->SetupAttachment(GetCapsuleComponent());
	Boom->TargetArmLength = 420.f;
	Boom->SetRelativeLocation(FVector(0, 0, 95));
	Boom->SetRelativeRotation(FRotator(-8, 0, 0));
	// La vue d'attente reste en poursuite fixe : la rotation de contrôle peut
	// conserver un pitch extrême après une reprise de possession.
	// Jalon J3b : la perche suit le lacet de la rotation de contrôle (caméra du web à pied, recentrée derrière le marcheur
	// par le contrôleur) ; tangage et roulis restent ceux de la perche (−8°), jamais ceux du contrôle.
	Boom->bUsePawnControlRotation = true;
	Boom->bInheritPitch = false;
	Boom->bInheritRoll = false;
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(Boom);
	Camera->FieldOfView = 55.f;
}

void AStridesRider::BeginPlay()
{
	Super::BeginPlay();
	GetMesh()->PlayAnimation(GaitAnimations.IsValidIndex(0) ? GaitAnimations[0].Get() : nullptr, true);
	// Essai de monte (voie A, étape 6) : cavalière montée par les règles du web (étape S2 : StridesMonteOptions).
	if (StridesMonteOptions::FromCommandLine().bRiderRules)
	{
		FString Err;
		// Étape A : écarts volontaires au web demandés par Julien (pieds posés stricts à pied, bassin vivant en selle).
		const bool bStrict = StridesMonteOptions::StrictFeetFromCommandLine(), bLively = StridesMonteOptions::LivelyPelvisFromCommandLine();
		if (!EnableRulesRig(&Err))
		{
			UE_LOG(LogTemp, Error, TEXT("Strides cavalière : règles de monte et marche indisponibles (%s) : repli sur les clips cuits (pose montée à pied)"), *Err);
		}
		else
		{
			Rules->SetStrictFeet(bStrict);
			Rules->SetLivelyPelvis(bLively);
			UE_LOG(LogTemp, Log, TEXT("Strides cavalière : marche du web à pied (pieds %s), règles de monte en selle (bassin %s)"), bStrict ? TEXT("stricts") : TEXT("web"), bLively ? TEXT("vivant") : TEXT("web"));
		}
	}
#if !UE_BUILD_SHIPPING
	FString AnimLogPath;
	if (FParse::Value(FCommandLine::Get(), TEXT("StridesAnimLog="), AnimLogPath))
	{
		AnimLog.Reset(IFileManager::Get().CreateFileWriter(*AnimLogPath));
		if (AnimLog)
		{
			const FString H = TEXT("t,dt,mode,speed,phase,run,moving,ax,ay,az,yaw,hand_l_x,hand_l_y,hand_l_z,hand_r_x,hand_r_y,hand_r_z,heel_l_x,heel_l_y,heel_l_z,ball_l_x,ball_l_y,ball_l_z,heel_r_x,heel_r_y,heel_r_z,ball_r_x,ball_r_y,ball_r_z,"
				"pelvis_x,pelvis_y,pelvis_z,stance_l,stance_r,locked_l,locked_r,knee_l_x,knee_l_y,knee_l_z,knee_r_x,knee_r_y,knee_r_z,elbow_l_x,elbow_l_y,elbow_l_z,elbow_r_x,elbow_r_y,elbow_r_z,head_x,head_y,head_z,"
				"seat_x,seat_y,seat_z,seat_pitch,horse_speed,gait,jump,pelvis_delta_deg\n");
			const FTCHARToUTF8 U(*H);
			AnimLog->Serialize((void*)U.Get(), U.Length());
			UE_LOG(LogTemp, Log, TEXT("Strides cavalière : relevé des os dans %s"), *AnimLogPath);
		}
	}
#endif
}

void AStridesRider::EndPlay(const EEndPlayReason::Type Reason)
{
#if !UE_BUILD_SHIPPING
	if (AnimLog) AnimLog->Close();
	AnimLog.Reset();
#endif
	Super::EndPlay(Reason);
}

#if !UE_BUILD_SHIPPING
void AStridesRider::WriteAnimLog(float Dt)
{
	if (!AnimLog || !Rules || !RulesBody || !(bFootRules || bRulesActive)) return;
	AnimLogT += Dt;
	const FTransform C = RulesBody->GetComponentTransform();
	const auto B = [&](const TCHAR* N) { return RulesBody->GetBoneLocation(FName(N), EBoneSpaces::WorldSpace); };
	const FVector HL = B(TEXT("hand_l")), HR = B(TEXT("hand_r")), Pv = B(TEXT("pelvis")), KL = B(TEXT("calf_l")), KR = B(TEXT("calf_r"));
	const FVector EL = B(TEXT("lowerarm_l")), ER = B(TEXT("lowerarm_r")), Hd = B(TEXT("head"));
	const FVector Hl = C.TransformPosition(Rules->HeelPoint(0)), Bl = C.TransformPosition(Rules->BallPoint(0));
	const FVector Hr = C.TransformPosition(Rules->HeelPoint(1)), Br = C.TransformPosition(Rules->BallPoint(1));
	const strides::rider::HumanLocomotion* W = Rules->Walk();
	const bool bW = bFootRules && W;
	FVector Seat = FVector::ZeroVector;
	double SeatPitch = 0, HSpeed = 0, Jump = 0, Gait = -1;
	if (bRulesActive && MountedOn && MountedOn->HorseTack())
	{
		const FTransform S = MountedOn->HorseTack()->SeatWorld();
		Seat = S.GetLocation();
		SeatPitch = S.Rotator().Pitch;
		HSpeed = MountedOn->SpeedMS;
		Gait = MountedOn->GaitIndex;
		Jump = MountedOn->IsJumping() ? 1 : 0;
	}
	const strides::rider::Quat& Dq = Rules->LastPelvisDelta();
	const double DDeg = FMath::RadiansToDegrees(2 * FMath::Acos(FMath::Clamp(FMath::Abs(Dq.w), 0.0, 1.0)));
	const FVector A = GetActorLocation();
	FString L = FString::Printf(TEXT("%.4f,%.4f,%s,%.3f,%.4f,%.3f,%.3f,%.2f,%.2f,%.2f,%.2f"), AnimLogT, Dt, bW ? TEXT("pied") : TEXT("selle"), bW ? GetVelocity().Size2D() / 100.0 : HSpeed,
		bW ? W->phase() : 0.0, bW ? W->run() : 0.0, bW ? W->moving() : 0.0, A.X, A.Y, A.Z, GetActorRotation().Yaw);
	for (const FVector& P : {HL, HR, Hl, Bl, Hr, Br, Pv}) L += FString::Printf(TEXT(",%.2f,%.2f,%.2f"), P.X, P.Y, P.Z);
	L += FString::Printf(TEXT(",%d,%d,%d,%d"), bW && W->targets().stance[0], bW && W->targets().stance[1], bW && W->targets().locked[0], bW && W->targets().locked[1]);
	for (const FVector& P : {KL, KR, EL, ER, Hd}) L += FString::Printf(TEXT(",%.2f,%.2f,%.2f"), P.X, P.Y, P.Z);
	L += FString::Printf(TEXT(",%.2f,%.2f,%.2f,%.3f,%.3f,%.0f,%.0f,%.3f\n"), Seat.X, Seat.Y, Seat.Z, SeatPitch, HSpeed, Gait, Jump, DDeg);
	const FTCHARToUTF8 U(*L);
	AnimLog->Serialize((void*)U.Get(), U.Length());
	// Vidé à chaque image (correction finale 1) : le pilote d'entrées de l'agent lit la dernière ligne pour viser l'appel ;
	// vidé une fois par seconde, la ligne lue avait jusqu'à ~0,2 s de retard (1,5 m au galop). Relevé hors Shipping.
	AnimLog->Flush();
}
#endif

bool AStridesRider::EnableRulesRig(FString* Err)
{
	if (Rules) return Rules->IsReady();
	USkeletalMeshComponent* Main = GetMesh();
	USkeletalMesh* Asset = Main ? Main->GetSkeletalMeshAsset() : nullptr;
	if (!Asset)
	{
		if (Err) *Err = TEXT("maillage de la cavalière absent");
		return false;
	}
	RulesBody = NewObject<UPoseableMeshComponent>(this, TEXT("RulesBody"));
	RulesBody->SetupAttachment(GetCapsuleComponent());
	RulesBody->SetSkinnedAssetAndUpdate(Asset);
	RulesBody->SetRelativeTransform(Main->GetRelativeTransform());
	RulesBody->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	RulesBody->SetVisibility(false);
	RulesBody->RegisterComponent();
	Rules = NewObject<UStridesRiderRig>(this, TEXT("RulesRig"));
	Rules->RegisterComponent();
	if (!Rules->Init(RulesBody, Err)) return false;
	// Étape A : à pied, la cavalière est posée par la marche du web (plus de pose montée jouée en boucle).
	if (!MountedOn) SetFootRules(true);
	return true;
}

void AStridesRider::AttachPartsTo(USkinnedMeshComponent* Leader, bool bLeaderBounds)
{
	for (USkeletalMeshComponent* Part : MeshParts)
	{
		Part->AttachToComponent(Leader, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
		Part->SetLeaderPoseComponent(Leader, true);
		Part->bUseBoundsFromLeaderPoseComponent = bLeaderBounds;
		Part->InvalidateCachedBounds();
		Part->UpdateBounds();
		Part->MarkRenderTransformDirty();
	}
}

// À pied avec la marche du web : clip coupé, maillage posé visible (debout, pieds au sol) et meneur des vêtements.
void AStridesRider::SetFootRules(bool bOn)
{
	if (bOn == bFootRules || !RulesBody || !Rules || !Rules->IsReady()) return;
	bFootRules = bOn;
	USkeletalMeshComponent* Main = GetMesh();
	if (bOn)
	{
		Rules->RestartWalk();
		bHasWalkHeading = false;
		WalkTurnRate = 0;
		Main->Stop();
		Main->SetVisibility(false);
		RulesBody->SetRelativeTransform(Rules->MeshOnFoot(GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()));
		RulesBody->SetVisibility(true);
		AttachPartsTo(RulesBody, true);
		StepFoot(0.f);
	}
	else if (!bRulesActive)
	{
		AttachPartsTo(Main, false);
		RulesBody->SetVisibility(false);
		Main->SetVisibility(true);
	}
}

// Une image à pied (human.js update) : vitesse au sol, cap et taux de rotation filtré (0,6 / 0,4), repère du monde des
// pieds posés. Convention du web : x = −Y Unreal, z = X Unreal (m), cap h = −lacet (l'avant (sin h, cos h) du web est
// l'axe X de l'acteur), comme UStridesRiderRig::SeatToUnreal.
void AStridesRider::StepFoot(float Dt)
{
	const FVector P = GetActorLocation();
	const double H = -FMath::DegreesToRadians((double)GetActorRotation().Yaw);
	if (Dt > 0 && bHasWalkHeading)
	{
		const double Dh = FMath::UnwindRadians(H - LastWalkHeading);
		WalkTurnRate = WalkTurnRate * 0.6 + (Dh / Dt) * 0.4;
	}
	LastWalkHeading = H;
	bHasWalkHeading = true;
	WalkClock += Dt;
	strides::rider::WalkWorld W;
	W.has = true;
	W.x = -P.Y / 100.0;
	W.z = P.X / 100.0;
	W.h = H;
	W.s = 1;
	Rules->StepOnFoot(GetVelocity().Size2D() / 100.0, WalkTurnRate, W, Dt, WalkClock);
}

bool AStridesRider::RulesReady() const
{
	const UStridesHorseTack* Tack = MountedOn ? MountedOn->HorseTack() : nullptr;
	return Rules && Rules->IsReady() && Tack && Tack->IsReady();
}

// En selle avec la règle : clips cuits coupés, maillage posé visible et meneur des vêtements ; à pied : l'inverse.
void AStridesRider::SetRulesActive(bool bOn)
{
	if (bOn == bRulesActive || !RulesBody) return;
	bRulesActive = bOn;
	USkeletalMeshComponent* Main = GetMesh();
	UStridesHorseTack* Tack = MountedOn ? MountedOn->HorseTack() : nullptr;
	if (bOn)
	{
		bFootRules = false;
		Rules->ResetRide();
		Main->Stop();
		Main->SetVisibility(false);
		RulesBody->SetRelativeTransform(Rules->MeshInSeat());
		RulesBody->SetVisibility(true);
		// Vêtements rattachés au maillage posé : un suiveur lit les os du meneur dans SON propre repère de composant.
		// Bornes : un suiveur d'un UPoseableMeshComponent garde les bornes de SA pose de référence (cavalière debout) ; la
		// queue de cheval, les yeux, les sourcils et les cils, petits et placés à la tête, ont alors leurs bornes 75 à 100 cm
		// au-dessus de la tête assise et le rendu les écarte (hors du champ). Ils prennent les bornes du maillage posé
		// (mesuré par Strides.Monte.EnJeu).
		AttachPartsTo(RulesBody, true);
		// Après le cheval (déplacement de l'acteur) et sa sellerie (siège S de l'image) : sinon la cavalière est posée sur le
		// siège de l'image précédente (constaté au galop : 7 cm de retard). La sellerie tique en TG_PostUpdateWork (après
		// l'animation du cheval) : le moteur repousse donc le tick de la cavalière dans ce groupe. En fin d'image, l'acteur
		// est sur le siège de l'image (écart nul, Strides.Monte.EnJeu) ; un relevé fait plus tôt dans l'image (tick d'un
		// autre acteur en TG_PrePhysics, comme AStridesShots) voit encore la cavalière de l'image précédente.
		if (Tack) AddTickPrerequisiteComponent(Tack);
		if (MountedOn) AddTickPrerequisiteActor(MountedOn);
	}
	else
	{
		AttachPartsTo(Main, false);  // bornes propres, comme le jeu par défaut
		RulesBody->SetVisibility(false);
		Main->SetVisibility(true);
		if (Tack) RemoveTickPrerequisiteComponent(Tack);
		if (MountedOn) RemoveTickPrerequisiteActor(MountedOn);
	}
}

void AStridesRider::UpdateMountedAnimation()
{
	if (!MountedOn || !GetMesh()->GetSkeletalMeshAsset()) return;
	const bool bJumping = MountedOn->IsJumping();
	const int32 Gait = MountedOn->GaitIndex;
	if (bJumping == bLastAnimationJumping && (bJumping || Gait == LastAnimationGait)) return;
	UAnimationAsset* Next = bJumping
		? (MountedOn->SpeedMS >= 7.f ? JumpGallopAnimation.Get() : JumpCanterAnimation.Get())
		: (GaitAnimations.IsValidIndex(Gait) ? GaitAnimations[Gait].Get() : nullptr);
	if (Next)
	{
		GetMesh()->PlayAnimation(Next, !bJumping);
		GetMesh()->SetPlayRate(1.f);
	}
	LastAnimationGait = Gait;
	bLastAnimationJumping = bJumping;
}

void AStridesRider::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	if (NewController) NewController->SetControlRotation(FRotator(0, GetActorRotation().Yaw, 0));
}

bool AStridesRider::HorseInReach() const
{
	if (MountedOn || !GetWorld()) return false;
	for (TActorIterator<AStridesHorse> It(GetWorld()); It; ++It)
		if (!It->IsHidden() && FVector::Dist2D(It->GetActorLocation(), GetActorLocation()) < 300.0) return true;
	return false;
}

bool AStridesRider::TryMount(APlayerController* PC)
{
	if (MountedOn) return false;
	AStridesHorse* Best = nullptr;
	double BestD = 300.0;  // cm
	for (TActorIterator<AStridesHorse> It(GetWorld()); It; ++It)
	{
		if (It->IsHidden()) continue;  // jalon J3b : cheval embarqué dans le camion
		const double D = FVector::Dist2D(It->GetActorLocation(), GetActorLocation());
		if (D < BestD) { BestD = D; Best = *It; }
	}
	if (!Best) return false;
	MountedOn = Best;
	Best->Rider = this;
	GetCharacterMovement()->DisableMovement();
	SetActorEnableCollision(false);
	MountFrom = GetActorTransform();
	MountT = 0.f;
	LastAnimationGait = INDEX_NONE;
	bLastAnimationJumping = false;
	if (RulesReady()) SetRulesActive(true);
	else
	{
		// Étape A : plus de repli silencieux sur les clips cuits (pose figée, mal accordée à la selle).
		if (Rules) UE_LOG(LogTemp, Error, TEXT("Strides cavalière : règles de monte non prêtes (règle %s, sellerie %s) : repli sur les clips cuits"),
			Rules->IsReady() ? TEXT("prête") : TEXT("absente"), MountedOn && MountedOn->HorseTack() && MountedOn->HorseTack()->IsReady() ? TEXT("prête") : TEXT("absente"));
		if (bFootRules) { bFootRules = false; AttachPartsTo(GetMesh(), false); RulesBody->SetVisibility(false); GetMesh()->SetVisibility(true); }
		UpdateMountedAnimation();
	}
	if (PC) PC->Possess(Best);
	return true;
}

void AStridesRider::Dismount(APlayerController* PC)
{
	AStridesHorse* H = MountedOn;
	if (!H || H->IsJumping()) return;
	SetRulesActive(false);
	// Plus d'appel au parcours : l'épreuve lit à chaque image si le cavalier est en selle (AStridesHorse::RunFrame) et
	// élimine à tout moment du parcours, avant le départ compris (courses.js:329).
	MountedOn = nullptr;
	H->Rider = nullptr;
	H->Halt();
	DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	// Côté montoir : gauche du cheval (−Y local Unreal), 0,9 m du flanc, au sol.
	const FVector Left = -H->GetActorRightVector();
	SetActorLocationAndRotation(H->GetActorLocation() + Left * 120.0 + FVector(0, 0, 90), H->GetActorRotation());
	SetActorEnableCollision(true);
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	MountT = -1.f;
	LastAnimationGait = INDEX_NONE;
	bLastAnimationJumping = false;
	if (GaitAnimations.IsValidIndex(0) && GaitAnimations[0]) GetMesh()->PlayAnimation(GaitAnimations[0], true);
	// Étape A : à pied, de nouveau la marche du web (human.js dismount : nouvelle pose, sans lissage à la première image).
	SetFootRules(true);
	if (PC) PC->Possess(this);
}

void AStridesRider::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!MountedOn)
	{
		if (bFootRules)
		{
			StepFoot(Dt);
			// Bornes des suiveurs reprises au maillage posé (comme en selle, voir plus bas).
			for (USkeletalMeshComponent* Part : MeshParts)
			{
				Part->InvalidateCachedBounds();
				Part->UpdateBounds();
				Part->MarkRenderTransformDirty();
			}
		}
#if !UE_BUILD_SHIPPING
		WriteAnimLog(Dt);
#endif
		return;
	}
#if !UE_BUILD_SHIPPING
	ON_SCOPE_EXIT { WriteAnimLog(Dt); };
#endif
	if (bRulesActive)
	{
		// Règles de monte : pose de la règle à chaque image, cavalière posée au siège S de la sellerie (sans inclinaison
		// globale : le buste suit la règle).
		Rules->StepFromHorse(MountedOn, Dt);
		const FTransform RulesSeat = MountedOn->HorseTack()->SeatWorld();
		if (MountT >= 0.f && MountT < 0.8f)
		{
			MountT += Dt;
			FTransform T;
			T.Blend(MountFrom, RulesSeat, FMath::SmoothStep(0.f, 1.f, FMath::Min(1.f, MountT / 0.8f)));
			SetActorTransform(T);
		}
		else SetActorTransform(RulesSeat);
		// Bornes des suiveurs reprises au maillage posé à chaque image : un UPoseableMeshComponent ne les rafraîchit pas (le
		// cache des bornes locales d'un suiveur n'est invalidé que par un meneur USkeletalMeshComponent).
		for (USkeletalMeshComponent* Part : MeshParts)
		{
			Part->InvalidateCachedBounds();
			Part->UpdateBounds();
			Part->MarkRenderTransformDirty();
		}
		return;
	}
	UpdateMountedAnimation();
	FTransform Seat = MountedOn->SeatTransform();
	// La forme du cavalier est déjà en pose montée. Une inclinaison globale
	// légère accompagne la vitesse ; au saut elle avance le buste avec le cheval.
	const float LeanDeg = MountedOn->IsJumping() ? -14.f : FMath::GetMappedRangeValueClamped(FVector2D(5.f, 8.f), FVector2D(0.f, -5.f), MountedOn->SpeedMS);
	Seat.ConcatenateRotation(FQuat(FRotator(LeanDeg, 0.f, 0.f)));
	if (MountedOn->IsJumping()) Seat.AddToTranslation(MountedOn->GetActorForwardVector() * 8.f + FVector(0, 0, 4.f));
	if (MountT >= 0.f && MountT < 0.8f)
	{
		MountT += Dt;
		const float K = FMath::SmoothStep(0.f, 1.f, FMath::Min(1.f, MountT / 0.8f));
		FTransform T;
		T.Blend(MountFrom, Seat, K);
		SetActorTransform(T);
	}
	else SetActorTransform(Seat);
}
