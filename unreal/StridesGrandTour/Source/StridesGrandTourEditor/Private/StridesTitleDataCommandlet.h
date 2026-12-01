// Semaine 3, lot T2 (essai hybride text-first) : générateur de la DataTable des textes fixes de l'écran titre.
// Source : Content/Data/title_screen.json (ou -source=<fichier>) ; validation : StridesCore/TitleScreen (erreurs lisibles,
// sortie 1 sans rien écrire) ; sortie : /Game/Generated/DT_TitleScreen (Content/Generated/DT_TitleScreen.uasset), lignes dans
// l'ordre de la source, paquet existant repris tel quel (même identité de paquet d'une génération à l'autre) ;
// -dump=<fichier> écrit aussi la table relue en JSON (comparaison des valeurs). Aucun graphe Blueprint.
// Usage : UnrealEditor <uproject> -run=StridesTitleData [-source=<json>] [-dump=<json>] -unattended -nullrhi
// (zsh scripts/unreal/donnees/generer-titre.sh).
#pragma once

#include "Commandlets/Commandlet.h"
#include "StridesTitleDataCommandlet.generated.h"

UCLASS()
class UStridesTitleDataCommandlet : public UCommandlet
{
	GENERATED_BODY()
public:
	virtual int32 Main(const FString& Params) override;
};
