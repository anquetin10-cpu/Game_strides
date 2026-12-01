// Déroulé d'épreuve (tranche T4, unreal/docs/parite/cso-ecarts.md §4) dans le moteur :
//  - Strides.Parite.CsoRun : miroir de unreal/core/tests/test_core.cpp (testCsoRuns) par le chemin du jeu — AStridesCourse
//    construit avec les données (Content/Data : règles, lignes, textes), puis chaque scénario t4-* et « droit » de
//    unreal/core/tests/oracles/cso_runs/ (français et anglais) rejoué image par image : événements d'obstacle passés à HandleFenceOut (cause
//    traduite par le jeu), image passée à TickRun ; comparés comme dans le banc du cœur : appels d'interface et sons
//    journalisés par l'acteur, cadence remise à 0 par un refus et réécrite en sortie de piste, étape, objectif et pas de
//    l'étape, état de l'épreuve (chrono, cloche, fautes, refus, pénalités de temps, élimination, manche), mode de
//    concours, tableau de chrono (données et textes), numéro surligné, barres remises (appliquées par l'acteur), public
//    en liesse et journal des fautes (libellé, type, cause, texte de la cause traduit par le jeu) ;
//  - Strides.Cso.RunInGame : AStridesHorse, AStridesRider et AStridesCourse réels dans un monde de test : entrée de piste
//    rejointe à cheval, annonce, cloche, ligne de départ franchie (bip), puis descente de cheval (AStridesRider::Dismount)
//    pendant le parcours : éliminé ; tranche T7 : modèle du HUD nourri en jeu, DrawHUD du HUD de débogage appelé en
//    épreuve (retour anticipé : rien dessiné), boutons tactiles repliés par UStridesTouchControls::Sync (le corps de
//    NativeTick) puis rendus au bilan ;
//  - Strides.Cso.HudClock : temporisations du HUD sur l'horloge murale (setTimeout du web) : le pas du cheval (temps de
//    jeu) ne les fait pas échoir, l'heure murale si, sans pas du cheval (pause) ;
//  - Strides.Hud.ObjectiveLines : lignes d'objectif du HUD de débogage (objectif de l'épreuve, puis mission de carrière
//    lancée ; état des missions hors épreuve).
#include "Misc/AutomationTest.h"
#include "StridesCsoHud.h"
#include "Blueprint/UserWidget.h"
#include "Camera/CameraComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "StridesCore/CsoCourse.h"
#include "StridesCore/CsoFences.h"
#include "StridesCore/CsoRun.h"
#include "StridesCore/MiniJson.h"
#include "StridesCourse.h"
#include "StridesDataSubsystem.h"
#include "StridesHorse.h"
#include "StridesHUD.h"
#include "StridesRider.h"
#include "StridesTouchControls.h"
#include "StridesUnits.h"
#include "StridesOracleRuns.h"

// Lot V1 : tests hors Shipping (les crochets *ForTest qu'ils appellent n'y sont plus compilés).
#if WITH_DEV_AUTOMATION_TESTS

