// Semaine 3, lot T2 (essai hybride text-first) : textes fixes de l'écran titre passés par la chaîne
// Content/Data/title_screen.json → StridesCore/TitleScreen (validateur) → commandlet StridesTitleData → DataTable
// /Game/Generated/DT_TitleScreen → StridesTitleData::Load → UStridesTitleScreen.
//  - Strides.Donnees.TitreEcran.AJour : la source est valide et la DataTable générée porte exactement ses valeurs (une
//    source modifiée sans régénération casse ce test).
//  - Strides.Donnees.TitreEcran.Identite : l'écran construit dans le moteur affiche les MÊMES textes, polices, couleurs,
//    marges et retours à la ligne que les valeurs écrites en dur avant le lot (référence du commit b7b901f3).
//  - Strides.Donnees.TitreEcran.Invalide : le contrôle au chargement refuse une DataTable invalide avec des erreurs lisibles.
#include "Misc/AutomationTest.h"
#include "Blueprint/WidgetTree.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/DataTable.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "StridesTitleData.h"
#include "StridesTitleScreen.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace StridesTitleDataTest
{
struct FRef { const TCHAR* Id; const TCHAR* Text; const TCHAR* Face; float Px; const TCHAR* Hex; float PadTop, Wrap; };
// Valeurs écrites en dur dans StridesTitleScreen.cpp avant le lot T2 (b7b901f3).
const FRef Refs[] = {
	{TEXT("title"), TEXT("EQUESTRIAN TOUR"), TEXT("Bold"), 72, TEXT("0a0a09"), 0, 0},
	{TEXT("subtitle"), TEXT("LE MONDE ÉQUESTRE EN MONDE OUVERT"), TEXT("Regular"), 12, TEXT("605d56"), 12, 0},
	{TEXT("app_kicker"), TEXT("APPLICATION INTÉGRÉE · STRIDES"), TEXT("Bold"), 10, TEXT("605d56"), 16, 0},
	{TEXT("app_text"), TEXT("Avec l’application Strides intégrée au téléphone du personnage — missions et paiements fictifs dans le jeu."), TEXT("Regular"), 11.5f, TEXT("46443e"), 5, 300},
	{TEXT("foot"), TEXT("Clavier : ZQSD/WASD = galop (Ctrl trot, Alt pas) · Espace = saut · Maj = boost (grand galop) · E = action · P = téléphone"), TEXT("Regular"), 11.5f, TEXT("605d56"), -1, 560},
	{TEXT("setup_kicker"), TEXT("TON PROFIL STRIDES · VERSION JEU"), TEXT("Bold"), 10, TEXT("605d56"), 0, 0},
	{TEXT("setup_title"), TEXT("Qui monte en selle ?"), TEXT("Bold"), 28, TEXT("0a0a09"), 4, 0},
	{TEXT("setup_name"), TEXT("Prénom"), TEXT("Regular"), 13, TEXT("46443e"), 16, 0},
	{TEXT("setup_avatar"), TEXT("Personnage"), TEXT("Regular"), 13, TEXT("46443e"), 14, 0},
};
}  // namespace StridesTitleDataTest

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStridesTitreEcranAJourTest, "Strides.Donnees.TitreEcran.AJour", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FStridesTitreEcranAJourTest::RunTest(const FString&)
{
	TArray<uint8> Bytes;
	const FString Path = FPaths::ProjectContentDir() / TEXT("Data/title_screen.json");
	if (!TestTrue(TEXT("source title_screen.json lue"), FFileHelper::LoadFileToArray(Bytes, *Path))) return false;
	strides::TitleScreenData Src;
	std::vector<std::string> Errors;
	const bool bOk = strides::loadTitleScreen(std::string(reinterpret_cast<const char*>(Bytes.GetData()), Bytes.Num()), Src, Errors);
	for (const std::string& E : Errors) AddError(UTF8_TO_TCHAR(E.c_str()));
	if (!TestTrue(TEXT("source valide"), bOk)) return false;
	const UDataTable* Table = LoadObject<UDataTable>(nullptr, StridesTitleData::TablePath);
	if (!TestNotNull(TEXT("DataTable générée présente"), Table)) return false;
	const TArray<FString> TableErrors = StridesTitleData::Validate(Table);
	for (const FString& E : TableErrors) AddError(E);
	TestTrue(TEXT("DataTable valide (validateur du cœur)"), TableErrors.IsEmpty());
	TestEqual(TEXT("autant de lignes que la source"), Table->GetRowMap().Num(), (int32)Src.texts.size());
	// Ordre et valeurs : la table est la source, ligne pour ligne (sinon : régénérer, scripts/unreal/donnees/generer-titre.sh).
	int32 I = 0;
	for (const auto& [Name, Ptr] : Table->GetRowMap())
	{
		if (!Ptr || I >= (int32)Src.texts.size()) break;
		const strides::TitleText Got = StridesTitleData::ToCore(Name, *reinterpret_cast<const FStridesTitleTextRow*>(Ptr));
		const strides::TitleText& Want = Src.texts[I++];
		const bool bSame = Got.id == Want.id && Got.text == Want.text && Got.face == Want.face && Got.color == Want.color &&
			(float)Want.size == (float)Got.size && (float)Want.padTop == (float)Got.padTop && (float)Want.wrap == (float)Got.wrap;
		TestTrue(FString::Printf(TEXT("ligne %d « %s » = source « %s » (sinon régénérer la DataTable)"), I, *Name.ToString(), UTF8_TO_TCHAR(Want.id.c_str())), bSame);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStridesTitreEcranIdentiteTest, "Strides.Donnees.TitreEcran.Identite", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FStridesTitreEcranIdentiteTest::RunTest(const FString&)
{
	using namespace StridesTitleDataTest;
	UGameInstance* GI = NewObject<UGameInstance>(GEngine);
	GI->AddToRoot();
	GI->InitializeStandalone(TEXT("StridesTitreT2"));
	UWorld* World = GI->GetWorld();
	UStridesTitleScreen* W = World ? CreateWidget<UStridesTitleScreen>(World, UStridesTitleScreen::StaticClass()) : nullptr;
	if (TestNotNull(TEXT("écran titre construit"), W))
	{
		W->Open(false, FString());
		for (const FRef& R : Refs)
		{
			const FString Id = R.Id;
			UTextBlock* T = Cast<UTextBlock>(W->WidgetTree->FindWidget(Id == TEXT("foot") ? FName(TEXT("TitleFoot")) : FName(TEXT("Txt_") + Id)));
			if (!TestNotNull(FString::Printf(TEXT("texte %s présent"), *Id), T)) continue;
			TestEqual(FString::Printf(TEXT("%s : texte"), *Id), T->GetText().ToString(), FString(R.Text));
			TestEqual(FString::Printf(TEXT("%s : graisse"), *Id), T->GetFont().TypefaceFontName, FName(R.Face));
			TestEqual(FString::Printf(TEXT("%s : taille (pt)"), *Id), T->GetFont().Size, R.Px * 0.75f);
			const FLinearColor Want = FLinearColor::FromSRGBColor(FColor::FromHex(R.Hex));
			TestTrue(FString::Printf(TEXT("%s : couleur %s"), *Id, R.Hex), T->GetColorAndOpacity().GetSpecifiedColor() == Want);  // égalité exacte (Equals(…, 0) compare en « < 0 » : toujours faux)
			TestEqual(FString::Printf(TEXT("%s : retour à la ligne"), *Id), T->GetAutoWrapText(), R.Wrap > 0);
			if (R.Wrap > 0) TestEqual(FString::Printf(TEXT("%s : largeur de retour"), *Id), T->GetWrapTextAt(), R.Wrap);
			if (R.PadTop >= 0)
			{
				const UVerticalBoxSlot* S = Cast<UVerticalBoxSlot>(T->Slot);
				TestTrue(FString::Printf(TEXT("%s : marge haute %g"), *Id, R.PadTop), S && S->GetPadding() == FMargin(0, R.PadTop, 0, 0));
			}
		}
		// Le reste de l'écran (menu, page) ne dépend pas des données.
		TestEqual(TEXT("menu sans sauvegarde : Jouer"), FString::Join(W->Describe(), TEXT(" ; ")), FString(TEXT("page=title ; *play=Jouer")));
	}
	GI->Shutdown();
	GI->RemoveFromRoot();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStridesTitreEcranInvalideTest, "Strides.Donnees.TitreEcran.Invalide", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FStridesTitreEcranInvalideTest::RunTest(const FString&)
{
	auto Has = [](const TArray<FString>& Errors, const TCHAR* Part) { return Errors.ContainsByPredicate([Part](const FString& E) { return E.Contains(Part); }); };
	TestTrue(TEXT("table absente : erreur lisible"), Has(StridesTitleData::Validate(nullptr), TEXT("introuvable")));
	const UDataTable* Good = LoadObject<UDataTable>(nullptr, StridesTitleData::TablePath);
	if (!TestNotNull(TEXT("DataTable générée présente"), Good)) return false;
	UDataTable* Bad = NewObject<UDataTable>(GetTransientPackage());
	Bad->RowStruct = FStridesTitleTextRow::StaticStruct();
	for (const auto& [Name, Ptr] : Good->GetRowMap())
	{
		FStridesTitleTextRow R = *reinterpret_cast<const FStridesTitleTextRow*>(Ptr);
		if (Name == TEXT("subtitle")) R.Size = 0;
		if (Name == TEXT("app_text")) R.Color = TEXT("#ff0000");
		if (Name == TEXT("setup_avatar")) continue;
		Bad->AddRow(Name, R);
	}
	const TArray<FString> E = StridesTitleData::Validate(Bad);
	for (const FString& M : E) AddInfo(M);
	TestTrue(TEXT("taille nulle refusée"), Has(E, TEXT("texte « subtitle » : « size » vaut 0 px")));
	TestTrue(TEXT("couleur inconnue refusée"), Has(E, TEXT("texte « app_text » : « color » vaut « #ff0000 »")));
	TestTrue(TEXT("texte manquant signalé"), Has(E, TEXT("texte « setup_avatar » : manquant")));
	TestEqual(TEXT("trois erreurs exactement"), E.Num(), 3);
	// Paquet cuit : la casse des noms de ligne n'est pas garantie (« Title » pour « title ») : table toujours valide.
	TestEqual(TEXT("casse du nom de ligne rétablie"), StridesTitleData::CanonicalId(FName(TEXT("Title"))), FString(TEXT("title")));
	UDataTable* Case = NewObject<UDataTable>(GetTransientPackage());
	Case->RowStruct = FStridesTitleTextRow::StaticStruct();
	for (const auto& [Name, Ptr] : Good->GetRowMap())
		Case->AddRow(FName(Name.ToString().ToUpper()), *reinterpret_cast<const FStridesTitleTextRow*>(Ptr));
	const TArray<FString> CaseErrors = StridesTitleData::Validate(Case);
	for (const FString& M : CaseErrors) AddError(M);
	TestTrue(TEXT("noms de ligne en capitales : table valide"), CaseErrors.IsEmpty());
	return true;
}

#endif  // WITH_DEV_AUTOMATION_TESTS
