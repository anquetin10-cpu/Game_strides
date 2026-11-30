// Semaine 3, lot T2 : lecture et contrôle de la DataTable générée des textes de l'écran titre (voir StridesTitleData.h).
#include "StridesTitleData.h"

#include "UObject/UObjectGlobals.h"

namespace StridesTitleData
{
const TCHAR* const TablePath = TEXT("/Game/Generated/DT_TitleScreen.DT_TitleScreen");

namespace
{
std::string Std(const FString& S) { return std::string(TCHAR_TO_UTF8(*S)); }
FString Ue(const std::string& S) { return FString(UTF8_TO_TCHAR(S.c_str())); }
}  // namespace

FString CanonicalId(FName Id)
{
	// Un FName ne garde pas sa casse : dans un paquet cuit, les lignes « title », « subtitle », « foot » reviennent en
	// « Title », « Subtitle », « Foot » (casse du premier FName de même nom chargé, constaté au journal du paquet
	// Development du lot T2). La source JSON, elle, est contrôlée avec la casse exacte : ici, on rend l'identifiant attendu.
	const FString S = Id.ToString();
	for (const std::string& Want : strides::titleTextIds())
		if (S.Equals(Ue(Want), ESearchCase::IgnoreCase)) return Ue(Want);
	return S;
}

strides::TitleText ToCore(FName Id, const FStridesTitleTextRow& Row)
{
	strides::TitleText T;
	T.id = Std(CanonicalId(Id));
	T.text = Std(Row.Text);
	T.face = Std(Row.Face);
	T.color = Std(Row.Color);
	T.size = Row.Size;
	T.padTop = Row.PadTop;
	T.wrap = Row.Wrap;
	return T;
}

FStridesTitleTextRow FromCore(const strides::TitleText& T)
{
	FStridesTitleTextRow R;
	R.Text = Ue(T.text);
	R.Face = Ue(T.face);
	R.Color = Ue(T.color);
	R.Size = (float)T.size;
	R.PadTop = (float)T.padTop;
	R.Wrap = (float)T.wrap;
	return R;
}

TArray<FString> Validate(const UDataTable* Table)
{
	TArray<FString> Errors;
	if (!Table) { Errors.Add(FString::Printf(TEXT("DataTable %s introuvable (générer : zsh scripts/unreal/donnees/generer-titre.sh)"), TablePath)); return Errors; }
	if (Table->GetRowStruct() != FStridesTitleTextRow::StaticStruct())
	{
		Errors.Add(FString::Printf(TEXT("DataTable %s : type de ligne %s, attendu FStridesTitleTextRow"), *Table->GetPathName(), Table->GetRowStruct() ? *Table->GetRowStruct()->GetName() : TEXT("aucun")));
		return Errors;
	}
	std::vector<strides::TitleText> Core;
	for (const auto& [Name, Ptr] : Table->GetRowMap())
		if (Ptr) Core.push_back(ToCore(Name, *reinterpret_cast<const FStridesTitleTextRow*>(Ptr)));
	for (const std::string& E : strides::validateTitleTexts(Core)) Errors.Add(Ue(E));
	return Errors;
}

bool Load(TMap<FString, FStridesTitleTextRow>& Out, TArray<FString>& Errors)
{
	Out.Reset();
	const UDataTable* Table = LoadObject<UDataTable>(nullptr, TablePath, nullptr, LOAD_None);
	Errors = Validate(Table);
	if (Table && Table->GetRowStruct() == FStridesTitleTextRow::StaticStruct())
		for (const auto& [Name, Ptr] : Table->GetRowMap())
			if (Ptr) Out.Add(CanonicalId(Name), *reinterpret_cast<const FStridesTitleTextRow*>(Ptr));
	for (const FString& E : Errors) UE_LOG(LogTemp, Error, TEXT("Strides textes de l'écran titre : %s"), *E);
	return Errors.IsEmpty();
}
}  // namespace StridesTitleData
