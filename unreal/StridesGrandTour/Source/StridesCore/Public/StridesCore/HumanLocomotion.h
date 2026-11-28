// Marche et course à pied du jeu web v3 portées en C++20 standard, sans type Unreal (étape A, animations du personnage).
//
// Port ligne à ligne de src/entities/human/anim.js en pose « walk » : locomotion (:235-359), lockFoot (:160-227),
// plantFoot (:132-145), forwardTrunk, ik2, solveLeg, armFK et l'application lissée d'animateHuman (:925-975, branche des
// poses à pied, sans geste ni objet porté ni queue de cheval). Mêmes formules de Three.js (three 0.170.0) que
// RiderRules.cpp, dans le même ordre d'opérations, sans contraction en FMA. Le fichier RiderRules.cpp n'est pas modifié :
// ses fonctions sont dans un espace anonyme ; celles dont la marche a besoin sont reproduites ici à l'identique.
//
// Repères et unités : ceux du web. Repère du modèle : y vers le haut, +z vers l'avant, +x à gauche, origine au sol sous
// le personnage (le bassin est à hipsY au-dessus). Repère du monde des pieds posés (st.world) : x, z du web, cap h
// (avant = (sin h, cos h)), échelle s.
//
// Hasard : le web tire Math.random pour la phase et la fréquence du transfert d'appui au repos et pour le regard. Ici, un
// générateur déterministe (mulberry32, graine donnée) ; l'oracle (scripts/unreal/export-human-locomotion.mjs) remplace
// Math.random par le même générateur, ce qui rend la comparaison exacte.
//
// Preuve : unreal/core/tests/test_marche.cpp rejoue l'oracle (anim.js inchangé, rigs web_classic et rider_f).
#pragma once
#include <array>
#include <cstdint>
#include <string>

#include "StridesCore/Api.h"
#include "StridesCore/RiderPose.h"
#include "StridesCore/RiderRules.h"

struct J;  // StridesCore/MiniJson.h

