// Semaine 3, lot T2 (essai hybride text-first) : textes fixes de l'écran titre lus au runtime dans une DataTable
// GÉNÉRÉE (Content/Generated/DT_TitleScreen), jamais éditée à la main. Chaîne : source versionnée
// Content/Data/title_screen.json → validateur StridesCore/TitleScreen → commandlet StridesTitleData de l'éditeur
// (module StridesGrandTourEditor, absent des cibles de jeu) → DataTable → StridesTitleData::Load au chargement de
// l'écran → UStridesTitleScreen. Le même validateur contrôle la DataTable au chargement (erreurs au journal).
// Régénération : zsh scripts/unreal/donnees/generer-titre.sh.
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "StridesCore/TitleScreen.h"
#include "StridesTitleData.generated.h"

// Une ligne de la DataTable : nom de ligne = identifiant du texte (strides::titleTextIds).
USTRUCT()
struct FStridesTitleTextRow : public FTableRowBase
{
	GENERATED_BODY()
	UPROPERTY(VisibleAnywhere) FString Text;
	UPROPERTY(VisibleAnywhere) FString Face;    // « Bold » ou « Regular »
	UPROPERTY(VisibleAnywhere) float Size = 0;   // px CSS (police Slate = px × 0,75)
	UPROPERTY(VisibleAnywhere) FString Color;   // jeton du web : « text », « text-2 », « text-3 »
	UPROPERTY(VisibleAnywhere) float PadTop = 0; // px
	UPROPERTY(VisibleAnywhere) float Wrap = 0;   // px, 0 = sans retour
};

namespace StridesTitleData
{
// Objet de la DataTable générée.
STRIDESGRANDTOUR_API extern const TCHAR* const TablePath;
// Identifiant attendu d'une ligne, casse rétablie (un FName ne garde pas sa casse dans un paquet cuit).
STRIDESGRANDTOUR_API FString CanonicalId(FName Id);
STRIDESGRANDTOUR_API strides::TitleText ToCore(FName Id, const FStridesTitleTextRow& Row);
STRIDESGRANDTOUR_API FStridesTitleTextRow FromCore(const strides::TitleText& T);
// Contrôle d'une DataTable (type de ligne, puis validateur du cœur) : erreurs lisibles, vide si valide.
STRIDESGRANDTOUR_API TArray<FString> Validate(const UDataTable* Table);
// Lit la DataTable générée (chargement synchrone à la construction de l'écran) : textes par identifiant, erreurs.
// Faux en cas d'erreur : les lignes présentes restent servies et chaque erreur est écrite au journal (LogTemp, Error).
STRIDESGRANDTOUR_API bool Load(TMap<FString, FStridesTitleTextRow>& Out, TArray<FString>& Errors);
}  // namespace StridesTitleData
