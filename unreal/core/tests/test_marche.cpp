// Tests de la marche à pied (étape A, animations du personnage) : StridesCore/HumanLocomotion contre l'oracle
// tests/oracles/marche (anim.js inchangé, pose « walk », scripts/unreal/export-human-locomotion.mjs).
//
// 1. Données : les rigs des oracles sont ceux de tests/oracles/monte/rigs ; Content/Data/human_walk.json donne heelBack.
// 2. Rejeu : toutes les images de chaque scénario, entrées de l'oracle (dt, t, vitesse, turnRate, monde) ; aux images
//    enregistrées : rotations locales des 24 os, bassin, articulations, cibles des pieds, phase, pieds tenus au sol.
//    Tolérance : 1e-7 (rotations, composantes), 1e-7 m (positions).
// 3. Propriétés mesurées sur le rejeu C++ (les seuils de l'étape A) : bras en opposition des jambes, aucune pose figée en
//    mouvement, glissement d'un pied tenu au sol.
// Usage : strides_marche_tests <unreal/core/tests/oracles> <unreal/StridesGrandTour/Content/Data>. Sortie 1 au moindre écart.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "StridesCore/HumanLocomotion.h"
#include "StridesCore/MiniJson.h"
#include "StridesCore/RiderPose.h"

using namespace strides::rider;

static int g_checks = 0, g_fail = 0;
#define CHECK(cond, ...)                                    \
  do {                                                      \
    g_checks++;                                             \
    if (!(cond)) {                                          \
      g_fail++;                                             \
      if (g_fail < 25) {                                    \
        std::printf("ÉCHEC %s:%d : ", __FILE__, __LINE__);  \
        std::printf(__VA_ARGS__);                           \
        std::printf("\n");                                  \
      }                                                     \
    }                                                       \
  } while (0)

static const double TOL = 1e-7;  // 0,1 µm : écarts relevés ≤ 2e-8 (fonctions mathématiques de V8 et de la libm)

static Vec3 rotq(const Quat& q, const Vec3& v) {
  const double tx = 2 * (q.y * v.z - q.z * v.y), ty = 2 * (q.z * v.x - q.x * v.z), tz = 2 * (q.x * v.y - q.y * v.x);
  return Vec3{v.x + q.w * tx + q.y * tz - q.z * ty, v.y + q.w * ty + q.z * tx - q.x * tz, v.z + q.w * tz + q.x * ty - q.y * tx};
}
// Talon (cheville + (0, −ankleY, −heelBack)) ou tête du métatarse (cheville + (0, −ankleY, toe.z)), repère du pied (plantFoot).
static Vec3 contact(const RidePoseS& P, const Rig& rig, const WalkInfo& w, int sd, bool ball) {
  const int f = sd ? RFoot : LFoot;
  const Vec3 o = rotq(P.world[f], Vec3{0, -rig.info.ankleY, ball ? rig.info.toe.z : -w.heelBack});
  return Vec3{P.joints[f].x + o.x * rig.scale, P.joints[f].y + o.y * rig.scale, P.joints[f].z + o.z * rig.scale};
}

static double vdiff(const Vec3& a, const J& b) {
  return std::fmax(std::fabs(a.x - b[0].num()), std::fmax(std::fabs(a.y - b[1].num()), std::fabs(a.z - b[2].num())));
}
// Rotations : q et −q sont la même rotation, mais le lissage du web les distingue ; on compare composante à composante.
static double qdiff(const Quat& a, const J& b) {
  return std::fmax(std::fmax(std::fabs(a.x - b[0].num()), std::fabs(a.y - b[1].num())), std::fmax(std::fabs(a.z - b[2].num()), std::fabs(a.w - b[3].num())));
}

