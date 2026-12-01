// Semaine 3, lot T2 : validateur des textes fixes de l'écran titre (voir StridesCore/TitleScreen.h).
#include "StridesCore/TitleScreen.h"

#include <cstdio>
#include <exception>
#include <set>
#include "StridesCore/MiniJson.h"

namespace strides {

namespace {
const char* const kSchema = "strides.title_screen/1";
const char* const kFile = "title_screen.json";

std::string fmt(double v) {
  char b[32];
  std::snprintf(b, sizeof b, "%g", v);
  return b;
}

// Nombre de caractères (points de code UTF-8), pour une borne de longueur lisible par un humain.
size_t codePoints(const std::string& s) {
  size_t n = 0;
  for (unsigned char c : s) n += (c & 0xC0) != 0x80;
  return n;
}

std::string where(const std::string& id) { return std::string(kFile) + " : texte « " + id + " »"; }
}  // namespace

const TitleText* TitleScreenData::find(const std::string& id) const {
  for (const TitleText& t : texts)
    if (t.id == id) return &t;
  return nullptr;
}

const std::vector<std::string>& titleTextIds() {
  static const std::vector<std::string> ids = {"title", "subtitle", "app_kicker", "app_text", "foot",
                                               "setup_kicker", "setup_title", "setup_name", "setup_avatar"};
  return ids;
}

std::vector<std::string> validateTitleTexts(const std::vector<TitleText>& texts) {
  std::vector<std::string> err;
  const std::vector<std::string>& ids = titleTextIds();
  const std::set<std::string> known(ids.begin(), ids.end());
  std::set<std::string> seen;
  for (const TitleText& t : texts) {
    if (t.id.empty()) { err.push_back(std::string(kFile) + " : un texte n'a pas d'identifiant (« id »)"); continue; }
    if (!known.count(t.id)) err.push_back(where(t.id) + " : identifiant inconnu de l'écran titre");
    if (!seen.insert(t.id).second) err.push_back(where(t.id) + " : identifiant en double");
    if (t.text.empty()) err.push_back(where(t.id) + " : « text » est vide");
    else if (codePoints(t.text) > 200) err.push_back(where(t.id) + " : « text » dépasse 200 caractères (" + fmt((double)codePoints(t.text)) + ")");
    if (t.face != "Bold" && t.face != "Regular") err.push_back(where(t.id) + " : « face » vaut « " + t.face + " », attendu « Bold » ou « Regular »");
    if (!(t.size >= 6 && t.size <= 120)) err.push_back(where(t.id) + " : « size » vaut " + fmt(t.size) + " px, hors de [6, 120]");
    if (t.color != "text" && t.color != "text-2" && t.color != "text-3")
      err.push_back(where(t.id) + " : « color » vaut « " + t.color + " », attendu « text », « text-2 » ou « text-3 »");
    if (!(t.padTop >= 0 && t.padTop <= 64)) err.push_back(where(t.id) + " : « padTop » vaut " + fmt(t.padTop) + " px, hors de [0, 64]");
    if (!(t.wrap == 0 || (t.wrap >= 80 && t.wrap <= 1200))) err.push_back(where(t.id) + " : « wrap » vaut " + fmt(t.wrap) + " px, attendu 0 (sans retour) ou [80, 1200]");
  }
  for (const std::string& id : ids)
    if (!seen.count(id)) err.push_back(where(id) + " : manquant (l'écran titre en a besoin)");
  return err;
}

bool loadTitleScreen(const std::string& jsonText, TitleScreenData& out, std::vector<std::string>& errors) {
  errors.clear();
  out.texts.clear();
  J root;
  try {
    root = JParser(jsonText).parse();
  } catch (const std::exception&) {
    errors.push_back(std::string(kFile) + " : JSON illisible");
    return false;
  }
  if (root.t != J::Obj) { errors.push_back(std::string(kFile) + " : la racine doit être un objet"); return false; }
  if (root["schema"].t != J::Str || root["schema"].s != kSchema)
    errors.push_back(std::string(kFile) + " : « schema » doit valoir « " + kSchema + " »");
  const J& arr = root["texts"];
  if (arr.t != J::Arr) { errors.push_back(std::string(kFile) + " : « texts » doit être une liste"); return false; }
  static const std::set<std::string> fields = {"id", "text", "face", "size", "color", "padTop", "wrap"};
  size_t index = 0;
  for (const J& e : arr.a) {
    ++index;
    const std::string label = e.t == J::Obj && e["id"].t == J::Str ? where(e["id"].s) : std::string(kFile) + " : texte n° " + fmt((double)index);
    if (e.t != J::Obj) { errors.push_back(label + " : objet attendu"); continue; }
    for (const auto& [k, v] : e.o)
      if (!fields.count(k)) errors.push_back(label + " : champ inconnu « " + k + " »");
    TitleText t;
    auto str = [&](const char* k, std::string& dst) {
      const J& v = e[k];
      if (v.t == J::Str) dst = v.s;
      else errors.push_back(label + " : « " + k + " » doit être une chaîne");
    };
    auto num = [&](const char* k, double& dst) {
      const J& v = e[k];
      if (v.t == J::Num) dst = v.n;
      else errors.push_back(label + " : « " + k + " » doit être un nombre");
    };
    str("id", t.id);
    str("text", t.text);
    str("face", t.face);
    str("color", t.color);
    num("size", t.size);
    num("padTop", t.padTop);
    num("wrap", t.wrap);
    out.texts.push_back(t);
  }
  for (const std::string& m : validateTitleTexts(out.texts)) errors.push_back(m);
  return errors.empty();
}

}  // namespace strides
