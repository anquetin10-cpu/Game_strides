// Semaine 3, lot T2 (essai hybride text-first) : validateur des textes fixes de l'écran titre (StridesCore/TitleScreen).
// 1) La source versionnée Content/Data/title_screen.json est valide et porte EXACTEMENT les valeurs qui étaient écrites en
//    dur dans StridesTitleScreen.cpp avant le lot (référence recopiée ci-dessous) : preuve d'identité côté données.
// 2) Chaque donnée invalide (mutation de la source) casse le test avec une erreur lisible qui nomme le texte et le champ.
// Usage : strides_titre_tests <Content/Data>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include "StridesCore/TitleScreen.h"

static int g_checks = 0, g_fail = 0;
#define CHECK(cond, ...) do { g_checks++; if (!(cond)) { g_fail++; if (g_fail < 40) { std::printf("ÉCHEC %s:%d : ", __FILE__, __LINE__); std::printf(__VA_ARGS__); std::printf("\n"); } } } while (0)

static std::string readAll(const std::string& p) { std::ifstream f(p, std::ios::binary); std::stringstream ss; ss << f.rdbuf(); return ss.str(); }

static std::string replaceOnce(std::string s, const std::string& from, const std::string& to) {
  const size_t i = s.find(from);
  if (i == std::string::npos) return std::string();
  return s.replace(i, from.size(), to);
}

static bool hasError(const std::vector<std::string>& errs, const std::string& part) {
  for (const std::string& e : errs)
    if (e.find(part) != std::string::npos) return true;
  return false;
}

