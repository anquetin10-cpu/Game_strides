// Lot M3 : exécuteur de scénario déterministe (voir StridesScenarioRunner.h). Corps compilé hors Shipping seulement.
#include "StridesScenarioRunner.h"

#if STRIDES_SCENARIO
#include "EngineUtils.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Kismet/GameplayStatics.h"
#include "StridesCore/CsoRun.h"
#include "StridesCore/Ranking.h"
#include "StridesCourse.h"
#include "StridesDataSubsystem.h"
#include "StridesHorse.h"
#include "StridesPlayerController.h"
#include "StridesProgressionSubsystem.h"
#include "StridesRider.h"
#include "StridesSaveSubsystem.h"
#include "StridesUnits.h"
#include "StridesMemoryProbe.h"
#endif

AStridesScenarioRunner::AStridesScenarioRunner()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;
}

#if !STRIDES_SCENARIO
bool AStridesScenarioRunner::Requested() { return false; }
void AStridesScenarioRunner::Tick(float DeltaSeconds) { Super::Tick(DeltaSeconds); }
#else

bool AStridesScenarioRunner::Requested()
{
	FString V;
	return FParse::Value(FCommandLine::Get(), TEXT("StridesScenario="), V) && !V.IsEmpty();
}

FString AStridesScenarioRunner::ScenarioPath(const FString& IdOrPath)
{
	if (IdOrPath.EndsWith(TEXT(".json")) && FPaths::FileExists(IdOrPath)) return IdOrPath;
	return FPaths::Combine(FPaths::ProjectContentDir(), TEXT("Data/scenarios"), IdOrPath + TEXT(".json"));
}

bool AStridesScenarioRunner::LoadScenario(const FString& IdOrPath, strides::ScenarioScript& Out, FString& Err)
{
	const FString Path = ScenarioPath(IdOrPath);
	FString Text;
	if (!FFileHelper::LoadFileToString(Text, *Path))
	{
		Err = FString::Printf(TEXT("fichier illisible : %s"), *Path);
		return false;
	}
	std::string E;
	if (!strides::parseScenario(TCHAR_TO_UTF8(*Text), Out, E))
	{
		Err = FString::Printf(TEXT("%s : %s"), *Path, UTF8_TO_TCHAR(E.c_str()));
		return false;
	}
	return true;
}

void AStridesScenarioRunner::Configure(const strides::ScenarioScript& InS, const FString& InOutDir, int32 Run, bool bInRecord)
{
	S = InS;
	OutDir = InOutDir;
	RunNo = Run;
	bRecord = bInRecord;
	bConfigured = true;
	Cursor = strides::ScenarioCursor();
	Recorder = strides::ScenarioRecorder();
	Detector = strides::StuckDetector();
	FinalState = strides::ScenarioFinal();
	Stuck.Reset();
	Rows.Reset();
	Frame = 0;
	StopFrame = -1;
	bDone = false;
	bSawResult = bSawRun = false;
	bFlushedOnce = false;
	ResultSince = -1;
	BadDtFrames = 0;
	LastFenceLog = 0;
	GuidePts.Reset();
	GuideS.Reset();
	GuideJumpFor = -1;
	GuideWait = 0;
	GuideMarginFor = -1;
	if (bRecord) S.inputs.clear();
	// Pas de temps fixe et graines : mêmes entrées → mêmes images.
	FApp::SetUseFixedTimeStep(true);
	FApp::SetFixedDeltaTime(S.dt);
	FMath::RandInit((int32)S.seed);
	FMath::SRandInit((int32)S.seed);
	const FString Base = FString::Printf(TEXT("%s-%d"), UTF8_TO_TCHAR(S.id.c_str()), RunNo);
	if (!OutDir.IsEmpty())
	{
		IFileManager::Get().MakeDirectory(*OutDir, true);
		CsvPath = FPaths::Combine(OutDir, Base + TEXT(".csv"));
		FinalPath = FPaths::Combine(OutDir, Base + TEXT(".final.json"));
		RecordedPath = bRecord ? FPaths::Combine(OutDir, UTF8_TO_TCHAR((S.id + ".recorded.json").c_str())) : FString();
	}
	Rows.Add(TEXT("frame,t,x,z,heading,speed,cadence,jumpT,refusing,brake,rearT,gait,step,next,started,finished,eliminated,faults,refusals,"
				  "ob,ob_s,ob_u,ob_nose,ob_dist,inside,nose_in,collisions,horse_events,fence_events,keys,world_dt,world_t"));
	UE_LOG(LogTemp, Display, TEXT("Strides scénario : %s (exécution %d%s), graine %u, dt %.6f s, %d entrées, arrêt « %s », sortie %s"),
		UTF8_TO_TCHAR(S.id.c_str()), RunNo, bRecord ? TEXT(", ENREGISTREMENT par le guide") : TEXT(""), S.seed, S.dt, (int32)S.inputs.size(),
		UTF8_TO_TCHAR(S.stop.c_str()), OutDir.IsEmpty() ? TEXT("aucune") : *OutDir);
}

