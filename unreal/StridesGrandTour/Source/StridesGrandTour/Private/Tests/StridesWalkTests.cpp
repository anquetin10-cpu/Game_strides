// Étape A (animations du personnage) : Strides.Rider.Marche, la cavalière À PIED dans un monde qui tique, déplacée de façon
// continue sur un sol (vitesse et cap qui suivent la consigne avec l'accélération du web, pas de téléportation ; le
// CharacterMovement réel est joué en paquet), posée par la marche du web (StridesCore/HumanLocomotion) sur le maillage posé. Scénario de 60 images/s : repos 1,5 s, marche 1,69 m/s (vitesse du web au clavier avec la touche de pas,
// player.js:631) 5 s en ligne droite puis 3 s en virant, course 5,4 m/s (clavier du web) 4 s, arrêt 2 s, pivot sur place.
// Mesures sur les os du maillage rendu (espace monde), avec les seuils de l'étape A :
//  - opposition bras / jambes ≥ 95 % des images de marche (avance main gauche − main droite et pied gauche − pied droit de
//    signes contraires ; images au croisement des pieds ou des mains exclues) ; en course, corrélation < −0,5 ;
//  - aucune pose figée de plus de 0,5 s en mouvement (aucun os de bras ni de jambe ne bouge de plus de 1 cm, repère de l'acteur) ;
//  - glissement d'un pied posé ≤ 2 cm (point d'appui le plus bas, talon ou tête du métatarse, cumulé sur l'appui) ;
//  - transitions : déplacement d'un os d'une image à l'autre, repère de l'acteur, au-delà de ce qu'un pied en suspension
//    parcourt (10 cm + 2,5 × v × dt) ≤ 8 cm (résiduel à l'arrêt et au départ, choix A1).
// Les deux réglages (-StridesPieds=stricts, défaut, et =web) sont mesurés ; seuls les pieds stricts doivent tenir 2 cm.
#include "Misc/AutomationTest.h"
#include "Components/CapsuleComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/CommandLine.h"
#include "StridesRider.h"
#include "StridesRiderRig.h"

namespace StridesWalkTest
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
struct FCommandLineScope
{
	FString Saved;
	explicit FCommandLineScope(const FString& Extra) : Saved(FCommandLine::Get()) { FCommandLine::Set(*(Saved + TEXT(" ") + Extra)); }
	~FCommandLineScope() { FCommandLine::Set(*Saved); }
};
struct FMeasure
{
	int32 WalkFrames = 0, Opposed = 0, Ambiguous = 0, RunFrames = 0, FootDecided = 0, FootOpp = 0;
	FString JumpAt;
	double Sxy = 0, Sxx = 0, Syy = 0, Frozen = 0, LongestFrozen = 0, MaxSlide = 0, MaxJump = 0, MaxSpeed = 0, WalkSpeedSum = 0;
	FString Text(const TCHAR* Name) const
	{
		const int32 Dec = WalkFrames - Ambiguous;
		return FString::Printf(TEXT("%s : marche %d images, opposition mains / genoux %.1f %% (%d / %d, %d au croisement), mains / pieds %.1f %% ; course %d images, corrélation mains / genoux %.2f ; pose figée max %.3f s ; glissement d'un pied posé %.2f cm ; saut d'os au-delà d'un pied en suspension %.2f cm (%s) ; vitesse max %.2f m/s"),
			Name, WalkFrames, Dec ? 100.0 * Opposed / Dec : 0.0, Opposed, Dec, Ambiguous, FootDecided ? 100.0 * FootOpp / FootDecided : 0.0, RunFrames, Corr(), LongestFrozen, MaxSlide, MaxJump, *JumpAt, MaxSpeed);
	}
	double Corr() const { return Sxx > 0 && Syy > 0 ? Sxy / FMath::Sqrt(Sxx * Syy) : 0; }
	double Pct() const { const int32 Dec = WalkFrames - Ambiguous; return Dec ? 100.0 * Opposed / Dec : 0.0; }
};

