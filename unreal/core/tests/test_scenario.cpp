// Lot M3 : format des scénarios déterministes (StridesCore/Scenario) et mesure, dans le cœur seul, de la boucle « refus
// non compté → cadence gardée → nouveau refus » (cheval resté contre un obstacle abordé à rebours).
// Usage : strides_scenario_tests <Content/Data>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <map>
#include <sstream>
#include <string>

#include "StridesCore/CsoFences.h"
#include "StridesCore/CsoHorse.h"
#include "StridesCore/CsoRide.h"
#include "StridesCore/Scenario.h"

static int g_checks = 0, g_fail = 0;
#define CHECK(cond, ...)                                 \
  do {                                                   \
    g_checks++;                                          \
    if (!(cond)) {                                       \
      g_fail++;                                          \
      std::printf("ÉCHEC %s:%d : ", __FILE__, __LINE__); \
      std::printf(__VA_ARGS__);                          \
      std::printf("\n");                                 \
    }                                                    \
  } while (0)

static std::string readFile(const std::string& p) {
  std::ifstream f(p);
  std::stringstream ss;
  ss << f.rdbuf();
  return ss.str();
}

using namespace strides;

static void testFormat() {
  const std::string text =
      "{\"schema\": \"strides.scenario/1\", \"id\": \"t\", \"seed\": 7, \"dt\": 0.0333333333333333287, \"maxFrames\": 100,"
      " \"stop\": \"result\", \"endWait\": 3, \"start\": {\"kind\": \"pole-post\", \"x\": 1.5, \"z\": -2, \"h\": 0.25},"
      " \"inputs\": [[10, \"KeyW\", 1], [4, \"KeyE\", 1], [4, \"KeyE\", 0], [20, \"KeyW\", 0]]}";
  ScenarioScript s;
  std::string err;
  CHECK(parseScenario(text, s, err), "lecture : %s", err.c_str());
  CHECK(s.seed == 7 && s.maxFrames == 100 && s.stop == "result" && s.endWait == 3, "en-tête mal lu");
  CHECK(s.start.x == 1.5 && s.start.z == -2 && s.start.h == 0.25, "départ mal lu");
  CHECK(s.inputs.size() == 4 && s.inputs[0].frame == 4 && s.inputs[0].code == "KeyE" && s.inputs[0].down && !s.inputs[1].down &&
            s.inputs[2].frame == 10,
        "entrées non triées par image (ordre du fichier gardé à image égale)");
  // Aller-retour exact.
  const std::string w = scenarioJson(s);
  ScenarioScript s2;
  CHECK(parseScenario(w, s2, err), "relecture : %s", err.c_str());
  CHECK(scenarioJson(s2) == w, "écriture non stable");
  CHECK(s2.dt == s.dt, "dt non relu à l'identique");
  // Curseur.
  ScenarioCursor c;
  CHECK(c.take(s, 3).empty(), "entrée avant son image");
  const auto f4 = c.take(s, 4);
  CHECK(f4.size() == 2 && f4[0].down && !f4[1].down, "deux entrées de l'image 4 attendues dans l'ordre");
  CHECK(c.take(s, 9).empty() && c.take(s, 10).size() == 1 && !c.done(s), "image 10");
  CHECK(c.take(s, 50).size() == 1 && c.done(s), "fin du curseur");
  // Refus des fichiers mal formés.
  const char* bad[] = {
      "{\"schema\": \"x\", \"id\": \"t\"}",
      "{\"schema\": \"strides.scenario/1\"}",
      "{\"schema\": \"strides.scenario/1\", \"id\": \"t\", \"dt\": 0}",
      "{\"schema\": \"strides.scenario/1\", \"id\": \"t\", \"stop\": \"jamais\"}",
      "{\"schema\": \"strides.scenario/1\", \"id\": \"t\", \"inputs\": [[1.5, \"KeyW\", 1]]}",
      "{\"schema\": \"strides.scenario/1\", \"id\": \"t\", \"inputs\": [[1, \"KeyW\"]]}",
      "{\"schema\": \"strides.scenario/1\", \"id\": \"t\", \"start\": {\"kind\": \"ailleurs\"}}",
      "{\"schema\": ",
  };
  for (const char* b : bad) {
    ScenarioScript x;
    std::string e;
    CHECK(!parseScenario(b, x, e) && !e.empty(), "fichier mal formé accepté : %s", b);
  }
  // Enregistreur : seuls les changements d'état sont écrits.
  ScenarioRecorder r;
  std::vector<ScenarioInput> out;
  r.set(1, "KeyW", true, out);
  r.set(2, "KeyW", true, out);
  r.set(3, "KeyA", false, out);
  r.set(4, "KeyA", true, out);
  r.releaseAll(9, out);
  CHECK(out.size() == 4 && out[0].frame == 1 && out[1].code == "KeyA" && out[2].frame == 9 && !out[2].down && !out[3].down,
        "enregistreur : %zu entrées", out.size());
}