AStridesPlayerController* AStridesScenarioRunner::PC() const
{
	UWorld* W = GetWorld();
	if (!W) return nullptr;
	if (AStridesPlayerController* P = Cast<AStridesPlayerController>(W->GetFirstPlayerController())) return P;
	TActorIterator<AStridesPlayerController> It(W);
	return It ? *It : nullptr;
}

AStridesHorse* AStridesScenarioRunner::Horse() const
{
	UWorld* W = GetWorld();
	if (!W) return nullptr;
	for (TActorIterator<AStridesHorse> It(W); It; ++It)
		if (It->Course) return *It;
	return nullptr;
}

AStridesCourse* AStridesScenarioRunner::Course() const
{
	AStridesHorse* H = Horse();
	return H ? H->Course : nullptr;
}

void AStridesScenarioRunner::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	LastWorldDt = DeltaSeconds;
	if (bConfigured && !bDone && Frame > 1 && FMath::Abs(DeltaSeconds - S.dt) > 1e-5) BadDtFrames++;
	if (bDone && bRestart)
	{
		// Lot S1 : exécution suivante du rejeu en boucle, même scénario, même sortie, numéro suivant.
		bRestart = false;
		Configure(Original, OutDir, RunNo + 1, false);
	}
	if (!bConfigured)
	{
		FString Id;
		FParse::Value(FCommandLine::Get(), TEXT("StridesScenario="), Id);
		strides::ScenarioScript Loaded;
		FString Err;
		if (!LoadScenario(Id, Loaded, Err))
		{
			UE_LOG(LogTemp, Error, TEXT("Strides scénario : REFUS, %s"), *Err);
			bConfigured = bDone = true;
			return;
		}
		FString Out;
		if (!FParse::Value(FCommandLine::Get(), TEXT("StridesScenarioOut="), Out)) Out = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Scenarios"));
		int32 Run = 1;
		FParse::Value(FCommandLine::Get(), TEXT("StridesScenarioRun="), Run);
		bQuit = FParse::Param(FCommandLine::Get(), TEXT("StridesScenarioQuit"));
		if (!FParse::Value(FCommandLine::Get(), TEXT("StridesScenarioLoop="), LoopsLeft))
			LoopsLeft = FParse::Param(FCommandLine::Get(), TEXT("StridesScenarioLoop")) ? -1 : 0;
		Original = Loaded;
		Configure(Loaded, Out, Run, FParse::Param(FCommandLine::Get(), TEXT("StridesScenarioRecord")));
	}
	StepFrame();
}

void AStridesScenarioRunner::ApplyStart()
{
	AStridesPlayerController* P = PC();
	AStridesHorse* H = Horse();
	if (!P || !H) return;
	// Condition de départ « pole-post » (la seule pose) : cheval à l'arrêt, cavalier en selle.
	H->PlaceAt(S.start.x, S.start.z, S.start.h, 0);
	AStridesRider* R = nullptr;
	if (APawn* Pawn = P->GetPawn()) R = Cast<AStridesRider>(Pawn);
	if (!R) for (TActorIterator<AStridesRider> It(GetWorld()); It && !R; ++It) R = *It;
	if (R && P->GetPawn() != H)
	{
		R->SetActorLocation(H->GetActorLocation() + FVector(0, 0, 90));
		const bool bOk = R->TryMount(P);
		UE_LOG(LogTemp, Display, TEXT("Strides scénario : départ %s en (%.2f ; %.2f) cap %.4f, cavalier %s"), UTF8_TO_TCHAR(S.start.kind.c_str()),
			S.start.x, S.start.z, S.start.h, bOk && P->GetPawn() == H ? TEXT("en selle") : TEXT("NON monté"));
	}
}