// Un parcours : renvoie les mesures. Speeds et durées du scénario (m/s, s), direction tournant pendant le virage.
bool RunWalk(FAutomationTestBase& T, const TCHAR* Option, FMeasure& Out)
{
	FTestWorld W(TEXT("StridesWalkTest"));
	if (!T.TestNotNull(TEXT("monde de test"), W.World) || !T.TestTrue(TEXT("monde commencé"), W.Begin())) return false;
	AStaticMeshActor* Floor = W.World->SpawnActor<AStaticMeshActor>(FVector(0, 0, -50), FRotator::ZeroRotator);
	UStaticMeshComponent* FM = Floor ? Floor->GetStaticMeshComponent() : nullptr;
	if (!T.TestNotNull(TEXT("sol"), FM)) return false;
	FM->SetMobility(EComponentMobility::Movable);
	FM->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	FM->SetWorldScale3D(FVector(400, 400, 1));  // 400 m de côté, dessus à z = 0
	FM->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	FM->SetCollisionResponseToAllChannels(ECR_Block);
	AStridesRider* Rider = nullptr;
	{
		FCommandLineScope Cl(FString(TEXT("-StridesRider=regles ")) + Option);
		Rider = W.World->SpawnActor<AStridesRider>(FVector(0, 0, 90), FRotator::ZeroRotator);
	}
	if (!T.TestNotNull(TEXT("cavalière"), Rider)) return false;
	UStridesRiderRig* Rig = Rider->RulesRig();
	UPoseableMeshComponent* RB = Rider->RulesMesh();
	if (!T.TestNotNull(TEXT("règle"), Rig) || !T.TestNotNull(TEXT("maillage posé"), RB)) return false;
	T.TestTrue(FString::Printf(TEXT("%s : à pied, marche du web sur le maillage posé, maillage du jeu caché"), Option), Rider->FootRulesActive() && RB->IsVisible() && !Rider->GetMesh()->IsVisible());
	UCharacterMovementComponent* M = Rider->GetCharacterMovement();
	M->bRunPhysicsWithNoController = true;
	// Contrôleur comme en jeu (l'entrée de déplacement est consommée par le pion contrôlé).
	APlayerController* PC = W.World->SpawnActor<APlayerController>();
	if (!T.TestNotNull(TEXT("contrôleur"), PC)) return false;
	PC->Possess(Rider);
	RB->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	struct FPhase { double Dur, Speed, Yaw0, Yaw1; };
	const FPhase Plan[] = {{1.5, 0, 0, 0}, {5, 1.69, 0, 0}, {3, 1.69, 0, 120}, {4, 5.4, 120, 120}, {2, 0, 120, 120}, {1.5, 0.05, 120, 300}};
	const float Dt = 1.f / 60.f;
	const TCHAR* Pts[] = {TEXT("hand_l"), TEXT("hand_r"), TEXT("lowerarm_l"), TEXT("lowerarm_r"), TEXT("calf_l"), TEXT("calf_r"), TEXT("foot_l"), TEXT("foot_r")};
	TArray<FVector> Prev;
	bool bHasPrev = false, WasLk[2] = {false, false};
	int32 LastPt[2] = {-1, -1};
	FVector LastC[2];
	double Slide[2] = {0, 0};
	int32 Frame = 0;
	double Speed = 0;
	// Posée au sol (bas de la capsule à z = 0), mouvement du CharacterMovement coupé (voir plus bas).
	Rider->SetActorLocation(FVector(0, 0, Rider->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()));
	M->SetMovementMode(MOVE_None);
	for (const FPhase& Ph : Plan)
	{
		const int32 N = FMath::RoundToInt(Ph.Dur / Dt);
		for (int32 I = 0; I < N; I++)
		{
			const double Yaw = FMath::Lerp(Ph.Yaw0, Ph.Yaw1, (I + 1.0) / N);
			// Déplacement continu (pas de téléportation) : vitesse qui suit la consigne avec l'accélération du web (14 m/s² en
			// montée, 18 en descente, human.js move), cap tourné vers la consigne à 540°/s (RotationRate du jeu). Le
			// CharacterMovement est mis en MOVE_None pour garder cette vitesse (sans contrôleur joueur dans ce monde de test,
			// il ne consomme pas l'entrée) ; la cavalière lit sa vitesse par GetVelocity, comme en jeu.
			{
				const double Target = Ph.Speed > 0.06 ? Ph.Speed : 0.0;
				const double Acc = Target > Speed ? 14 : 18;
				Speed += FMath::Clamp(Target - Speed, -Acc * Dt, Acc * Dt);
				const double CurYaw = Rider->GetActorRotation().Yaw;
				const double NewYaw = CurYaw + FMath::Clamp(FMath::FindDeltaAngleDegrees(CurYaw, Yaw), -540.0 * Dt, 540.0 * Dt);
				Rider->SetActorRotation(FRotator(0, NewYaw, 0));
				const FVector Vel = FRotator(0, NewYaw, 0).Vector() * Speed * 100.0;
				M->Velocity = Vel;
				Rider->SetActorLocation(Rider->GetActorLocation() + Vel * Dt);
			}
			GFrameCounter++;
			W.World->Tick(LEVELTICK_All, Dt);
			const double V = Rider->GetVelocity().Size2D() / 100.0;
			Out.MaxSpeed = FMath::Max(Out.MaxSpeed, V);
			const FTransform A = Rider->GetActorTransform();
			const FVector F = A.GetUnitAxis(EAxis::X);
			const FTransform C = RB->GetComponentTransform();
			const FVector HL = RB->GetBoneLocation(TEXT("hand_l"), EBoneSpaces::WorldSpace), HR = RB->GetBoneLocation(TEXT("hand_r"), EBoneSpaces::WorldSpace);
			const FVector FL = RB->GetBoneLocation(TEXT("foot_l"), EBoneSpaces::WorldSpace), FR = RB->GetBoneLocation(TEXT("foot_r"), EBoneSpaces::WorldSpace);
			const FVector KL = RB->GetBoneLocation(TEXT("calf_l"), EBoneSpaces::WorldSpace), KR = RB->GetBoneLocation(TEXT("calf_r"), EBoneSpaces::WorldSpace);
			// Jambe = cuisse (genou, os calf) : le bras gauche avance avec la jambe droite ; pieds relevés à part.
			const double Dh = FVector::DotProduct(HL - HR, F) / 100.0, Df = FVector::DotProduct(KL - KR, F) / 100.0;
			const double Dp = FVector::DotProduct(FL - FR, F) / 100.0;
			if (V > 0.5 && V < 2.2)
			{
				Out.WalkFrames++;
				if (FMath::Abs(Df) < 0.05 || FMath::Abs(Dh) < 0.03) Out.Ambiguous++;
				else if (Dh * Df < 0) Out.Opposed++;
				if (FMath::Abs(Dp) >= 0.05 && FMath::Abs(Dh) >= 0.03) Out.FootDecided++, Out.FootOpp += Dh * Dp < 0;
			}
			else if (V >= 2.2)
			{
				Out.RunFrames++;
				Out.Sxy += Dh * Df, Out.Sxx += Dh * Dh, Out.Syy += Df * Df;
			}
			TArray<FVector> Cur;
			for (const TCHAR* P : Pts) Cur.Add(A.InverseTransformPosition(RB->GetBoneLocation(P, EBoneSpaces::WorldSpace)));
			if (bHasPrev && ++Frame > 30)  // 0,5 s de mise en place (pose initiale, cavalière posée au sol)
			{
				double Mx = 0;
				for (int32 K = 0; K < Cur.Num(); K++) Mx = FMath::Max(Mx, (Cur[K] - Prev[K]).Size());
				// Saut d'os : au-delà de ce qu'un pied en suspension parcourt (10 cm + 2,5 × v × dt).
				const double Ex = Mx - (10.0 + 250.0 * V * Dt);
				if (Ex > Out.MaxJump)
				{
					Out.MaxJump = Ex;
					int32 Wk = 0;
					for (int32 K = 1; K < Cur.Num(); K++)
						if ((Cur[K] - Prev[K]).Size() > (Cur[Wk] - Prev[Wk]).Size()) Wk = K;
					Out.JumpAt = FString::Printf(TEXT("image %d, %.2f m/s, os %s"), Frame, V, Pts[Wk]);
				}
				if (V > 0.3 && Mx < 1.0) Out.Frozen += Dt;
				else Out.Frozen = 0;
				Out.LongestFrozen = FMath::Max(Out.LongestFrozen, Out.Frozen);
			}
			Prev = Cur;
			bHasPrev = true;
			const strides::rider::HumanLocomotion* Wk = Rig->Walk();
			for (int32 S = 0; S < 2; S++)
			{
				const bool bLk = Wk && Wk->targets().locked[S] && Wk->targets().stance[S];
				const FVector He = C.TransformPosition(Rig->HeelPoint(S)), Ba = C.TransformPosition(Rig->BallPoint(S));
				const int32 Pt = Ba.Z < He.Z ? 1 : 0;
				const FVector Cp = Pt ? Ba : He;
				if (bLk && WasLk[S] && LastPt[S] == Pt)
				{
					Slide[S] += FVector::Dist2D(Cp, LastC[S]);
					Out.MaxSlide = FMath::Max(Out.MaxSlide, Slide[S]);
				}
				else if (!bLk) Slide[S] = 0;
				LastC[S] = Cp;
				LastPt[S] = Pt;
				WasLk[S] = bLk;
			}
		}
	}
	return true;
}
}  // namespace StridesWalkTest

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStridesWalkTest, "Strides.Rider.Marche", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FStridesWalkTest::RunTest(const FString&)
{
	using namespace StridesWalkTest;
	FMeasure Strict, Web;
	if (!RunWalk(*this, TEXT("-StridesPieds=stricts"), Strict)) return false;
	if (!RunWalk(*this, TEXT("-StridesPieds=web"), Web)) return false;
	AddInfo(Strict.Text(TEXT("pieds stricts")));
	AddInfo(Web.Text(TEXT("web exact")));
	for (const FMeasure* Mm : {&Strict, &Web})
	{
		const TCHAR* Nm = Mm == &Strict ? TEXT("pieds stricts") : TEXT("web exact");
		TestTrue(FString::Printf(TEXT("%s : vitesse lue par GetVelocity jusqu'à la course (%.2f m/s)"), Nm, Mm->MaxSpeed), Mm->MaxSpeed > 5.0);
		TestTrue(FString::Printf(TEXT("%s : images de marche mesurées (%d)"), Nm, Mm->WalkFrames), Mm->WalkFrames > 300);
		TestTrue(FString::Printf(TEXT("%s : opposition bras / jambes à la marche %.1f %% (≥ 95 %%)"), Nm, Mm->Pct()), Mm->Pct() >= 95);
		TestTrue(FString::Printf(TEXT("%s : pose figée la plus longue en mouvement %.3f s (≤ 0,5 s)"), Nm, Mm->LongestFrozen), Mm->LongestFrozen <= 0.5);
	}
	// Pieds stricts (défaut du jeu) ; le web exact est relevé (AddInfo).
	TestTrue(FString::Printf(TEXT("pieds stricts : course, corrélation mains / genoux %.2f (< −0,5)"), Strict.Corr()), Strict.Corr() < -0.5);
	// Résiduel connu (plan.md, choix A1) : à l'arrêt et au départ, pas forcé du web et pied qui se repose ; borne 8 cm.
	TestTrue(FString::Printf(TEXT("pieds stricts : transitions, %.2f cm au-delà d'un pied en suspension (≤ 8 cm)"), Strict.MaxJump), Strict.MaxJump <= 8);
	TestTrue(FString::Printf(TEXT("pieds stricts : glissement d'un pied posé %.2f cm (≤ 2 cm)"), Strict.MaxSlide), Strict.MaxSlide <= 2.0);
	TestTrue(FString::Printf(TEXT("pieds stricts glissent moins que le web exact (%.2f < %.2f cm)"), Strict.MaxSlide, Web.MaxSlide), Strict.MaxSlide < Web.MaxSlide);
	return true;
}

