// Lot M3 : exécuteur de scénario déterministe (outil de développement, absent du Shipping : STRIDES_SCENARIO).
//
// -StridesScenario=<id ou chemin> : lit Content/Data/scenarios/<id>.json (format StridesCore/Scenario.h), fixe le pas de
// temps du moteur (FApp fixed time step, dt du scénario) et les graines (FMath::RandInit / SRandInit), pose la condition de
// départ (partie neuve dans l'emplacement « strides_scenario », jamais strides_main ; sauvegarde automatique coupée ;
// cavalier monté, cheval à l'arrêt au point de départ : la seule pose du scénario), puis, à chaque image, passe les entrées
// de l'image à AStridesPlayerController::FeedKey, le point d'entrée du clavier (préprocesseur Slate du contrôleur), AVANT
// les commandes de l'image (le contrôleur ne joue qu'après l'exécuteur). Aucune téléportation, aucun autopilote, aucun
// PlaceAt après le départ.
//
// Journal d'état par image (<sortie>/<id>-<run>.csv) : position, cap, vitesse, cadence, saut, refus, freinage, cabré,
// étape de l'épreuve, obstacle attendu, obstacle le plus proche (repère local, nez, dedans), contacts du monde (lice,
// chandeliers, ailes), événements du cheval et des obstacles, touches passées. État final (<sortie>/<id>-<run>.final.json,
// StridesCore ScenarioFinal) et résumé au journal du jeu (« Strides scénario : … »).
//   -StridesScenarioOut=<dossier> : sortie (absolu) ; sinon Saved/Scenarios (conteneur du paquet sous App Sandbox).
//   -StridesScenarioRun=<n> : numéro d'exécution dans les noms de fichiers (défaut 1).
//   -StridesScenarioQuit : quitte le jeu à la fin.
//   -StridesScenarioLoop[=<n>] : semaine 2, lot S1 (mesure mémoire EN JEU sur 30 min) : à la fin d'une exécution, rejoue
//     le même scénario dans le même processus (exécution n + 1, même pose de départ), n fois, ou sans fin sans valeur.
//     Outil de mesure : les exécutions suivantes partent d'un monde déjà joué (record, crédits de l'emplacement
//     strides_scenario) et ne sont pas des preuves de déterminisme ; -StridesScenarioQuit ne quitte qu'après la dernière.
//   Pas fixe : le moteur ne l'applique qu'avec -UseFixedTimeStep -FPS=<1/dt> sur la ligne de commande (FApp réglé en
//   cours de partie : constaté sans effet le 29/11) ; chaque image dont le pas diffère de dt est comptée et signalée.
//   -StridesScenarioRecord : outil d'écriture des scénarios, PAS une preuve : un guide en boucle fermée (tracé du
//     parcours, cadence, SAUT à la zone d'appel « bonne ») choisit les touches de chaque image, les passe par le même
//     FeedKey et les enregistre ; <sortie>/<id>.recorded.json est le scénario à rejouer (entrées horodatées seules).
// Mode d'emploi : unreal/docs/livraison/scenarios.md.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

#ifndef STRIDES_SCENARIO
#define STRIDES_SCENARIO (!UE_BUILD_SHIPPING)
#endif

#include "StridesCore/Scenario.h"
#include "StridesScenarioRunner.generated.h"

UCLASS()
class STRIDESGRANDTOUR_API AStridesScenarioRunner : public AActor
{
	GENERATED_BODY()
public:
	AStridesScenarioRunner();
	// Option -StridesScenario= présente (toujours faux en Shipping).
	static bool Requested();
	virtual void Tick(float DeltaSeconds) override;
	// Le corps des méthodes est vide en Shipping (StridesScenarioRunner.cpp) ; la classe reste déclarée pour UHT.
	// Chemin d'un scénario : chemin absolu existant, ou Content/Data/scenarios/<id>.json.
	static FString ScenarioPath(const FString& IdOrPath);
	static bool LoadScenario(const FString& IdOrPath, strides::ScenarioScript& Out, FString& Err);
	// Pour les tests moteur : scénario donné, sortie dans Dir (vide : aucun fichier), sans quitter.
	void Configure(const strides::ScenarioScript& S, const FString& OutDir, int32 Run, bool bRecord);
	// Une image de l'exécuteur (appelée par Tick ; publique pour les tests, qui n'ont pas de boucle moteur).
	void StepFrame();
	bool IsDone() const { return bDone; }
	int32 FrameIndex() const { return Frame; }
	const strides::ScenarioFinal& Final() const { return FinalState; }
	const TArray<strides::StuckEpisode>& StuckEpisodes() const { return Stuck; }
	const strides::ScenarioScript& Script() const { return S; }
	// Pose de départ faite par l'exécuteur (tests : faux pour garder la pose du monde de test).
	bool bApplyStart = true;
	// Fichiers écrits (tests).
	FString CsvPath, FinalPath, RecordedPath;

private:
	void ApplyStart();
	void Sample();
	void GuideInputs(TArray<strides::ScenarioInput>& Out);
	void Finish(const TCHAR* Why);
	void Flush();
	class AStridesPlayerController* PC() const;
	class AStridesHorse* Horse() const;
	class AStridesCourse* Course() const;

	strides::ScenarioScript S;
	strides::ScenarioCursor Cursor;
	strides::ScenarioRecorder Recorder;
	strides::StuckDetector Detector;
	strides::ScenarioFinal FinalState;
	TArray<strides::StuckEpisode> Stuck;
	FString OutDir;
	int32 RunNo = 1;
	bool bRecord = false;
	bool bConfigured = false;
	bool bDone = false;
	bool bQuit = false;
	// Lot S1 : rejeu en boucle (-StridesScenarioLoop) : exécutions restantes (-1 : sans fin), scénario d'origine.
	int32 LoopsLeft = 0;
	bool bRestart = false;
	strides::ScenarioScript Original;
	int32 Frame = 0;
	int32 StopFrame = -1;
	int32 LastFenceLog = 0;
	int32 LastCollisions = 0;
	bool bSawResult = false;
	bool bSawRun = false;
	bool bFlushedOnce = false;
	int32 ResultSince = -1;
	float LastWorldDt = 0.f;
	int32 BadDtFrames = 0;
	int32 GuideMarginFor = -1;
	double GuideMargin = 0;
	FString PendingKeys;
	TArray<FString> Rows;
	// Guide d'enregistrement.
	int32 GuideIdx = 0;
	int32 GuideWait = 0;
	int32 GuideJumpFor = -1;
	TArray<FVector2D> GuidePts;
	TArray<double> GuideS;
};