namespace
{
FString JoinBar(const TArray<FString>& A) { return FString::Join(A, TEXT("|")); }
}

void AStridesScenarioRunner::Sample()
{
	AStridesHorse* H = Horse();
	AStridesCourse* C = Course();
	if (!H) return;
	const strides::CsoHorseState& St = H->CsoState();
	const UStridesDataSubsystem* Data = GetGameInstance() ? GetGameInstance()->GetSubsystem<UStridesDataSubsystem>() : nullptr;
	const strides::CsoHorseParams& HP = Data ? Data->HorseParams() : strides::csoHorseDefaults();
	static const std::vector<strides::CsoObstacle> None;
	const std::vector<strides::CsoObstacle>& Obs = C ? C->Obstacles() : None;
	const strides::ObstacleProbe Pr = strides::probeObstacles(Obs, -1, St, HP);
	const strides::CsoRun* Run = C ? C->Run() : nullptr;
	const bool bRunLive = Run && !Run->finished();
	FString StepName = TEXT("none");
	if (Run) StepName = Run->finished() ? TEXT("done") : UTF8_TO_TCHAR(strides::csoStepName(Run->step()));
	// Événements d'obstacle du parcours écrits depuis l'image précédente.
	TArray<FString> NewFence;
	if (C)
	{
		const TArray<FString>& Log = C->FenceEventLog();
		if (Log.Num() < LastFenceLog) LastFenceLog = 0;
		for (int32 K = LastFenceLog; K < Log.Num(); K++) NewFence.Add(Log[K]);
		LastFenceLog = Log.Num();
	}
	const int32 Fr = Frame - 1;
	const double Cad = St.hasCadence ? St.cadence : 0.0;
	if (Detector.feed(Fr, St.x, St.z, Pr, Cad))
	{
		const strides::StuckEpisode& E = Detector.episodes().back();
		UE_LOG(LogTemp, Display, TEXT("Strides scénario : cheval contre l'obstacle %hs depuis l'image %d (5 s sans avancer de 1 m, cadence %.2f m/s, distance %.2f m, épaules %s, nez %s)"),
			Obs[E.obstacle].label.c_str(), E.startFrame, Cad, Pr.dist, Pr.inside ? TEXT("dedans") : TEXT("dehors"), Pr.noseIn ? TEXT("dans l'obstacle") : TEXT("dehors"));
	}
	Stuck = TArray<strides::StuckEpisode>(Detector.episodes().data(), (int32)Detector.episodes().size());
	const strides::CsoRunState* RS = Run ? &Run->state() : nullptr;
	Rows.Add(FString::Printf(TEXT("%d,%.4f,%.4f,%.4f,%.5f,%.4f,%.3f,%.3f,%d,%.3f,%.3f,%d,%s,%d,%d,%d,%d,%d,%d,%hs,%.3f,%.3f,%.3f,%.3f,%d,%d,%d,%s,%s,%s,%.6f,%.5f"),
		Fr, Fr * S.dt, St.x, St.z, St.heading, St.speed, Cad, St.jumpT, St.refusing, St.brake, St.rearT, H->GaitIndex, *StepName, RS ? RS->next : 0,
		RS ? RS->started : 0, RS ? RS->finished : 0, RS ? RS->eliminated : 0, RS ? RS->faults : 0, RS ? RS->refusals : 0,
		Pr.index >= 0 ? Obs[Pr.index].label.c_str() : "", Pr.s, Pr.u, Pr.nose, Pr.index >= 0 ? Pr.dist : -1.0, Pr.inside, Pr.noseIn, H->CollisionCount,
		*JoinBar(H->LastEvents()), *FString::Join(NewFence, TEXT("|")).Replace(TEXT(","), TEXT(";")), *PendingKeys, LastWorldDt,
		GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0));
	for (const FString& E : NewFence) UE_LOG(LogTemp, Display, TEXT("Strides scénario : image %d, %s"), Fr, *E);
	if (H->CollisionCount != LastCollisions && LastCollisions >= 0 && Pr.index >= 0 && Pr.dist < 1.5)
		UE_LOG(LogTemp, Verbose, TEXT("Strides scénario : image %d, contact du monde près de %hs"), Fr, Obs[Pr.index].label.c_str());
	LastCollisions = H->CollisionCount;
	// État final (cœur) : relevé tant que l'épreuve vit ; gardé après sa fin.
	FinalState.frames = Frame;
	FinalState.step = TCHAR_TO_UTF8(*StepName);
	if (bRunLive && RS)
	{
		bSawRun = true;
		FinalState.started = RS->started;
		FinalState.finished = RS->finished;
		FinalState.eliminated = RS->eliminated;
		FinalState.faults = RS->faults;
		FinalState.refusals = RS->refusals;
		FinalState.timeFaults = RS->timeFaults;
		FinalState.next = RS->next;
		FinalState.attempt = RS->attempt;
		FinalState.timeMs = (long long)FMath::RoundToDouble(RS->t * 1000.0);
	}
	if (C && C->Screen() == AStridesCourse::EScreen::Result)
	{
		if (!bSawResult) UE_LOG(LogTemp, Display, TEXT("Strides scénario : image %d, carte de bilan ouverte"), Fr);
		bSawResult = true;
		const strides::CsoResultCard& RC = C->ResultCard();
		FinalState.result = RC.title;
		for (const auto& Row : RC.rows)
			if (Row.first == "Récompense" || Row.first == "Reward") FinalState.reward = Row.second;
	}
	if (C)
	{
		FinalState.events.clear();
		for (const FString& E : C->FenceEventLog()) FinalState.events += (FinalState.events.empty() ? "" : " ; ") + std::string(TCHAR_TO_UTF8(*E));
	}
	if (const UStridesProgressionSubsystem* Pg = GetGameInstance() ? GetGameInstance()->GetSubsystem<UStridesProgressionSubsystem>() : nullptr)
	{
		FinalState.credits = Pg->Credits;
		FinalState.reputation = Pg->Reputation;
	}
	if (const UStridesSaveSubsystem* Sv = GetGameInstance() ? GetGameInstance()->GetSubsystem<UStridesSaveSubsystem>() : nullptr)
	{
		double B = 0;
		FinalState.record = Sv->BestTime(TEXT("cso_train"), B);
	}
	FinalState.stuckEpisodes = (int32)Detector.episodes().size();
	FinalState.x = St.x;
	FinalState.z = St.z;
	FinalState.heading = St.heading;
	FinalState.speed = St.speed;
	// Conditions d'arrêt.
	if (StopFrame < 0)
	{
		const bool bQuitDone = bSawResult && (!Run || Run->finished()) && !(C && C->Screen() == AStridesCourse::EScreen::Result);
		if ((S.stop == "result" && bSawResult) || (S.stop == "quit" && bQuitDone)) StopFrame = Frame + S.endWait;
	}
}