// Étape A : Strides.Rider.BassinVivant, l'écart volontaire « bassin vivant » en selle (-StridesBassin=vivant, choix A2) dans
// un monde qui tique, au pas, au trot et au galop : le bassin reçoit une rotation (non nulle en mouvement, nulle à
// l'arrêt), bornée par les amplitudes du choix A2 ; la cavalière reste sur le siège de la sellerie (écart nul en fin
// d'image) ; pieds et mains restent sur les cibles de la règle (les deux os par membre les rejoignent ; leur correction
// reste ≤ 2 cm) ; avec -StridesBassin=web, aucune rotation ajoutée.
#include "StridesHorse.h"
#include "StridesHorseTack.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStridesLivelyPelvisTest, "Strides.Rider.BassinVivant", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FStridesLivelyPelvisTest::RunTest(const FString&)
{
	using namespace StridesWalkTest;
	for (const TCHAR* Opt : {TEXT("-StridesBassin=vivant"), TEXT("-StridesBassin=web")})
	{
		const bool bLively = FString(Opt).EndsWith(TEXT("vivant"));
		FTestWorld W(TEXT("StridesLivelyPelvisTest"));
		if (!TestTrue(TEXT("monde commencé"), W.Begin())) return false;
		AStridesHorse* Horse = nullptr;
		AStridesRider* Rider = nullptr;
		{
			FCommandLineScope Cl(FString(TEXT("-StridesRider=regles ")) + Opt);
			Horse = W.World->SpawnActor<AStridesHorse>(FVector::ZeroVector, FRotator::ZeroRotator);
			Rider = W.World->SpawnActor<AStridesRider>(FVector(0, -150, 90), FRotator::ZeroRotator);
		}
		if (!TestNotNull(TEXT("cheval"), Horse) || !TestNotNull(TEXT("cavalière"), Rider) || !TestNotNull(TEXT("règle"), Rider->RulesRig())) return false;
		TestEqual(FString::Printf(TEXT("%s : option lue au BeginPlay"), Opt), Rider->RulesRig()->LivelyPelvis(), bLively);
		Horse->BodyMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		if (!TestTrue(TEXT("montée"), Rider->TryMount(nullptr))) return false;
		const float Dt = 1.f / 60.f;
		struct FG { const TCHAR* Name; double Speed; double Stick; double MaxDeg; };
		// Commande comme le clavier du web (pas 0,25, trot 0,5, galop 1) ; amplitudes du choix A2 en borne d'angle total (°).
		const FG Gaits[] = {{TEXT("pas"), 1.5, 0.25, 5.5}, {TEXT("trot"), 3.5, 0.5, 3.0}, {TEXT("galop"), 7.0, 1.0, 5.0}};
		for (const FG& G : Gaits)
		{
			Horse->PlaceAt(0, 0, 0, G.Speed);
			double MaxDeg = 0, MaxIK = 0, MaxGap = 0;
			for (int32 F = 0; F < 180; F++)
			{
				Horse->SetMoveInput(FVector2D(0, G.Stick), true);
				GFrameCounter++;
				W.World->Tick(LEVELTICK_All, Dt);
				if (F < 90) continue;
				const strides::rider::Quat& Q = Rider->RulesRig()->LastPelvisDelta();
				MaxDeg = FMath::Max(MaxDeg, FMath::RadiansToDegrees(2 * FMath::Acos(FMath::Min(1.0, FMath::Abs(Q.w)))));
				MaxIK = FMath::Max(MaxIK, Rider->RulesRig()->LastIKCorrection());
				MaxGap = FMath::Max(MaxGap, (Rider->GetActorLocation() - Horse->HorseTack()->SeatWorld().GetLocation()).Size());
			}
			AddInfo(FString::Printf(TEXT("%s, %s : vitesse %.2f m/s, rotation ajoutée au bassin max %.2f°, correction deux os %.2f cm, écart au siège %.4f cm"), Opt, G.Name, Horse->SpeedMS, MaxDeg, MaxIK, MaxGap));
			if (bLively) TestTrue(FString::Printf(TEXT("vivant, %s : bassin tourné (%.2f°, ≤ %.1f°)"), G.Name, MaxDeg, G.MaxDeg), MaxDeg > 0.3 && MaxDeg <= G.MaxDeg);
			else TestTrue(FString::Printf(TEXT("web, %s : aucune rotation ajoutée (%.4f°)"), G.Name, MaxDeg), MaxDeg < 1e-6);
			TestTrue(FString::Printf(TEXT("%s, %s : pieds et mains sur les cibles (correction des deux os %.2f cm ≤ 2 cm)"), Opt, G.Name, MaxIK), MaxIK <= 2.0);
			TestTrue(FString::Printf(TEXT("%s, %s : sur le siège (écart %.4f cm)"), Opt, G.Name, MaxGap), MaxGap <= 1e-3);
		}
	}
	return true;
}
