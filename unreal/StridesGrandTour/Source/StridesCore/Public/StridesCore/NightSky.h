// Jalon J3b : ciel de nuit du web (src/world/sky.js, fragment du ciel : étoiles et lune ; src/world/rain.js : pluie), en
// C++ sans type Unreal.
//  - étoiles : cellules floor(d × 300) de la sphère des directions, étoile si hash13(cellule) > 0,9972, éclat
//    0,25 + 0,6 × hash13(cellule + 3), estompées sous l'horizon (smoothstep(0,02 ; 0,2 ; d.y)) ; hash13 du web calculé en
//    simple précision comme le GLSL (le tirage peut différer d'une cellule près du seuil : écart visuel assumé) ;
//  - nightFactor de sky.js : smoothstep(0,03 ; −0,16 ; sun.y) ;
//  - pluie : boîte de 46 × 26 × 46 m qui suit la caméra, chute de 9 à 12 m/s, une goutte gardée si sa graine < intensité.
#pragma once
#include <cstdint>
#include <vector>
#include "StridesCore/Api.h"

namespace strides::sky {

STRIDESCORE_API float hash13(float x, float y, float z);
struct Star {
  float x, y, z;  // direction unitaire (repère web, y vers le haut)
  float bright;   // 0,25 à 0,85, déjà estompé près de l'horizon
};
STRIDESCORE_API std::vector<Star> stars();
STRIDESCORE_API double nightFactor(double sunY);
// sky.js (Sky.update) : couleur du brouillard = mix(couleur d'horizon du jour, nightHor, night), nightHor = (0,004 ;
// 0,007 ; 0,016) en linéaire. Le jour, le portage garde sa couleur d'horizon fixe (le modèle de Preetham n'est pas porté,
// choix n° 22) : `day` est cette couleur. Jalon J5 : avant, le brouillard gardait la couleur du jour la nuit, d'où un ciel
// de nuit clair et des étoiles grises (P2 de J3b).
STRIDESCORE_API void fogColor(double night, const double day[3], double out[3]);

// Jalon J5 (correction après contrôle) : lumières du ciel en valeur d'ÉCRAN (après exposition), pour que les étoiles, la
// lune, les nuages et les flaques des lampadaires gardent le même éclat quel que soit le relèvement d'exposition du portage
// (StridesWorldClock : biais de −1,5 à +2,5 IL). Émissif à poser = valeur d'écran × exposureCompensation(biais).
STRIDESCORE_API double exposureCompensation(double biasEv);  // 2^(−biais)
// Étoile : éclat du web (0,25 à 0,85, ajouté tel quel au ciel par sky.js) × night × kStarGain. Gain du portage : l'étoile la
// plus vive (0,85) sort blanche après la courbe de ton d'Unreal, la plus faible (0,25) reste visible.
constexpr double kStarGain = 3.0;
STRIDESCORE_API double starEmissive(double bright, double night, double biasEv);
// Lune de sky.js : (0,75 ; 0,78 ; 0,85) × 1,6 × night (disque).
STRIDESCORE_API void moonEmissive(double night, double biasEv, double out[3]);
// Nuages de sky.js : couverture = smoothstep(1 − cover ; 1,15 − 0,6 × cover ; fbm).
STRIDESCORE_API void cloudCoverRange(double cover, double& lo, double& hi);
STRIDESCORE_API double cloudCoverage(double cover, double fbm);
// sky.js update : cloudWind −= dt × 0,00042 × vent × 0,9 (vent du web par défaut (3,8 ; 1,4) m/s ; le décalage recule
// pour que les nuages avancent dans le sens du vent). ox, oz : décalage en unités de p du web.
STRIDESCORE_API void cloudWindStep(double dt, double windX, double windZ, double& ox, double& oz);
// Couleur d'écran des nuages (portage simplifié de sky.js cloudCol : lumière d'ambiance et soleil ; l'éclairage par le
// dessus « lit » est pris à sa moyenne) : blanc bleuté le jour (× 0,35 + 0,65 × jour), sombre la nuit (× (1 − 0,8 night)
// comme le terme solaire du web, vers la couleur d'horizon de nuit).
STRIDESCORE_API void cloudColor(double daylight, double night, double out[3]);
// Flaques de lumière des lampadaires (world.js update) : visibles si night > 0,05, opacité = night ; couleur du centre du
// dégradé du web (255, 222, 170) en linéaire × 0,55 (portage : flaque additive, à confirmer à l'œil).
STRIDESCORE_API double lampPoolOpacity(double night);
STRIDESCORE_API void lampPoolColor(double biasEv, double out[3]);

struct RainDrop {
  float x, y, z, seed;
};
// Gouttes de base (rain.js : Math.random, ici une suite fixe) ; position au temps t autour de la caméra (cx, cy, cz).
STRIDESCORE_API std::vector<RainDrop> rainDrops(int count, uint32_t seed = 2026);
STRIDESCORE_API void rainAt(const RainDrop& d, double t, double cx, double cy, double cz, double& x, double& y, double& z);

}  // namespace strides::sky
