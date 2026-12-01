// Semaine 3, lot T2 : générateur de la DataTable des textes de l'écran titre (voir StridesTitleDataCommandlet.h).
#include "StridesTitleDataCommandlet.h"

#include "Engine/DataTable.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "StridesCore/TitleScreen.h"
#include "StridesTitleData.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"

DEFINE_LOG_CATEGORY_STATIC(LogStridesTitleData, Display, All);

int32 UStridesTitleDataCommandlet::Main(const FString& Params)
{
	const double T0 = FPlatformTime::Seconds();
	FString Source = FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir() / TEXT("Data/title_screen.json"));
	FParse::Value(*Params, TEXT("source="), Source);
	FString Dump;
	FParse::Value(*Params, TEXT("dump="), Dump);
	TArray<uint8> Bytes;
	if (!FFileHelper::LoadFileToArray(Bytes, *Source))
	{
		UE_LOG(LogStridesTitleData, Error, TEXT("source introuvable : %s"), *Source);
		return 1;
	}
	strides::TitleScreenData Data;
	std::vector<std::string> Errors;
	if (!strides::loadTitleScreen(std::string(reinterpret_cast<const char*>(Bytes.GetData()), Bytes.Num()), Data, Errors))
	{
		for (const std::string& E : Errors) UE_LOG(LogStridesTitleData, Error, TEXT("%s"), UTF8_TO_TCHAR(E.c_str()));
		UE_LOG(LogStridesTitleData, Error, TEXT("%d erreur(s) dans %s : DataTable NON régénérée"), (int32)Errors.size(), *Source);
		return 1;
	}
	const FString PackageName = TEXT("/Game/Generated/DT_TitleScreen");
	const FString Filename = FPaths::ConvertRelativePathToFull(FPackageName::LongPackageNameToFilename(PackageName, FPackageName::GetAssetPackageExtension()));
	UPackage* Package = nullptr;
	UDataTable* Table = nullptr;
	if (IFileManager::Get().FileExists(*Filename))
	{
		Package = LoadPackage(nullptr, *PackageName, LOAD_None);
		Table = Package ? FindObject<UDataTable>(Package, TEXT("DT_TitleScreen")) : nullptr;
	}
	if (!Package) Package = CreatePackage(*PackageName);
	if (!Table) Table = NewObject<UDataTable>(Package, TEXT("DT_TitleScreen"), RF_Public | RF_Standalone);
	// Type de ligne d'abord : EmptyTable sur une table neuve sans RowStruct écrit une erreur au journal (code 1).
	Table->RowStruct = FStridesTitleTextRow::StaticStruct();
	Table->EmptyTable();
	for (const strides::TitleText& T : Data.texts) Table->AddRow(FName(UTF8_TO_TCHAR(T.id.c_str())), StridesTitleData::FromCore(T));
	// Contrôle de la table telle qu'elle sera lue par le jeu (même validateur que la source).
	const TArray<FString> TableErrors = StridesTitleData::Validate(Table);
	for (const FString& E : TableErrors) UE_LOG(LogStridesTitleData, Error, TEXT("%s"), *E);
	if (!TableErrors.IsEmpty()) return 1;
	Package->MarkPackageDirty();
	IFileManager::Get().MakeDirectory(*FPaths::GetPath(Filename), true);
	FSavePackageArgs Args;
	Args.TopLevelFlags = RF_Public | RF_Standalone;
	Args.SaveFlags = SAVE_NoError;
	if (!UPackage::SavePackage(Package, Table, *Filename, Args))
	{
		UE_LOG(LogStridesTitleData, Error, TEXT("écriture impossible : %s"), *Filename);
		return 1;
	}
	if (!Dump.IsEmpty() && !FFileHelper::SaveStringToFile(Table->GetTableAsJSON(), *Dump, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		UE_LOG(LogStridesTitleData, Error, TEXT("relevé impossible : %s"), *Dump);
		return 1;
	}
	UE_LOG(LogStridesTitleData, Display, TEXT("Strides DataTable générée : %d lignes, %lld octets, %s (%.2f s)"), Table->GetRowMap().Num(), IFileManager::Get().FileSize(*Filename), *Filename, FPlatformTime::Seconds() - T0);
	return 0;
}
