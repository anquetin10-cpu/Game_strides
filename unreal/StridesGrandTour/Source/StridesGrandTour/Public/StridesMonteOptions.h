#pragma once

#include "CoreMinimal.h"

// Étape S2 de la voie A (décision de Julien du 24/11/2026) : la monte du web forme UN ensemble cohérent, lu à un seul
// endroit par le cheval et la cavalière (BeginPlay) et par les modes de capture.
//  - cavalière posée par les règles de monte du web (étape 6, UStridesRiderRig) ;
//  - main du web au galop et sauts en miroir (étape M2, mélangeur à couches, clips miroir ; seuil du grand saut de la vue
//    du web : jump_gallop au-delà de 8 m/s, au lieu de 7 m/s dans l'ancien comportement) ;
//  - sellerie complète du web affichée (étape S1, UStridesHorseTackMesh).
// Lecture de la ligne de commande (la plus précise l'emporte) :
//  - -StridesMonte=web | ancien : l'ensemble ; sans elle, StridesMonteOptions::bWebByDefault ;
//  - -StridesRider=regles | ancien : la cavalière seule ;
//  - -StridesHorseLead=web | droite : la main du cheval seule (« droite » : clips d'origine, toujours à main droite) ;
//  - -StridesTack=web | aucune : la sellerie seule ; sans elle, la sellerie suit l'ensemble ou la cavalière de la règle
//    (comportement de l'étape S1 : -StridesRider=regles l'affiche).
// Une valeur inconnue est ignorée (signalée par FromCommandLine).
namespace StridesMonteOptions
{
// Comportement du jeu sans aucune option. Vrai depuis l'étape S2 b (25/11/2026, contrôles de S2 a conformes) : monte du
// web par défaut ; -StridesMonte=ancien rend l'ancien comportement (cavalière aux clips cuits, clips d'origine à main
// droite, seuil du grand saut à 7 m/s, pas de sellerie affichée).
inline constexpr bool bWebByDefault = true;

struct FMonte
{
	bool bRiderRules = false;  // cavalière posée par les règles du web
	bool bWebLead = false;     // main du web et sauts en miroir
	bool bTackMesh = false;    // sellerie complète du web affichée
	bool operator==(const FMonte& O) const { return bRiderRules == O.bRiderRules && bWebLead == O.bWebLead && bTackMesh == O.bTackMesh; }
};

// Résolution sur une ligne de commande donnée (tests) ; Unknown reçoit les options aux valeurs non reconnues.
STRIDESGRANDTOUR_API FMonte Resolve(const TCHAR* CommandLine, TArray<FString>* Unknown = nullptr);
// Résolution sur la ligne de commande du processus (FCommandLine::Get()) ; valeurs inconnues signalées dans le journal.
STRIDESGRANDTOUR_API FMonte FromCommandLine();
// « web » si les trois sont actifs, « ancien » si aucun, sinon le détail (journaux, relevés des captures).
STRIDESGRANDTOUR_API FString Describe(const FMonte& M);

// Étape S3 (décision de Julien du 24/11/2026, choix C de decision-voie-a.md) : taille du cheval. Le web met le modèle à
// l'échelle (1,68 − 0,2) / hauteur de spine_04 au-dessus des articulations des sabots (src/entities/pjl/asset.js:144-154),
// soit 0,0103883 m par unité de la scène du GLB, exportée dans Content/Data/pjl_horse_tack.json (inner.scale,
// scripts/unreal/export-horse-tack.mjs) ; le jeu Unreal posait 0,01 (constante du constructeur d'AStridesHorse) : cheval
// 3,74 % plus petit. Décision séparée de l'ensemble de la monte (elle touche les captures du concours) :
//  - -StridesHorseScale=web | jeu : « web » = échelle du web lue dans les données, « jeu » = 0,01 ;
//  - sans elle : faux avec -StridesMonte=ancien, sinon bWebHorseScaleByDefault.
// Une valeur inconnue est ignorée (signalée par WebHorseScaleFromCommandLine).
// Vrai depuis l'étape S3 b (25/11/2026, contrôles de S3 a conformes) : cheval à la taille du web par défaut ;
// -StridesHorseScale=jeu ou -StridesMonte=ancien rend l'échelle 0,01.
inline constexpr bool bWebHorseScaleByDefault = true;
STRIDESGRANDTOUR_API bool ResolveWebHorseScale(const TCHAR* CommandLine, TArray<FString>* Unknown = nullptr);
STRIDESGRANDTOUR_API bool WebHorseScaleFromCommandLine();

// Étape S4 (décision de Julien du 24/11/2026) : vue du cheval du web (src/entities/pjl/view.js, pjlHorse.js, horse/anim.js :
// inclinaison en virage, corps et horloge du saut, cadence des clips, phase de foulée, membres repliés et bascule face aux
// barres ; AStridesHorse::EnableWebView). Elle demande la main du web (mélangeur à couches, clips miroir).
//  - -StridesHorseView=web | jeu ;
//  - sans elle : faux avec -StridesMonte=ancien, sinon bWebHorseViewByDefault.
// Une valeur inconnue est ignorée (signalée par WebHorseViewFromCommandLine).
// Vrai depuis l'étape S4 b (25/11/2026, contrôles de S4 a conformes) : vue du web par défaut ; -StridesHorseView=jeu ou
// -StridesMonte=ancien rend la vue du jeu (clip d'allure de la vitesse à vitesse 1, saut joué une fois, corps immobile).
inline constexpr bool bWebHorseViewByDefault = true;
STRIDESGRANDTOUR_API bool ResolveWebHorseView(const TCHAR* CommandLine, TArray<FString>* Unknown = nullptr);
STRIDESGRANDTOUR_API bool WebHorseViewFromCommandLine();

// Étape A (animations du personnage, demande de Julien du 28/11) : deux écarts volontaires au web, chacun derrière une
// option (unreal/docs/livraison/plan.md, choix A1 et A2) ; hors Shipping seulement, Shipping prend le défaut.
//  - -StridesPieds=stricts | web : à pied, pieds posés tenus au sol (bassin et jambes sans lissage après la transition,
//    bassin abaissé de tout ce qu'il faut, point d'appui le long du pied) ; « web » : marche du web exacte. Défaut :
//    bStrictFeetByDefault.
//  - -StridesBassin=vivant | web : en selle, bassin qui suit la selle (UStridesRiderRig::SetLivelyPelvis) ; « web » :
//    règles de monte du web exactes. Défaut : bLivelyPelvisByDefault.
// Une valeur inconnue est ignorée (signalée dans le journal).
inline constexpr bool bStrictFeetByDefault = true;
inline constexpr bool bLivelyPelvisByDefault = false;
STRIDESGRANDTOUR_API bool ResolveStrictFeet(const TCHAR* CommandLine, TArray<FString>* Unknown = nullptr);
STRIDESGRANDTOUR_API bool ResolveLivelyPelvis(const TCHAR* CommandLine, TArray<FString>* Unknown = nullptr);
STRIDESGRANDTOUR_API bool StrictFeetFromCommandLine();
STRIDESGRANDTOUR_API bool LivelyPelvisFromCommandLine();
}  // namespace StridesMonteOptions
