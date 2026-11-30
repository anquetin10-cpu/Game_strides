// Lot M3 : exécuteur de scénario déterministe (AStridesScenarioRunner), dans le moteur.
//  - Strides.Scenario.RunnerFiles : scénarios livrés (Content/Data/scenarios) lisibles par le chargeur du jeu.
//  - Strides.Scenario.RunnerReplay : dans un monde de test (parcours du Pôle, cheval monté), un scénario d'entrées
//    horodatées passe par AStridesPlayerController::FeedKey (point d'entrée du clavier) et conduit le cheval ; deux
//    exécutions donnent le même état final (égalité stricte, aucune tolérance), et l'exécuteur ne pose jamais le cheval
//    après le départ (bApplyStart faux : la pose est celle du monde de test).
//  - Strides.Scenario.RefusAReboursCadence : non-régression du P1 « cheval resté dans l'obstacle » (cause mesurée par le
//    scénario j4-p1-6b) : en épreuve, l'oxer 6B abordé à rebours au clavier. Règle du jeu = règle du web
//    (bAnyRefusalStopsForTest faux, valeur par défaut, courses.js:243-245) : le refus non compté garde la cadence et le
//    cheval refuse en boucle contre l'obstacle (comportement caractérisé, à inverser seulement si Julien valide l'option
//    n° 46). Option n° 46 rejouée (vrai) : la cadence tombe à 0 au premier refus, un seul cabré, et gauche tenue 3 s puis
//    avant le dégagent. Entrée dans l'épreuve comme
//    Strides.Scenario.PoleRun (E au poteau, bouton « Entrer en piste » de la carte), cheval posé derrière le 6B AVANT le
//    scénario (pose du test, jamais pendant le scénario).
#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Misc/App.h"
#include "StridesActivityPost.h"
#include "StridesCourse.h"
#include "StridesDataSubsystem.h"
#include "StridesHorse.h"
#include "StridesPlayerController.h"
#include "StridesRider.h"
#include "StridesScenarioRunner.h"
#include "StridesCore/CsoRun.h"

#if WITH_DEV_AUTOMATION_TESTS && STRIDES_SCENARIO

