// Marche et course à pied (voir HumanLocomotion.h) : src/entities/human/anim.js, pose « walk », ligne pour ligne. Les
// références « anim.js:N » renvoient au web v3 du dépôt. Calculs de Three.js (three 0.170.0) dans le même ordre
// d'opérations que RiderRules.cpp.
#include "StridesCore/HumanLocomotion.h"

#include <cmath>
#include <limits>

#include "StridesCore/MathUtil.h"
#include "StridesCore/MiniJson.h"

// Pas de contraction a * b + c en FMA (le web arrondit chaque opération). Rétabli en fin de fichier.
#if defined(__clang__)
#pragma float_control(push)
#pragma clang fp contract(off)
#endif

namespace strides::rider {
namespace {

constexpr double kTau = kPi * 2;
inline double lerp(double a, double b, double t) { return a + (b - a) * t; }
inline double frac(double x) { return x - std::floor(x); }
inline double sstep(double a, double b, double x) {
  const double t = clampd((x - a) / (b - a), 0, 1);
  return t * t * (3 - 2 * t);
}
inline double wrapA(double a) {
  while (a > kPi) a -= kTau;
  while (a < -kPi) a += kTau;
  return a;
}

inline Vec3 vset(double x, double y, double z) { return Vec3{x, y, z}; }
inline Vec3 vadd(const Vec3& a, const Vec3& b) { return Vec3{a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec3 vsub(const Vec3& a, const Vec3& b) { return Vec3{a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec3 vmul(const Vec3& a, double s) { return Vec3{a.x * s, a.y * s, a.z * s}; }
inline Vec3 vdiv(const Vec3& a, double s) { return vmul(a, 1 / s); }
inline Vec3 vaddScaled(const Vec3& a, const Vec3& v, double s) { return Vec3{a.x + v.x * s, a.y + v.y * s, a.z + v.z * s}; }
inline Vec3 vneg(const Vec3& a) { return Vec3{-a.x, -a.y, -a.z}; }
inline double vdot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline double vlenSq(const Vec3& a) { return a.x * a.x + a.y * a.y + a.z * a.z; }
inline double vlen(const Vec3& a) { return std::sqrt(a.x * a.x + a.y * a.y + a.z * a.z); }
inline Vec3 vnormalize(const Vec3& a) {
  const double l = vlen(a);
  return vdiv(a, l == 0 || std::isnan(l) ? 1 : l);
}
inline Vec3 vlerp(const Vec3& a, const Vec3& b, double t) {
  return Vec3{a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t};
}
inline Vec3 vcross(const Vec3& a, const Vec3& b) {
  return Vec3{a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline Vec3 applyQ(const Vec3& v, const Quat& q) {
  const double tx = 2 * (q.y * v.z - q.z * v.y);
  const double ty = 2 * (q.z * v.x - q.x * v.z);
  const double tz = 2 * (q.x * v.y - q.y * v.x);
  return Vec3{v.x + q.w * tx + q.y * tz - q.z * ty, v.y + q.w * ty + q.z * tx - q.x * tz, v.z + q.w * tz + q.x * ty - q.y * tx};
}
inline Quat qmul(const Quat& a, const Quat& b) {
  return Quat{a.x * b.w + a.w * b.x + a.y * b.z - a.z * b.y, a.y * b.w + a.w * b.y + a.z * b.x - a.x * b.z,
              a.z * b.w + a.w * b.z + a.x * b.y - a.y * b.x, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z};
}
inline Quat qconj(const Quat& q) { return Quat{q.x * -1, q.y * -1, q.z * -1, q.w}; }
inline Quat qAxis(const Vec3& axis, double angle) {
  const double half = angle / 2, s = std::sin(half);
  return Quat{axis.x * s, axis.y * s, axis.z * s, std::cos(half)};
}
inline Quat qEuler(double x, double y, double z) {
  const double c1 = std::cos(x / 2), c2 = std::cos(y / 2), c3 = std::cos(z / 2);
  const double s1 = std::sin(x / 2), s2 = std::sin(y / 2), s3 = std::sin(z / 2);
  return Quat{s1 * c2 * c3 + c1 * s2 * s3, c1 * s2 * c3 - s1 * c2 * s3, c1 * c2 * s3 - s1 * s2 * c3, c1 * c2 * c3 + s1 * s2 * s3};
}
Quat qFromBasis(const Vec3& X, const Vec3& Y, const Vec3& Z) {
  const double m11 = X.x, m12 = Y.x, m13 = Z.x, m21 = X.y, m22 = Y.y, m23 = Z.y, m31 = X.z, m32 = Y.z, m33 = Z.z;
  const double trace = m11 + m22 + m33;
  Quat q;
  if (trace > 0) {
    const double s = 0.5 / std::sqrt(trace + 1.0);
    q.w = 0.25 / s;
    q.x = (m32 - m23) * s;
    q.y = (m13 - m31) * s;
    q.z = (m21 - m12) * s;
  } else if (m11 > m22 && m11 > m33) {
    const double s = 2.0 * std::sqrt(1.0 + m11 - m22 - m33);
    q.w = (m32 - m23) / s;
    q.x = 0.25 * s;
    q.y = (m12 + m21) / s;
    q.z = (m13 + m31) / s;
  } else if (m22 > m33) {
    const double s = 2.0 * std::sqrt(1.0 + m22 - m11 - m33);
    q.w = (m13 - m31) / s;
    q.x = (m12 + m21) / s;
    q.y = 0.25 * s;
    q.z = (m23 + m32) / s;
  } else {
    const double s = 2.0 * std::sqrt(1.0 + m33 - m11 - m22);
    q.w = (m21 - m12) / s;
    q.x = (m13 + m31) / s;
    q.y = (m23 + m32) / s;
    q.z = 0.25 * s;
  }
  return q;
}
inline Quat qNormalize(const Quat& q) {
  double l = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
  if (l == 0) return Quat{0, 0, 0, 1};
  l = 1 / l;
  return Quat{q.x * l, q.y * l, q.z * l, q.w * l};
}
Quat qSlerp(const Quat& a, const Quat& qb, double t) {
  if (t == 0) return a;
  if (t == 1) return qb;
  const double x = a.x, y = a.y, z = a.z, w = a.w;
  double cosHalfTheta = w * qb.w + x * qb.x + y * qb.y + z * qb.z;
  Quat r;
  if (cosHalfTheta < 0) {
    r = Quat{-qb.x, -qb.y, -qb.z, -qb.w};
    cosHalfTheta = -cosHalfTheta;
  } else {
    r = qb;
  }
  if (cosHalfTheta >= 1.0) return Quat{x, y, z, w};
  const double sqrSinHalfTheta = 1.0 - cosHalfTheta * cosHalfTheta;
  if (sqrSinHalfTheta <= std::numeric_limits<double>::epsilon()) {
    const double s = 1 - t;
    return qNormalize(Quat{s * x + t * r.x, s * y + t * r.y, s * z + t * r.z, s * w + t * r.w});
  }
  const double sinHalfTheta = std::sqrt(sqrSinHalfTheta);
  const double halfTheta = std::atan2(sinHalfTheta, cosHalfTheta);
  const double ratioA = std::sin((1 - t) * halfTheta) / sinHalfTheta, ratioB = std::sin(t * halfTheta) / sinHalfTheta;
  return Quat{x * ratioA + r.x * ratioB, y * ratioA + r.y * ratioB, z * ratioA + r.z * ratioB, w * ratioA + r.w * ratioB};
}

const Vec3 kX{1, 0, 0}, kZv{0, 0, 1};
const int kClav[2] = {LClav, RClav}, kArm[2] = {LArm, RArm}, kFore[2] = {LFore, RFore}, kHand[2] = {LHand, RHand};
const int kFing[2] = {LFing, RFing}, kThigh[2] = {LThigh, RThigh}, kShin[2] = {LShin, RShin}, kFoot[2] = {LFoot, RFoot};
const int kToe[2] = {LToe, RToe};
inline double sideSign(int side) { return side == 0 ? 1 : -1; }

// Repères calculés (P.mq, P.mp) de la marche.
struct Trunk {
  Quat mqHips, mqSpine, mqChest, mqNeck, mqClav[2], mqShin[2];
  Vec3 mpSpine, mpChest, mpClav[2], mpArm[2], mpThigh[2];
};

// anim.js:56-70
void forwardTrunk(const Rig& rig, const std::array<Quat, BoneCount>& q, const Vec3& hips, Trunk& T) {
  const auto& rest = rig.rest;
  T.mqHips = q[Hips];
  T.mqSpine = qmul(T.mqHips, q[Spine]);
  T.mqChest = qmul(T.mqSpine, q[Chest]);
  T.mqNeck = qmul(T.mqChest, q[Neck]);
  T.mpSpine = vadd(applyQ(rest[Spine], T.mqHips), hips);
  T.mpChest = vadd(applyQ(rest[Chest], T.mqSpine), T.mpSpine);
  for (int s = 0; s < 2; s++) {
    T.mqClav[s] = qmul(T.mqChest, q[kClav[s]]);
    T.mpClav[s] = vadd(applyQ(rest[kClav[s]], T.mqChest), T.mpChest);
    T.mpArm[s] = vadd(applyQ(rest[kArm[s]], T.mqClav[s]), T.mpClav[s]);
    T.mpThigh[s] = vadd(applyQ(rest[kThigh[s]], T.mqHips), hips);
  }
}

// anim.js:75-102
void ik2(const Vec3& root, const Quat& parentQ, const Vec3& upperRest, const Vec3& lowerRest, const Vec3& target,
         const Vec3& pole, double poleLocalZ, double bendSign, Quat& outUpper, Quat& outLower, Quat* outLowerModel) {
  const double a = vlen(upperRest), b = vlen(lowerRest);
  const Vec3 D = vsub(target, root);
  const double d = vlen(D);
  const double dc = clampd(d, std::abs(a - b) + 1e-4, (a + b) * 0.9995);
  const Vec3 u = d > 1e-6 ? vdiv(D, d) : vset(0, -1, 0);
  Vec3 v = vaddScaled(pole, u, -vdot(pole, u));
  if (vlenSq(v) < 1e-8) v = vaddScaled(vset(0, 0, poleLocalZ), u, -u.z * poleLocalZ);
  v = vnormalize(v);
  const double cosA = clampd((a * a + dc * dc - b * b) / (2 * a * dc), -1, 1);
  const double sinA = std::sqrt(1 - cosA * cosA);
  const Vec3 dir = vaddScaled(vmul(u, cosA), v, sinA);
  const Vec3 pdir = vaddScaled(vmul(u, -sinA), v, cosA);
  const Vec3 ly = vneg(dir);
  const Vec3 lz = vmul(pdir, poleLocalZ);
  const Vec3 lx = vcross(ly, lz);
  const Quat q1 = qFromBasis(lx, ly, lz);
  outUpper = qmul(qconj(parentQ), q1);
  const double cosK = clampd((a * a + b * b - dc * dc) / (2 * a * b), -1, 1);
  const double bend = kPi - std::acos(cosK);
  outLower = qAxis(kX, bend * bendSign);
  if (outLowerModel) *outLowerModel = qmul(q1, outLower);
}

// anim.js:132-145 : pied posé.
// strict (pieds stricts, écart volontaire) : le point d'appui (talon ou tête du métatarse) est décalé de (x, z) le long
// du pied tourné de son lacet, et non le long de l'axe du corps ; sans cela, le pied à plat qui passe du talon à la pointe
// saute de (heelBack + toe.z) × sin(lacet) sur le côté (1,7 cm avec le lacet de 0,1 rad du web), et un pied posé tourne
// autour d'un point qui glisse quand le corps vire.
void plantFoot(Vec3& out, Quat& outQ, const RigInfo& info, const WalkInfo& w, double x, double z, double ground, double pitch, double yaw,
               bool strict = false) {
  outQ = qEuler(-pitch, yaw, 0);
  const double ay = info.ankleY;
  const double sy = strict ? std::sin(yaw) : 0, cy = strict ? std::cos(yaw) : 1;
  if (pitch >= 0) {
    const Vec3 hc = applyQ(vset(0, -ay, -w.heelBack), outQ);
    out = vsub(strict ? vset(x - w.heelBack * sy, ground, z - w.heelBack * cy) : vset(x, ground, z - w.heelBack), hc);
  } else {
    const Vec3 bc = applyQ(vset(0, -ay, info.toe.z), outQ);
    out = vsub(strict ? vset(x + info.toe.z * sy, ground, z + info.toe.z * cy) : vset(x, ground, z + info.toe.z), bc);
  }
}

constexpr double STEP_DUR = 0.22;
constexpr double STEP_DEV = 0.15;

}  // namespace

double mulberry32Next(uint32_t& a) {
  a += 0x6D2B79F5u;
  uint32_t t = (a ^ (a >> 15)) * (1u | a);
  t = (t + ((t ^ (t >> 7)) * (61u | t))) ^ t;
  return static_cast<double>(t ^ (t >> 14)) / 4294967296.0;
}

bool walkInfoFromJson(const J& info, double heelBack, WalkInfo& out, std::string& err) {
  for (const char* k : {"hipsY", "hipJointY", "hipHalf"})
    if (info[k].t != J::Num) {
      err = std::string("mesure de marche absente : ") + k;
      return false;
    }
  out.hipsY = info["hipsY"].num();
  out.hipJointY = info["hipJointY"].num();
  out.hipHalf = info["hipHalf"].num();
  out.heelBack = info["heelBack"].t == J::Num ? info["heelBack"].num() : heelBack;
  return true;
}

HumanLocomotion::HumanLocomotion(const Rig& rig, const WalkInfo& walk, uint32_t seed) : rig_(rig), w_(walk), rng_(seed) {
  for (int b = 0; b < BoneCount; b++) boneQ_[b] = Quat{};
  hipsPos_ = rig_.rest[Hips];
}

double HumanLocomotion::rnd() { return mulberry32Next(rng_); }

void HumanLocomotion::restart() {
  init_ = false;
  started_ = false;
}

// anim.js:160-227
HumanLocomotion::Lk HumanLocomotion::lockFoot(int side, bool stance, double u, double duty, double x, double z, double yawF, double dt,
                                              double v, const WalkWorld& W) {
  Lk lk{x, z, yawF, 0};
  if (!W.has) return lk;
  const double c = std::cos(W.h), s = std::sin(W.h), sc = W.s != 0 ? W.s : 1;
  const auto toW = [&](double lx, double lz, double& ox, double& oz) {
    ox = W.x + sc * (lx * c + lz * s);
    oz = W.z + sc * (-lx * s + lz * c);
  };
  const auto toL = [&](double wx, double wz, double& ox, double& oz) {
    const double dx = (wx - W.x) / sc, dz = (wz - W.z) / sc;
    ox = dx * c - dz * s;
    oz = dx * s + dz * c;
  };
  FootLock& L = S_.fl[side];
  if (!L.exists) L = FootLock{}, L.exists = true;
  const FootLock& other = S_.fl[side == 0 ? 1 : 0];
  const auto done = [&]() {
    toW(lk.x, lk.z, L.cwx, L.cwz);
    L.hasCw = true;
    L.cwh = W.h + lk.yaw;
    return lk;
  };
  // Personnage déplacé d'un coup : pied à plus de 50 cm de sa place, replacé sans pas.
  bool hasRef = false;
  double rx = 0, rz = 0;
  if (L.hasStep) hasRef = true, rx = L.stepX, rz = L.stepZ;
  else if (L.on) hasRef = true, rx = L.wx, rz = L.wz;
  else if (L.hasLift) hasRef = true, rx = L.liftX, rz = L.liftZ;
  if (hasRef) {
    double qx, qz;
    toL(rx, rz, qx, qz);
    if (jsHypot(qx - x, qz - z) > 0.5) {
      if (!strict_ || teleported_) {
        L.hasStep = false;
        L.on = false;
        L.hasLift = false;
        L.hasCw = false;
      }
      // Pieds stricts, sans déplacement d'un coup du personnage : un pied posé ou en suspension loin de sa place y reste
      // (la foulée longue du web l'éloigne de plus de 50 cm en course ; le web le replaçait alors d'une image à l'autre :
      // saut mesuré de 26 à 56 cm). Le pas forcé ci-dessous (écart à la place naturelle en appui) reste celui du web.
    }
  }
  if (L.hasStep) {
    L.stepT += dt;
    const double k = std::min(1.0, L.stepT / STEP_DUR), e = k * k * (3 - 2 * k);
    double qx, qz;
    toL(L.stepX, L.stepZ, qx, qz);
    lk.x = qx + (x - qx) * e;
    lk.z = qz + (z - qz) * e;
    lk.yaw = wrapA(L.stepH - W.h) * (1 - e) + yawF * e;
    lk.lift = 0.07 * std::sin(kPi * k);
    if (k >= 1) {
      L.hasStep = false;
      double wx, wz;
      toW(x, z, wx, wz);
      L.wx = wx;
      L.wz = wz;
      L.wh = W.h + yawF;
      L.on = true;
      L.hasLift = false;
    }
    return done();
  }
  const bool idle = !(v > 0.05 || S_.need > 0 || stance);
  if (stance || idle) {
    if (!L.on) {
      double wx, wz, wh;
      if (L.hasCw && L.hasLift) wx = L.cwx, wz = L.cwz, wh = L.cwh;
      else toW(x, z, wx, wz), wh = W.h + yawF;
      L.wx = wx;
      L.wz = wz;
      L.wh = wh;
      L.on = true;
      L.hasLift = false;
    }
    toL(L.wx, L.wz, lk.x, lk.z);
    lk.yaw = wrapA(L.wh - W.h);
    const double dev = jsHypot(lk.x - x, lk.z - z), dyaw = std::abs(wrapA(lk.yaw - yawF));
    if ((dev > STEP_DEV || dyaw > 0.9) && !(other.exists && other.hasStep)) {
      L.hasStep = true;
      L.stepX = L.wx;
      L.stepZ = L.wz;
      L.stepH = L.wh;
      L.stepT = 0;
      L.on = false;
      return done();
    }
    if (idle && (dev > 0.06 || dyaw > 0.35) && S_.need <= 0) S_.need = 1.2;
    return done();
  }
  if (L.on) {
    L.hasLift = true;
    L.liftX = L.wx;
    L.liftZ = L.wz;
    L.liftH = L.wh;
    L.on = false;
    // Pieds stricts : point de lever retenu aussi dans le repère du corps (voir plus bas).
    toL(L.wx, L.wz, L.liftLX, L.liftLZ);
  }
  if (!L.hasLift) return done();
  const double k = std::min(1.0, std::max(0.0, (u - duty) / (1 - duty)));
  const double e = k * k * (3 - 2 * k);
  double qx, qz;
  // Web : le pied en suspension part du point de lever FIXE DANS LE MONDE ; le corps s'éloigne, le pied traîne derrière
  // (au pas de 1,4 m/s il dépasse 50 cm et le web le replace d'un coup). Pieds stricts : il part du point de lever dans le
  // repère du corps, donc suit la courbe de suspension du web depuis l'endroit où il a quitté le sol.
  if (strict_) qx = L.liftLX, qz = L.liftLZ;
  else toL(L.liftX, L.liftZ, qx, qz);
  lk.x = qx + (x - qx) * e;
  lk.z = qz + (z - qz) * e;
  lk.yaw = wrapA(L.liftH - W.h) * (1 - e) + yawF * e;
  return done();
}

// anim.js:235-359
void HumanLocomotion::locomotion(const WalkInputs& in, double dt) {
  const RigInfo& info = rig_.info;
  auto& q = q_;
  const double v = std::max(0.0, in.speed);
  const double t = in.t;
  const double run = sstep(2.2, 3.1, v);
  const double pivot = sstep(0.9, 2.6, std::abs(in.turnRate)) * (1 - sstep(0.2, 0.5, v));
  WalkState& S = S_;
  // Déplacement d'un coup du personnage (plus de 50 cm en une image : descente de cheval, téléportation).
  teleported_ = !hasLastW_ || jsHypot(in.world.x - lastWx_, in.world.z - lastWz_) > 0.5;
  lastWx_ = in.world.x;
  lastWz_ = in.world.z;
  hasLastW_ = in.world.has;
  if (S.need > 0) S.need -= dt;
  const double moving = std::max(std::max(sstep(0.05, 0.35, v), pivot * 0.75), S.need > 0 ? 0.75 : 0.0);
  const double fw = 0.6 + 0.2 * std::min(v, 2.6);
  const double fr = 1.15 + 0.075 * std::min(v, 8.0);
  const double f = lerp(fw, fr, run);
  const double duty = lerp(0.62 - 0.02 * std::min(v, 2.5), 0.36 - 0.024 * std::min(v, 7.5), run);
  const double legLen = info.thighLen + info.shinLen;
  cadence_ = f;
  S.phase = frac(S.phase + f * dt * moving);
  const double ph = S.phase;
  const double L = moving > 0 ? v / f : 0;
  const double idle = 1 - moving;
  if (!S.wsStarted) {
    S.wsStarted = true;
    S.wsP = rnd() * 10;
    S.wsF = 0.09 + rnd() * 0.05;
    S.look = 0;
    S.lookT = 0;
    S.lookTo = 0;
  }
  S.wsP += dt * S.wsF * kTau;
  const double shift = std::sin(S.wsP) * idle;
  const double breath = std::sin(t * 1.55 + S.wsF * 30);
  S.lookT -= dt;
  if (S.lookT <= 0) {
    S.lookT = 2 + rnd() * 4;
    S.lookTo = (rnd() - 0.5) * in.lookRange;
  }
  S.look = lerp(S.look, S.lookTo, 1 - std::exp(-2.2 * dt));

  // Bassin
  const double bobW = (0.012 + 0.006 * std::min(v, 2.5)) * moving * (1 - run);
  const double bobR = 0.028 * run * moving;
  const double walkBob = bobW * std::cos(kTau * 2 * (ph - duty * 0.5));
  const double runBob = -bobR * std::cos(kTau * 2 * (ph - duty * 0.5));
  const double crouch = 0.01 * moving + 0.035 * run + std::max(0.0, std::abs(shift) - 0.3) * 0.01;
  const double latShift = 0.022 * (1 - run) * moving * std::cos(kTau * (ph - duty * 0.5)) + shift * 0.028;
  const double yaw = -(0.07 + 0.02 * std::min(v, 2.0)) * (1 - run * 0.4) * moving * std::cos(kTau * ph);
  const double roll = (0.06 * (1 - run) + 0.05 * run) * moving * std::cos(kTau * (ph - duty * 0.5)) + shift * 0.045;
  const double lean = 0.03 * moving + run * (0.1 + 0.012 * std::min(v, 7.0)) + 0;  // opts.carry : jamais (pose « walk »)
  const double hy = w_.hipsY - crouch + walkBob + runBob;
  hips_ = vset(latShift, hy, 0.0);

  // Pieds
  const double stepW = lerp(w_.hipHalf * 1.05, w_.hipHalf * 0.72, run) + idle * 0.018;
  const double lift = lerp(0.05 + 0.025 * std::min(v, 2.5), 0.11 + 0.025 * std::min(v, 7.0), run) * moving;
  for (int side = 0; side < 2; side++) {
    const double sg = sideSign(side);
    const double u = frac(ph + (side == 0 ? 0 : 0.5));
    double z, y = 0, pitch = 0, toe = 0;
    const double zOff = lerp(-0.07, -0.11, run) * moving;
    const double heelStrike = lerp(0.3, 0.06, run);
    const double toeOff = lerp(0.75, 0.9, run);
    if (u < duty) {
      const double s = u / duty;
      z = L * duty * (0.5 - s) + zOff;
      const double ho = lerp(0.58, 0.32, run);
      if (s < 0.14) pitch = heelStrike * (1 - sstep(0, 0.14, s));
      else if (s > ho) pitch = -toeOff * std::pow(sstep(ho, 1, s), 1.4);
      toe = pitch < 0 ? -pitch * 0.9 : 0;
    } else {
      const double s = (u - duty) / (1 - duty);
      const double e = s * s * (3 - 2 * s);
      z = lerp(-L * duty * 0.5 + zOff, L * duty * 0.5 + zOff, e);
      y = lift * std::sin(kPi * std::pow(s, lerp(0.85, 0.6, run)));
      if (run > 0) z -= run * 0.1 * std::sin(kPi * std::min(1.0, s * 1.6)) * std::min(1.0, v / 5);
      pitch = lerp(-toeOff * 0.85, heelStrike * 0.8, sstep(0.1, 0.85, s));
      toe = std::max(0.0, -pitch) * 0.4 * (1 - s);
    }
    const double zIdle = side == 0 ? 0.035 : -0.025;
    z = lerp(zIdle, z, moving);
    const double x = sg * stepW;
    const double yawF = sg * (0.1 + 0.04 * idle);
    const bool stance = u < duty && moving > 0.02;
    const Lk lk = lockFoot(side, stance, u, duty, x, z, yawF, dt, v, in.world);
    plantFoot(tg_.foot[side], tg_.footQ[side], info, w_, lk.x, lk.z, y * moving + lk.lift, pitch * moving, lk.yaw, strict_);
    tg_.toe[side] = toe * moving;
    tg_.stance[side] = stance;
    tg_.locked[side] = in.world.has && S.fl[side].on;
  }
  // Abaisser le bassin si une cheville est hors de portée.
  const Quat hipsQ = qEuler(lean * 0.4, yaw, roll);
  q[Hips] = hipsQ;
  for (int side = 0; side < 2; side++) {
    const Vec3 hj = vadd(applyQ(rig_.rest[kThigh[side]], hipsQ), hips_);
    const Vec3& fp = tg_.foot[side];
    const double dx = hj.x - fp.x, dz = hj.z - fp.z;
    const double reach = legLen * 0.992;
    const double h2 = reach * reach - dx * dx - dz * dz;
    const double maxY = fp.y + std::sqrt(std::max(h2, 0.01)) - (hj.y - hips_.y);
    if (hips_.y > maxY) hips_.y = strict_ ? maxY : lerp(hips_.y, maxY, 0.85);  // pieds stricts : cheville toujours à portée
  }
  // Tronc
  q[Spine] = qEuler(lean * 0.35 + breath * 0.008, -yaw * 0.55, -roll * 0.5);
  q[Chest] = qEuler(lean * 0.25 - breath * 0.012, -yaw * 0.6, -roll * 0.35);
  q[Neck] = qEuler(-lean * 0.3, S.look * 0.35 * idle + yaw * 0.25, roll * 0.2);
  q[Head] = qEuler(-lean * 0.25 + 0.02, S.look * 0.6 * idle + yaw * 0.3, roll * 0.25);
  Trunk T;
  forwardTrunk(rig_, q, hips_, T);
  for (int side = 0; side < 2; side++) {
    const double sg = sideSign(side);
    const Vec3 pole = vnormalize(vset(sg * 0.12, 0, 1));
    // solveLeg (anim.js:114-121)
    ik2(T.mpThigh[side], T.mqHips, rig_.rest[kShin[side]], rig_.rest[kFoot[side]], tg_.foot[side], pole, 1, 1, q[kThigh[side]], q[kShin[side]],
        &T.mqShin[side]);
    q[kFoot[side]] = qmul(qconj(T.mqShin[side]), tg_.footQ[side]);
    q[kToe[side]] = qAxis(kX, -tg_.toe[side]);
  }
  // Bras : balancier opposé aux jambes ; course : coudes à 90°, poings.
  const double swingA = (lerp(0.2 + 0.09 * std::min(v, 2.5), 0.5 + 0.03 * std::min(v, 7.0), run)) * moving;
  for (int side = 0; side < 2; side++) {
    const double sg = sideSign(side);
    const double c = std::cos(kTau * (ph + (side == 0 ? 0 : 0.5)));
    const double sw = -swingA * c + 0.04 * moving;
    const double elbow = lerp(0.22 + std::max(0.0, sw) * 0.5, 1.45 + std::max(0.0, sw) * 0.25, run) + idle * 0.08;
    const double abd = 0.07 + run * 0.05 + idle * (side == 0 ? shift : -shift) * 0.02 + breath * 0.004;
    // armFK (anim.js:130-134)
    const double swing = sw + idle * 0.02, twist = run * 0.25;
    q[kArm[side]] = qEuler(-swing, twist * sg, abd * sg);
    q[kFore[side]] = qAxis(kX, -elbow);
    q[kHand[side]] = qEuler(0.05, 0, -sg * 0.08);
    q[kFing[side]] = qAxis(kZv, -sg * (0.15 + run * 0.9));
    q[kClav[side]] = qEuler(0, -sg * sw * 0.08, breath * 0.012 * sg);
  }
  tg_.hips = hips_;
  run_ = run;
  moving_ = moving;
}

// anim.js:925-975, pose « walk ».
void HumanLocomotion::step(const WalkInputs& in) {
  const double dt = in.dt;
  if (!started_) {
    started_ = true;
    blendT_ = 0;
  }
  blendT_ += dt;
  for (int n = Hips; n < BoneCount; n++) q_[n] = Quat{};
  locomotion(in, dt);
  const double rate = blendT_ < 0.45 ? 9 : 40;
  const double k = init_ ? 1 - std::exp(-rate * dt) : 1;
  init_ = true;
  // Pieds stricts : arrêt brusque (heurt d'un mur : vitesse qui change de plus de 25 m/s², au-delà des 14 et 18 m/s² du
  // web) : la foulée et le temps d'appui changent d'un coup ; lissage du web pendant 0,25 s (saut d'os relevé en paquet :
  // talon de 31 cm d'une image à l'autre).
  if (dt > 0 && hasPrevSpeed_ && std::abs(in.speed - prevSpeed_) / dt > 25) shock_ = 0.25;
  else shock_ = std::max(0.0, shock_ - dt);
  prevSpeed_ = in.speed;
  hasPrevSpeed_ = true;
  const bool exact = strict_ && blendT_ >= 0.45 && shock_ <= 0;
  for (int n = Hips; n < BoneCount; n++) {
    const bool legChain = n == Hips || n == LThigh || n == LShin || n == LFoot || n == LToe || n == RThigh || n == RShin ||
                          n == RFoot || n == RToe;
    if (k >= 1 || (exact && legChain)) boneQ_[n] = q_[n];
    else boneQ_[n] = qSlerp(boneQ_[n], q_[n], k);
  }
  if (k >= 1 || exact) hipsPos_ = hips_;
  else hipsPos_ = vlerp(hipsPos_, hips_, k);
}

RidePoseS HumanLocomotion::pose() const {
  RidePoseS out;
  const double s = rig_.scale;
  std::array<Vec3, BoneCount> pos{};
  for (int b = 0; b < BoneCount; b++) {
    const int p = boneParent(b);
    out.world[b] = p < 0 ? boneQ_[b] : qmul(out.world[p], boneQ_[b]);
    const Vec3& local = b == Hips ? hipsPos_ : rig_.rest[b];
    pos[b] = p < 0 ? local : vadd(pos[p], applyQ(local, out.world[p]));
  }
  for (int b = 0; b < BoneCount; b++) out.joints[b] = vmul(pos[b], s);
  const RigInfo& info = rig_.info;
  for (int side = 0; side < 2; side++) {
    const int f = kFoot[side], h = kHand[side];
    out.sole[side] = vmul(vadd(pos[f], applyQ(vset(0, -info.ankleY + 0.012, info.toe.z - 0.005), out.world[f])), s);
    const Vec3& fi = side == 1 && rig_.hasFistR ? rig_.fistR : rig_.fist;
    out.fist[side] = vmul(vadd(pos[h], applyQ(fi, out.world[h])), s);
  }
  return out;
}

}  // namespace strides::rider

#if defined(__clang__)
#pragma float_control(pop)
#endif
