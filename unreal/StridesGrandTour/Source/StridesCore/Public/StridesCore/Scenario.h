// Lot M3 (semaine 1, « mesurer avant de corriger ») : scénario de jeu déterministe décrit en JSON, sans type Unreal.
//
// Un scénario = graine, pas de temps fixe, condition de départ, puis une suite d'entrées du joueur horodatées en images
// (t = image × dt) : codes de touches du web (KeyW, Space, Enter…), appui ou relâché. L'exécuteur du jeu
// (AStridesScenarioRunner, hors Shipping) les passe à image fixe au même point d'entrée que le clavier
// (AStridesPlayerController::FeedKey), sans téléportation ni autopilote ; seule la condition de départ pose le joueur.
// Ce module lit et écrit le fichier, découpe les entrées par image, décrit l'état final (cœur à égalité stricte,
// physique à tolérance écrite) et détecte un cheval resté contre ou dans un obstacle (mesure du P1 de l'étape P).
// Format : unreal/docs/livraison/scenarios.md ; tests : unreal/core/tests/test_scenario.cpp.
#pragma once
#include <map>
#include <string>
#include <vector>
#include "StridesCore/Api.h"
#include "StridesCore/CsoHorse.h"

namespace strides {

struct ScenarioInput {
  int frame = 0;      // image où l'entrée est passée (avant les commandes de cette image)
  std::string code;   // code de touche du web (KeyboardEvent.code)
  bool down = true;   // appui (vrai) ou relâché
};

// Condition de départ, la seule pose du joueur : « pole-post » = partie neuve (emplacement de sauvegarde du scénario),
// cavalier monté, cheval posé en (x, z) au cap h (repère du web), à l'arrêt.
struct ScenarioStart {
  std::string kind = "pole-post";
  double x = 330, z = -187, h = 3.141592653589793;
};

// Tolérance de la partie physique de l'état final (position, cap, vitesse) ; le cœur (épreuve, points, chrono en images,
// récompense) est comparé à l'égalité stricte.
struct ScenarioTolerance {
  double pos = 0.05;      // m
  double heading = 0.01;  // rad
  double speed = 0.05;    // m/s
};

struct ScenarioScript {
  std::string schema = "strides.scenario/1";
  std::string id, doc;
  unsigned seed = 20261129;
  double dt = 1.0 / 30;
  int maxFrames = 9000;
  // Arrêt : "result" (carte de bilan ouverte), "quit" (bilan quitté, épreuve finie, retour au monde) ou "frames"
  // (maxFrames atteint) ; endWait = images jouées après la condition d'arrêt.
  std::string stop = "quit";
  int endWait = 30;
  ScenarioStart start;
  ScenarioTolerance tol;
  std::vector<ScenarioInput> inputs;  // triées par image (ordre du fichier gardé à image égale)
  std::string recordedBy;             // provenance des entrées (enregistrement, écrit à la main…)
};

// Lecture : faux et message si le texte est mal formé (sans exception). Entrées : [image, code, 0|1].
STRIDESCORE_API bool parseScenario(const std::string& text, ScenarioScript& out, std::string& err);
// Écriture stable (mêmes champs, mêmes octets) : en-tête puis une entrée par ligne.
STRIDESCORE_API std::string scenarioJson(const ScenarioScript& s);

// Curseur des entrées : celles de l'image f (f croissant), dans l'ordre du fichier.
class STRIDESCORE_API ScenarioCursor {
 public:
  std::vector<ScenarioInput> take(const ScenarioScript& s, int frame);
  bool done(const ScenarioScript& s) const { return i_ >= s.inputs.size(); }
 private:
  size_t i_ = 0;
};

// Enregistreur : changements d'état des touches d'une image → entrées du scénario (rien si l'état ne change pas).
class STRIDESCORE_API ScenarioRecorder {
 public:
  void set(int frame, const std::string& code, bool down, std::vector<ScenarioInput>& out);
  void releaseAll(int frame, std::vector<ScenarioInput>& out);
 private:
  std::map<std::string, bool> down_;
};

// État final d'une exécution.
struct ScenarioFinal {
  // Cœur : égalité stricte.
  int frames = 0;          // images jouées
  std::string step;        // étape de l'épreuve à l'arrêt (csoStepName) ou "none"
  bool started = false, finished = false, eliminated = false;
  int faults = 0, refusals = 0, timeFaults = 0, next = 0, attempt = 0;
  long long timeMs = 0;    // chrono de l'épreuve, arrondi à la milliseconde
  std::string result;      // titre de la carte de bilan (« Sans faute », « Éliminé »…)
  std::string reward;      // ligne « Récompense » de la carte de bilan
  int credits = 0, reputation = 0;
  bool record = false;     // meilleur temps écrit
  int stuckEpisodes = 0;   // épisodes « cheval contre / dans un obstacle » détectés
  std::string events;      // journal des obstacles de l'épreuve (clear / fault / refusal), dans l'ordre
  // Physique : tolérance.
  double x = 0, z = 0, heading = 0, speed = 0;
};
STRIDESCORE_API std::string scenarioFinalJson(const ScenarioFinal& f);
STRIDESCORE_API bool parseScenarioFinal(const std::string& text, ScenarioFinal& out, std::string& err);
// Écarts (vide : identiques) : cœur à l'égalité stricte, physique dans la tolérance.
STRIDESCORE_API std::vector<std::string> compareScenarioFinal(const ScenarioFinal& a, const ScenarioFinal& b, const ScenarioTolerance& tol);

// Position du cheval par rapport à un obstacle (repère local : s le long de l'axe de saut n depuis le centre, u le long des
// barres t) ; nose = s du nez ; inside = point d'épaules (ref) entre les faces avant et arrière et dans la largeur.
struct ObstacleProbe {
  int index = -1;          // obstacle le plus proche (boîte), −1 : aucun à moins de maxDist
  double dist = 1e9;       // distance du point d'épaules à la boîte de l'obstacle (0 : dedans)
  double s = 0, u = 0, nose = 0;
  bool inside = false;     // épaules dans la boîte
  bool noseIn = false;     // nez au-delà de la face la plus proche (dans l'obstacle)
};
STRIDESCORE_API ObstacleProbe probeObstacles(const std::vector<CsoObstacle>& obstacles, int count, const CsoHorseState& s,
                                             const CsoHorseParams& P, double maxDist = 6);

// Détecteur « cheval resté contre ou dans un obstacle » : un épisode commence quand, sur window images, le cheval a
// parcouru moins de minMove m en restant à moins de nearDist m de la boîte du même obstacle avec une cadence retenue
// non nulle ; il finit quand le cheval s'éloigne de plus de nearDist ou que la cadence tombe à 0.
struct StuckEpisode { int obstacle = -1; int startFrame = 0, endFrame = -1; double cadence = 0; };
class STRIDESCORE_API StuckDetector {
 public:
  int window = 150;       // 5 s à 30 i/s
  double minMove = 1.0;   // m
  double nearDist = 1.0;  // m
  // Une image ; renvoie vrai à l'image où un épisode commence.
  bool feed(int frame, double x, double z, const ObstacleProbe& p, double cadence);
  const std::vector<StuckEpisode>& episodes() const { return eps_; }
  bool active() const { return open_; }
 private:
  struct Sample { int frame; double x, z; int ob; double dist, cad; };
  std::vector<Sample> hist_;
  std::vector<StuckEpisode> eps_;
  bool open_ = false;
};

}  // namespace strides
