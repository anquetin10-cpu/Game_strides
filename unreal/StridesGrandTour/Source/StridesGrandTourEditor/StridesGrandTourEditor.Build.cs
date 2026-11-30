// Semaine 3, lot T2 (essai hybride text-first) : module de l'ÉDITEUR seulement (type Editor dans le .uproject, nommé par
// la seule cible StridesGrandTourEditor) : générateurs de données (commandlet StridesTitleData). Absent des cibles de jeu
// (Development, Shipping, iOS) : aucun outil de génération dans un paquet.
using UnrealBuildTool;

public class StridesGrandTourEditor : ModuleRules
{
	public StridesGrandTourEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PrivateDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "StridesCore", "StridesGrandTour" });
	}
}
