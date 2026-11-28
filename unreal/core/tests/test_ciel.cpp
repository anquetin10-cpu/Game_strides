// Jalon J3b : ciel de nuit et pluie du web (StridesCore/NightSky) : hash13 de sky.js (simple précision, valeurs de
// référence calculées sous Node avec Math.fround), densité des étoiles, estompage à l'horizon, nightFactor, gouttes de
// rain.js enroulées autour de la caméra.
#include <cmath>
#include <cstdio>

#include "StridesCore/NightSky.h"

static int g_checks = 0, g_fail = 0;
#define CHECK(cond, ...)                                   \
  do {                                                     \
    g_checks++;                                            \
    if (!(cond)) {                                         \
      g_fail++;                                            \
      std::printf("ÉCHEC %s:%d : ", __FILE__, __LINE__);   \
      std::printf(__VA_ARGS__);                            \
      std::printf("\n");                                   \
    }                                                      \
  } while (0)

int main() {
  namespace S = strides::sky;
  struct Ref { float x, y, z, h; };
  const Ref refs[] = {{0, 0, 0, 0.0563030f}, {12, 250, -31, 0.9003906f}, {-200, 180, 77, 0.0498047f}, {5, 299, 3, 0.8222046f}, {299, 10, -3, 0.1460571f}};
  for (const Ref& r : refs) {
    const float h = S::hash13(r.x, r.y, r.z);
    CHECK(std::fabs(h - r.h) < 2e-3, "hash13(%g, %g, %g) = %.7f au lieu de %.7f", r.x, r.y, r.z, h, r.h);
  }
  const auto st = S::stars();
  int low = 0;
  float bmin = 9, bmax = 0;
  for (const auto& s : st) {
    low += s.y < 0.02f;
    bmin = std::fmin(bmin, s.bright);
    bmax = std::fmax(bmax, s.bright);
    CHECK(std::fabs(std::sqrt(s.x * s.x + s.y * s.y + s.z * s.z) - 1) < 1e-4, "direction non unitaire");
  }
  // Densité du web : 0,28 % des cellules de la sphère de rayon 300 (≈ 565 000 cellules sur l'hémisphère haut).
  CHECK(st.size() > 1000 && st.size() < 2600, "%zu étoiles", st.size());
  CHECK(low == 0 && bmin > 0 && bmax <= 0.85f + 1e-4f, "estompage : %d sous l'horizon, éclat %.3f à %.3f", low, bmin, bmax);
  CHECK(S::nightFactor(0.1) == 0 && S::nightFactor(-0.2) == 1 && std::fabs(S::nightFactor(-0.065) - 0.5) < 1e-9, "nightFactor");
  {
    // sky.js : fog.color = lerp(horizon du jour, nightHor (0,004 ; 0,007 ; 0,016), night).
    const double day[3] = {0.45, 0.58, 0.75};
    double o[3];
    S::fogColor(0, day, o);
    CHECK(o[0] == 0.45 && o[1] == 0.58 && o[2] == 0.75, "brouillard de jour %.3f %.3f %.3f", o[0], o[1], o[2]);
    S::fogColor(1, day, o);
    CHECK(std::fabs(o[0] - 0.004) < 1e-12 && std::fabs(o[1] - 0.007) < 1e-12 && std::fabs(o[2] - 0.016) < 1e-12, "brouillard de nuit %.4f %.4f %.4f", o[0], o[1], o[2]);
    S::fogColor(0.5, day, o);
    CHECK(std::fabs(o[2] - (0.75 + 0.016) / 2) < 1e-12, "brouillard à mi-nuit %.4f", o[2]);
    S::fogColor(2, day, o);
    CHECK(std::fabs(o[0] - 0.004) < 1e-12, "night borné à 1");
    // Nuit pleine (soleil à −10°) : le brouillard est au moins 25 fois plus sombre que le jour sur chaque canal.
    S::fogColor(S::nightFactor(std::sin(-10 * 3.14159265358979 / 180)), day, o);
    CHECK(o[0] * 25 < day[0] && o[1] * 25 < day[1] && o[2] * 25 < day[2], "nuit pleine encore claire %.4f %.4f %.4f", o[0], o[1], o[2]);
  }
  // Jalon J5 (correction) : lumières du ciel en valeur d'écran (compensées de l'exposition du portage).
  {
    CHECK(std::fabs(S::exposureCompensation(2) - 0.25) < 1e-12 && std::fabs(S::exposureCompensation(-1) - 2) < 1e-12, "compensation d'exposition");
    // Étoile la plus vive (0,85), nuit pleine : valeur d'écran 0,85 × 3 = 2,55 (blanche après la courbe de ton), quel que
    // soit le biais ; la plus faible (0,25) : 0,75 (visible). Le jour (night 0) : éteinte.
    for (double bias : {-1.0, 0.0, 2.0, 2.5}) {
      CHECK(std::fabs(S::starEmissive(0.85, 1, bias) / S::exposureCompensation(bias) - 2.55) < 1e-9, "étoile vive, biais %g", bias);
      CHECK(S::starEmissive(0.25, 1, bias) / S::exposureCompensation(bias) >= 0.75 - 1e-9, "étoile faible, biais %g", bias);
    }
    CHECK(S::starEmissive(0.85, 0, 2) == 0, "étoile de jour");
    double m[3];
    S::moonEmissive(1, 0, m);
    CHECK(std::fabs(m[0] - 1.2) < 1e-12 && std::fabs(m[2] - 1.36) < 1e-12, "lune %.3f %.3f %.3f", m[0], m[1], m[2]);
    // Nuages (sky.js) : smoothstep(1 − cover ; 1,15 − 0,6 cover ; n) ; ciel découvert (0) : rien ; couvert (1) : presque tout.
    double lo, hi;
    S::cloudCoverRange(0.42, lo, hi);
    CHECK(std::fabs(lo - 0.58) < 1e-12 && std::fabs(hi - 0.898) < 1e-12, "seuils de couverture %.3f %.3f", lo, hi);
    CHECK(S::cloudCoverage(0, 0.84) == 0 && S::cloudCoverage(1, 0.6) == 1 && S::cloudCoverage(0.42, 0.58) == 0, "couverture");
    CHECK(std::fabs(S::cloudCoverage(0.42, (lo + hi) / 2) - 0.5) < 1e-12, "couverture à mi-seuil");
    double ox = 0, oz = 0;
    S::cloudWindStep(10, 3.8, 1.4, ox, oz);
    CHECK(std::fabs(ox + 10 * 0.00042 * 3.8 * 0.9) < 1e-15 && std::fabs(oz + 10 * 0.00042 * 1.4 * 0.9) < 1e-15, "vent des nuages");
    double cd[3], cn[3];
    S::cloudColor(1, 0, cd);
    S::cloudColor(0, 1, cn);
    CHECK(cd[0] > 0.8 && cd[2] > cd[0] && cn[0] < 0.03 && cn[2] < 0.05, "nuages : jour %.2f, nuit %.3f", cd[0], cn[0]);
    // Lampadaires (world.js) : éteints jusqu'à night 0,05, puis opacité = night.
    CHECK(S::lampPoolOpacity(0.05) == 0 && S::lampPoolOpacity(0.06) == 0.06 && S::lampPoolOpacity(1) == 1, "flaques : opacité");
    double lp[3];
    S::lampPoolColor(2, lp);
    CHECK(std::fabs(lp[0] - 0.55 * 0.25) < 1e-12 && lp[1] < lp[0] && lp[2] < lp[1], "flaques : couleur chaude compensée");
  }
  const auto drops = S::rainDrops(3000);
  int outside = 0;
  for (const auto& d : drops) {
    double x, y, z;
    S::rainAt(d, 123.4, 500, 12, -300, x, y, z);
    outside += std::fabs(x - 500) > 23 || std::fabs(z + 300) > 23 || y < 12 - 8 || y > 12 + 18;
  }
  CHECK(outside == 0, "%d gouttes hors de la boîte de 46 × 26 m autour de la caméra", outside);
  {
    double x0, y0, z0, x1, y1, z1;
    S::rainAt(drops[0], 1.0, 0, 0, 0, x0, y0, z0);
    S::rainAt(drops[0], 1.05, 0, 0, 0, x1, y1, z1);
    const double v = (y0 - y1) / 0.05;
    CHECK((v > 8.99 && v < 12.01) || v < 0, "chute de %.2f m/s (9 à 12 m/s au web)", v);
  }
  std::printf("ciel : %d vérifications, %d échecs ; %zu étoiles\n", g_checks, g_fail, st.size());
  return g_fail ? 1 : 0;
}
