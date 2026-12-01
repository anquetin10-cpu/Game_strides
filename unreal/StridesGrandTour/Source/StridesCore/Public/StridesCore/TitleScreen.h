// Semaine 3, lot T2 (essai hybride text-first) : textes fixes de l'écran titre et de la création du personnage
// (StridesTitleScreen, jalon J4-A ; web : src/ui/screens.js showTitle et showSetup, styles.css .title-screen), sortis
// du code C++ vers une source texte versionnée (Content/Data/title_screen.json). Ce validateur, sans type Unreal, est le
// même pour les trois usages : génération de la DataTable (commandlet StridesTitleData de l'éditeur), test hors moteur
// (ctest « titre ») et contrôle au chargement dans le jeu (DataTable lue au démarrage de l'écran titre).
// Les erreurs sont des phrases en français qui nomment le texte et le champ fautifs.
#pragma once
#include <string>
#include <vector>
#include "StridesCore/Api.h"

namespace strides {

// Un texte fixe de l'écran : identifiant (nom de ligne de la DataTable), texte affiché, graisse (« Bold » ou
// « Regular »), taille en px CSS (police Slate = px × 0,75), jeton de couleur du web (« text », « text-2 »,
// « text-3 »), marge haute dans sa colonne (px) et largeur de retour à la ligne (px, 0 = sans retour).
struct TitleText {
  std::string id, text, face, color;
  double size = 0, padTop = 0, wrap = 0;
};

struct TitleScreenData {
  std::vector<TitleText> texts;
  STRIDESCORE_API const TitleText* find(const std::string& id) const;
};

// Identifiants attendus, dans l'ordre de l'écran (titre, puis pied de page, puis carte de création).
STRIDESCORE_API const std::vector<std::string>& titleTextIds();
// Contrôle des valeurs (ensemble complet, sans doublon ni inconnu, bornes) : liste vide si tout est valide.
STRIDESCORE_API std::vector<std::string> validateTitleTexts(const std::vector<TitleText>& texts);
// Lecture de la source JSON (schéma strides.title_screen/1) puis validateTitleTexts. Faux si au moins une erreur.
STRIDESCORE_API bool loadTitleScreen(const std::string& jsonText, TitleScreenData& out, std::vector<std::string>& errors);

}  // namespace strides
