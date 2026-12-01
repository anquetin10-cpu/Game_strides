// Jalon J4 (boucle produit, unreal/docs/livraison/plan.md) : épreuves des missions cross et derby dans le moteur,
// pilotées par les entrées du joueur (touches passées au contrôleur par FeedKey : E, Espace, Z, Q, D, Maj).
//  - Strides.Events.Cross : mission « cross » acceptée → épreuve lancée par le directeur du monde ; objectif et GPS du web ;
//    arrivée au départ → dialogue de Paul fermé par E → compte à rebours (cheval bloqué) → tableau du cross ; les dix
//    obstacles fixes de Saint-Gatien sautés par le cœur du cheval (Espace en bonne zone) et jugés par les obstacles du
//    cœur (course « xc ») ; arrivée → mission payée (320 € + pourboire 5★) et réputation.
//  - Strides.Events.CrossRefusals : trois refus au trot devant le 1 → éliminé (« 3e refus sur le même obstacle ») →
//    mission échouée, rien payé, offre rendue.
//  - Strides.Events.Derby : mission « derby » → piste, dialogue de Victor, stalles (cheval placé, 5 adversaires
//    affichés), compte à rebours, course au clavier (Z tenu, Maj par à-coups, direction suivie au clavier) ; adversaires
//    déplacés par le cœur (PathAI) ; arrivée, place, dotation au prorata, réputation.
// Ce n'est NI l'autopilote (F8) NI une partie jouée à la main : la partie par entrées système (paquet) le complète.
#include "Misc/AutomationTest.h"
#include "StridesCore/SaveGame.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Engine/Canvas.h"
#include "Kismet/GameplayStatics.h"
#include "StridesActivityPost.h"
#include "StridesCore/Epreuves.h"
#include "StridesCore/CsoHorse.h"
#include "StridesCourse.h"
#include "StridesCourseAids.h"
#include "StridesDataSubsystem.h"
#include "StridesFence.h"
#include "StridesHorse.h"
#include "StridesHUD.h"
#include "StridesPlayerController.h"
#include "StridesProgressionSubsystem.h"
#include "StridesRider.h"
#include "StridesRivalHorse.h"
#include "StridesSaveSubsystem.h"
#include "StridesTouchControls.h"
#include "Blueprint/UserWidget.h"
#include "StridesUnits.h"
#include "StridesWorldDirector.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace StridesEventsTest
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
	~FTestWorld()
	{
		GI->Shutdown();
		if (World)
		{
			GEngine->DestroyWorldContext(World);
			World->DestroyWorld(false);
		}
		GI->RemoveFromRoot();
	}
};

struct FGame
{
	AStridesCourse* Course = nullptr;
	AStridesHorse* Horse = nullptr;
	AStridesPlayerController* PC = nullptr;
	AStridesRider* Rider = nullptr;
	AStridesWorldDirector* Dir = nullptr;
	double Acc = 0;
	bool Make(UWorld* World, const UStridesDataSubsystem& Data)
	{
		Course = World->SpawnActor<AStridesCourse>();
		strides::CourseDesign D = Data.PoleCourse();
		D.x += Data.PoleArena.X;
		D.z += Data.PoleArena.Y;
		Course->Build(D, Data);
		// Poteau « Chrono » (le contrôleur trouve l'acteur du parcours par lui, comme en jeu).
		const strides::CsoActivity* A = Data.CsoActivity();
		if (!A) return false;
		AStridesActivityPost* Post = World->SpawnActor<AStridesActivityPost>();
		Post->Setup(*A, Course);
		Horse = World->SpawnActor<AStridesHorse>();
		Horse->Course = Course;
		Horse->PlaceAt(-104, 168, 0.35, 0);
		PC = World->SpawnActor<AStridesPlayerController>();
		Rider = World->SpawnActor<AStridesRider>(Horse->GetActorLocation() + FVector(0, 0, 90), FRotator::ZeroRotator);
		if (!PC || !Rider || !Rider->TryMount(PC) || PC->GetPawn() != Horse) return false;
		PC->SetViewCssForTest(FVector2D(844, 390));
		Dir = World->SpawnActor<AStridesWorldDirector>();
		if (!Dir) return false;
		Dir->PoleCourse = Course;
		return true;
	}
	// Une image du jeu : commandes, cheval (épreuve comprise), directeur du monde toutes les 0,25 s.
	void Frame()
	{
		PC->StepCommands(1.0 / 30);
		Horse->Tick(1.0 / 30);
		Acc += 1.0 / 30;
		if (Acc >= 0.25) { Acc = 0; Dir->Tick(0.3f); }
	}
	void Key(const TCHAR* Code, bool bDown) { PC->FeedKey(Code, bDown, false); }
	void Tap(const TCHAR* Code)
	{
		Key(Code, true);
		Frame();
		Key(Code, false);
		Frame();
	}
	const strides::EventRun* Ev() const { return Course->Event(); }
};

void PrepCareer(UStridesProgressionSubsystem* P, std::initializer_list<const TCHAR*> Done)
{
	TArray<FString> C;
	for (const TCHAR* D : Done) C.Add(D);
	P->Restore(1000, 2000, FString(), C);
}
const std::initializer_list<const TCHAR*> UpToFer = {TEXT("tuto"), TEXT("m1"), TEXT("m2"), TEXT("m3"), TEXT("groom"), TEXT("livraison"), TEXT("transport"), TEXT("fugueur"), TEXT("plage"), TEXT("fer")};

