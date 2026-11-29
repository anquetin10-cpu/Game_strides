// Lot M4 (mesure, sans correction) : P1 « voiture qui avance seule après un passage en R ».
// Rejoue la TruckSim du portage (StridesCore/Vehicle) sur les séquences et le balayage de l'oracle
// tests/oracles/vehicule_sens.json (TruckSim du jeu web, scripts/unreal/mesure/vehicule-sens.mjs) et vérifie :
//  1) que le portage reproduit le web au millième (vitesse, rapport, régime), défaut compris ;
//  2) le défaut mesuré, au même endroit que le web : une vitesse de sens contraire au rapport engagé (R en roulant vers
//     l'avant, D en roulant vers l'arrière), sans aucune touche, est ACCÉLÉRÉE par le frein moteur (Vehicle.cpp : le
//     couple de frein moteur est signé par le rapport, gear < 0 ? -1 : 1, et non par le sens de la vitesse).
// Ce test caractérise l'état actuel (web = portage). La correction de la semaine 2 devra inverser l'attente (2).
// Usage : strides_vehicule_sens_tests <dossier des oracles> <Content/Data>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

#include "StridesCore/MiniJson.h"
#include "StridesCore/Vehicle.h"

static int g_checks = 0, g_fail = 0;
#define CHECK(cond, ...)                                   \
  do {                                                     \
    g_checks++;                                            \
    if (!(cond)) {                                         \
      g_fail++;                                            \
      if (g_fail < 40) {                                   \
        std::printf("ÉCHEC %s:%d : ", __FILE__, __LINE__); \
        std::printf(__VA_ARGS__);                          \
        std::printf("\n");                                 \
      }                                                    \
    }                                                      \
  } while (0)

static std::string readAll(const std::string& p) {
  std::ifstream f(p);
  std::stringstream ss;
  ss << f.rdbuf();
  return ss.str();
}

int main(int argc, char** argv) {
  if (argc < 3) { std::printf("usage : %s <oracles> <Content/Data>\n", argv[0]); return 2; }
  strides::VehicleData d;
  std::string err;
  if (!strides::loadVehicles(readAll(std::string(argv[2]) + "/vehicles.json"), d, err)) { std::printf("lecture : %s\n", err.c_str()); return 1; }
  const J o = JParser(readAll(std::string(argv[1]) + "/vehicule_sens.json")).parse();
  const std::string kind = o["kind"].s;
  if (!d.specs.count(kind)) { std::printf("modèle %s absent\n", kind.c_str()); return 1; }
  const double dt = 1.0 / 30;
  const auto fresh = [&]() { strides::TruckSim s(d.specs[kind]); s.engineOn = true; return s; };

  // 1. Séquences scriptées : portage contre web.
  double worstV = 0, worstRpm = 0;
  int rows = 0;
  for (const auto& [name, run] : o["runs"].o) {
    strides::TruckSim s = fresh();
    size_t ri = 0;
    int n = 0;
    for (const J& seg : run["seq"].a) {
      if (seg.a.size() > 2) s.impact(seg.a[2].n);
      strides::DriveInput in;
      in.throttle = seg.a[1].n;
      const int steps = (int)std::lround(seg.a[0].n / dt);
      for (int i = 0; i < steps; ++i) {
        s.step(dt, &in);
        if (++n % 3 != 0 || ri >= run["rows"].a.size()) continue;
        const J& w = run["rows"].a[ri++];
        worstV = std::max(worstV, std::fabs(s.vx - w.a[2].n));
        worstRpm = std::max(worstRpm, std::fabs(s.rpm - w.a[4].n));
        CHECK(s.gear == (int)w.a[3].n, "%s, t=%.2f : rapport %d (web %d)", name.c_str(), w.a[0].n, s.gear, (int)w.a[3].n);
        ++rows;
      }
    }
    CHECK(ri == run["rows"].a.size(), "%s : %zu relevés sur %zu", name.c_str(), ri, run["rows"].a.size());
    std::printf("%s : fin %.2f m/s, rapport %s (web %.2f m/s, %s)\n", name.c_str(), s.vx, s.gearLabel().c_str(), run["final"]["vx"].n, run["final"]["label"].s.c_str());
  }
  CHECK(worstV < 1e-3 && worstRpm < 0.5, "écart au web : vitesse %.2e m/s, régime %.2e tr/min", worstV, worstRpm);
  std::printf("séquences : %d relevés, écart maximal au web %.2e m/s et %.2e tr/min\n", rows, worstV, worstRpm);

  // 2. Défaut caractérisé (état actuel, web = portage) : choc en marche arrière à ~50 km/h, puis aucune touche :
  //    la voiture repart vers l'AVANT, rapport R affiché, et accélère seule ; choc en avant : recule seule en D.
  {
    const J& rc = o["runs"]["R-choc-puis-rien"];
    CHECK(rc["final"]["label"].s == "R" && rc["final"]["vx"].n > 10, "R après choc : %.2f m/s vers l'avant en %s", rc["final"]["vx"].n, rc["final"]["label"].s.c_str());
    const J& dc = o["runs"]["D-choc-puis-rien"];
    CHECK(dc["final"]["label"].s[0] == 'D' && dc["final"]["vx"].n < -6, "D après choc : %.2f m/s vers l'arrière en %s", dc["final"]["vx"].n, dc["final"]["label"].s.c_str());
  }
  // 3. Balayage : rapport posé, vitesse de sens contraire posée, aucune touche, 30 s ; portage contre web, puis seuil.
  for (const J& w : o["sweep"].a) {
    strides::TruckSim s = fresh();
    const int g = (int)w["gear"].n;
    s.gear = s.shiftTo = g < 0 ? -1 : s.spec.startGear;
    s.shiftT = 0;
    s.vx = w["v0"].n;
    double v5 = 0, vmax = std::fabs(s.vx);
    strides::DriveInput in;
    for (int i = 0; i < 900; ++i) {
      s.step(dt, &in);
      vmax = std::max(vmax, std::fabs(s.vx));
      if (i == 149) v5 = s.vx;
    }
    CHECK(std::fabs(v5 - w["v5"].n) < 1e-3 && std::fabs(s.vx - w["v30"].n) < 1e-3, "balayage %d / %.0f : %.4f / %.4f (web %.4f / %.4f)", g, w["v0"].n, v5, s.vx, w["v5"].n, w["v30"].n);
    const double a = std::fabs(w["v0"].n);
    // Mesuré : à partir de 3 m/s de sens contraire, la vitesse augmente seule (R : jusqu'à 70 à 121 km/h ; D : 25 à 44 km/h).
    if (a >= 3) CHECK(vmax > a + 0.1 && s.vx * w["v0"].n > 0, "balayage %s %.0f m/s : la vitesse devait croître seule (max %.2f m/s)", g < 0 ? "R" : "D", a, vmax);
    else CHECK(std::fabs(s.vx) < 0.05, "balayage %s %.0f m/s : arrêt attendu (%.2f m/s)", g < 0 ? "R" : "D", a, s.vx);
    std::printf("balayage %s, %.0f m/s de sens contraire, aucune touche : %.2f m/s à 30 s, max %.1f km/h\n", g < 0 ? "R" : "D", a, s.vx, vmax * 3.6);
  }
  std::printf("%d vérifications, %d échec(s)\n", g_checks, g_fail);
  return g_fail ? 1 : 0;
}
