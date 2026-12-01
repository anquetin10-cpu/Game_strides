#include "StridesMonteOptions.h"

#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace StridesMonteOptions
{
#if UE_BUILD_SHIPPING
// Shipping (lot J1-F) : options -Strides* de comparaison ignorées, réglages par défaut seulement.
FMonte Resolve(const TCHAR*, TArray<FString>*)
{
	FMonte M;
	M.bRiderRules = M.bWebLead = M.bTackMesh = bWebByDefault;
	return M;
}
bool ResolveWebHorseScale(const TCHAR*, TArray<FString>*) { return bWebHorseScaleByDefault; }
bool ResolveWebHorseView(const TCHAR*, TArray<FString>*) { return bWebHorseViewByDefault; }
#else
FMonte Resolve(const TCHAR* CommandLine, TArray<FString>* Unknown)
{
	const TCHAR* Cmd = CommandLine ? CommandLine : TEXT("");
	// Option à deux valeurs : 1 (Oui), 0 (Non), -1 (absente ou inconnue).
	const auto Read = [&](const TCHAR* Key, const TCHAR* Yes, const TCHAR* No) -> int32 {
		FString V;
		if (!FParse::Value(Cmd, Key, V)) return -1;
		if (V == Yes) return 1;
		if (V == No) return 0;
		if (Unknown) Unknown->Add(FString::Printf(TEXT("-%s%s"), Key, *V));
		return -1;
	};
	const int32 Group = Read(TEXT("StridesMonte="), TEXT("web"), TEXT("ancien"));
	const bool bGroup = Group < 0 ? bWebByDefault : Group == 1;
	FMonte M;
	const int32 Rider = Read(TEXT("StridesRider="), TEXT("regles"), TEXT("ancien"));
	M.bRiderRules = Rider < 0 ? bGroup : Rider == 1;
	const int32 Lead = Read(TEXT("StridesHorseLead="), TEXT("web"), TEXT("droite"));
	M.bWebLead = Lead < 0 ? bGroup : Lead == 1;
	const int32 Tack = Read(TEXT("StridesTack="), TEXT("web"), TEXT("aucune"));
	M.bTackMesh = Tack < 0 ? (bGroup || M.bRiderRules) : Tack == 1;
	return M;
}

#endif  // UE_BUILD_SHIPPING

#if !UE_BUILD_SHIPPING
bool ResolveWebHorseScale(const TCHAR* CommandLine, TArray<FString>* Unknown)
{
	const TCHAR* Cmd = CommandLine ? CommandLine : TEXT("");
	FString V;
	if (FParse::Value(Cmd, TEXT("StridesHorseScale="), V))
	{
		if (V == TEXT("web")) return true;
		if (V == TEXT("jeu")) return false;
		if (Unknown) Unknown->Add(FString::Printf(TEXT("-StridesHorseScale=%s"), *V));
	}
	FString G;
	if (FParse::Value(Cmd, TEXT("StridesMonte="), G) && G == TEXT("ancien")) return false;
	return bWebHorseScaleByDefault;
}

#endif

bool WebHorseScaleFromCommandLine()
{
	TArray<FString> Unknown;
	const bool B = ResolveWebHorseScale(FCommandLine::Get(), &Unknown);
	for (const FString& U : Unknown) UE_LOG(LogTemp, Warning, TEXT("Strides taille du cheval : option %s inconnue, ignorée"), *U);
	return B;
}

#if !UE_BUILD_SHIPPING
bool ResolveWebHorseView(const TCHAR* CommandLine, TArray<FString>* Unknown)
{
	const TCHAR* Cmd = CommandLine ? CommandLine : TEXT("");
	FString V;
	if (FParse::Value(Cmd, TEXT("StridesHorseView="), V))
	{
		if (V == TEXT("web")) return true;
		if (V == TEXT("jeu")) return false;
		if (Unknown) Unknown->Add(FString::Printf(TEXT("-StridesHorseView=%s"), *V));
	}
	FString G;
	if (FParse::Value(Cmd, TEXT("StridesMonte="), G) && G == TEXT("ancien")) return false;
	return bWebHorseViewByDefault;
}

#endif

bool WebHorseViewFromCommandLine()
{
	TArray<FString> Unknown;
	const bool B = ResolveWebHorseView(FCommandLine::Get(), &Unknown);
	for (const FString& U : Unknown) UE_LOG(LogTemp, Warning, TEXT("Strides vue du cheval : option %s inconnue, ignorée"), *U);
	return B;
}

#if UE_BUILD_SHIPPING
bool ResolveStrictFeet(const TCHAR*, TArray<FString>*) { return bStrictFeetByDefault; }
bool ResolveLivelyPelvis(const TCHAR*, TArray<FString>*) { return bLivelyPelvisByDefault; }
#else
namespace
{
bool ReadTwo(const TCHAR* CommandLine, const TCHAR* Key, const TCHAR* Yes, const TCHAR* No, bool bDefault, TArray<FString>* Unknown)
{
	const TCHAR* Cmd = CommandLine ? CommandLine : TEXT("");
	FString V;
	if (FParse::Value(Cmd, Key, V))
	{
		if (V == Yes) return true;
		if (V == No) return false;
		if (Unknown) Unknown->Add(FString::Printf(TEXT("-%s%s"), Key, *V));
	}
	return bDefault;
}
}  // namespace
bool ResolveStrictFeet(const TCHAR* CommandLine, TArray<FString>* Unknown)
{
	return ReadTwo(CommandLine, TEXT("StridesPieds="), TEXT("stricts"), TEXT("web"), bStrictFeetByDefault, Unknown);
}
bool ResolveLivelyPelvis(const TCHAR* CommandLine, TArray<FString>* Unknown)
{
	return ReadTwo(CommandLine, TEXT("StridesBassin="), TEXT("vivant"), TEXT("web"), bLivelyPelvisByDefault, Unknown);
}
#endif

bool StrictFeetFromCommandLine()
{
	TArray<FString> Unknown;
	const bool B = ResolveStrictFeet(FCommandLine::Get(), &Unknown);
	for (const FString& U : Unknown) UE_LOG(LogTemp, Warning, TEXT("Strides pieds : option %s inconnue, ignorée"), *U);
	return B;
}

bool LivelyPelvisFromCommandLine()
{
	TArray<FString> Unknown;
	const bool B = ResolveLivelyPelvis(FCommandLine::Get(), &Unknown);
	for (const FString& U : Unknown) UE_LOG(LogTemp, Warning, TEXT("Strides bassin : option %s inconnue, ignorée"), *U);
	return B;
}

FMonte FromCommandLine()
{
	TArray<FString> Unknown;
	const FMonte M = Resolve(FCommandLine::Get(), &Unknown);
	for (const FString& U : Unknown) UE_LOG(LogTemp, Warning, TEXT("Strides monte : option %s inconnue, ignorée"), *U);
	return M;
}

FString Describe(const FMonte& M)
{
	if (M.bRiderRules && M.bWebLead && M.bTackMesh) return TEXT("web");
	if (!M.bRiderRules && !M.bWebLead && !M.bTackMesh) return TEXT("ancien");
	return FString::Printf(TEXT("cavalière %s, main %s, sellerie %s"), M.bRiderRules ? TEXT("règles") : TEXT("ancienne"),
		M.bWebLead ? TEXT("web") : TEXT("droite"), M.bTackMesh ? TEXT("web") : TEXT("aucune"));
}
}  // namespace StridesMonteOptions