int main(int argc, char** argv) {
  if (argc < 3) {
    std::printf("usage : %s <oracles> <Content/Data>\n", argv[0]);
    return 2;
  }
  const std::string ORA = argv[1], DATA = argv[2];
  try {
    std::string err;
    const J hw = loadJson(DATA + "/human_walk.json");
    CHECK(hw["schema"].s == "strides.human_walk/1", "human_walk.json : schéma %s", hw["schema"].s.c_str());
    const double heelBack = hw["heelBack"].num();
    const J idx = loadJson(ORA + "/marche/index.json");
    CHECK(idx["heelBack"].num() == heelBack, "heelBack de l'oracle différent des données du jeu");
    const int every = (int)idx["every"].num();
    int runs = 0, images = 0;
    double worstQ = 0, worstP = 0;
    std::string worstAt;
    for (const J& e : idx["runs"].a) {
      const std::string id = e["id"].s;
      const J o = loadJson(ORA + "/marche/" + e["file"].s);
      Rig rig;
      CHECK(rigFromJson(o["setup"], rig, err), "%s : setup : %s", id.c_str(), err.c_str());
      // Le rig de l'oracle est celui du dépôt.
      Rig ref;
      CHECK(rigFromJson(loadJson(ORA + "/monte/rigs/" + o["rig"].s + ".json"), ref, err), "%s : rig : %s", id.c_str(), err.c_str());
      for (int b = 0; b < BoneCount; b++) CHECK(rig.rest[b].x == ref.rest[b].x && rig.rest[b].y == ref.rest[b].y && rig.rest[b].z == ref.rest[b].z, "%s : repos %s", id.c_str(), boneName(b));
      double webSlide = 0;
      WalkInfo wi;
      CHECK(walkInfoFromJson(o["setup"]["info"], heelBack, wi, err), "%s : %s", id.c_str(), err.c_str());
      for (int strict = 0; strict < 2; strict++) {
      HumanLocomotion loco(rig, wi, (uint32_t)o["seed"].num());
      loco.setStrictFeet(strict == 1);
      const auto& in = o["inputs"].a;
      size_t fi = 0;
      const auto& frames = o["frames"].a;
      // Propriétés (seuils de l'étape A), relevées sur le rejeu C++.
      int movingFrames = 0, opposed = 0, ambiguous = 0, runN = 0, runDecided = 0, runOpp = 0, footDecided = 0, footOpp = 0;
      double sxy = 0, sxx = 0, syy = 0, maxJump = 0;
      size_t maxJumpAt = 0;
      double maxSlide = 0, longestFrozen = 0, frozen = 0;
      std::array<Vec3, BoneCount> prevJ{};
      bool hasPrev = false;
      Vec3 lastC[2];
      int lastPt[2] = {-1, -1};
      double slide[2] = {0, 0};
      bool wasLocked[2] = {false, false};
      for (size_t k = 0; k < in.size(); k++) {
        WalkInputs w;
        w.dt = in[k][0].num();
        w.t = in[k][1].num();
        w.speed = in[k][2].num();
        w.turnRate = in[k][3].num();
        w.world.has = true;
        w.world.x = in[k][4].num();
        w.world.z = in[k][5].num();
        w.world.h = in[k][6].num();
        w.world.s = 1;
        loco.step(w);
        const RidePoseS P = loco.pose();
        // Repère du monde du web : modèle tourné du cap, à la position (x, z).
        const double c = std::cos(w.world.h), s = std::sin(w.world.h);
        const auto toWorld = [&](const Vec3& m) { return Vec3{w.world.x + m.x * c + m.z * s, m.y, w.world.z - m.x * s + m.z * c}; };
        // Opposition : avance (z du modèle) main gauche − main droite et genou gauche − genou droit (jambe = cuisse : le
        // bras gauche avance avec la jambe droite) de signes contraires ; relevé aussi avec les pieds (chevilles), dont le
        // croisement vient plus tard dans la foulée du web (pied en suspension mené par un smoothstep).
        if (w.speed > 0.5) {
          if (w.speed < 2.2) movingFrames++;
          // Images retenues : genoux (ou pieds) écartés d'au moins 5 cm ET mains d'au moins 3 cm (au croisement le signe ne
          // dit rien) ; les autres sont comptées à part.
          const double dh = P.joints[LHand].z - P.joints[RHand].z, df = P.joints[LShin].z - P.joints[RShin].z;
          const double dp = P.joints[LFoot].z - P.joints[RFoot].z;
          const bool walking = w.speed < 2.2;  // sous le mélange de course (anim.js : run = smoothstep(2,2 ; 3,1 ; v))
          if (!walking) {
            runN++;
            sxy += dh * df, sxx += dh * dh, syy += df * df;
            if (std::fabs(df) >= 0.05 && std::fabs(dh) >= 0.03) runDecided++, runOpp += dh * df < 0;
          } else {
            if (std::fabs(df) < 0.05 || std::fabs(dh) < 0.03) ambiguous++;
            else if (dh * df < 0) opposed++;
            if (std::fabs(dp) >= 0.05 && std::fabs(dh) >= 0.03) footDecided++, footOpp += dh * dp < 0;
          }
          // Pose figée : aucun os de bras ni de jambe ne bouge de plus de 1 cm (repère du modèle) d'une image à l'autre.
          double mx = 0;
          if (hasPrev)
            for (int b : {LArm, LFore, LHand, RArm, RFore, RHand, LShin, LFoot, RShin, RFoot}) {
              const double d = std::sqrt(std::pow(P.joints[b].x - prevJ[b].x, 2) + std::pow(P.joints[b].y - prevJ[b].y, 2) + std::pow(P.joints[b].z - prevJ[b].z, 2));
              mx = std::fmax(mx, d);
            }
          if (hasPrev && mx < 0.01) frozen += w.dt;
          else frozen = 0;
          longestFrozen = std::fmax(longestFrozen, frozen);
        } else frozen = 0;
        // Saut d'os, à toute vitesse (arrêts et départs compris) : déplacement d'une image à l'autre au-delà de ce qu'un pied
        // en suspension parcourt (10 cm + 2,5 × v × dt).
        if (hasPrev) {
          double mj = 0;
          for (int b : {LArm, LFore, LHand, RArm, RFore, RHand, LShin, LFoot, RShin, RFoot}) {
            const double d = std::sqrt(std::pow(P.joints[b].x - prevJ[b].x, 2) + std::pow(P.joints[b].y - prevJ[b].y, 2) + std::pow(P.joints[b].z - prevJ[b].z, 2));
            mj = std::fmax(mj, d);
          }
          if (mj - (0.10 + 2.5 * w.speed * w.dt) > maxJump) maxJump = mj - (0.10 + 2.5 * w.speed * w.dt), maxJumpAt = k;
        }
        // Glissement d'un pied posé : le point du pied au contact du sol (talon ou tête du métatarse, le plus bas des
        // deux) ne doit pas se déplacer horizontalement d'une image à l'autre ; on cumule ce déplacement sur chaque appui
        // (le pied qui déroule du talon vers la pointe change de point de contact : ce changement n'est pas compté).
        for (int sd = 0; sd < 2; sd++) {
          const bool lk = loco.targets().locked[sd] && loco.targets().stance[sd];
          const Vec3 hl = toWorld(contact(P, rig, wi, sd, false)), bl = toWorld(contact(P, rig, wi, sd, true));
          const int pt = bl.y < hl.y ? 1 : 0;
          const Vec3 cur = pt ? bl : hl;
          if (lk && wasLocked[sd] && lastPt[sd] == pt) {
            slide[sd] += std::hypot(cur.x - lastC[sd].x, cur.z - lastC[sd].z);
            maxSlide = std::fmax(maxSlide, slide[sd]);
          } else if (!lk) {
            if (slide[sd] > 0.015 && strict && getenv("MARCHE_STANCES")) std::printf("appui %s image %zu pied %d v=%.2f tr=%.2f glissement %.1f cm\n", id.c_str(), k, sd, w.speed, w.turnRate, slide[sd] * 100);
            slide[sd] = 0;
          }
          lastC[sd] = cur;
          lastPt[sd] = pt;
          wasLocked[sd] = lk;
        }
        prevJ = P.joints;
        hasPrev = true;
        if (!strict && fi < frames.size() && (size_t)frames[fi]["i"].num() == k) {
          const J& F = frames[fi];
          images++;
          for (int b = Hips; b < BoneCount; b++) {
            const double d = qdiff(loco.boneQuat(b), F["bq"][b - 1]);
            if (d > worstQ) worstQ = d, worstAt = id + " image " + std::to_string(k) + " " + boneName(b);
            CHECK(d <= TOL, "%s image %zu : rotation %s écart %.3g", id.c_str(), k, boneName(b), d);
          }
          const double dh = vdiff(loco.hipsPosition(), F["hp"]);
          CHECK(dh <= TOL, "%s image %zu : bassin écart %.3g", id.c_str(), k, dh);
          for (int b = 0; b < BoneCount; b++) {
            const double d = vdiff(P.joints[b], F["j"][b]) / rig.scale;
            worstP = std::fmax(worstP, d);
            CHECK(d <= TOL, "%s image %zu : articulation %s écart %.3g", id.c_str(), k, boneName(b), d);
          }
          for (int sd = 0; sd < 2; sd++) {
            CHECK(vdiff(loco.targets().foot[sd], F["ft"][sd]) <= TOL, "%s image %zu : cible du pied %d", id.c_str(), k, sd);
            CHECK(loco.state().fl[sd].on == F["on"][sd].b, "%s image %zu : pied %d tenu au sol", id.c_str(), k, sd);
          }
          CHECK(std::fabs(loco.phase() - F["ph"].num()) <= TOL, "%s image %zu : phase", id.c_str(), k);
          fi++;
        }
      }
      if (!strict) CHECK(fi == frames.size(), "%s : %zu images enregistrées sur %zu rejouées", id.c_str(), fi, frames.size());
      const int decided = movingFrames - ambiguous;
      const double pct = decided ? 100.0 * opposed / decided : 0;
      const double corr = sxx > 0 && syy > 0 ? sxy / std::sqrt(sxx * syy) : 0;
      std::printf("%s %s : %zu images ; marche (0,5 à 2,2 m/s) : opposition bras / jambes (genoux) %.1f %% (%d / %d images, %d au croisement exclues), avec les pieds %.1f %% ; "
                  "course : %.1f %% des images (%d / %d), corrélation avance des mains / des pieds %.2f (−1 : opposition parfaite) ; "
                  "pose figée la plus longue %.3f s ; glissement d'un pied posé %.2f cm ; saut d'os au-delà d'un pied en suspension %.1f cm (image %zu)\n",
                  id.c_str(), strict ? "pieds stricts" : "web exact", in.size(), pct, opposed, decided, ambiguous, footDecided ? 100.0 * footOpp / footDecided : 0, runDecided ? 100.0 * runOpp / runDecided : 0,
                  runOpp, runDecided, corr, longestFrozen, maxSlide * 100, maxJump * 100, maxJumpAt);
      if (runN && strict) CHECK(corr < -0.5, "%s : course, corrélation mains / pieds %.2f (≥ −0,5)", id.c_str(), corr);
      // Seuils de l'étape A : sur le chemin du jeu (pieds stricts) ; le web exact est relevé (il manque le glissement, la
      // corrélation en course et l'absence de saut d'os) ; opposition à la marche et pose figée exigées des deux.
      CHECK(pct >= 95, "%s : opposition bras / jambes %.1f %% (< 95 %%)", id.c_str(), pct);
      CHECK(longestFrozen <= 0.5, "%s : pose figée %.3f s en mouvement", id.c_str(), longestFrozen);
      // Seuil de 2 cm sur le rig du jeu (rider_f) ; le classique du web est relevé seulement.
      if (strict && o["rig"].s == "rider_f") CHECK(maxSlide <= 0.02, "%s : glissement d'un pied posé %.2f cm (pieds stricts)", id.c_str(), maxSlide * 100);
      // Saut d'os résiduel des pieds stricts : à l'arrêt et au départ (pas forcé du web, pied qui se repose, bassin qui
      // remonte quand le pied lointain se lève), relevé ≤ 6,1 cm (web exact : jusqu'à 22 cm) ; borne 8 cm.
      if (strict) CHECK(maxJump <= 0.08, "%s %s : saut d'os de %.1f cm au-delà d'un pied en suspension (image %zu)", id.c_str(), strict ? "pieds stricts" : "web exact", maxJump * 100, maxJumpAt);
      if (strict) CHECK(maxSlide < webSlide, "%s : les pieds stricts ne réduisent pas le glissement", id.c_str());
      else webSlide = maxSlide;
      }
      runs++;
    }
    CHECK(runs >= 3, "%d scénarios seulement", runs);
    std::printf("marche : %d scénarios, %d images comparées, écart max rotation %.3g (%s), articulation %.3g m\n", runs, images, worstQ, worstAt.c_str(), worstP);
  } catch (const std::exception& e) {
    std::printf("ÉCHEC : %s\n", e.what());
    return 1;
  }
  std::printf("%d contrôles, %d échecs\n", g_checks, g_fail);
  return g_fail ? 1 : 0;
}