static void testFinal() {
  ScenarioFinal a;
  a.frames = 2400;
  a.step = "record";
  a.started = a.finished = true;
  a.faults = 4;
  a.timeMs = 61234;
  a.result = "4 points";
  a.reward = "hors dotation";
  a.events = "clear 1 ; fault 2";
  a.x = 375.123456789;
  a.z = -195.5;
  a.heading = 3.1;
  a.speed = 1.2;
  ScenarioFinal b;
  std::string err;
  CHECK(parseScenarioFinal(scenarioFinalJson(a), b, err), "relecture de l'état final : %s", err.c_str());
  ScenarioTolerance tol;
  CHECK(compareScenarioFinal(a, b, tol).empty(), "aller-retour de l'état final : écart");
  b.x += 0.04;
  b.heading = 3.1 + 2 * 3.141592653589793 - 0.005;  // même cap à un tour près
  CHECK(compareScenarioFinal(a, b, tol).empty(), "écart dans la tolérance signalé");
  b.x += 0.02;
  CHECK(compareScenarioFinal(a, b, tol).size() == 1, "écart de position hors tolérance non signalé");
  b = a;
  b.timeMs += 1;
  CHECK(compareScenarioFinal(a, b, tol).size() == 1, "chrono : égalité stricte attendue");
  b = a;
  b.reward = "aucune (éliminé)";
  b.faults = 0;
  CHECK(compareScenarioFinal(a, b, tol).size() == 2, "cœur : deux écarts attendus");
}

// Oxer n° 6B (relevé : écartement 1,3 m), cheval qui l'aborde par l'arrière. Renvoie le nombre d'images passées contre lui.
struct LoopResult { int refuseEvents = 0, stuckFrames = 0, escapeFrame = -1; double cadence = 0; };
static LoopResult runLoop(bool resetCadenceOnRefusal, bool holdLeft, bool holdBack, int frames) {
  std::vector<CsoObstacle> obs{makeCsoObstacle("o", 0, 0, 0, 1.15, 3.6, 1.3, "6B", 1, "pole")};
  std::vector<CsoFenceState> st = csoFenceStates(obs);
  const CsoHorseParams& P = csoHorseDefaults();
  const CsoRideParams& R = csoRideDefaults();
  CsoHorseState s;
  // Par l'arrière : face arrière à s = back, cheval au-delà, tourné vers l'obstacle (cap π : vers −z).
  s.x = 0;
  s.z = obs[0].back + 6;
  s.heading = 3.141592653589793;
  s.speed = 5;
  s.hasCadence = true;
  s.cadence = 5;
  LoopResult r;
  StuckDetector det;
  for (int f = 0; f < frames; f++) {
    CsoFrameInput in;
    in.dt = 1.0 / 30;
    in.keyMove = true;
    in.moveX = holdLeft ? -1 : 0;  // gauche du clavier : x = −1 (input.js)
    in.moveY = holdBack ? -1 : 0;
    in.time = f / 30.0;
    const double x0 = s.x, z0 = s.z;
    std::vector<CsoHorseEvent> ev;
    csoHorseStep(s, in, obs, ev, R, jumpDefaults(), P);
    CsoUpdateHorseInput u;
    u.prevX = x0;
    u.prevZ = z0;
    u.time = in.time;
    CsoFenceOut out;
    csoFencesUpdateHorse(s, obs, st, u, out, jumpDefaults(), P, csoFenceDefaults());
    for (CsoHorseEvent e : ev) r.refuseEvents += e == CsoHorseEvent::Refuse;
    for (CsoHorseEvent e : out.horse) r.refuseEvents += e == CsoHorseEvent::Refuse;
    bool refusal = false;
    for (const CsoFenceEvent& e : out.events) refusal |= e.kind == CsoFenceEventKind::Refusal;
    // Épreuve : refus à rebours non compté (courses.js:243, dir < 0) → cadence gardée ; variante : remise à 0.
    if (refusal && resetCadenceOnRefusal) s.cadence = 0;
    const ObstacleProbe p = probeObstacles(obs, -1, s, P);
    det.feed(f, s.x, s.z, p, s.cadence);
    if (p.index == 0 && p.dist < 1.0) r.stuckFrames++;
    else if (r.escapeFrame < 0 && r.stuckFrames > 0) r.escapeFrame = f;
  }
  r.cadence = s.cadence;
  return r;
}