void AStridesScenarioRunner::GuideInputs(TArray<strides::ScenarioInput>& Out)
{
	std::vector<strides::ScenarioInput> V;
	AStridesHorse* H = Horse();
	AStridesCourse* C = Course();
	AStridesPlayerController* P = PC();
	auto Set = [&](const char* Code, bool bOn) { Recorder.set(Frame, Code, bOn, V); };
	// Touches tapées : relâchées l'image suivante.
	Set("Enter", false);
	Set("KeyE", false);
	Set("Space", false);
	if (!H || !C || !P)
	{
		for (const auto& I : V) Out.Add(I);
		return;
	}
	if (GuideWait > 0) GuideWait--;
	const strides::CsoRun* Run = C->Run();
	const bool bCard = C->Screen() == AStridesCourse::EScreen::Presentation || C->Screen() == AStridesCourse::EScreen::Result || C->DialogOpen();
	auto Release = [&]() { for (const char* K : {"KeyW", "KeyS", "KeyA", "KeyD"}) Set(K, false); };
	if (bCard)
	{
		Release();
		if (C->Screen() == AStridesCourse::EScreen::Result)
		{
			// Bilan : 3 s affiché, puis « Quitter l'épreuve » (bouton principal, Entrée).
			if (ResultSince < 0) ResultSince = Frame;
			if (Frame - ResultSince == 90) Set("Enter", true);
		}
		else if (GuideWait == 0)
		{
			Set("Enter", true);
			GuideWait = 20;
		}
	}
	else if (!bSawRun && !(Run && !Run->finished()))
	{
		// Au poteau : E lance l'activité (action « Chrono » du web).
		Release();
		if (Frame >= 5 && GuideWait == 0) { Set("KeyE", true); GuideWait = 30; }
	}
	else if (Run && !Run->finished())
	{
		const strides::CsoHorseState& St = H->CsoState();
		if (GuidePts.Num() == 0)
		{
			const strides::CourseTrace& T = C->CourseTraceData();
			for (const strides::TracePoint& Pt : T.leadIn) { GuidePts.Add(FVector2D(Pt.x, Pt.z)); GuideS.Add(Pt.s); }
			for (const strides::TracePoint& Pt : T.pts) { GuidePts.Add(FVector2D(Pt.x, Pt.z)); GuideS.Add(Pt.s); }
			GuideIdx = 0;
		}
		const FVector2D Pos(St.x, St.z);
		for (int32 K = 0; K < 60 && GuideIdx + 1 < GuidePts.Num(); K++)
		{
			if (FVector2D::Distance(GuidePts[GuideIdx + 1], Pos) <= FVector2D::Distance(GuidePts[GuideIdx], Pos)) GuideIdx++;
			else break;
		}
		const double Look = 6.0;
		int32 Ti = GuideIdx;
		while (Ti + 1 < GuidePts.Num() && GuideS[Ti] < GuideS[GuideIdx] + Look) Ti++;
		FVector2D Tg = GuidePts[Ti];
		if (Ti + 1 >= GuidePts.Num())
		{
			const FVector2D Dir = (GuidePts.Last() - GuidePts[FMath::Max(0, GuidePts.Num() - 4)]).GetSafeNormal();
			Tg = GuidePts.Last() + Dir * 15.0;
		}
		const double Want = FMath::Atan2(Tg.X - St.x, Tg.Y - St.z);
		const double Err = FMath::UnwindRadians(Want - St.heading);
		Set("KeyD", Err < -0.04);
		Set("KeyA", Err > 0.04);
		// Cadence : galop de travail ; plus d'élan avant un oxer (relevé de Strides.Scenario.PoleRun).
		double CadWant = 6.2;
		const std::vector<strides::CsoObstacle>& Obs = C->Obstacles();
		const int32 NextI = Run->state().next - 1;
		if (NextI >= 0 && NextI < C->CourseFenceCount() && Obs[NextI].kind == "o") CadWant = 7.0;
		const double Cad = St.hasCadence ? St.cadence : St.speed;
		const bool bStraight = FMath::Abs(Err) < 0.15;
		Set("KeyW", bStraight && Cad < CadWant - 0.2);
		Set("KeyS", bStraight && Cad > CadWant + 0.3);
		// SAUT à la première image où la zone d'appel est « bonne » pour l'obstacle attendu.
		if (Run->step() == strides::CsoStep::Course && St.jumpT < 0 && H->JumpTiming() == strides::Zone::Good && GuideJumpFor != NextI)
		{
			const UStridesDataSubsystem* Data = GetGameInstance()->GetSubsystem<UStridesDataSubsystem>();
			const strides::CsoTarget Tt = strides::csoTarget(Obs, St, H->JumpPower(), 0.0, true, Data->Jump(), Data->HorseParams());
			// Appel au plus fort de la marge prévue (milieu de la zone « bonne ») : SAUT quand la marge commence à baisser.
			if (Tt.index == NextI)
			{
				if (GuideMarginFor == NextI && Tt.plan.margin < GuideMargin - 1e-4)
				{
					Set("Space", true);
					GuideJumpFor = NextI;
				}
				GuideMarginFor = NextI;
				GuideMargin = Tt.plan.margin;
			}
		}
	}
	else Release();
	for (const auto& I : V) Out.Add(I);
}