// Distance le long de l'axe de saut d'un obstacle du cross.
double Along(const strides::EventFence& F, double X, double Z) { return (X - F.x) * FMath::Sin(F.rot) + (Z - F.z) * FMath::Cos(F.rot); }
}  // namespace StridesEventsTest

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStridesEventsCrossTest, "Strides.Events.Cross", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FStridesEventsCrossTest::RunTest(const FString&)
{
	using namespace StridesEventsTest;
	FTestWorld W(TEXT("StridesEventsCross"));
	const UStridesDataSubsystem* Data = W.GI->GetSubsystem<UStridesDataSubsystem>();
	UStridesProgressionSubsystem* P = W.GI->GetSubsystem<UStridesProgressionSubsystem>();
	UStridesSaveSubsystem* Save = W.GI->GetSubsystem<UStridesSaveSubsystem>();
	if (!TestTrue(TEXT("sous-systèmes"), Data && P && Save && Data->Events())) return false;
	Save->SlotName = TEXT("strides_test_j4_cross");
	FGame G;
	if (!TestTrue(TEXT("jeu monté"), G.Make(W.World, *Data))) return false;
	const strides::CrossData& X = Data->Events()->cross;
	TestEqual(TEXT("10 obstacles du cross posés (course « xc »)"), G.Course->CrossFenceCount(), 10);
	for (int32 I = 0; I < G.Course->CrossFenceCount(); ++I)
	{
		AStridesFence* F = G.Course->FenceAt(G.Course->CrossFenceStart() + I);
		TestTrue(*FString::Printf(TEXT("obstacle %d : fixe, course xc"), I + 1), F && F->Course == TEXT("xc") && F->CoreObstacle().solid && F->CoreObstacle().num == I + 1);
	}
	PrepCareer(P, UpToFer);
	TestTrue(TEXT("mission « cross » acceptée (plus « À venir »)"), P->StartMission(TEXT("cross")));
	G.Dir->Tick(0.3f);
	if (!TestNotNull(TEXT("épreuve lancée par le directeur du monde"), G.Ev())) return false;
	G.Frame();
	G.Dir->Tick(0.3f);
	AddInfo(FString::Printf(TEXT("objectif « %s »"), *P->MissionStatus()));
	TestTrue(TEXT("objectif du web « Rejoins le départ du cross · … »"), P->MissionStatus().StartsWith(TEXT("Rejoins le départ du cross · ")));
	FVector2D T;
	FString L;
	TestTrue(TEXT("GPS vers le départ"), P->GuideTarget(T, L) && FVector2D::Distance(T, FVector2D(X.startX, X.startZ)) < 0.01);
	// Arrivée au départ (rayon 7 m, à cheval).
	G.Horse->PlaceAt(X.startX + 2, X.startZ, -PI / 2, 0);
	for (int32 K = 0; K < 10 && !G.Course->DialogOpen(); ++K) G.Frame();
	TestTrue(TEXT("dialogue de Paul ouvert"), G.Course->DialogOpen() && G.Course->DialogCall().args.size() == 3 && G.Course->DialogCall().args[0].s == "Paul Faure");
	TestTrue(TEXT("joueur bloqué pendant le dialogue"), G.Course->EventLocksPlayer());
	G.Tap(TEXT("KeyE"));
	TestFalse(TEXT("E : dialogue fermé"), G.Course->DialogOpen());
	// « Prends ton élan… », compte à rebours de 3 s (joueur bloqué), puis le parcours.
	int32 K = 0;
	bool bLockedCd = false;
	for (; K < 200 && G.Ev() && G.Ev()->step() != strides::EventRun::Step::XcCourse; ++K) { G.Frame(); bLockedCd |= G.Ev() && G.Ev()->step() == strides::EventRun::Step::Countdown && G.Course->EventLocksPlayer(); }
	TestTrue(TEXT("compte à rebours : joueur bloqué"), bLockedCd);
	if (!TestTrue(FString::Printf(TEXT("parcours lancé après %d images"), K), G.Ev() && G.Ev()->step() == strides::EventRun::Step::XcCourse)) return false;
	TestTrue(TEXT("chrono lancé sans ligne de départ (cross)"), G.Ev()->course().started);
	strides::CsoBoard B;
	TestTrue(TEXT("tableau du cross (accordé 110 s)"), G.Ev()->board(B) && B.ta == 110 && B.txt[1] == "/ 110 s");
	TestEqual(TEXT("objectif « Obstacle n°1 sur 10 »"), FString(UTF8_TO_TCHAR(G.Ev()->text().c_str())), FString(TEXT("Obstacle n°1 sur 10")));
	// Les dix obstacles : abord à 13 m dans l'axe au galop de concours, Espace en bonne zone (aide à l'appel du cœur).
	// Aides du cross (courses.js:188 CourseAids(game, 'xc') : pas de PARIS_COURSES.xc ni de CSO_LINE, donc pas de tracé ;
	// repère au-dessus de l'obstacle suivant et zone d'appel si l'aide au saut est « Complète »), relevées à chaque image.
	bool bAidsXc = true, bAidsSeen = false, bMark = false, bZone = false, bLine = false;
	for (const strides::EventFence& F : X.fences)
	{
		const int32 Idx = G.Course->CrossFenceStart() + F.num - 1;
		G.Horse->PlaceAt(F.x - FMath::Sin(F.rot) * 13, F.z - FMath::Cos(F.rot) * 13, F.rot, 6.2);
		bool bJ = false;
		for (K = 0; K < 300; ++K)
		{
			const strides::CsoTarget Tg = strides::csoTarget(G.Course->Obstacles(), G.Horse->CsoState(), G.Horse->JumpPower(), 0.0, true, Data->Jump(), Data->HorseParams());
			if (!bJ && G.Horse->CsoState().jumpT < 0 && Tg.index == Idx && Tg.plan.zone == strides::Zone::Good && Tg.plan.ideal <= Tg.plan.L + 0.3) { bJ = true; G.Tap(TEXT("Space")); continue; }
			G.Frame();
			if (const AStridesCourseAids* A = G.Course->CourseAids(); A && A->Active())
			{
				bAidsSeen = true;
				bAidsXc &= G.Course->AidsCourse() == TEXT("xc");
				bMark |= A->IsShown(TEXT("mark"));
				bZone |= A->IsShown(TEXT("ok")) || A->IsShown(TEXT("good"));
				bLine |= A->IsShown(TEXT("line")) || A->LineQuads() > 0;
			}
			if (bJ && G.Horse->CsoState().jumpT < 0 && Along(F, G.Horse->CsoState().x, G.Horse->CsoState().z) > 5) break;
		}
		TestTrue(*FString::Printf(TEXT("obstacle %d (%s) sauté : suivant %d, fautes %d"), F.num, UTF8_TO_TCHAR(F.kind.c_str()), G.Ev()->course().next, G.Ev()->course().faults), bJ && G.Ev()->course().next == F.num + 1);
	}
	TestTrue(TEXT("aides du cross en place pendant le parcours (course « xc »)"), bAidsSeen && bAidsXc);
	TestTrue(TEXT("aides du cross : repère au-dessus de l'obstacle suivant"), bMark);
	TestTrue(TEXT("aides du cross : zone d'appel (aide « Complète »)"), bZone);
	TestFalse(TEXT("aides du cross : pas de tracé au sol (le web n'en a pas pour 'xc')"), bLine);
	AddInfo(FString::Printf(TEXT("cross : fautes %d, refus %d, chrono %.2f s ; obstacles %s"), G.Ev()->course().faults, G.Ev()->course().refusals, G.Ev()->course().t, *FString::Join(G.Course->FenceEventLog(), TEXT(", "))));
	TestEqual(TEXT("objectif « Passe la ligne d’arrivée ! »"), FString(UTF8_TO_TCHAR(G.Ev()->text().c_str())), FString(TEXT("Passe la ligne d’arrivée !")));
	const int32 Faults = G.Ev()->course().faults;
	// Arrivée (à moins de 7 m du point d'arrivée).
	G.Horse->PlaceAt(X.finX + 2, X.finZ, -PI / 2, 2);
	for (K = 0; K < 60 && !P->ActiveMissionId.IsEmpty(); ++K) G.Frame();
	AddInfo(FString::Printf(TEXT("fin : %s"), *P->LastMessage));
	TestTrue(TEXT("mission terminée"), P->ActiveMissionId.IsEmpty() && P->CompletedMissions.Contains(TEXT("cross")));
	const int32 Pay = Faults == 0 ? 352 : 320;
	TestEqual(FString::Printf(TEXT("payée %d € (320 € %s)"), Pay, Faults == 0 ? TEXT("+ pourboire 5★") : TEXT("sans pourboire")), P->Credits, 1000 + Pay);
	TestEqual(TEXT("+350 réputation"), P->Reputation, 2350);
	TestTrue(TEXT("épreuve retirée"), G.Ev() == nullptr && !G.Course->MissionActive());
	TestTrue(TEXT("aides du cross retirées après l'épreuve"), !G.Course->CourseAids() || !G.Course->CourseAids()->Active());
	TestTrue(TEXT("derby proposé ensuite"), P->OfferLock(TEXT("derby")).IsEmpty());
	UGameplayStatics::DeleteGameInSlot(Save->SlotName, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStridesEventsCrossRefusalsTest, "Strides.Events.CrossRefusals", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FStridesEventsCrossRefusalsTest::RunTest(const FString&)
{
	using namespace StridesEventsTest;
	FTestWorld W(TEXT("StridesEventsCrossRefusals"));
	const UStridesDataSubsystem* Data = W.GI->GetSubsystem<UStridesDataSubsystem>();
	UStridesProgressionSubsystem* P = W.GI->GetSubsystem<UStridesProgressionSubsystem>();
	if (!TestTrue(TEXT("sous-systèmes"), Data && P && Data->Events())) return false;
	FGame G;
	if (!TestTrue(TEXT("jeu monté"), G.Make(W.World, *Data))) return false;
	const strides::CrossData& X = Data->Events()->cross;
	PrepCareer(P, UpToFer);
	TestTrue(TEXT("mission « cross » acceptée"), P->StartMission(TEXT("cross")));
	G.Dir->Tick(0.3f);
	G.Horse->PlaceAt(X.startX + 2, X.startZ, -PI / 2, 0);
	for (int32 K = 0; K < 20 && !G.Course->DialogOpen(); ++K) G.Frame();
	G.Tap(TEXT("KeyE"));
	for (int32 K = 0; K < 200 && G.Ev() && G.Ev()->step() != strides::EventRun::Step::XcCourse; ++K) G.Frame();
	if (!TestTrue(TEXT("parcours lancé"), G.Ev() && G.Ev()->step() == strides::EventRun::Step::XcCourse)) return false;
	// Trois présentations au trot lent (2,6 m/s) devant le tronc n° 1 : refus du cœur (obstacles.js), +20 chacun.
	const strides::EventFence& F = X.fences[0];
	FString Last;
	for (int32 R = 0; R < 3 && G.Ev(); ++R)
	{
		const int32 Before = G.Ev()->course().refusals;
		G.Horse->PlaceAt(F.x - FMath::Sin(F.rot) * 8, F.z - FMath::Cos(F.rot) * 8, F.rot, 2.6);
		for (int32 K = 0; K < 200 && G.Ev() && G.Ev()->course().refusals == Before && !G.Ev()->finished(); ++K) G.Frame();
		if (G.Ev()) AddInfo(FString::Printf(TEXT("présentation %d : refus %d, fautes %d"), R + 1, G.Ev()->course().refusals, G.Ev()->course().faults));
	}
	for (int32 K = 0; K < 30 && !P->ActiveMissionId.IsEmpty(); ++K) G.Frame();
	AddInfo(FString::Printf(TEXT("fin : %s ; obstacles %s"), *P->LastMessage, *FString::Join(G.Course->FenceEventLog(), TEXT(", "))));
	TestTrue(TEXT("mission échouée"), P->ActiveMissionId.IsEmpty() && !P->CompletedMissions.Contains(TEXT("cross")) && P->FailCount == 1);
	TestTrue(TEXT("raison du web « 3e refus sur le même obstacle : éliminé du parcours. »"), P->LastMessage.Contains(TEXT("3e refus sur le même obstacle : éliminé du parcours.")));
	TestEqual(TEXT("rien payé"), P->Credits, 1000);
	TestTrue(TEXT("offre rendue (acceptable à nouveau)"), P->OfferLock(TEXT("cross")).IsEmpty() && P->StartMission(TEXT("cross")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStridesEventsDerbyTest, "Strides.Events.Derby", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FStridesEventsDerbyTest::RunTest(const FString&)
{
	using namespace StridesEventsTest;
	FTestWorld W(TEXT("StridesEventsDerby"));
	const UStridesDataSubsystem* Data = W.GI->GetSubsystem<UStridesDataSubsystem>();
	UStridesProgressionSubsystem* P = W.GI->GetSubsystem<UStridesProgressionSubsystem>();
	if (!TestTrue(TEXT("sous-systèmes"), Data && P && Data->Events())) return false;
	FGame G;
	if (!TestTrue(TEXT("jeu monté"), G.Make(W.World, *Data))) return false;
	const strides::RaceData& R = Data->Events()->race;
	PrepCareer(P, {TEXT("tuto"), TEXT("m1"), TEXT("m2"), TEXT("m3"), TEXT("groom"), TEXT("livraison"), TEXT("transport"), TEXT("fugueur"), TEXT("plage"), TEXT("fer"), TEXT("cross")});
	TestTrue(TEXT("mission « derby » acceptée"), P->StartMission(TEXT("derby")));
	G.Dir->Tick(0.3f);
	if (!TestNotNull(TEXT("épreuve lancée"), G.Ev())) return false;
	G.Horse->PlaceAt(R.meetX + 2, R.meetZ, PI / 2, 0);
	for (int32 K = 0; K < 20 && !G.Course->DialogOpen(); ++K) G.Frame();
	TestTrue(TEXT("dialogue de Victor"), G.Course->DialogOpen() && G.Course->DialogCall().args[0].s == "Victor Girard");
	G.Tap(TEXT("KeyE"));
	for (int32 K = 0; K < 10 && G.Ev()->step() != strides::EventRun::Step::RaceSetup; ++K) G.Frame();
	G.Frame();
	const double StallZ = R.hippo.z - strides::stallRadius(R.hippo, R.playerStall);
	AddInfo(FString::Printf(TEXT("stalles : cheval en (%.2f, %.2f), %d adversaires affichés"), G.Horse->WebX(), G.Horse->WebZ(), G.Course->RivalActors().Num()));
	TestTrue(TEXT("cheval placé dans la stalle n° 3"), FMath::Abs(G.Horse->WebZ() - StallZ) < 0.05);
	TestEqual(TEXT("5 adversaires affichés"), G.Course->RivalActors().Num(), 5);
	int32 K = 0;
	for (; K < 300 && G.Ev() && G.Ev()->step() != strides::EventRun::Step::Race; ++K) G.Frame();
	if (!TestTrue(TEXT("départ donné"), G.Ev() && G.Ev()->step() == strides::EventRun::Step::Race)) return false;
	// Course au clavier : Z tenu (cadence), direction vers un point 14 m devant sur l'ovale du couloir, Maj par à-coups
	// (BOOST tant que l'endurance dépasse 40 %, relâché sous 10 %).
	const double Lane = strides::stallRadius(R.hippo, R.playerStall);
	G.Key(TEXT("KeyW"), true);
	bool bBoost = false, bKeyL = false, bKeyR = false;
	double MaxSpeed = 0;
	for (K = 0; K < 30 * 150 && G.Ev() && !G.Ev()->finished(); ++K)
	{
		double S, Off;
		strides::ovalProject(R.hippo, G.Horse->WebX(), G.Horse->WebZ(), S, Off);
		double Ax, Az;
		strides::ovalPoint(R.hippo, S + 14, Lane, Ax, Az);
		const double Want = FMath::Atan2(Ax - G.Horse->WebX(), Az - G.Horse->WebZ());
		const double D = strides::wrapAngle(Want - G.Horse->Heading());
		// Direction (steerRate du web : x > 0 tourne vers les caps décroissants).
		const bool L = D > 0.04, Rr = D < -0.04;
		if (L != bKeyL) { G.Key(TEXT("KeyA"), L); bKeyL = L; }
		if (Rr != bKeyR) { G.Key(TEXT("KeyD"), Rr); bKeyR = Rr; }
		const double St = G.Horse->Stamina().v;
		const bool Want2 = bBoost ? St > 10 : St > 40;
		if (Want2 != bBoost) { G.Key(TEXT("ShiftLeft"), Want2); bBoost = Want2; }
		G.Frame();
		MaxSpeed = FMath::Max(MaxSpeed, G.Horse->CsoState().speed);
	}
	G.Key(TEXT("KeyW"), false);
	G.Key(TEXT("ShiftLeft"), false);
	G.Key(TEXT("KeyA"), false);
	G.Key(TEXT("KeyD"), false);
	for (int32 J = 0; J < 30 && !P->ActiveMissionId.IsEmpty(); ++J) G.Frame();
	AddInfo(FString::Printf(TEXT("course : %d images, vitesse max %.1f m/s, fin « %s »"), K, MaxSpeed, *P->LastMessage));
	TestTrue(TEXT("grand galop atteint (BOOST)"), MaxSpeed > 12.0);
	TestTrue(TEXT("mission finie (réussie ou échouée selon la place)"), P->ActiveMissionId.IsEmpty());
	if (P->CompletedMissions.Contains(TEXT("derby")))
	{
		TestTrue(TEXT("dotation au prorata de la place (420 / 250 / 150 €, pourboire 5★ aux deux premières places)"), P->Credits == 1000 + 462 || P->Credits == 1000 + 275 || P->Credits == 1000 + 150);
		TestEqual(TEXT("+400 réputation"), P->Reputation, 2400);
	}
	else TestTrue(TEXT("échec expliqué (« Il faut finir dans le top 3 » ou « Course terminée sans toi »)"), P->LastMessage.Contains(TEXT("top 3")) || P->LastMessage.Contains(TEXT("sans toi")));
	TestTrue(TEXT("adversaires retirés"), G.Course->RivalActors().Num() == 0);
	return true;
}

namespace StridesEventsTest
{
// Lot T3b : Derby joué par les entrées du joueur, graine des adversaires fixée (EventSeedForTest) pour une reproduction
// déterministe. Direction et cadence au clavier (Z tenu, Q / D vers un point 14 m devant sur l'ovale du couloir, comme
// Strides.Events.Derby) ; BOOST par à-coups (tenu au-delà de 40 % d'endurance, relâché sous 10 %) par Boost(bool), ou
// jamais si Boost est nul. Before(G) est appelé une fois la course partie (contrôles du widget).
struct FDerbyOut
{
	bool bStarted = false, bMission = false, bWon = false;
	int32 Frames = 0, FinishPos = 0;
	double MaxSpeed = 0, FinishT = 0;
	FString End, Order;
};
FDerbyOut RunDerby(FTestWorld& W, double Seed, TFunctionRef<void(FGame&)> Before, TFunction<void(bool)> Boost, TFunction<void(FGame&)> EachFrame = nullptr)
{
	FDerbyOut O;
	const UStridesDataSubsystem* Data = W.GI->GetSubsystem<UStridesDataSubsystem>();
	UStridesProgressionSubsystem* P = W.GI->GetSubsystem<UStridesProgressionSubsystem>();
	if (!Data || !P || !Data->Events()) return O;
	FGame G;
	if (!G.Make(W.World, *Data)) return O;
	G.Course->EventSeedForTest = Seed;
	const strides::RaceData& R = Data->Events()->race;
	PrepCareer(P, {TEXT("tuto"), TEXT("m1"), TEXT("m2"), TEXT("m3"), TEXT("groom"), TEXT("livraison"), TEXT("transport"), TEXT("fugueur"), TEXT("plage"), TEXT("fer"), TEXT("cross")});
	if (!P->StartMission(TEXT("derby"))) return O;
	G.Dir->Tick(0.3f);
	if (!G.Ev()) return O;
	G.Horse->PlaceAt(R.meetX + 2, R.meetZ, PI / 2, 0);
	for (int32 K = 0; K < 20 && !G.Course->DialogOpen(); ++K) G.Frame();
	G.Tap(TEXT("KeyE"));
	for (int32 K = 0; K < 400 && G.Ev() && G.Ev()->step() != strides::EventRun::Step::Race; ++K) G.Frame();
	O.bStarted = G.Ev() && G.Ev()->step() == strides::EventRun::Step::Race;
	if (!O.bStarted) return O;
	Before(G);
	const double Lane = strides::stallRadius(R.hippo, R.playerStall);
	G.Key(TEXT("KeyW"), true);
	bool bBoost = false, bKeyL = false, bKeyR = false;
	int32 K = 0;
	for (; K < 30 * 150 && G.Ev() && !G.Ev()->finished(); ++K)
	{
		double S, Off;
		strides::ovalProject(R.hippo, G.Horse->WebX(), G.Horse->WebZ(), S, Off);
		double Ax, Az;
		strides::ovalPoint(R.hippo, S + 14, Lane, Ax, Az);
		const double D = strides::wrapAngle(FMath::Atan2(Ax - G.Horse->WebX(), Az - G.Horse->WebZ()) - G.Horse->Heading());
		const bool L = D > 0.04, Rr = D < -0.04;
		if (L != bKeyL) { G.Key(TEXT("KeyA"), L); bKeyL = L; }
		if (Rr != bKeyR) { G.Key(TEXT("KeyD"), Rr); bKeyR = Rr; }
		if (Boost)
		{
			const double St = G.Horse->Stamina().v;
			const bool Want = bBoost ? St > 10 : St > 40;
			if (Want != bBoost) { Boost(Want); bBoost = Want; }
		}
		G.Frame();
		if (EachFrame) EachFrame(G);
		O.MaxSpeed = FMath::Max(O.MaxSpeed, G.Horse->CsoState().speed);
		if (G.Ev())
		{
			O.FinishPos = G.Ev()->race().finishPos;
			O.FinishT = G.Ev()->race().t;
			TArray<FString> L2;
			for (const std::string& N : G.Ev()->race().order) L2.Add(UTF8_TO_TCHAR(N.c_str()));
			O.Order = FString::Join(L2, TEXT(", "));
		}
	}
	O.Frames = K;
	if (Boost && bBoost) Boost(false);
	for (const TCHAR* Key : {TEXT("KeyW"), TEXT("KeyA"), TEXT("KeyD")}) G.Key(Key, false);
	for (int32 J = 0; J < 30 && !P->ActiveMissionId.IsEmpty(); ++J) G.Frame();
	O.bMission = P->ActiveMissionId.IsEmpty();
	O.bWon = P->CompletedMissions.Contains(TEXT("derby"));
	O.End = P->LastMessage;
	return O;
}
const double DerbySeeds[] = {7, 4242, 99991};
}  // namespace StridesEventsTest

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStridesEventsDerbyNoBoostTest, "Strides.Events.DerbyNoBoost", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FStridesEventsDerbyNoBoostTest::RunTest(const FString&)
{
	// Lot T3b : effet du BOOST sur le Derby, mesuré au moteur (le modèle simplifié du lot T3, derby-sans-boost.py,
	// annonçait 5e sur 6 sans BOOST). Même course, mêmes graines, sans BOOST puis avec BOOST au clavier (Maj) : place,
	// temps, vitesse maximale. Le contrôle porte sur le sens de l'effet (sans BOOST : hors du top 3, plafond de 9,72 m/s ;
	// avec : grand galop et top 3) ; les places exactes sont relevées dans le journal.
	using namespace StridesEventsTest;
	for (const double Seed : DerbySeeds)
	{
		FDerbyOut A, B;
		{
			FTestWorld W(TEXT("StridesEventsDerbyNoBoostA"));
			A = RunDerby(W, Seed, [](FGame&) {}, nullptr);
		}
		{
			FTestWorld W(TEXT("StridesEventsDerbyNoBoostB"));
			FGame* GP = nullptr;
			B = RunDerby(W, Seed, [&](FGame& G) { GP = &G; }, [&](bool bOn) { if (GP) GP->Key(TEXT("ShiftLeft"), bOn); });
		}
		const FString Msg = FString::Printf(TEXT("graine %.0f : sans BOOST %de (%.2f s, max %.2f m/s, ordre %s, « %s ») ; avec BOOST (Maj) %de (%.2f s, max %.2f m/s, « %s »)"),
			Seed, A.FinishPos, A.FinishT, A.MaxSpeed, *A.Order, *A.End, B.FinishPos, B.FinishT, B.MaxSpeed, *B.End);
		AddInfo(Msg);
		UE_LOG(LogTemp, Display, TEXT("Strides.Events.DerbyNoBoost : %s"), *Msg);
		TestTrue(FString::Printf(TEXT("graine %.0f : courses parties et missions finies"), Seed), A.bStarted && B.bStarted && A.bMission && B.bMission);
		TestTrue(FString::Printf(TEXT("graine %.0f : sans BOOST, plafond 9,72 m/s (max %.2f)"), Seed, A.MaxSpeed), A.MaxSpeed <= 9.73);
		TestTrue(FString::Printf(TEXT("graine %.0f : sans BOOST, hors du top 3 (%de), mission échouée"), Seed, A.FinishPos), (A.FinishPos == 0 || A.FinishPos > 3) && !A.bWon);
		TestTrue(FString::Printf(TEXT("graine %.0f : avec BOOST, grand galop (max %.2f) et top 3 (%de)"), Seed, B.MaxSpeed, B.FinishPos), B.MaxSpeed > 12 && B.FinishPos >= 1 && B.FinishPos <= 3 && B.bWon);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStridesEventsDerbyTouchBoostTest, "Strides.Events.DerbyTouchBoost", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FStridesEventsDerbyTouchBoostTest::RunTest(const FString&)
{
	// Lot T3b : BOOST tactile (parité de .btn-gallop, hud.js:119-121, 268-275, 344-349 ; styles.css:255-266 ; input.js:134-152).
	// En mode tactile, à cheval pendant le Derby : bouton « Boost » visible, libellé BOOST, à la place et à la taille du
	// web (68 px) ; appui tenu = « gallop » tenu (bindButton : held tant que le doigt est posé) ; course jouée avec le
	// BOOST tactile seul (aucune touche Maj) : grand galop et top 3. À pied : COURIR. Avant le correctif, ce test échoue
	// (aucun bouton « Boost », appui sans effet).
	using namespace StridesEventsTest;
	for (const double Seed : DerbySeeds)
	{
		FTestWorld W(TEXT("StridesEventsDerbyTouchBoost"));
		UStridesTouchControls* Touch = CreateWidget<UStridesTouchControls>(W.World, UStridesTouchControls::StaticClass());
		if (!TestNotNull(TEXT("widget des commandes"), Touch)) return false;
		bool bShown = false, bHeld = false, bReleased = false;
		FString Label, Shown;
		FVector4 Box(0, 0, 0, 0);
		AStridesPlayerController* PC = nullptr;
		const FDerbyOut O = RunDerby(W, Seed, [&](FGame& G)
		{
			PC = G.PC;
			Touch->SetControllerForTest(G.PC);
			Touch->SetViewCssForTest(FVector2D(844, 390));
			Touch->SetTouchMode(true);
			Touch->Sync();
			Shown = FString::Join(Touch->VisibleButtons(), TEXT(", "));
			bShown = Touch->VisibleButtons().Contains(TEXT("Boost"));
			Label = Touch->ButtonText(TEXT("Boost"));
			if (const FVector4* B = Touch->VisibleButtonBoxes().Find(TEXT("Boost"))) Box = *B;
		}, [&](bool bOn)
		{
			Touch->PressForTest(TEXT("Boost"), bOn);
			if (PC && bOn) bHeld |= PC->Commands().isHeld("gallop");
			if (PC && !bOn) bReleased |= !PC->Commands().isHeld("gallop");
		});
		const FString Msg = FString::Printf(TEXT("graine %.0f : boutons « %s », BOOST « %s » en (%.0f ; %.0f) %.0f × %.0f px CSS ; course %de (%.2f s, max %.2f m/s, « %s »)"),
			Seed, *Shown, *Label, Box.X, Box.Y, Box.Z, Box.W, O.FinishPos, O.FinishT, O.MaxSpeed, *O.End);
		AddInfo(Msg);
		UE_LOG(LogTemp, Display, TEXT("Strides.Events.DerbyTouchBoost : %s"), *Msg);
		TestTrue(TEXT("course partie"), O.bStarted);
		TestTrue(TEXT("à cheval pendant le Derby : bouton BOOST visible au toucher"), bShown && Label == TEXT("BOOST"));
		// Place de .btn-gallop retenue au choix n° 41 (celle du bouton ALLURE + qu'il remplace) : 68 px, à 116 / 14 px du
		// coin bas droit, soit (660 ; 308) en 844 × 390 sans encoche. Le web l'affiche réduit à 0,88 (.actions sous 420 px
		// de haut) en (680,2 ; 316,6), 59,84 px ; le portage garde 68 px un peu plus à gauche parce que son SAUT garde hors
		// épreuve la taille d'épreuve (104 px × 0,88) et le recouvrirait (écart P3 documenté, j4-tactile.md).
		TestTrue(FString::Printf(TEXT("BOOST à la place du choix n° 41 (%.1f ; %.1f) %.1f × %.1f"), Box.X, Box.Y, Box.Z, Box.W),
			FMath::IsNearlyEqual(Box.X, 660.0, 0.05) && FMath::IsNearlyEqual(Box.Y, 308.0, 0.05) && FMath::IsNearlyEqual(Box.Z, 68.0, 0.05) && FMath::IsNearlyEqual(Box.W, 68.0, 0.05));
		TestTrue(TEXT("appui tenu = « gallop » tenu ; relâché = rendu"), bHeld && bReleased);
		TestTrue(FString::Printf(TEXT("BOOST tactile seul : grand galop (max %.2f m/s) et top 3 (%de), mission réussie"), O.MaxSpeed, O.FinishPos), O.MaxSpeed > 12 && O.FinishPos >= 1 && O.FinishPos <= 3 && O.bWon);
	}
	// À pied : libellé COURIR (hud.js:348), même bouton.
	{
		FTestWorld W(TEXT("StridesEventsTouchRun"));
		UStridesTouchControls* Touch = CreateWidget<UStridesTouchControls>(W.World, UStridesTouchControls::StaticClass());
		if (!TestNotNull(TEXT("widget des commandes"), Touch)) return false;
		strides::CsoInput Cmd;
		Touch->SetCommandsForTest(&Cmd, false);
		Touch->SetViewCssForTest(FVector2D(844, 390));
		Touch->SetTouchMode(true);
		Touch->Sync();
		TestTrue(FString::Printf(TEXT("à pied : bouton « %s »"), *Touch->ButtonText(TEXT("Boost"))), Touch->VisibleButtons().Contains(TEXT("Boost")) && Touch->ButtonText(TEXT("Boost")) == TEXT("COURIR"));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStridesEventsBoostLitTest, "Strides.Events.BoostLit", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FStridesEventsBoostLitTest::RunTest(const FString&)
{
	// Lot U1 (remarque du contrôle de la semaine 3) : BOOST tactile tenu à cheval HORS de la course de l'hippodrome.
	// Web : le fond doré « boosting » suit l'allure RÉELLE du cheval (hud.js:255 gi = p.horse.gait, hud.js:274
	// toggle('boosting', gi === 4) ; gait = gaitIndex(vitesse), anim.js:42-49 : grand galop à partir de 10,5 m/s), pas
	// l'appui. Le web lance bien le grand galop hors course (player.js:654 c.gallop = isHeld('gallop'), horse.js:252
	// gi = 4), au clavier (Maj) comme au toucher : même entrée « gallop ». Le portage monte partout en commandes de
	// concours (cadence plafonnée à 8 m/s hors course, choix n° 30 ; allures du monde ouvert non portées, MATRICE.md) :
	// hors course, Maj comme BOOST tactile restent sans effet. Avant le correctif, le bouton s'allumait quand même dès
	// l'appui (retour visuel faux) : ce test échouait sur « aucun fond doré sans grand galop ».
	using namespace StridesEventsTest;
	const double Edge = 10.5;  // GAIT_EDGES.canter (anim.js:42)
	{
		FTestWorld W(TEXT("StridesEventsBoostLitOpen"));
		const UStridesDataSubsystem* Data = W.GI->GetSubsystem<UStridesDataSubsystem>();
		if (!TestNotNull(TEXT("données"), Data)) return false;
		FGame G;
		if (!TestTrue(TEXT("jeu monté"), G.Make(W.World, *Data))) return false;
		UStridesTouchControls* Touch = CreateWidget<UStridesTouchControls>(W.World, UStridesTouchControls::StaticClass());
		if (!TestNotNull(TEXT("widget des commandes"), Touch)) return false;
		Touch->SetControllerForTest(G.PC);
		Touch->SetViewCssForTest(FVector2D(844, 390));
		Touch->SetTouchMode(true);
		G.Key(TEXT("KeyW"), true);
		for (int32 K = 0; K < 150; ++K) { G.Frame(); Touch->Sync(); }
		const double Cruise = G.Horse->CsoState().speed;
		int32 LitTouch = 0, LitKey = 0, Frames = 0;
		double MaxTouch = 0, MaxKey = 0;
		Touch->PressForTest(TEXT("Boost"), true);
		const bool bHeld = G.PC->Commands().isHeld("gallop");
		for (int32 K = 0; K < 120; ++K, ++Frames)
		{
			G.Frame();
			Touch->Sync();
			MaxTouch = FMath::Max(MaxTouch, G.Horse->CsoState().speed);
			LitTouch += Touch->BoostLitForTest() ? 1 : 0;
		}
		Touch->PressForTest(TEXT("Boost"), false);
		G.Key(TEXT("ShiftLeft"), true);
		for (int32 K = 0; K < 120; ++K)
		{
			G.Frame();
			Touch->Sync();
			MaxKey = FMath::Max(MaxKey, G.Horse->CsoState().speed);
			LitKey += Touch->BoostLitForTest() ? 1 : 0;
		}
		G.Key(TEXT("ShiftLeft"), false);
		G.Key(TEXT("KeyW"), false);
		const FString Msg = FString::Printf(TEXT("hors course : cadence %.2f m/s ; BOOST tactile tenu 4 s (« gallop » tenu : %d) : max %.2f m/s, fond doré %d / %d images ; Maj tenue 4 s : max %.2f m/s, fond doré %d / %d images"),
			Cruise, bHeld ? 1 : 0, MaxTouch, LitTouch, Frames, MaxKey, LitKey, Frames);
		AddInfo(Msg);
		UE_LOG(LogTemp, Display, TEXT("Strides.Events.BoostLit : %s"), *Msg);
		TestTrue(TEXT("appui BOOST tactile = « gallop » tenu"), bHeld);
		// Constat du portage (choix n° 30), identique au clavier et au toucher : pas de grand galop hors course.
		TestTrue(FString::Printf(TEXT("hors course, BOOST tactile et Maj sans grand galop (max %.2f et %.2f m/s)"), MaxTouch, MaxKey), MaxTouch < Edge && MaxKey < Edge);
		TestEqual(TEXT("hors course : aucun fond doré sans grand galop (BOOST tactile tenu)"), LitTouch, 0);
		TestEqual(TEXT("hors course : aucun fond doré sans grand galop (Maj tenue)"), LitKey, 0);
	}
	{
		// Course de l'hippodrome (graine 7), BOOST tactile seul : le fond doré suit le grand galop réel, image par image.
		FTestWorld W(TEXT("StridesEventsBoostLitRace"));
		UStridesTouchControls* Touch = CreateWidget<UStridesTouchControls>(W.World, UStridesTouchControls::StaticClass());
		if (!TestNotNull(TEXT("widget des commandes"), Touch)) return false;
		int32 Lit = 0, Fast = 0, Mismatch = 0, Frames = 0;
		const FDerbyOut O = RunDerby(W, 7, [&](FGame& G)
		{
			Touch->SetControllerForTest(G.PC);
			Touch->SetViewCssForTest(FVector2D(844, 390));
			Touch->SetTouchMode(true);
			Touch->Sync();
		}, [&](bool bOn) { Touch->PressForTest(TEXT("Boost"), bOn); }, [&](FGame& G)
		{
			Touch->Sync();
			const bool bFast = G.Horse->CsoState().speed >= Edge;
			const bool bLit = Touch->BoostLitForTest();
			Frames++;
			Lit += bLit ? 1 : 0;
			Fast += bFast ? 1 : 0;
			Mismatch += bLit != bFast ? 1 : 0;
		});
		const FString Msg = FString::Printf(TEXT("course (graine 7) : %d images, grand galop %d, fond doré %d, écarts %d ; %de, max %.2f m/s"),
			Frames, Fast, Lit, Mismatch, O.FinishPos, O.MaxSpeed);
		AddInfo(Msg);
		UE_LOG(LogTemp, Display, TEXT("Strides.Events.BoostLit : %s"), *Msg);
		TestTrue(TEXT("course partie, grand galop atteint au BOOST tactile"), O.bStarted && O.MaxSpeed > 12 && Fast > 0);
		TestTrue(TEXT("fond doré allumé pendant le grand galop"), Lit > 0);
		TestEqual(TEXT("fond doré = grand galop réel (≥ 10,5 m/s), image par image"), Mismatch, 0);
	}
	{
		// Lot V1 : le web compare vitesse / max(0,5, speedMul) (horse.js:71) ; le portage passe speedMul = 1. Constat moteur :
		// un cheval de profil speed ≠ 1 (Onyx 1,13, Ulysse 0,98 ; data.js:9-10) engagé (ProfileId, comme une sauvegarde qui
		// l'aurait) va exactement à la vitesse de Comète : la locomotion du portage n'applique pas le speed du profil, sa
		// vitesse est donc déjà « normalisée » et speedMul = 1 est la règle du web appliquée à ce cheval-là.
		TArray<FString> Ids = {TEXT("comete"), TEXT("onyx"), TEXT("ulysse")};
		TArray<double> Speeds;
		for (const FString& Id : Ids)
		{
			FTestWorld W(*FString::Printf(TEXT("StridesEventsBoostLitMul_%s"), *Id));
			const UStridesDataSubsystem* Data = W.GI->GetSubsystem<UStridesDataSubsystem>();
			if (!TestNotNull(TEXT("données"), Data)) return false;
			const FStridesHorseProfile* Pr = Data->FindHorse(Id);
			if (!TestNotNull(*FString::Printf(TEXT("profil %s"), *Id), Pr)) return false;
			FGame G;
			if (!TestTrue(TEXT("jeu monté"), G.Make(W.World, *Data))) return false;
			G.Horse->ProfileId = Id;
			G.Key(TEXT("KeyW"), true);
			double Max = 0;
			for (int32 K = 0; K < 150; ++K) { G.Frame(); Max = FMath::Max(Max, G.Horse->CsoState().speed); }
			G.Key(TEXT("KeyW"), false);
			Speeds.Add(Max);
			const FString Msg = FString::Printf(TEXT("cheval %s (speed du profil %.2f) : vitesse max %.4f m/s au joystick à fond"), *Id, Pr->SpeedMul, Max);
			AddInfo(Msg);
			UE_LOG(LogTemp, Display, TEXT("Strides.Events.BoostLit : %s"), *Msg);
		}
		TestTrue(TEXT("Onyx et Ulysse à la vitesse de Comète (speed du profil non appliqué par le portage : speedMul effectif 1)"),
			Speeds.Num() == 3 && FMath::IsNearlyEqual(Speeds[1], Speeds[0], 1e-9) && FMath::IsNearlyEqual(Speeds[2], Speeds[0], 1e-9));
	}
	return true;
}

namespace StridesEventsTest
{
// Lot V2 (semaine 4) : une course de la mission « plage » montée au clavier, image par image (1/30 s), sans téléportation.
struct FPlageRun
{
	bool bStarted = false, bTimerStarted = false, bArrived = false, bMissionDone = false, bMissionFailed = false;
	double Limit = 0;          // compte à rebours posé au départ du galop (s)
	double FailT = -1;         // instant de l'échec de la mission (s depuis le départ du compte à rebours)
	int32 FailStep = -1;       // étape de l'itinéraire au moment de l'échec
	double ArriveT = -1;       // itinéraire entier parcouru (7 anneaux puis écurie), mission ou non (s)
	double Dist = 0, MaxSpeed = 0;
	TArray<double> RingT;      // passage de chaque anneau (s)
	FString End;
	FString Sig() const
	{
		FString R;
		for (double T : RingT) R += FString::Printf(TEXT("%.4f;"), T);
		return FString::Printf(TEXT("%d%d%d%d %.6f %.6f %.6f %.6f %.6f %s"), bTimerStarted, bArrived, bMissionDone, bMissionFailed, FailT, ArriveT, Dist, MaxSpeed, Limit, *R);
	}
};

// bFlying : départ lancé (cheval déjà à la cadence maximale, 25 m avant le point de l'écurie, cap sur le 1er anneau : cas le
// plus favorable au joueur) ; sinon départ arrêté sur le point de l'écurie. bShift : Maj tenue (BOOST du clavier).
FPlageRun RunPlage(FTestWorld& W, bool bFlying, bool bShift)
{
	FPlageRun O;
	const UStridesDataSubsystem* Data = W.GI->GetSubsystem<UStridesDataSubsystem>();
	UStridesProgressionSubsystem* P = W.GI->GetSubsystem<UStridesProgressionSubsystem>();
	const strides::StoryData* St = Data ? Data->Story() : nullptr;
	const strides::StoryMission* M = St ? St->find("plage") : nullptr;
	if (!P || !M || M->route.size() != 9) return O;
	FGame G;
	if (!G.Make(W.World, *Data)) return O;
	PrepCareer(P, {TEXT("tuto"), TEXT("m1"), TEXT("m2"), TEXT("m3"), TEXT("groom"), TEXT("livraison"), TEXT("fugueur")});
	if (!P->StartMission(TEXT("plage"))) return O;
	O.bStarted = true;
	O.Limit = M->route[1].timer;
	const strides::MissionStep& S0 = M->route[0];
	const strides::MissionStep& R1 = M->route[1];
	const double H0 = FMath::Atan2(R1.x - S0.x, R1.z - S0.z);
	const double Cruise = 8.0;  // cadence plafonnée hors course (Strides.Events.BoostLit)
	if (bFlying) G.Horse->PlaceAt(S0.x - FMath::Sin(H0) * 25, S0.z - FMath::Cos(H0) * 25, H0, Cruise);
	else G.Horse->PlaceAt(S0.x, S0.z, H0, 0);
	G.Key(TEXT("KeyW"), true);
	if (bShift) G.Key(TEXT("ShiftLeft"), true);
	// Compte à rebours de la mission exactement égal au temps simulé : directeur du monde appelé avec le temps écoulé.
	double Acc = 0, T = 0;
	int32 LastStep = 0;
	int32 Ring = 1;  // prochaine étape visée de l'itinéraire (1..7 anneaux, 8 écurie), suivie par le test lui-même
	bool bKeyL = false, bKeyR = false;
	for (int32 K = 0; K < 30 * 400 && !O.bArrived; ++K)
	{
		const strides::MissionStep& Tg = M->route[Ring];
		const double D = strides::wrapAngle(FMath::Atan2(Tg.x - G.Horse->WebX(), Tg.z - G.Horse->WebZ()) - G.Horse->Heading());
		const bool L = D > 0.04, Rr = D < -0.04;
		if (L != bKeyL) { G.Key(TEXT("KeyA"), L); bKeyL = L; }
		if (Rr != bKeyR) { G.Key(TEXT("KeyD"), Rr); bKeyR = Rr; }
		const double X0 = G.Horse->WebX(), Z0 = G.Horse->WebZ();
		G.PC->StepCommands(1.0 / 30);
		G.Horse->Tick(1.0 / 30);
		Acc += 1.0 / 30;
		if (Acc >= 0.25 - 1e-9) { G.Dir->Tick((float)Acc); Acc = 0; }
		if (O.bTimerStarted)
		{
			T += 1.0 / 30;
			O.Dist += FMath::Sqrt(FMath::Square(G.Horse->WebX() - X0) + FMath::Square(G.Horse->WebZ() - Z0));
			O.MaxSpeed = FMath::Max(O.MaxSpeed, G.Horse->CsoState().speed);
		}
		if (!O.bTimerStarted && P->MissionTimeLeft >= 0) { O.bTimerStarted = true; T = 0; }
		if (!O.bTimerStarted) continue;
		if (!P->ActiveMissionId.IsEmpty()) LastStep = P->MissionStep;  // l'échec remet l'étape à 0 (failMission)
		if (!O.bMissionFailed && !O.bMissionDone && P->ActiveMissionId.IsEmpty())
		{
			O.bMissionDone = P->CompletedMissions.Contains(TEXT("plage"));
			O.bMissionFailed = !O.bMissionDone;
			if (O.bMissionFailed) { O.FailT = T; O.FailStep = LastStep; O.End = P->LastMessage; }
			if (O.bMissionDone) O.End = P->LastMessage;
		}
		// Itinéraire suivi image par image (même rayon que l'étape), poursuivi après un échec pour connaître l'arrivée.
		if (FMath::Sqrt(FMath::Square(G.Horse->WebX() - Tg.x) + FMath::Square(G.Horse->WebZ() - Tg.z)) <= Tg.r)
		{
			if (Ring <= 7) O.RingT.Add(T);
			if (Ring == 8) { O.bArrived = true; O.ArriveT = T; }
			else ++Ring;
		}
	}
	for (const TCHAR* Key : {TEXT("KeyW"), TEXT("KeyA"), TEXT("KeyD"), TEXT("ShiftLeft")}) G.Key(Key, false);
	// Mission encore en cours à l'arrivée : quelques vérifications du directeur pour voir l'issue.
	for (int32 J = 0; J < 8 && !O.bMissionDone && !O.bMissionFailed; ++J)
	{
		G.Frame();
		if (P->ActiveMissionId.IsEmpty())
		{
			O.bMissionDone = P->CompletedMissions.Contains(TEXT("plage"));
			O.bMissionFailed = !O.bMissionDone;
			O.End = P->LastMessage;
		}
	}
	return O;
}
}  // namespace StridesEventsTest

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStridesMesurePlageGalopTest, "Strides.Mesure.PlageGalop", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FStridesMesurePlageGalopTest::RunTest(const FString&)
{
	// Lot V2 (semaine 4) : MESURE déterministe du P1 candidat « Galop sur la plage » (story.js:298-385 ; itinéraire du
	// portage story_missions.json : Écurie des Dunes, 7 anneaux de rayon 5,5 m, retour à l'écurie, compte à rebours de 95 s
	// posé au départ du galop et arrêté à l'écurie). Aucune correction : gel jusqu'au 26/12, monte du monde ouvert non
	// portée (choix n° 30). La mission est menée par les touches du joueur (Z tenue, Q / D pour le cap, Maj selon le cas),
	// sans téléportation ; le compte à rebours de la mission avance exactement du temps simulé. Le cheval va droit au
	// centre de chaque anneau : le monde du portage n'a aucun obstacle entre l'écurie et la plage (collisions du Pôle
	// seulement), ce qui en fait le cas le PLUS favorable au joueur. Quatre cas (départ lancé ou arrêté, avec ou sans Maj),
	// chacun joué deux fois : les deux exécutions doivent être identiques.
	// Constat attendu (calcul de U1) : au plafond de 8 m/s, l'itinéraire (~1 054 m) demande ~132 s > 95 s. Le test vérifie
	// le constat ; s'il échoue un jour sur « mission échouée », c'est que la vitesse du monde ouvert a changé : revoir le P1.
	using namespace StridesEventsTest;
	struct FCase { const TCHAR* Name; bool bFlying, bShift; };
	const FCase Cases[] = {{TEXT("départ lancé, Z tenue"), true, false}, {TEXT("départ lancé, Z + Maj tenues"), true, true},
		{TEXT("départ arrêté, Z tenue"), false, false}, {TEXT("départ arrêté, Z + Maj tenues"), false, true}};
	for (const FCase& C : Cases)
	{
		FPlageRun A, B;
		{
			FTestWorld W(TEXT("StridesMesurePlageA"));
			A = RunPlage(W, C.bFlying, C.bShift);
		}
		{
			FTestWorld W(TEXT("StridesMesurePlageB"));
			B = RunPlage(W, C.bFlying, C.bShift);
		}
		FString Rings;
		for (double T : A.RingT) Rings += FString::Printf(TEXT("%s%.2f"), Rings.IsEmpty() ? TEXT("") : TEXT(", "), T);
		const FString Msg = FString::Printf(TEXT("%s : limite %.0f s ; mission %s%s ; itinéraire entier parcouru en %.2f s (%.1f m, moyenne %.3f m/s, max %.3f m/s), %+.2f s par rapport à la limite ; anneaux à %s s ; « %s » ; 2e exécution identique : %s"),
			C.Name, A.Limit, A.bMissionDone ? TEXT("RÉUSSIE") : A.bMissionFailed ? TEXT("ÉCHOUÉE") : TEXT("sans issue"),
			A.bMissionFailed ? *FString::Printf(TEXT(" à %.2f s (étape %d sur 9 en cours)"), A.FailT, A.FailStep + 1) : TEXT(""),
			A.ArriveT, A.Dist, A.ArriveT > 0 ? A.Dist / A.ArriveT : 0.0, A.MaxSpeed, A.ArriveT - A.Limit, *Rings, *A.End,
			A.Sig() == B.Sig() ? TEXT("oui") : TEXT("NON"));
		AddInfo(Msg);
		UE_LOG(LogTemp, Display, TEXT("Strides.Mesure.PlageGalop : %s"), *Msg);
		TestTrue(FString::Printf(TEXT("%s : mission lancée, compte à rebours posé, itinéraire entier parcouru"), C.Name), A.bStarted && A.bTimerStarted && A.bArrived && A.RingT.Num() == 7);
		TestEqual(FString::Printf(TEXT("%s : deux exécutions identiques"), C.Name), A.Sig(), B.Sig());
		TestEqual(FString::Printf(TEXT("%s : compte à rebours de 95 s (story_missions.json)"), C.Name), A.Limit, 95.0);
		// Constat du portage (P1) : plafond de 8 m/s, Maj sans effet hors course, arrivée après la limite, mission échouée.
		TestTrue(FString::Printf(TEXT("%s : constat P1, vitesse plafonnée à 8 m/s (max %.3f)"), C.Name, A.MaxSpeed), A.MaxSpeed <= 8.0 + 1e-6);
		TestTrue(FString::Printf(TEXT("%s : constat P1, arrivée après la limite et mission échouée par le temps"), C.Name), A.ArriveT > A.Limit && A.bMissionFailed && !A.bMissionDone);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStridesChallengePoleTest, "Strides.Challenge.Pole", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FStridesChallengePoleTest::RunTest(const FString&)
{
	// Jalon J4-D : défi du Pôle (v6) lancé par l'app Activités du téléphone (« Règles et départ », touches du joueur) ;
	// départ derrière la ligne, à cheval, cheval fourni (saut 1,06), heure du défi tenue ; ligne de départ, obstacles du
	// parcours sautés (Espace en bonne zone), ligne d'arrivée → résultat, record écrit dans la sauvegarde (emplacement de
	// test), carte du défi mise à jour ; 2e tentative éliminée (cavalier descendu) : pas de record, 2 tentatives.
	using namespace StridesEventsTest;
	FTestWorld W(TEXT("StridesChallengePole"));
	const UStridesDataSubsystem* Data = W.GI->GetSubsystem<UStridesDataSubsystem>();
	UStridesProgressionSubsystem* P = W.GI->GetSubsystem<UStridesProgressionSubsystem>();
	UStridesSaveSubsystem* Save = W.GI->GetSubsystem<UStridesSaveSubsystem>();
	if (!TestTrue(TEXT("sous-systèmes"), Data && P && Save && Data->Challenges())) return false;
	Save->SlotName = TEXT("strides_test_j4_defi");
	UGameplayStatics::DeleteGameInSlot(Save->SlotName, 0);
	Save->ChallengeRecords.clear();
	P->Restore(0, 0, FString(), {});
	FGame G;
	if (!TestTrue(TEXT("jeu monté"), G.Make(W.World, *Data))) return false;
	FActorSpawnParameters Sp;
	Sp.Owner = G.PC;
	AStridesHUD* Hud = W.World->SpawnActor<AStridesHUD>(Sp);
	Hud->PlayerOwner = G.PC;
	G.PC->MyHUD = Hud;
	UCanvas* Toile = NewObject<UCanvas>();
	Toile->SizeX = 1280;
	Toile->SizeY = 800;
	auto Draw = [&] { Hud->SetCanvasForTest(Toile); Hud->DrawHUD(); };
	auto Index = [&](const FString& Id) { for (int32 I = 0; I < Hud->PhoneItems().Num(); ++I) if (Hud->PhoneItems()[I].Id == Id) return I; return -1; };
	auto Choose = [&](const FString& Id)
	{
		Draw();
		const int32 Want = Index(Id);
		if (Want < 0) return false;
		for (int32 K = 0; K < 40 && G.PC->PhoneSelection() != Want; ++K) { G.Tap(G.PC->PhoneSelection() < Want ? TEXT("ArrowRight") : TEXT("ArrowLeft")); Draw(); }
		if (G.PC->PhoneSelection() != Want) return false;
		G.Tap(TEXT("Enter"));
		Draw();
		return true;
	};
	const strides::ChallengeConfig* Cfg = Data->Challenges()->find(Data->Challenges()->current);
	if (!TestNotNull(TEXT("défi courant"), Cfg)) return false;
	const FString Item = FString(TEXT("challenge:")) + UTF8_TO_TCHAR(Cfg->id.c_str());
	auto Launch = [&]
	{
		G.Tap(TEXT("KeyP"));
		Draw();
		return Choose(TEXT("app:activities")) && Index(Item) >= 0 && Choose(Item);
	};
	TestTrue(TEXT("app Activités : carte du défi, « Règles et départ »"), Launch());
	TestTrue(TEXT("défi lancé, téléphone rangé"), G.Course->ChallengeActive() && !G.PC->IsPhoneOpen());
	TestTrue(TEXT("cheval fourni : saut 1,06"), FMath::Abs(G.Horse->JumpMulOverride - 1.06) < 1e-9);
	const strides::CsoRunConfig& RC = G.Course->Run()->config();
	TestTrue(TEXT("règles du défi : 64 s accordées, 2 refus, sans présentation ni bilan"), RC.timeAllowed == Cfg->timeAllowed && RC.maxRefusals == 2 && !RC.present && !RC.result);
	// Entrée en piste et cloche.
	int32 K = 0;
	for (; K < 400 && G.Course->Run()->step() != strides::CsoStep::Course; ++K) G.Frame();
	if (!TestTrue(TEXT("parcours du défi (cloche passée)"), G.Course->Run()->step() == strides::CsoStep::Course)) return false;
	TestTrue(TEXT("heure du défi tenue (jour 2, 11 h)"), FMath::Abs(Save->GameTime - (2 * 86400.0 + 11 * 3600.0)) < 1e-6);
	TestTrue(TEXT("hauteur unique 1,10 m"), G.Course->FenceHeights().size() > 0 && FMath::Abs(G.Course->FenceHeights()[0] - 1.1) < 1e-9);
	// Ligne de départ franchie au galop, dans son sens.
	const strides::CsoRunLine& S0 = RC.start;
	G.Horse->PlaceAt(S0.x - FMath::Sin(S0.rot) * 4, S0.z - FMath::Cos(S0.rot) * 4, S0.rot, 6.2);
	for (K = 0; K < 60 && !G.Course->Run()->state().started; ++K) G.Frame();
	TestTrue(TEXT("chrono lancé à la ligne de départ"), G.Course->Run()->state().started);
	// Obstacles du parcours dans l'ordre (cœur : abord à 13 m dans l'axe, Espace en bonne zone).
	for (int32 I = 0; I < G.Course->CourseFenceCount(); ++I)
	{
		const strides::CsoObstacle& O = G.Course->Obstacles()[I];
		// Élément B d'une combinaison : enchaîné depuis l'élément A, sans replacer le cheval.
		if (O.label.empty() || O.label.back() != 'B') G.Horse->PlaceAt(O.x - O.n.x * 13, O.z - O.n.z * 13, O.rot, 6.2);
		bool bJ = false;
		for (K = 0; K < 300; ++K)
		{
			const strides::CsoTarget Tg = strides::csoTarget(G.Course->Obstacles(), G.Horse->CsoState(), G.Horse->JumpPower(), 0.0, true, Data->Jump(), Data->HorseParams());
			if (!bJ && G.Horse->CsoState().jumpT < 0 && Tg.index == I && Tg.plan.zone == strides::Zone::Good && Tg.plan.ideal <= Tg.plan.L + 0.3) { bJ = true; G.Tap(TEXT("Space")); continue; }
			G.Frame();
			if (bJ && G.Horse->CsoState().jumpT < 0 && G.Course->Run()->state().next > O.num) break;
		}
	}
	AddInfo(FString::Printf(TEXT("défi : suivant %d / %d, fautes %d, chrono %.2f s ; obstacles %s"), G.Course->Run()->state().next, G.Course->CourseFenceCount(), G.Course->Run()->state().faults, G.Course->Run()->state().t, *FString::Join(G.Course->FenceEventLog(), TEXT(", "))));
	const strides::CsoRunLine& F0 = RC.finish;
	G.Horse->PlaceAt(F0.x - FMath::Sin(F0.rot) * 4, F0.z - FMath::Cos(F0.rot) * 4, F0.rot, 6.2);
	for (K = 0; K < 200 && G.Course->ChallengeActive(); ++K) G.Frame();
	TestFalse(TEXT("tentative terminée"), G.Course->ChallengeActive());
	AddInfo(FString::Printf(TEXT("fin : %s"), *P->LastMessage));
	const auto It = Save->ChallengeRecords.find(Cfg->id);
	TestTrue(TEXT("record écrit"), It != Save->ChallengeRecords.end() && It->second.hasBest && It->second.attempts == 1 && P->LastMessage.Contains(TEXT("Nouveau record")));
	TestTrue(TEXT("cheval du joueur rendu"), G.Horse->JumpMulOverride < 0);
	{
		strides::SaveGame Core;
		UStridesSaveGame* SG = Cast<UStridesSaveGame>(UGameplayStatics::LoadGameFromSlot(Save->SlotName, 0));
		std::string E;
		TestTrue(TEXT("record relu dans l'emplacement"), SG && strides::SaveGame::fromJson(TCHAR_TO_UTF8(*SG->Json), Core, E) && Core.challenges.count(Cfg->id) && Core.challenges[Cfg->id].hasBest);
	}
	G.Tap(TEXT("KeyP"));
	Draw();
	Choose(TEXT("app:activities"));
	Draw();
	const FString Texts = FString::Join(Hud->PhoneTexts(), TEXT(" | "));
	TestTrue(FString::Printf(TEXT("carte : « Record : … » (%s)"), *Texts.Left(300)), Texts.Contains(TEXT("Record : ")) && Texts.Contains(TEXT("1 tentative")));
	// 2e tentative : cavalier descendu → éliminé, pas de record.
	TestTrue(TEXT("2e tentative lancée"), Index(Item) >= 0 && Choose(Item) && G.Course->ChallengeActive());
	for (K = 0; K < 400 && G.Course->Run()->step() != strides::CsoStep::Course; ++K) G.Frame();
	G.Tap(TEXT("KeyE"));  // descendre (à l'arrêt)
	for (K = 0; K < 200 && G.Course->ChallengeActive(); ++K) G.Frame();
	AddInfo(FString::Printf(TEXT("2e tentative : %s"), *P->LastMessage));
	TestTrue(TEXT("2e tentative : éliminé, record gardé, 2 tentatives"), !G.Course->ChallengeActive() && Save->ChallengeRecords[Cfg->id].attempts == 2 && Save->ChallengeRecords[Cfg->id].hasBest && P->LastMessage.Contains(TEXT("Éliminé")));
	UGameplayStatics::DeleteGameInSlot(Save->SlotName, 0);
	return true;
}

#endif