namespace StridesScenarioRunnerTest
{
struct FWorld
{
	UGameInstance* GI = nullptr;
	UWorld* World = nullptr;
	explicit FWorld(const TCHAR* Name)
	{
		GI = NewObject<UGameInstance>(GEngine);
		GI->AddToRoot();
		GI->InitializeStandalone(Name);
		World = GI->GetWorld();
	}
	~FWorld()
	{
		FApp::SetUseFixedTimeStep(false);
		GI->Shutdown();
		if (World)
		{
			GEngine->DestroyWorldContext(World);
			World->DestroyWorld(false);
		}
		GI->RemoveFromRoot();
	}
};

// Une exécution : monde neuf, cheval monté au poteau (comme Strides.Scenario.PoleRun), scénario rejoué image par image.
static bool RunOnce(FAutomationTestBase& T, const strides::ScenarioScript& S, strides::ScenarioFinal& Out, double& Moved, double& MaxCad)
{
	FWorld W(TEXT("StridesScenarioRunner"));
	if (!W.World) return false;
	const UStridesDataSubsystem* Data = W.GI->GetSubsystem<UStridesDataSubsystem>();
	if (!Data || !Data->CsoActivity()) return false;
	AStridesCourse* Course = W.World->SpawnActor<AStridesCourse>();
	strides::CourseDesign D = Data->PoleCourse();
	D.x += Data->PoleArena.X;
	D.z += Data->PoleArena.Y;
	Course->Build(D, *Data);
	AStridesHorse* Horse = W.World->SpawnActor<AStridesHorse>();
	Horse->Course = Course;
	Horse->PlaceAt(S.start.x, S.start.z, S.start.h, 0);
	AStridesPlayerController* PC = W.World->SpawnActor<AStridesPlayerController>();
	AStridesRider* Rider = W.World->SpawnActor<AStridesRider>(Horse->GetActorLocation() + FVector(0, 0, 90), FRotator::ZeroRotator);
	if (!PC || !Rider || !Rider->TryMount(PC) || PC->GetPawn() != Horse) return false;
	PC->SetViewCssForTest(FVector2D(844, 390));
	AStridesScenarioRunner* R = W.World->SpawnActor<AStridesScenarioRunner>();
	R->bApplyStart = false;
	R->Configure(S, FString(), 1, false);
	const double X0 = Horse->CsoState().x, Z0 = Horse->CsoState().z;
	MaxCad = 0;
	for (int32 K = 0; K < S.maxFrames + 5 && !R->IsDone(); K++)
	{
		R->StepFrame();  // entrées de l'image (FeedKey), puis commandes et cheval, dans l'ordre du jeu
		PC->StepCommands(S.dt);
		Horse->Tick(S.dt);
		MaxCad = FMath::Max(MaxCad, Horse->CsoState().hasCadence ? Horse->CsoState().cadence : 0.0);
	}
	Moved = FMath::Sqrt(FMath::Square(Horse->CsoState().x - X0) + FMath::Square(Horse->CsoState().z - Z0));
	Out = R->Final();
	T.TestTrue(TEXT("exécuteur arrivé au bout"), R->IsDone());
	return true;
}
}  // namespace StridesScenarioRunnerTest

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStridesScenarioRunnerFilesTest, "Strides.Scenario.RunnerFiles", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FStridesScenarioRunnerFilesTest::RunTest(const FString&)
{
	// Lot S3 (semaine 2) : reproductions du mur 5 et du vertical 1 de l'étape P.
	// Lot S5 (semaine 2) : traversée de la zone de Paris (mesure du pilote de streaming).
	for (const TCHAR* Id : {TEXT("j4-prix-strides"), TEXT("j4-p1-6b"), TEXT("j4-s3-mur5"), TEXT("j4-s3-vertical1"), TEXT("s5-paris-zone")})
	{
		strides::ScenarioScript S;
		FString Err;
		TestTrue(FString::Printf(TEXT("%s lisible (%s)"), Id, *Err), AStridesScenarioRunner::LoadScenario(Id, S, Err));
		TestEqual(FString::Printf(TEXT("%s : id"), Id), FString(UTF8_TO_TCHAR(S.id.c_str())), FString(Id));
		TestTrue(FString::Printf(TEXT("%s : entrées horodatées"), Id), !S.inputs.empty());
	}
	strides::ScenarioScript Bad;
	FString Err;
	TestFalse(TEXT("scénario absent refusé"), AStridesScenarioRunner::LoadScenario(TEXT("n-existe-pas"), Bad, Err));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStridesScenarioRunnerReplayTest, "Strides.Scenario.RunnerReplay", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FStridesScenarioRunnerReplayTest::RunTest(const FString&)
{
	using namespace StridesScenarioRunnerTest;
	strides::ScenarioScript S;
	S.id = "test-runner";
	S.maxFrames = 240;
	S.stop = "frames";
	S.start.x = 330;
	S.start.z = -187;
	S.start.h = PI;
	// Cadence prise (W 1,5 s), virage à gauche (A 1 s), puis ralenti (S 1 s) : entrées du joueur seules.
	S.inputs = {{1, "KeyW", true}, {46, "KeyW", false}, {60, "KeyA", true}, {90, "KeyA", false}, {150, "KeyS", true}, {180, "KeyS", false}};
	strides::ScenarioFinal A, B;
	double MovedA = 0, MovedB = 0, CadA = 0, CadB = 0;
	if (!TestTrue(TEXT("exécution 1"), RunOnce(*this, S, A, MovedA, CadA))) return false;
	if (!TestTrue(TEXT("exécution 2"), RunOnce(*this, S, B, MovedB, CadB))) return false;
	TestTrue(FString::Printf(TEXT("les touches passées par FeedKey conduisent le cheval (cadence max %.2f m/s, %.2f m parcourus)"), CadA, MovedA), CadA > 2.0 && MovedA > 5.0);
	strides::ScenarioTolerance Strict;
	Strict.pos = Strict.heading = Strict.speed = 0;
	const std::vector<std::string> Diff = strides::compareScenarioFinal(A, B, Strict);
	FString D;
	for (const std::string& L : Diff) D += UTF8_TO_TCHAR(L.c_str()) + FString(TEXT(" ; "));
	TestTrue(FString::Printf(TEXT("deux exécutions identiques à l'égalité stricte (%s)"), *D), Diff.empty());
	TestEqual(TEXT("images jouées"), A.frames, S.maxFrames);
	return true;
}

namespace StridesScenarioRunnerTest
{
struct FRefusResult { int32 Rears = 0; double CadAfter = -1; double HeadingTurned = 0; double FinalDist = 0; int32 Stuck = 0; bool bEntered = false; };
static FRefusResult RunRefus(bool bFix)
{
	FRefusResult Res;
	FWorld W(TEXT("StridesScenarioRefus"));
	const UStridesDataSubsystem* Data = W.World ? W.GI->GetSubsystem<UStridesDataSubsystem>() : nullptr;
	const strides::CsoActivity* A = Data ? Data->CsoActivity() : nullptr;
	if (!A) return Res;
	AStridesCourse* Course = W.World->SpawnActor<AStridesCourse>();
	strides::CourseDesign D = Data->PoleCourse();
	D.x += Data->PoleArena.X;
	D.z += Data->PoleArena.Y;
	Course->Build(D, *Data);
	AStridesActivityPost* Post = W.World->SpawnActor<AStridesActivityPost>();
	Post->Setup(*A, Course);
	AStridesHorse* Horse = W.World->SpawnActor<AStridesHorse>();
	Horse->Course = Course;
	Horse->bAnyRefusalStopsForTest = bFix;
	Horse->PlaceAt(A->startX, A->startZ + 4, PI, 0);
	AStridesPlayerController* PC = W.World->SpawnActor<AStridesPlayerController>();
	AStridesRider* Rider = W.World->SpawnActor<AStridesRider>(Horse->GetActorLocation() + FVector(0, 0, 90), FRotator::ZeroRotator);
	if (!PC || !Rider || !Rider->TryMount(PC)) return Res;
	PC->SetViewCssForTest(FVector2D(844, 390));
	const double Dt = 1.0 / 30;
	auto Frame = [&]() { PC->StepCommands(Dt); Horse->Tick(Dt); };
	PC->FeedKey(TEXT("KeyE"), true, false);
	Frame();
	PC->FeedKey(TEXT("KeyE"), false, false);
	for (int32 K = 0; K < 120 && Course->Screen() != AStridesCourse::EScreen::Presentation; K++) { if (Course->DialogOpen()) Course->AdvanceDialog(); Frame(); }
	Course->PressScreenButton(TEXT("enter"));
	for (int32 K = 0; K < 300 && !(Course->Run() && Course->Run()->step() == strides::CsoStep::Course); K++) Frame();
	Res.bEntered = Course->Run() && Course->Run()->step() == strides::CsoStep::Course && Course->Run()->course().active;
	// Oxer 6B (rang 8) : cheval posé 5 m derrière sa face arrière, dans son axe, tourné vers lui (sens −1).
	int32 I6B = -1;
	for (int32 K = 0; K < Course->CourseFenceCount(); K++) if (Course->Obstacles()[K].label == "6B") I6B = K;
	if (I6B < 0) return Res;
	const strides::CsoObstacle& O = Course->Obstacles()[I6B];
	Horse->PlaceAt(O.x + O.n.x * (O.back + 5), O.z + O.n.z * (O.back + 5), FMath::Atan2(-O.n.x, -O.n.z), 0);
	Frame();
	strides::ScenarioScript S;
	S.id = "test-refus-6b";
	S.stop = "frames";
	S.maxFrames = 1200;
	// Cadence prise au clavier (W 1,5 s), puis rien pendant 20 s, puis gauche tenue 3 s et avant 2 s.
	S.inputs = {{1, "KeyW", true}, {46, "KeyW", false}, {800, "KeyA", true}, {890, "KeyA", false}, {900, "KeyW", true}, {960, "KeyW", false}};
	AStridesScenarioRunner* R = W.World->SpawnActor<AStridesScenarioRunner>();
	R->bApplyStart = false;
	R->Configure(S, FString(), 1, false);
	double H0 = 0;
	for (int32 K = 0; K < S.maxFrames + 2 && !R->IsDone(); K++)
	{
		R->StepFrame();
		Frame();
		for (const FString& E : Horse->LastEvents()) Res.Rears += E == TEXT("horse:refuse");
		if (R->FrameIndex() == 790) { Res.CadAfter = Horse->CsoState().hasCadence ? Horse->CsoState().cadence : 0; H0 = Horse->CsoState().heading; }
	}
	Res.HeadingTurned = FMath::Abs(FMath::UnwindRadians(Horse->CsoState().heading - H0));
	Res.FinalDist = strides::probeObstacles(Course->Obstacles(), -1, Horse->CsoState(), Data->HorseParams()).dist;
	Res.Stuck = R->StuckEpisodes().Num();
	return Res;
}
}  // namespace StridesScenarioRunnerTest

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStridesScenarioRefusAReboursTest, "Strides.Scenario.RefusAReboursCadence", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FStridesScenarioRefusAReboursTest::RunTest(const FString&)
{
	using namespace StridesScenarioRunnerTest;
	// Le jeu (Development comme Shipping) suit la règle du web : la valeur par défaut est celle du web.
	TestFalse(TEXT("règle du jeu = règle du web (option n° 46 non appliquée)"), GetDefault<AStridesHorse>()->bAnyRefusalStopsForTest);
	const FRefusResult Before = RunRefus(false);
	const FRefusResult After = RunRefus(true);
	AddInfo(FString::Printf(TEXT("règle du web (jeu) : %d cabré(s), cadence à 26 s %.2f, %d épisode(s) contre l'obstacle ; option n° 46 : %d cabré(s), cadence %.2f, %d épisode(s), demi-tour %.2f rad, distance finale %.2f m"),
		Before.Rears, Before.CadAfter, Before.Stuck, After.Rears, After.CadAfter, After.Stuck, After.HeadingTurned, After.FinalDist));
	TestTrue(TEXT("épreuve en cours (avant)"), Before.bEntered);
	TestTrue(TEXT("épreuve en cours (après)"), After.bEntered);
	// Règle du web (celle du jeu) : refus en boucle, cadence gardée, cheval détecté contre l'obstacle.
	TestTrue(FString::Printf(TEXT("avant : refus en boucle (%d cabrés)"), Before.Rears), Before.Rears >= 3);
	TestTrue(FString::Printf(TEXT("avant : cadence gardée (%.2f)"), Before.CadAfter), Before.CadAfter > 1.0);
	TestTrue(TEXT("avant : épisode contre l'obstacle"), Before.Stuck >= 1);
	// Option n° 46 (à valider par Julien, non appliquée au jeu) : un seul cabré, cheval arrêté, puis dégagé par le joueur.
	TestEqual(TEXT("après : un seul cabré"), After.Rears, 1);
	TestEqual(TEXT("après : cadence remise à 0"), After.CadAfter, 0.0);
	TestEqual(TEXT("après : aucun épisode contre l'obstacle"), After.Stuck, 0);
	TestTrue(FString::Printf(TEXT("après : demi-tour au clavier (%.2f rad)"), After.HeadingTurned), After.HeadingTurned > 1.0);
	TestTrue(FString::Printf(TEXT("après : cheval sorti de l'obstacle (%.2f m)"), After.FinalDist), After.FinalDist > 1.5);
	return true;
}

#endif