void AStridesScenarioRunner::StepFrame()
{
	if (bDone || !bConfigured) return;
	AStridesPlayerController* P = PC();
	if (!P) return;
	if (Frame == 0)
	{
		if (bApplyStart) ApplyStart();
		// Les commandes du contrôleur (StepCommands) lisent les touches APRÈS l'exécuteur, dans la même image.
		P->AddTickPrerequisiteActor(this);
	}
	else Sample();
	// Semaine 2, lot S5 : repère de la sonde mémoire toutes les 30 images (1 s de jeu au pas fixe), index = image, pour
	// rapprocher la mémoire de la position du scénario. Inerte sans -StridesMemProbe.
	if (Frame % 30 == 0) StridesMemoryProbe::Mark(TEXT("scenario"), Frame);
	if (StopFrame >= 0 && Frame >= StopFrame) { Finish(TEXT("condition d'arrêt atteinte")); return; }
	if (Frame >= S.maxFrames) { Finish(TEXT("maxFrames atteint")); return; }
	TArray<strides::ScenarioInput> In;
	if (bRecord)
	{
		GuideInputs(In);
		for (const strides::ScenarioInput& I : In) S.inputs.push_back(I);
	}
	else for (const strides::ScenarioInput& I : Cursor.take(S, Frame)) In.Add(I);
	PendingKeys.Reset();
	for (const strides::ScenarioInput& I : In)
	{
		P->FeedKey(UTF8_TO_TCHAR(I.code.c_str()), I.down, false);
		PendingKeys += FString::Printf(TEXT("%s%hs%hs"), PendingKeys.IsEmpty() ? TEXT("") : TEXT(" "), I.down ? "+" : "-", I.code.c_str());
	}
	Frame++;
	if (Rows.Num() >= 600) Flush();
}

