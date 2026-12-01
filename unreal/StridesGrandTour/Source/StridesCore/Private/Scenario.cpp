// Lot M3 : scénario déterministe (voir StridesCore/Scenario.h).
#include "StridesCore/Scenario.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <sstream>

#include "StridesCore/MiniJson.h"

namespace strides {
namespace {

std::string esc(const std::string& s) {
  std::string o;
  o.reserve(s.size() + 2);
  for (char c : s) {
    switch (c) {
      case '"': o += "\\\""; break;
      case '\\': o += "\\\\"; break;
      case '\n': o += "\\n"; break;
      case '\t': o += "\\t"; break;
      default:
        if ((unsigned char)c < 0x20) {
          char b[8];
          std::snprintf(b, sizeof b, "\\u%04x", (unsigned)c);
          o += b;
        } else o += c;
    }
  }
  return o;
}

std::string num(double v) {
  // 17 chiffres significatifs : relu à l'identique (aller-retour exact d'un double).
  char b[40];
  std::snprintf(b, sizeof b, "%.17g", v);
  return b;
}

double numOr(const J& j, double d) { return j.t == J::Num ? j.n : d; }
std::string strOr(const J& j, const std::string& d) { return j.t == J::Str ? j.s : d; }
bool boolOr(const J& j, bool d) { return j.t == J::Bool ? j.b : d; }

}  // namespace

bool parseScenario(const std::string& text, ScenarioScript& out, std::string& err) {
  J root;
  try {
    root = JParser(text).parse();
  } catch (const std::exception& e) {
    err = std::string("JSON illisible : ") + e.what();
    return false;
  }
  if (root.t != J::Obj) { err = "objet JSON attendu"; return false; }
  ScenarioScript s;
  s.schema = strOr(root["schema"], "");
  if (s.schema != "strides.scenario/1") { err = "schéma inconnu : « " + s.schema + " » (attendu strides.scenario/1)"; return false; }
  s.id = strOr(root["id"], "");
  if (s.id.empty()) { err = "id manquant"; return false; }
  s.doc = strOr(root["doc"], "");
  s.seed = (unsigned)numOr(root["seed"], s.seed);
  s.dt = numOr(root["dt"], s.dt);
  if (!(s.dt > 0 && s.dt <= 0.1)) { err = "dt hors de ]0 ; 0,1] s"; return false; }
  s.maxFrames = (int)numOr(root["maxFrames"], s.maxFrames);
  if (s.maxFrames <= 0) { err = "maxFrames doit être positif"; return false; }
  s.stop = strOr(root["stop"], s.stop);
  if (s.stop != "result" && s.stop != "quit" && s.stop != "frames") { err = "stop inconnu : « " + s.stop + " »"; return false; }
  s.endWait = (int)numOr(root["endWait"], s.endWait);
  s.recordedBy = strOr(root["recordedBy"], "");
  const J& st = root["start"];
  if (st.t == J::Obj) {
    s.start.kind = strOr(st["kind"], s.start.kind);
    s.start.x = numOr(st["x"], s.start.x);
    s.start.z = numOr(st["z"], s.start.z);
    s.start.h = numOr(st["h"], s.start.h);
  }
  if (s.start.kind != "pole-post") { err = "départ inconnu : « " + s.start.kind + " »"; return false; }
  const J& tol = root["tolerance"];
  if (tol.t == J::Obj) {
    s.tol.pos = numOr(tol["pos"], s.tol.pos);
    s.tol.heading = numOr(tol["heading"], s.tol.heading);
    s.tol.speed = numOr(tol["speed"], s.tol.speed);
  }
  const J& in = root["inputs"];
  if (in.t != J::Arr && !in.isNull()) { err = "inputs : tableau attendu"; return false; }
  for (size_t k = 0; k < in.a.size(); k++) {
    const J& e = in.a[k];
    if (e.t != J::Arr || e.a.size() != 3 || e.a[0].t != J::Num || e.a[1].t != J::Str || e.a[2].t != J::Num) {
      err = "inputs[" + std::to_string(k) + "] : [image, code, 0|1] attendu";
      return false;
    }
    ScenarioInput i;
    i.frame = (int)e.a[0].n;
    i.code = e.a[1].s;
    i.down = e.a[2].n != 0;
    if (i.frame < 0 || (double)i.frame != e.a[0].n) { err = "inputs[" + std::to_string(k) + "] : image entière positive attendue"; return false; }
    if (i.code.empty()) { err = "inputs[" + std::to_string(k) + "] : code vide"; return false; }
    s.inputs.push_back(i);
  }
  std::stable_sort(s.inputs.begin(), s.inputs.end(), [](const ScenarioInput& a, const ScenarioInput& b) { return a.frame < b.frame; });
  out = std::move(s);
  return true;
}

std::string scenarioJson(const ScenarioScript& s) {
  std::ostringstream o;
  o << "{\"schema\": \"" << esc(s.schema) << "\",\n";
  o << " \"id\": \"" << esc(s.id) << "\",\n";
  o << " \"doc\": \"" << esc(s.doc) << "\",\n";
  o << " \"recordedBy\": \"" << esc(s.recordedBy) << "\",\n";
  o << " \"seed\": " << s.seed << ", \"dt\": " << num(s.dt) << ", \"maxFrames\": " << s.maxFrames << ", \"stop\": \"" << esc(s.stop)
    << "\", \"endWait\": " << s.endWait << ",\n";
  o << " \"start\": {\"kind\": \"" << esc(s.start.kind) << "\", \"x\": " << num(s.start.x) << ", \"z\": " << num(s.start.z)
    << ", \"h\": " << num(s.start.h) << "},\n";
  o << " \"tolerance\": {\"pos\": " << num(s.tol.pos) << ", \"heading\": " << num(s.tol.heading) << ", \"speed\": " << num(s.tol.speed)
    << "},\n";
  o << " \"inputs\": [";
  for (size_t k = 0; k < s.inputs.size(); k++) {
    const ScenarioInput& i = s.inputs[k];
    o << (k ? ",\n  " : "\n  ") << "[" << i.frame << ", \"" << esc(i.code) << "\", " << (i.down ? 1 : 0) << "]";
  }
  o << (s.inputs.empty() ? "]}\n" : "\n ]}\n");
  return o.str();
}

std::vector<ScenarioInput> ScenarioCursor::take(const ScenarioScript& s, int frame) {
  std::vector<ScenarioInput> r;
  while (i_ < s.inputs.size() && s.inputs[i_].frame <= frame) r.push_back(s.inputs[i_++]);
  return r;
}

void ScenarioRecorder::set(int frame, const std::string& code, bool down, std::vector<ScenarioInput>& out) {
  bool& d = down_[code];
  if (d == down) return;
  d = down;
  out.push_back(ScenarioInput{frame, code, down});
}

void ScenarioRecorder::releaseAll(int frame, std::vector<ScenarioInput>& out) {
  for (auto& [code, d] : down_)
    if (d) {
      d = false;
      out.push_back(ScenarioInput{frame, code, false});
    }
}

std::string scenarioFinalJson(const ScenarioFinal& f) {
  std::ostringstream o;
  o << "{\"frames\": " << f.frames << ", \"step\": \"" << esc(f.step) << "\", \"started\": " << (f.started ? "true" : "false")
    << ", \"finished\": " << (f.finished ? "true" : "false") << ", \"eliminated\": " << (f.eliminated ? "true" : "false")
    << ",\n \"faults\": " << f.faults << ", \"refusals\": " << f.refusals << ", \"timeFaults\": " << f.timeFaults << ", \"next\": " << f.next
    << ", \"attempt\": " << f.attempt << ", \"timeMs\": " << f.timeMs << ",\n \"result\": \"" << esc(f.result) << "\", \"reward\": \""
    << esc(f.reward) << "\", \"credits\": " << f.credits << ", \"reputation\": " << f.reputation << ", \"record\": "
    << (f.record ? "true" : "false") << ", \"stuckEpisodes\": " << f.stuckEpisodes << ",\n \"events\": \"" << esc(f.events)
    << "\",\n \"x\": " << num(f.x) << ", \"z\": " << num(f.z) << ", \"heading\": " << num(f.heading) << ", \"speed\": " << num(f.speed)
    << "}\n";
  return o.str();
}

bool parseScenarioFinal(const std::string& text, ScenarioFinal& out, std::string& err) {
  J r;
  try {
    r = JParser(text).parse();
  } catch (const std::exception& e) {
    err = std::string("JSON illisible : ") + e.what();
    return false;
  }
  if (r.t != J::Obj) { err = "objet attendu"; return false; }
  ScenarioFinal f;
  f.frames = (int)numOr(r["frames"], 0);
  f.step = strOr(r["step"], "");
  f.started = boolOr(r["started"], false);
  f.finished = boolOr(r["finished"], false);
  f.eliminated = boolOr(r["eliminated"], false);
  f.faults = (int)numOr(r["faults"], 0);
  f.refusals = (int)numOr(r["refusals"], 0);
  f.timeFaults = (int)numOr(r["timeFaults"], 0);
  f.next = (int)numOr(r["next"], 0);
  f.attempt = (int)numOr(r["attempt"], 0);
  f.timeMs = (long long)numOr(r["timeMs"], 0);
  f.result = strOr(r["result"], "");
  f.reward = strOr(r["reward"], "");
  f.credits = (int)numOr(r["credits"], 0);
  f.reputation = (int)numOr(r["reputation"], 0);
  f.record = boolOr(r["record"], false);
  f.stuckEpisodes = (int)numOr(r["stuckEpisodes"], 0);
  f.events = strOr(r["events"], "");
  f.x = numOr(r["x"], 0);
  f.z = numOr(r["z"], 0);
  f.heading = numOr(r["heading"], 0);
  f.speed = numOr(r["speed"], 0);
  out = f;
  return true;
}

std::vector<std::string> compareScenarioFinal(const ScenarioFinal& a, const ScenarioFinal& b, const ScenarioTolerance& tol) {
  std::vector<std::string> d;
  auto eqI = [&](const char* k, long long x, long long y) {
    if (x != y) d.push_back(std::string(k) + " : " + std::to_string(x) + " ≠ " + std::to_string(y));
  };
  auto eqS = [&](const char* k, const std::string& x, const std::string& y) {
    if (x != y) d.push_back(std::string(k) + " : « " + x + " » ≠ « " + y + " »");
  };
  auto near = [&](const char* k, double x, double y, double t) {
    if (!(std::abs(x - y) <= t)) d.push_back(std::string(k) + " : " + num(x) + " ≠ " + num(y) + " (tolérance " + num(t) + ")");
  };
  eqI("frames", a.frames, b.frames);
  eqS("step", a.step, b.step);
  eqI("started", a.started, b.started);
  eqI("finished", a.finished, b.finished);
  eqI("eliminated", a.eliminated, b.eliminated);
  eqI("faults", a.faults, b.faults);
  eqI("refusals", a.refusals, b.refusals);
  eqI("timeFaults", a.timeFaults, b.timeFaults);
  eqI("next", a.next, b.next);
  eqI("attempt", a.attempt, b.attempt);
  eqI("timeMs", a.timeMs, b.timeMs);
  eqS("result", a.result, b.result);
  eqS("reward", a.reward, b.reward);
  eqI("credits", a.credits, b.credits);
  eqI("reputation", a.reputation, b.reputation);
  eqI("record", a.record, b.record);
  eqI("stuckEpisodes", a.stuckEpisodes, b.stuckEpisodes);
  eqS("events", a.events, b.events);
  near("x", a.x, b.x, tol.pos);
  near("z", a.z, b.z, tol.pos);
  double dh = std::remainder(a.heading - b.heading, 2 * 3.141592653589793);
  near("heading", dh, 0, tol.heading);
  near("speed", a.speed, b.speed, tol.speed);
  return d;
}

ObstacleProbe probeObstacles(const std::vector<CsoObstacle>& obstacles, int count, const CsoHorseState& s, const CsoHorseParams& P, double maxDist) {
  ObstacleProbe best;
  const double fx = std::sin(s.heading), fz = std::cos(s.heading);
  const double px = s.x + fx * P.ref, pz = s.z + fz * P.ref;
  const int n = std::min<int>(count < 0 ? (int)obstacles.size() : count, (int)obstacles.size());
  for (int i = 0; i < n; i++) {
    const CsoObstacle& o = obstacles[i];
    if (o.off) continue;
    const double ls = (px - o.x) * o.n.x + (pz - o.z) * o.n.z;
    const double lu = (px - o.x) * o.t.x + (pz - o.z) * o.t.z;
    const double ds = ls < o.front ? o.front - ls : ls > o.back ? ls - o.back : 0;
    const double du = std::max(0.0, std::abs(lu) - o.w / 2);
    const double dist = std::hypot(ds, du);
    if (dist > maxDist || dist >= best.dist) continue;
    best.index = i;
    best.dist = dist;
    best.s = ls;
    best.u = lu;
    const double fn = fx * o.n.x + fz * o.n.z;
    best.nose = ls + fn * (P.nose - P.ref);
    best.inside = dist == 0;
    const bool inWidth = std::abs(lu) < o.w / 2;
    best.noseIn = inWidth && best.nose > o.front && best.nose < o.back;
  }
  return best;
}

bool StuckDetector::feed(int frame, double x, double z, const ObstacleProbe& p, double cadence) {
  hist_.push_back(Sample{frame, x, z, p.index, p.dist, cadence});
  if ((int)hist_.size() > window) hist_.erase(hist_.begin());
  if (open_) {
    StuckEpisode& e = eps_.back();
    if (p.index != e.obstacle || p.dist > nearDist || !(cadence > 0)) {
      e.endFrame = frame;
      open_ = false;
    }
    return false;
  }
  if ((int)hist_.size() < window) return false;
  const Sample& a = hist_.front();
  double moved = 0;
  for (const Sample& h : hist_) {
    if (h.ob != p.index || h.ob < 0 || h.dist > nearDist || !(h.cad > 0)) return false;
    moved = std::max(moved, std::hypot(h.x - a.x, h.z - a.z));
  }
  if (moved >= minMove) return false;
  eps_.push_back(StuckEpisode{p.index, a.frame, -1, cadence});
  open_ = true;
  return true;
}

}  // namespace strides