int main(int argc, char** argv) {
  if (argc < 2) { std::printf("usage : %s <Content/Data>\n", argv[0]); return 2; }
  const std::string src = readAll(std::string(argv[1]) + "/title_screen.json");
  CHECK(!src.empty(), "title_screen.json introuvable");
  strides::TitleScreenData d;
  std::vector<std::string> errs;
  const bool ok = strides::loadTitleScreen(src, d, errs);
  CHECK(ok && errs.empty(), "source valide (%zu erreur(s), première : %s)", errs.size(), errs.empty() ? "-" : errs[0].c_str());
  for (const std::string& e : errs) std::printf("  %s\n", e.c_str());

  // Référence : valeurs écrites en dur dans StridesTitleScreen.cpp au commit b7b901f3 (avant le lot T2).
  struct Ref { const char* id; const char* text; const char* face; double size; const char* color; double padTop, wrap; };
  const Ref ref[] = {
      {"title", "EQUESTRIAN TOUR", "Bold", 72, "text", 0, 0},
      {"subtitle", "LE MONDE ÉQUESTRE EN MONDE OUVERT", "Regular", 12, "text-3", 12, 0},
      {"app_kicker", "APPLICATION INTÉGRÉE · STRIDES", "Bold", 10, "text-3", 16, 0},
      {"app_text", "Avec l’application Strides intégrée au téléphone du personnage — missions et paiements fictifs dans le jeu.", "Regular", 11.5, "text-2", 5, 300},
      {"foot", "Clavier : ZQSD/WASD = galop (Ctrl trot, Alt pas) · Espace = saut · Maj = boost (grand galop) · E = action · P = téléphone", "Regular", 11.5, "text-3", 0, 560},
      {"setup_kicker", "TON PROFIL STRIDES · VERSION JEU", "Bold", 10, "text-3", 0, 0},
      {"setup_title", "Qui monte en selle ?", "Bold", 28, "text", 4, 0},
      {"setup_name", "Prénom", "Regular", 13, "text-2", 16, 0},
      {"setup_avatar", "Personnage", "Regular", 13, "text-2", 14, 0},
  };
  CHECK(d.texts.size() == sizeof ref / sizeof ref[0], "%zu textes (attendu 9)", d.texts.size());
  for (const Ref& r : ref) {
    const strides::TitleText* t = d.find(r.id);
    CHECK(t != nullptr, "texte %s absent", r.id);
    if (!t) continue;
    CHECK(t->text == r.text, "%s : texte « %s »", r.id, t->text.c_str());
    CHECK(t->face == r.face && t->size == r.size && t->color == r.color && t->padTop == r.padTop && t->wrap == r.wrap,
          "%s : %s %g px %s marge %g retour %g", r.id, t->face.c_str(), t->size, t->color.c_str(), t->padTop, t->wrap);
  }
  CHECK(strides::titleTextIds().size() == 9, "9 identifiants attendus");

  // Données invalides : chaque mutation doit être refusée avec un message qui nomme le texte et le champ.
  struct Mut { const char* name; std::string text; const char* expect; };
  const Mut muts[] = {
      {"taille nulle", replaceOnce(src, "\"size\": 72", "\"size\": 0"), "texte « title » : « size » vaut 0 px, hors de [6, 120]"},
      {"graisse inconnue", replaceOnce(src, "\"face\": \"Bold\", \"size\": 10, \"color\": \"text-3\", \"padTop\": 16", "\"face\": \"Gras\", \"size\": 10, \"color\": \"text-3\", \"padTop\": 16"), "texte « app_kicker » : « face » vaut « Gras »"},
      {"couleur inconnue", replaceOnce(src, "\"color\": \"text-2\", \"padTop\": 5", "\"color\": \"#ff0000\", \"padTop\": 5"), "texte « app_text » : « color » vaut « #ff0000 »"},
      {"texte vide", replaceOnce(src, "\"Qui monte en selle ?\"", "\"\""), "texte « setup_title » : « text » est vide"},
      {"texte manquant", replaceOnce(src, "\"id\": \"setup_avatar\"", "\"id\": \"setup_avatars\""), "texte « setup_avatar » : manquant"},
      {"identifiant inconnu", replaceOnce(src, "\"id\": \"setup_avatar\"", "\"id\": \"setup_avatars\""), "texte « setup_avatars » : identifiant inconnu"},
      {"doublon", replaceOnce(src, "\"id\": \"setup_name\"", "\"id\": \"setup_title\""), "texte « setup_title » : identifiant en double"},
      {"champ mal orthographié", replaceOnce(src, "\"padTop\": 14", "\"padtop\": 14"), "champ inconnu « padtop »"},
      {"nombre en chaîne", replaceOnce(src, "\"wrap\": 560", "\"wrap\": \"560\""), "texte « foot » : « wrap » doit être un nombre"},
      {"retour trop étroit", replaceOnce(src, "\"wrap\": 300", "\"wrap\": 30"), "texte « app_text » : « wrap » vaut 30 px"},
      {"marge négative", replaceOnce(src, "\"padTop\": 12", "\"padTop\": -3"), "texte « subtitle » : « padTop » vaut -3 px"},
      {"schéma", replaceOnce(src, "strides.title_screen/1", "strides.title_screen/2"), "« schema » doit valoir « strides.title_screen/1 »"},
      {"JSON tronqué", src.substr(0, src.size() / 2), "JSON illisible"},
      {"liste absente", replaceOnce(src, "\"texts\": [", "\"textes\": ["), "« texts » doit être une liste"},
  };
  for (const Mut& m : muts) {
    CHECK(!m.text.empty(), "%s : mutation non appliquée (source changée ?)", m.name);
    if (m.text.empty()) continue;
    strides::TitleScreenData bad;
    std::vector<std::string> e;
    const bool accepted = strides::loadTitleScreen(m.text, bad, e);
    CHECK(!accepted, "%s : donnée invalide acceptée", m.name);
    CHECK(hasError(e, m.expect), "%s : erreur attendue « %s », reçue « %s »", m.name, m.expect, e.empty() ? "-" : e[0].c_str());
  }
  // Le validateur seul (chemin de la DataTable au chargement dans le jeu) refuse aussi un ensemble incomplet.
  std::vector<strides::TitleText> partial(d.texts.begin(), d.texts.begin() + 3);
  CHECK(strides::validateTitleTexts(partial).size() == 6, "6 textes manquants signalés (reçu %zu)", strides::validateTitleTexts(partial).size());

  std::printf("titre : %d vérifications, %d échec(s)\n", g_checks, g_fail);
  return g_fail == 0 ? 0 : 1;
}