static void testRefusalLoop() {
  // Sans rien toucher, cadence gardée (refus à rebours non compté, comme courses.js) : le cheval refuse en boucle.
  const LoopResult kept = runLoop(false, false, false, 600);
  std::printf("mesure cœur : refus à rebours, cadence gardée, aucune touche : %d cabrés en 20 s, %d images contre l'obstacle, cadence %.2f\n",
              kept.refuseEvents, kept.stuckFrames, kept.cadence);
  CHECK(kept.refuseEvents >= 10 && kept.stuckFrames > 500, "boucle de refus attendue (cabrés %d, images %d)", kept.refuseEvents, kept.stuckFrames);
  // Gauche tenue : le demi-tour ne se fait que dans les courts instants entre deux cabrés.
  const LoopResult left = runLoop(false, true, false, 900);
  std::printf("mesure cœur : idem, gauche tenue : %d cabrés, sorti à l'image %d (%.1f s)\n", left.refuseEvents, left.escapeFrame, left.escapeFrame / 30.0);
  // Cadence remise à 0 au refus (règle des refus comptés, courses.js:265) : un cabré, puis demi-tour possible.
  const LoopResult reset = runLoop(true, true, false, 900);
  std::printf("mesure cœur : cadence remise à 0 au refus, gauche tenue : %d cabrés, sorti à l'image %d (%.1f s)\n", reset.refuseEvents, reset.escapeFrame,
              reset.escapeFrame / 30.0);
  CHECK(reset.refuseEvents == 1, "cadence remise à 0 : un seul cabré attendu (%d)", reset.refuseEvents);
}

static void testProbe() {
  std::vector<CsoObstacle> obs{makeCsoObstacle("v", 10, 0, 0, 1.1, 3.6, 0, "1", 1, "pole")};
  const CsoHorseParams& P = csoHorseDefaults();
  CsoHorseState s;
  s.x = 10;
  s.z = -P.ref;  // épaules au centre
  s.heading = 0;
  ObstacleProbe p = probeObstacles(obs, -1, s, P);
  CHECK(p.index == 0 && p.inside && p.dist == 0, "épaules au centre : dedans");
  s.z = obs[0].front - 2 - P.ref;
  p = probeObstacles(obs, -1, s, P);
  CHECK(p.index == 0 && !p.inside && std::abs(p.dist - 2) < 1e-9, "2 m devant la face : distance %.3f", p.dist);
  s.x = 100;
  CHECK(probeObstacles(obs, -1, s, P).index < 0, "loin : aucun obstacle");
  CHECK(probeObstacles(obs, 0, s, P).index < 0, "count = 0 : aucun obstacle");
  // Détecteur : immobile contre l'obstacle, cadence retenue → un épisode après window images ; cadence 0 → fin.
  StuckDetector d;
  d.window = 10;
  s.x = 10;
  s.z = obs[0].front - 0.5 - P.ref;
  int started = 0;
  for (int f = 0; f < 30; f++) started += d.feed(f, s.x, s.z, probeObstacles(obs, -1, s, P), 4.0);
  CHECK(started == 1 && d.active(), "un épisode attendu (%d)", started);
  d.feed(30, s.x, s.z, probeObstacles(obs, -1, s, P), 0.0);
  CHECK(!d.active() && d.episodes().size() == 1 && d.episodes()[0].endFrame == 30 && d.episodes()[0].startFrame == 0, "fin d'épisode");
  // Au pas lent loin de tout : rien.
  StuckDetector d2;
  d2.window = 10;
  s.x = 100;
  for (int f = 0; f < 30; f++) d2.feed(f, s.x, s.z, probeObstacles(obs, -1, s, P), 4.0);
  CHECK(d2.episodes().empty(), "aucun épisode loin des obstacles");
}

static void testGameScenarios(const std::string& data) {
  // Scénarios livrés avec le jeu : lisibles, stables à l'écriture, entrées appariées (chaque appui relâché).
  for (const char* id : {"j4-prix-strides", "j4-p1-6b"}) {
    const std::string path = data + "/scenarios/" + id + ".json";
    const std::string text = readFile(path);
    CHECK(!text.empty(), "%s absent", path.c_str());
    if (text.empty()) continue;
    ScenarioScript s;
    std::string err;
    CHECK(parseScenario(text, s, err), "%s : %s", id, err.c_str());
    CHECK(s.id == id, "%s : id « %s »", id, s.id.c_str());
    std::map<std::string, bool> down;
    for (const ScenarioInput& i : s.inputs) {
      CHECK(down[i.code] != i.down, "%s : %s %s deux fois de suite (image %d)", id, i.code.c_str(), i.down ? "appuyée" : "relâchée", i.frame);
      down[i.code] = i.down;
      CHECK(i.frame < s.maxFrames, "%s : entrée après maxFrames (image %d)", id, i.frame);
    }
    for (auto& [c, d] : down) CHECK(!d, "%s : %s jamais relâchée", id, c.c_str());
  }
}

int main(int argc, char** argv) {
  testFormat();
  testFinal();
  testProbe();
  testRefusalLoop();
  if (argc > 1) testGameScenarios(argv[1]);
  std::printf("scenario : %d vérifications, %d échec(s)\n", g_checks, g_fail);
  return g_fail ? 1 : 0;
}