namespace StridesRunTest
{
// Monde de test autonome (instance de jeu, sous-système de données lu dans Content/Data).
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

// Parcours du Pôle tel que le construit AStridesWorldDirector (tracé des données décalé de la carrière).
AStridesCourse* SpawnPoleCourse(UWorld* World, const UStridesDataSubsystem& Data)
{
	AStridesCourse* Course = World->SpawnActor<AStridesCourse>();
	strides::CourseDesign D = Data.PoleCourse();
	D.x += Data.PoleArena.X;
	D.z += Data.PoleArena.Y;
	Course->Build(D, Data);
	return Course;
}

// Format du journal d'AStridesCourse (« fn | arg | arg ») appliqué aux appels relevés dans le jeu web.
FString CallLine(const J& C)
{
	FString L = UTF8_TO_TCHAR(C["fn"].s.c_str());
	for (const J& A : C["args"].a) L += TEXT(" | ") + (A.t == J::Num ? FString::SanitizeFloat(A.n) : FString(UTF8_TO_TCHAR(A.s.c_str())));
	return L;
}
}  // namespace StridesRunTest

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStridesPariteCsoRunTest, "Strides.Parite.CsoRun", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FStridesPariteCsoRunTest::RunTest(const FString&)
{
	using namespace StridesRunTest;
	const TArray<StridesOracleRuns::FEntry> Runs = StridesOracleRuns::List();
	if (!TestTrue(TEXT("index des oracles cso_runs lu"), Runs.Num() > 0)) return false;
	FTestWorld W(TEXT("StridesCsoRunTest"));
	if (!TestNotNull(TEXT("monde de test"), W.World)) return false;
	const UStridesDataSubsystem* Data = W.GI->GetSubsystem<UStridesDataSubsystem>();
	if (!TestNotNull(TEXT("sous-système de données"), Data) || !TestNotNull(TEXT("textes de l'épreuve (strings_cso.json)"), Data->CsoText())) return false;
	// Exécutions t4-*, t7-* (déroulé enregistré depuis le lancement de l'activité) et « droit » de l'index, chacune lue
	// seule (un fichier par exécution) par le lecteur du cœur.
	TArray<FString> Done;
	int32 Frames = 0, HudCmp = 0, AudioCmp = 0, BoardCmp = 0, LogCmp = 0, Bad = 0, LastJumps = 0;
	for (const StridesOracleRuns::FEntry& Entry : Runs)
	{
		if (!Entry.Id.StartsWith(TEXT("t4-")) && !Entry.Id.StartsWith(TEXT("t7-")) && Entry.Id != TEXT("droit")) continue;
		FString Text;
		if (!TestTrue(FString::Printf(TEXT("cso_runs/%s lu"), *Entry.File), FFileHelper::LoadFileToString(Text, *StridesOracleRuns::Path(Entry)))) return false;
		const std::string Utf8 = TCHAR_TO_UTF8(*Text);
		const J R = JParser(Utf8).parse();
		const std::string Id = R["id"].s, Lang = R["lang"].s;
		if (!TestTrue(FString::Printf(TEXT("cso_runs/%s conforme à l'index"), *Entry.File), Id == TCHAR_TO_UTF8(*Entry.Id) && Lang == TCHAR_TO_UTF8(*Entry.Lang) && (int32)R["frames"].a.size() == Entry.Frames)) return false;
		const J& Su = R["setup"];
		AStridesCourse* Course = SpawnPoleCourse(W.World, *Data);
		Course->Lang = UTF8_TO_TCHAR(Lang.c_str());
		if (!TestTrue(TEXT("épreuve préparée par les données"), Course->StartRun(UTF8_TO_TCHAR(Su["playerName"].s.c_str()), UTF8_TO_TCHAR(Su["horseName"].s.c_str())))) return false;
		int32 HudAt = 0, AudioAt = 0, RunBad = 0;
		auto Compare = [&](const J& Calls, bool bHud, int32 F)
		{
			TArray<FString> Want;
			for (const J& C : Calls.a)
			{
				const std::string& Src = C["src"].s;
				const std::string& Fn = C["fn"].s;
				// Mot d'appel (hud.jumpFeedback) compris depuis la tranche T7 ; fin de mission (closeDialog) depuis T11.
				const bool Keep = bHud ? Src == "gameplay/courses.js" || (Src == "gameplay/missions.js" && (Fn == "clearHint" || Fn == "closeDialog")) : Src == "gameplay/courses.js";
				if (Keep) Want.Add(CallLine(C));
			}
			const TArray<FString>& Log = bHud ? Course->HudLog() : Course->AudioLog();
			int32& At = bHud ? HudAt : AudioAt;
			TArray<FString> Got;
			for (; At < Log.Num(); At++) Got.Add(Log[At]);
			(bHud ? HudCmp : AudioCmp) += Want.Num();
			if (Got != Want)
			{
				if (++RunBad < 4) AddError(FString::Printf(TEXT("%hs (%hs) image %d : %s « %s » / web « %s »"), Id.c_str(), Lang.c_str(), F, bHud ? TEXT("interface") : TEXT("sons"), *FString::Join(Got, TEXT(" ; ")), *FString::Join(Want, TEXT(" ; "))));
			}
		};
		Compare(Su["calls"]["hud"], true, -1);
		AudioAt = Course->AudioLog().Num();
		int32 HlWant = -1, Resets = Course->RailResets();
		TArray<FString> LogWant;  // journal des fautes du jeu web (state.log), relevé quand il change
		auto Fail = [&](int32 F, const FString& What)
		{
			if (++RunBad < 4) AddError(FString::Printf(TEXT("%hs (%hs) image %d : %s"), Id.c_str(), Lang.c_str(), F, *What));
		};
		auto R6 = [](double V) { return FMath::FloorToDouble(V * 1e6 + 0.5) / 1e6; };  // Math.round(v * 1e6) / 1e6
		for (const J& Fr : R["frames"].a)
		{
			const int32 F = (int32)Fr["f"].num();
			const J& Ep = Fr["ep"];
			if (Ep.isNull()) continue;
			// Dernier saut du cheval (ep.lj, relevé quand il change), lu par le mot d'appel (tranche T7).
			if (Ep.o.count("lj"))
			{
				strides::CsoLastJump Lj;
				const J& V = Ep["lj"];
				Lj.has = !V.isNull();
				if (Lj.has)
				{
					Lj.num = V[0].isNull() ? -1 : (int)V[0].num();
					Lj.quality = V[1].isNull() ? std::string() : V[1].s;
				}
				Course->Run()->setLastJump(Lj);
				LastJumps++;
			}
			strides::CsoFenceOut Out;
			for (size_t K = 0; K < (size_t)Ep["e0"].num() && K < Fr["ev"].a.size(); K++)
			{
				const J& E = Fr["ev"][K];
				const std::string& En = E["e"].s;
				if ((En != "obstacle:clear" && En != "obstacle:fault" && En != "obstacle:refusal") || E["d"]["obstacle"]["course"].s != "cso") continue;
				strides::CsoFenceEvent Ev;
				Ev.kind = En == "obstacle:clear" ? strides::CsoFenceEventKind::Clear : En == "obstacle:fault" ? strides::CsoFenceEventKind::Fault : strides::CsoFenceEventKind::Refusal;
				Ev.obstacle = (int)E["d"]["obstacle"]["num"].num() - 1;
				Ev.dir = (int)E["d"]["dir"].num();
				if (!E["d"]["cause"].isNull()) Ev.cause = E["d"]["cause"].s;
				Out.events.push_back(Ev);
			}
			// Événements avant l'image : un refus compté remet la cadence à 0 (courses.js:265), lue ensuite par Run.update.
			const int32 Refusals0 = Course->Run()->state().refusals;
			strides::CsoCadence Cad{!Ep["cad"].isNull(), -12345.0};
			if (!Out.events.empty()) Course->HandleFenceOut(Out, Cad);
			if (Course->Run()->state().refusals != Refusals0 ? Cad.has && !(Cad.v == 0 && Ep["cad"].num() == 0) : Cad.v != -12345.0) Fail(F, TEXT("cadence remise à 0 par un refus compté"));
			strides::CsoRunFrame In;
			In.dt = Ep["dt"].num();
			In.time = Ep["gt"].num();
			In.x = Ep["x"].num();
			In.z = Ep["z"].num();
			In.heading = Ep["h"].num();
			In.focusX = Ep["fx"].isNull() ? In.x : Ep["fx"].num();
			In.focusZ = Ep["fz"].isNull() ? In.z : Ep["fz"].num();
			In.riding = Ep["mode"].s == "ride";
			In.driving = Ep["mode"].s == "drive";
			In.inTruck = !Ep["tk"].isNull() && Ep["tk"].b;
			In.vehicle = !Ep["vh"].isNull() && Ep["vh"].b;
			strides::CsoCadence Cad2{!Ep["cad"].isNull(), Ep["cad"].isNull() ? 0 : Ep["cad"].num()};
			if ((int)Ep["i"].num() != Course->Run()->stepIndex()) Fail(F, TEXT("étape avant Run.update"));
			Course->TickRun(In, Cad2);
			Frames++;
			Compare(Fr["hud"], true, F);
			Compare(Fr["audio"], false, F);
			strides::CsoRun& Run = *Course->Run();
			// Cadence réécrite (sortie de piste), étape, objectif, pas de l'étape.
			if (Cad2.has != !Ep["cad1"].isNull() || (Cad2.has && Cad2.v != Ep["cad1"].num())) Fail(F, TEXT("cadence après l'image"));
			const J& Rr = Fr["run"];
			if ((int)Ep["i1"].num() != Run.stepIndex() || (int)Rr["i"].num() != Run.stepIndex() || Rr["text"].s != Run.text() || R6(Run.stepT()) != Rr["stepT"].num()) Fail(F, TEXT("étape / objectif"));
			// État de l'épreuve.
			const J& C = Rr["course"];
			const strides::CsoRunState& S = Run.state();
			const bool bElim = !C["eliminated"].isNull();
			if (C["started"].b != S.started || R6(S.t) != C["t"].num() || (int)C["next"].num() != S.next || (int)C["faults"].num() != S.faults || (int)C["refusals"].num() != S.refusals ||
				(int)C["fenceRefusals"].num() != S.fenceRefusals || C["finished"].b != S.finished || bElim != S.eliminated || (bElim && C["eliminated"].s != S.eliminatedReason) ||
				(int)C["timeFaults"].num() != S.timeFaults || R6(S.bell) != C["bell"].num() || (int)C["attempt"].num() != S.attempt || C["running"].b != S.running)
				Fail(F, TEXT("état de l'épreuve"));
			// Mode de concours (game.course) et tableau de chrono (données et textes de hud.js).
			const J& Gc = Fr["course"];
			const strides::CsoCourseMode& M = Run.course();
			if (Gc.isNull() != !M.active || (M.active && (Gc["running"].b != M.running || Gc["pre"].b != M.pre || Gc["controls"].s != "cso" || (Gc["next"].isNull() ? -1 : (int)Gc["next"]["num"].num() - 1) != M.next)))
				Fail(F, TEXT("mode de concours"));
			strides::CsoBoard B;
			const bool bBoard = Run.board(B);
			const J& Wb = Fr["board"];
			if (Wb.isNull() != !bBoard) Fail(F, TEXT("tableau présent / absent"));
			else if (bBoard)
			{
				bool bSame = Wb["started"].b == B.started && R6(B.bell) == Wb["bell"].num() && R6(B.t) == Wb["t"].num() && (int)Wb["ta"].num() == B.ta && (int)Wb["pen"].num() == B.pen &&
					Wb["over"].b == B.over && Wb["next"].s == B.next && Wb["finished"].b == B.finished && Wb["eliminated"].b == B.eliminated;
				for (int K = 0; K < 4; K++) bSame = bSame && Wb["txt"][(size_t)K].s == B.txt[K];
				if (!bSame) Fail(F, TEXT("tableau de chrono"));
				BoardCmp++;
			}
			// Numéro surligné, barres remises (appliquées par AStridesCourse), public en liesse.
			if (!Ep["hl"].isNull()) HlWant = (int)Ep["hl"].num();
			if (Run.highlight() != HlWant) Fail(F, FString::Printf(TEXT("numéro surligné %d / %d"), Run.highlight(), HlWant));
			if (Course->RailResets() - Resets != (Ep["rr"].isNull() ? 0 : (int)Ep["rr"].num())) Fail(F, TEXT("barres remises"));
			Resets = Course->RailResets();
			if (Run.takeCheer() != (Ep["cheer"].isNull() ? 0.0 : Ep["cheer"].num())) Fail(F, TEXT("public en liesse"));
			// Journal des fautes (libellé, type, cause, texte de la cause ; absent = vide).
			if (!Ep["lg"].isNull())
			{
				LogWant.Reset();
				for (const J& E : Ep["lg"].a)
				{
					FString Row;
					for (size_t K = 0; K < 4; K++) Row += (K ? TEXT("|") : TEXT("")) + (E[K].isNull() ? FString() : FString(UTF8_TO_TCHAR(E[K].s.c_str())));
					LogWant.Add(Row);
				}
				LogCmp++;
			}
			TArray<FString> LogGot;
			for (const strides::CsoRunLog& E : S.log) LogGot.Add(FString(UTF8_TO_TCHAR(E.label.c_str())) + TEXT("|") + UTF8_TO_TCHAR(E.kind.c_str()) + TEXT("|") + UTF8_TO_TCHAR(E.cause.c_str()) + TEXT("|") + UTF8_TO_TCHAR(E.causeText.c_str()));
			if (LogGot != LogWant) Fail(F, FString::Printf(TEXT("journal des fautes « %s » / web « %s »"), *FString::Join(LogGot, TEXT(" ; ")), *FString::Join(LogWant, TEXT(" ; "))));
		}
		Bad += RunBad;
		if (RunBad == 0) Done.Add(FString::Printf(TEXT("%hs %hs"), Id.c_str(), Lang.c_str()));
		Course->Destroy();
	}
	const TCHAR* Required[] = {TEXT("droit"), TEXT("t4-sans-faute"), TEXT("t4-depart-lance"), TEXT("t4-cloche"), TEXT("t4-erreur-parcours"), TEXT("t4-deux-refus"),
		TEXT("t4-temps-limite"), TEXT("t4-descente"), TEXT("t4-saute-avant-depart"), TEXT("t4-arrivee-barre"), TEXT("t4-lignes"), TEXT("t4-gardes"), TEXT("t4-un-point"), TEXT("t4-entree"),
		TEXT("t4-lance-limites"), TEXT("t4-lance-limites-gauche"), TEXT("t4-lance-loin"), TEXT("t4-lance-large"), TEXT("t4-lance-cap"), TEXT("t4-lance-derriere"), TEXT("t4-hors-parcours"),
		TEXT("t4-sortie-descente"), TEXT("t7-parfait-barre-2")};
	for (const TCHAR* Id : Required)
		for (const TCHAR* L : {TEXT("fr"), TEXT("en")}) TestTrue(FString::Printf(TEXT("scénario %s (%s) rejoué"), Id, L), Done.Contains(FString::Printf(TEXT("%s %s"), Id, L)));
	TestEqual(TEXT("écarts au jeu web (interface, sons, état, cadence, mode de concours, tableau, surlignage, barres, public, journal)"), Bad, 0);
	TestTrue(TEXT("journal des fautes relevé"), LogCmp > 0);
	TestTrue(TEXT("derniers sauts relevés (mot d'appel)"), LastJumps > 0);
	const FString Info = FString::Printf(TEXT("déroulé d'épreuve dans le jeu : %d exécutions sans écart, %d images, %d appels d'interface (mots d'appel compris), %d sons, %d tableaux, %d changements du journal des fautes et %d derniers sauts"), Done.Num(), Frames, HudCmp, AudioCmp, BoardCmp, LogCmp, LastJumps);
	AddInfo(Info);
	UE_LOG(LogTemp, Display, TEXT("Strides.Parite.CsoRun : %s"), *Info);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStridesCsoRunInGameTest, "Strides.Cso.RunInGame", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FStridesCsoRunInGameTest::RunTest(const FString&)
{
	using namespace StridesRunTest;
	FTestWorld W(TEXT("StridesCsoRunInGameTest"));
	if (!TestNotNull(TEXT("monde de test"), W.World)) return false;
	const UStridesDataSubsystem* Data = W.GI->GetSubsystem<UStridesDataSubsystem>();
	if (!TestNotNull(TEXT("sous-système de données"), Data)) return false;
	AStridesCourse* Course = SpawnPoleCourse(W.World, *Data);
	if (!TestTrue(TEXT("épreuve lancée (règles et textes des données)"), Course->StartRun(TEXT("Alex"), TEXT("Comète")))) return false;
	const strides::CsoRunConfig& Cfg = Course->Run()->config();
	AStridesHorse* Horse = W.World->SpawnActor<AStridesHorse>();
	Horse->Course = Course;
	const double Dt = 1.0 / 30;
	auto Logged = [&](const FString& Line) { return Course->HudLog().Contains(Line) || Course->AudioLog().Contains(Line); };
	// 1) Cheval posé à l'entrée de la carrière, cavalier en selle (AStridesRider::TryMount) : entrée, annonce, cloche.
	Horse->PlaceAt(Cfg.gateX, Cfg.gateZ, Cfg.start.rot, 0);
	AStridesRider* Rider = W.World->SpawnActor<AStridesRider>(Horse->GetActorLocation() + FVector(0, 0, 90), FRotator::ZeroRotator);
	if (!TestTrue(TEXT("cavalier en selle"), Rider && Rider->TryMount(nullptr) && Horse->Rider == Rider)) return false;
	TestTrue(TEXT("caméra de concours inactive avant l'entrée en piste"), !Horse->IsCourseCameraActive());
	for (int32 K = 0; K < 90 && Course->Run()->step() != strides::CsoStep::Course; K++) Horse->Tick(Dt);
	// Tranche T6 : de l'entrée en piste à la sortie (game.course.camera), la caméra du cheval est la caméra de concours ;
	// FOV vertical amorti vers 58° (lissé), appliqué au rendu par paliers de plus de 0,05°.
	const strides::CsoCamState& Cs = Horse->CourseCameraState();
	TestTrue(FString::Printf(TEXT("caméra de concours active en épreuve, FOV vertical lissé %.4f°, appliqué %.4f° (composant %.4f°)"), Cs.fov, Cs.camFov, Horse->CourseCameraComponent()->FieldOfView),
		Horse->IsCourseCameraActive() && Horse->CourseCameraComponent()->IsActive() && FMath::Abs(Cs.fov - 58.0) <= 0.05 && FMath::Abs(Cs.camFov - Cs.fov) <= 0.05 &&
		FMath::Abs(Horse->CourseCameraComponent()->FieldOfView - Cs.camFov) <= 1e-4);
	TestTrue(TEXT("parcours atteint (entrée de piste, capacité, présentation, entrée en piste, cloche)"), Course->Run()->step() == strides::CsoStep::Course);
	TestTrue(TEXT("annonce du dossard"), Course->HudLog().ContainsByPredicate([](const FString& L) { return L.StartsWith(TEXT("big | N° ")) && L.EndsWith(TEXT(" · Alex | et Comète | 2400.0")); }));
	TestTrue(TEXT("cloche : grand message et son"), Logged(TEXT("big | CLOCHE | Tu as 45 s pour franchir la ligne de départ | 2000.0")) && Logged(TEXT("bell")));
	TestTrue(TEXT("chrono pas lancé avant la ligne"), !Course->Run()->state().started);
	// Tranche T7 : HUD d'épreuve nourri par l'épreuve (classes de concours, tableau « Départ … s »), HUD de débogage et
	// boutons hors épreuve masqués.
	{
		const strides::CsoHud& H = Course->HudModel();
		strides::CsoBoard B;
		Course->Run()->board(B);
		TestTrue(FString::Printf(TEXT("HUD d'épreuve : cso-ctl, cso-sober, cso-on, tableau « %hs %hs »"), H.boardText(0).c_str(), H.boardText(1).c_str()),
			H.csoCtl() && H.csoSober() && H.csoOn() && !H.boardHidden() && H.boardText(0) == B.txt[0] && H.boardText(1) == B.txt[1] && H.boardText(0).rfind("Départ ", 0) == 0);
		TestTrue(FString::Printf(TEXT("HUD d'épreuve : grand message « %hs » reçu"), H.bigTitle().c_str()), H.bigTitle() == "CLOCHE");
		TestFalse(TEXT("HUD de débogage masqué en épreuve"), AStridesHUD::DebugVisible(&H));
		TestTrue(TEXT("boutons tactiles en épreuve : SAUT seul"), UStridesTouchControls::ButtonVisible(TEXT("Jump"), &H) && !UStridesTouchControls::ButtonVisible(TEXT("Save"), &H) &&
			!UStridesTouchControls::ButtonVisible(TEXT("Interact"), &H) && !UStridesTouchControls::ButtonVisible(TEXT("Boost"), &H) && !UStridesTouchControls::ButtonVisible(TEXT("Phone"), &H) &&
			!UStridesTouchControls::ButtonVisible(TEXT("Mission"), &H) && !UStridesTouchControls::ButtonVisible(TEXT("Load"), &H));
	}
	// Effets réels (contrôle adverse de T7) : DrawHUD du HUD de débogage appelé en épreuve sur une toile de 844 × 390 (retour
	// anticipé : ni lignes ni minicarte) ; widget des commandes tactiles replié par Sync, le corps de son NativeTick.
	AStridesHUD* DebugHud = W.World->SpawnActor<AStridesHUD>();
	UCanvas* Toile = NewObject<UCanvas>();
	Toile->SizeX = 844;
	Toile->SizeY = 390;
	if (DebugHud) DebugHud->SetCanvasForTest(Toile);
	if (DebugHud) DebugHud->DrawHUD();
	TestTrue(TEXT("DrawHUD en épreuve : rien dessiné (retour anticipé)"), DebugHud && !DebugHud->DrewDebugLastFrame());
	// Jalon J2d : en épreuve (cso-sober, cso-on), ni objectif, ni télémétrie, ni invite d'action dans la surcouche.
	{
		const AStridesHUD::FRaceOverlay O = AStridesHUD::RaceOverlay(Course->HudModel(), true, TEXT("Parcours"), TEXT("Galop"), 6.0, TEXT("Terminer"), false);
		TestTrue(TEXT("épreuve : surcouche vide (HUD sobre du web)"), O.Objective.IsEmpty() && O.Telemetry.IsEmpty() && O.Prompt.IsEmpty());
	}
	// Tranche T8 : widget en mode tactile, cavalière en selle (bouton SAUT du mode « ride ») ; en épreuve, SAUT et pause seuls.
	UStridesTouchControls* Touch = CreateWidget<UStridesTouchControls>(W.World, UStridesTouchControls::StaticClass());
	strides::CsoInput TouchCmd;
	if (Touch)
	{
		Touch->SetTouchMode(true);
		Touch->SetCommandsForTest(&TouchCmd, true);
		Touch->SetViewCssForTest(FVector2D(844, 390));
		Touch->Sync();
	}
	const TArray<FString> InRace = Touch ? Touch->VisibleButtons() : TArray<FString>();
	TestTrue(FString::Printf(TEXT("commandes tactiles en épreuve : boutons visibles « %s » (SAUT et pause seuls)"), *FString::Join(InRace, TEXT(", "))), InRace == (TArray<FString>{TEXT("Jump"), TEXT("Pause")}));
	// 2) Cheval posé 6 m avant la ligne de départ, dans son axe, au trot : ligne franchie, bip, chrono lancé.
	Horse->PlaceAt(Cfg.start.x - FMath::Sin(Cfg.start.rot) * 6, Cfg.start.z - FMath::Cos(Cfg.start.rot) * 6, Cfg.start.rot, 4.6);
	for (int32 K = 0; K < 60 && !Course->Run()->state().started; K++) Horse->Tick(Dt);
	TestTrue(TEXT("ligne de départ franchie : chrono lancé, bip"), Course->Run()->state().started && Logged(TEXT("tone | 1568.0 | 0.1 | sine | 0.08")));
	for (int32 K = 0; K < 10; K++) Horse->Tick(Dt);
	TestTrue(TEXT("chrono qui tourne"), Course->Run()->state().t > 0.3);
	// 3) Descente de cheval pendant le parcours (le 1 n'est pas encore atteint) : éliminé à l'image suivante
	//    (courses.js:329), bilan.
	Rider->Dismount(nullptr);
	TestTrue(TEXT("cavalier à pied"), Horse->Rider == nullptr);
	Horse->Tick(Dt);
	TestTrue(TEXT("à pied : caméra de concours quittée (perche du monde ouvert)"), !Horse->IsCourseCameraActive() && !Horse->CourseCameraComponent()->IsActive());
	const strides::CsoRunState& S = Course->Run()->state();
	TestTrue(FString::Printf(TEXT("descente : éliminé (« %hs »)"), S.eliminatedReason.c_str()), S.eliminated && S.eliminatedReason == "Tu es descendu de cheval : éliminé.");
	TestTrue(TEXT("descente : grand message ÉLIMINÉ et cloche double"), Logged(TEXT("big | ÉLIMINÉ | Tu es descendu de cheval : éliminé. | 2600.0")) && Logged(TEXT("bell | 2.0")));
	TestTrue(TEXT("bilan (étape suivante)"), Course->Run()->step() == strides::CsoStep::Result);
	TestTrue(TEXT("HUD d'épreuve : ÉLIMINÉ reçu, mode concours quitté au bilan, HUD de débogage rendu"), Course->HudModel().bigTitle() == "ÉLIMINÉ" && !Course->HudModel().csoCtl() &&
		AStridesHUD::DebugVisible(&Course->HudModel()) && UStridesTouchControls::ButtonVisible(TEXT("Save"), &Course->HudModel()));
	// Cavalière à pied (pas de SAUT : mode « foot » du web) ; hors épreuve, boutons du portage et pause.
	if (Touch)
	{
		Touch->SetCommandsForTest(&TouchCmd, false);
		Touch->Sync();
	}
	const TArray<FString> AtResult = Touch ? Touch->VisibleButtons() : TArray<FString>();
	TestTrue(FString::Printf(TEXT("commandes tactiles au bilan : %d boutons visibles « %s »"), AtResult.Num(), *FString::Join(AtResult, TEXT(", "))),
		AtResult.Num() == 8 && AtResult.Contains(TEXT("Pause")) && !AtResult.Contains(TEXT("Jump")));
	AddInfo(FString::Printf(TEXT("épreuve en jeu : %d appels d'interface, %d sons ; %s"), Course->HudLog().Num(), Course->AudioLog().Num(), *Course->StatusText()));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStridesCsoHudClockTest, "Strides.Cso.HudClock", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FStridesCsoHudClockTest::RunTest(const FString&)
{
	// Temporisations du HUD d'épreuve (setTimeout du web : horloge murale, qui court en pause et ne suit pas le ralenti) :
	// le monde de test ne tourne pas (heure murale fixe), le cheval fait des pas de jeu ; l'heure murale est avancée à la
	// main par SyncHudClock, comme le fait le widget d'épreuve à chaque image, pas du cheval ou non.
	using namespace StridesRunTest;
	FTestWorld W(TEXT("StridesCsoHudClockTest"));
	if (!TestNotNull(TEXT("monde de test"), W.World)) return false;
	const UStridesDataSubsystem* Data = W.GI->GetSubsystem<UStridesDataSubsystem>();
	if (!TestNotNull(TEXT("sous-système de données"), Data)) return false;
	AStridesCourse* Course = SpawnPoleCourse(W.World, *Data);
	if (!TestTrue(TEXT("épreuve lancée"), Course->StartRun(TEXT("Alex"), TEXT("Comète")))) return false;
	const strides::CsoRunConfig& Cfg = Course->Run()->config();
	AStridesHorse* Horse = W.World->SpawnActor<AStridesHorse>();
	Horse->Course = Course;
	Horse->PlaceAt(Cfg.gateX, Cfg.gateZ, Cfg.start.rot, 0);
	AStridesRider* Rider = W.World->SpawnActor<AStridesRider>(Horse->GetActorLocation() + FVector(0, 0, 90), FRotator::ZeroRotator);
	if (!TestTrue(TEXT("cavalier en selle"), Rider && Rider->TryMount(nullptr))) return false;
	const double Dt = 1.0 / 30;
	for (int32 K = 0; K < 90 && Course->Run()->step() != strides::CsoStep::Course; K++) Horse->Tick(Dt);
	const strides::CsoHud& H = Course->HudModel();
	const double W0 = Course->WallSeconds();
	TestTrue(FString::Printf(TEXT("cloche : grand message « %hs » affiché"), H.bigTitle().c_str()), !H.bigHidden() && H.bigTitle() == "CLOCHE");
	// 3 s de pas du cheval (temps de jeu), heure murale inchangée : la cloche (2 000 ms) reste affichée.
	for (int32 K = 0; K < 90; K++) Horse->Tick(Dt);
	TestTrue(TEXT("3 s de pas du cheval sans heure murale : CLOCHE toujours affichée"), !H.bigHidden() && H.bigTitle() == "CLOCHE");
	// Heure murale avancée sans pas du cheval (pause) : 1,9 s, la cloche reste ; 2,1 s, elle est retirée ; un retour en
	// arrière est ignoré.
	Course->SyncHudClock(W0 + 1.9);
	TestTrue(TEXT("1,9 s d'heure murale : CLOCHE affichée"), !H.bigHidden());
	Course->SyncHudClock(W0 + 2.1);
	TestTrue(TEXT("2,1 s d'heure murale, sans pas du cheval : CLOCHE retirée"), H.bigHidden());
	const int64 Now = H.now();
	Course->SyncHudClock(W0 + 1.0);
	TestEqual(TEXT("heure murale en arrière : horloge du HUD inchangée"), (int64)H.now(), Now);
	TestEqual(TEXT("2,1 s d'heure murale = 6 300 ticks de 1/3 ms"), (int64)H.now(), (int64)6300);
	// Hauteur réelle du viewport transmise par le widget d'épreuve au modèle (innerHeight du web, hud.js:447) : deux toasts
	// au plus sur un écran de plus de 420 px CSS (iPad, fenêtre Mac 1280 × 720), un seul en 844 × 390.
	{
		UStridesCsoHud* Widget = CreateWidget<UStridesCsoHud>(W.World, UStridesCsoHud::StaticClass());
		if (!TestNotNull(TEXT("widget UStridesCsoHud"), Widget)) return false;
		strides::CsoHud& M = Course->HudModel();
		Widget->SetCourseViewport(FVector2D(1280, 720));
		TestEqual(TEXT("viewport 1280 × 720 : hauteur transmise au modèle de l'épreuve"), M.viewportHeight(), 720.0);
		M.toast("a");
		M.toast("b");
		M.toast("c");
		TestEqual(TEXT("720 px de haut : deux toasts au plus"), (int32)M.toasts().size(), 2);
		Widget->SetCourseViewport(FVector2D(844, 390));
		M.toast("d");
		TestEqual(TEXT("390 px de haut : un seul toast"), (int32)M.toasts().size(), 1);
		UStridesCsoHud* FrozenW = CreateWidget<UStridesCsoHud>(W.World, UStridesCsoHud::StaticClass());
		strides::CsoHud Other;
		FrozenW->SetFrozen(&Other);
		FrozenW->SetCourseViewport(FVector2D(1280, 720));
		TestEqual(TEXT("widget figé (captures) : modèle de l'épreuve inchangé"), M.viewportHeight(), 390.0);
		FrozenW->SetFrozen(nullptr);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStridesHudObjectiveLinesTest, "Strides.Hud.ObjectiveLines", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FStridesHudObjectiveLinesTest::RunTest(const FString&)
{
	// Second contrôle adverse de T4 : la mission de carrière lancée pendant l'épreuve (touche M) reste affichée.
	const FString Obj = TEXT("Franchis la ligne de départ"), Mission = TEXT("Premier contrat · rejoindre Pôle"), None = TEXT("Aucune mission active");
	auto Expect = [this](const TCHAR* What, const TArray<FString>& Got, const TArray<FString>& Want)
	{
		TestTrue(FString::Printf(TEXT("%s : « %s » / attendu « %s »"), What, *FString::Join(Got, TEXT(" ; ")), *FString::Join(Want, TEXT(" ; "))), Got == Want);
	};
	Expect(TEXT("épreuve en cours, mission lancée : objectif puis mission"), AStridesHUD::ObjectiveLines(true, Obj, TEXT("m1"), Mission), TArray<FString>{Obj, Mission});
	Expect(TEXT("épreuve en cours, aucune mission : objectif seul"), AStridesHUD::ObjectiveLines(true, Obj, FString(), None), TArray<FString>{Obj});
	Expect(TEXT("épreuve en cours, objectif vide (cloche), mission lancée : mission seule"), AStridesHUD::ObjectiveLines(true, FString(), TEXT("m1"), Mission), TArray<FString>{Mission});
	Expect(TEXT("hors épreuve : état des missions"), AStridesHUD::ObjectiveLines(false, FString(), FString(), None), TArray<FString>{None});
	Expect(TEXT("hors épreuve, mission lancée : mission"), AStridesHUD::ObjectiveLines(false, FString(), TEXT("m1"), Mission), TArray<FString>{Mission});
	return true;
}

#endif  // WITH_DEV_AUTOMATION_TESTS