void AStridesScenarioRunner::Flush()
{
	if (CsvPath.IsEmpty() || Rows.Num() == 0) { Rows.Reset(); return; }
	FFileHelper::SaveStringToFile(FString::Join(Rows, TEXT("\n")) + TEXT("\n"), *CsvPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM,
		&IFileManager::Get(), bFlushedOnce ? FILEWRITE_Append : 0);
	bFlushedOnce = true;
	Rows.Reset();
}

void AStridesScenarioRunner::Finish(const TCHAR* Why)
{
	bDone = true;
	if (bRecord)
	{
		std::vector<strides::ScenarioInput> Rel;
		Recorder.releaseAll(Frame, Rel);
		for (const auto& I : Rel) S.inputs.push_back(I);
		S.recordedBy = "AStridesScenarioRunner -StridesScenarioRecord (guide en boucle fermée : outil d'écriture, pas une preuve)";
		if (!RecordedPath.IsEmpty())
			FFileHelper::SaveStringToFile(UTF8_TO_TCHAR(strides::scenarioJson(S).c_str()), *RecordedPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	}
	Flush();
	const std::string FinalText = strides::scenarioFinalJson(FinalState);
	if (!FinalPath.IsEmpty()) FFileHelper::SaveStringToFile(UTF8_TO_TCHAR(FinalText.c_str()), *FinalPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	UE_LOG(LogTemp, Display, TEXT("Strides scénario : FIN %hs exécution %d (%s) à l'image %d : étape %hs, départ %d, arrivée %d, éliminé %d, %d point(s), %d refus, chrono %lld ms, bilan « %hs », récompense « %hs », crédits %d, record %d, %d épisode(s) contre un obstacle, position (%.4f ; %.4f)"),
		S.id.c_str(), RunNo, Why, Frame, FinalState.step.c_str(), FinalState.started, FinalState.finished, FinalState.eliminated, FinalState.faults,
		FinalState.refusals, FinalState.timeMs, FinalState.result.c_str(), FinalState.reward.c_str(), FinalState.credits, FinalState.record,
		FinalState.stuckEpisodes, FinalState.x, FinalState.z);
	UE_LOG(LogTemp, Display, TEXT("Strides scénario : fichiers %s ; %s%s%s"), *CsvPath, *FinalPath, RecordedPath.IsEmpty() ? TEXT("") : TEXT(" ; "), *RecordedPath);
	if (BadDtFrames > 0)
	{
		UE_LOG(LogTemp, Error, TEXT("Strides scénario : %d image(s) hors du pas fixe de %.6f s : exécution NON déterministe (lancer avec -UseFixedTimeStep -FPS=%.0f)"),
			BadDtFrames, S.dt, 1.0 / S.dt);
	}
	else
	{
		UE_LOG(LogTemp, Display, TEXT("Strides scénario : pas fixe tenu sur toutes les images (%.6f s)"), S.dt);
	}
	FApp::SetUseFixedTimeStep(false);
	if (LoopsLeft != 0 && !bRecord)
	{
		if (LoopsLeft > 0) LoopsLeft--;
		bRestart = true;
		UE_LOG(LogTemp, Display, TEXT("Strides scénario : rejeu en boucle, exécution %d à suivre (%s)"), RunNo + 1,
			LoopsLeft < 0 ? TEXT("sans fin") : *FString::Printf(TEXT("%d restante(s) ensuite"), LoopsLeft));
		return;
	}
	if (bQuit) FPlatformMisc::RequestExit(false, TEXT("StridesScenarioQuit"));
}
#endif  // STRIDES_SCENARIO