namespace strides::rider {

// Mesures du corps lues par la marche (skeleton.js rigInfo) en plus de RigInfo : hauteur du bassin, de l'articulation de
// la hanche, demi-écart des hanches, recul du talon depuis la cheville (unités du modèle).
struct WalkInfo {
  double hipsY = 0, hipJointY = 0, hipHalf = 0, heelBack = 0.055;
};
// Lit hipsY, hipJointY, hipHalf dans info (rig de règle) ; heelBack donné (null dans le rig rider_f : valeur du web).
STRIDESCORE_API bool walkInfoFromJson(const J& info, double heelBack, WalkInfo& out, std::string& err);

// Repère du monde des pieds posés (human.js update : st.world). has = faux : pas de verrouillage (comportement d'origine).
struct WalkWorld {
  bool has = false;
  double x = 0, z = 0, h = 0, s = 1;
};
// Entrées d'une image (st de human.js à pied).
struct WalkInputs {
  double dt = 0;        // pas de l'image (s)
  double t = 0;         // horloge de l'animation (s), déjà avancée de dt
  double speed = 0;     // vitesse au sol (m/s)
  double turnRate = 0;  // taux de rotation filtré (rad/s)
  WalkWorld world;
  double lookRange = 0.9;  // pose « walk » : 0,9
};

// Pied verrouillé (lockFoot, st._fl[side]).
struct FootLock {
  bool exists = false;
  double wx = 0, wz = 0, wh = 0;
  bool on = false;
  bool hasLift = false;
  double liftX = 0, liftZ = 0, liftH = 0;
  double liftLX = 0, liftLZ = 0;  // pieds stricts : point de lever dans le repère du corps
  bool hasStep = false;
  double stepX = 0, stepZ = 0, stepH = 0, stepT = 0;
  bool hasCw = false;
  double cwx = 0, cwz = 0, cwh = 0;
};

struct WalkState {
  double phase = 0;
  bool wsStarted = false;
  double wsP = 0, wsF = 0, look = 0, lookT = 0, lookTo = 0;
  double need = 0;
  FootLock fl[2];
};

// Cibles de la marche (_P) d'une image, repère du modèle.
struct WalkTargets {
  Vec3 foot[2];
  Quat footQ[2];
  double toe[2] = {0, 0};
  Vec3 hips;
  bool stance[2] = {false, false};  // pied en appui à cette image (u < duty et en mouvement)
  bool locked[2] = {false, false};  // pied posé et tenu au sol par lockFoot à cette image
};

class STRIDESCORE_API HumanLocomotion {
 public:
  HumanLocomotion(const Rig& rig, const WalkInfo& walk, uint32_t seed = 1);
  // Nouvelle pose (descente de cheval : human.js dismount, _init = false ; la pose change, blendT = 0).
  void restart();
  void step(const WalkInputs& in);
  // Écart volontaire au web (étape A, demande de Julien du 28/11 : pied posé qui glisse de 2 cm au plus), faux par défaut
  // (= web exact, prouvé par l'oracle). Vrai : (1) une fois la transition finie (blendT ≥ 0,45 s), bassin et jambes
  // appliqués tels que résolus, sans lissage (le web le fait déjà en selle : anim.js « exact »), sauf 0,25 s après un arrêt
  // brusque (vitesse qui change de plus de 25 m/s², heurt d'un mur) ; (2) bassin abaissé de
  // tout ce qu'il faut pour que la cheville en appui soit à portée (le web n'en fait que 85 % : anim.js:286, la cheville
  // visée reste alors hors de portée et le pied posé traîne). Mesuré sur le web (ctest « marche ») : jusqu'à 4,8 cm au
  // pas de 1,4 m/s, 12 cm à 2,4 m/s, 11 cm en course ; (3) point d'appui le long du pied (plantFoot) ; (4) pied posé
  // replacé d'un coup (au-delà de 50 cm de sa place) seulement si le personnage a été déplacé d'un coup ; sinon un pied posé
  // fait un pas et un pied en suspension continue (le web le replaçait au milieu de l'appui en course : saut de 26 à 56 cm).
  void setStrictFeet(bool on) { strict_ = on; }
  bool strictFeet() const { return strict_; }
  double cadence() const { return cadence_; }  // foulées par seconde à la dernière image

  const Quat& boneQuat(int bone) const { return boneQ_[bone]; }
  const Vec3& hipsPosition() const { return hipsPos_; }
  const WalkTargets& targets() const { return tg_; }
  const WalkState& state() const { return S_; }
  double phase() const { return S_.phase; }
  double run() const { return run_; }
  double moving() const { return moving_; }
  double blendT() const { return blendT_; }
  const Rig& rig() const { return rig_; }
  // Rotation monde de chaque os et articulations dans le repère du modèle × échelle du rig (mètres) : même forme que la
  // pose en selle (poseInSeat), pour le même reciblage sur le maillage (UStridesRiderRig).
  RidePoseS pose() const;

 private:
  double rnd();
  void locomotion(const WalkInputs& in, double dt);
  struct Lk {
    double x = 0, z = 0, yaw = 0, lift = 0;
  };
  Lk lockFoot(int side, bool stance, double u, double duty, double x, double z, double yawF, double dt, double v, const WalkWorld& W);

  Rig rig_;
  WalkInfo w_;
  uint32_t rng_ = 1;
  std::array<Quat, BoneCount> boneQ_{};
  std::array<Quat, BoneCount> q_{};
  Vec3 hipsPos_;
  Vec3 hips_;  // P.hips
  WalkTargets tg_;
  WalkState S_;
  bool init_ = false;
  double blendT_ = 9;
  bool started_ = false;  // lastPose === 'walk'
  double run_ = 0, moving_ = 0;
  bool strict_ = false;
  bool teleported_ = false, hasLastW_ = false, hasPrevSpeed_ = false;
  double prevSpeed_ = 0, shock_ = 0;
  double lastWx_ = 0, lastWz_ = 0;
  double cadence_ = 0;
};

// Générateur de l'oracle (mulberry32) : valeur dans [0, 1).
STRIDESCORE_API double mulberry32Next(uint32_t& state);

}  // namespace strides::rider
