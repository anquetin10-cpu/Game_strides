#include "StridesDisplayDiag.h"

#if STRIDES_DISPLAY_DIAG
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/PlatformTime.h"
#include "Mac/MacApplication.h"
#include "Mac/MacWindow.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "UnrealClient.h"
#include "Widgets/SWindow.h"
#import <AppKit/AppKit.h>
#import <QuartzCore/CAMetalLayer.h>
#include <atomic>
#include <objc/runtime.h>

namespace StridesDisplayDiag
{
namespace
{
	struct FDiag
	{
		bool bActive = false;
		FTSTicker::FDelegateHandle Ticker;
		double Start = 0, LastReport = 0, SimAt = -1;
		bool bSimDone = false;
		FString SimMode = TEXT("cg");
		uint32 SimFlags = kCGDisplaySetModeFlag | kCGDisplayDesktopShapeChangedFlag;
		FString LastGeom;
		// Remèdes d'essai (hors Shipping, -StridesEcranRemede=a+b+…), appliqués un par un tant que la présentation reste
		// bloquée (nextDrawable lent), à 30 s d'intervalle, pour identifier ce qui rend ses drawables à la couche.
		TArray<FString> Remedes;
		int32 NextRemede = 0;
		double SlowSince = -1, NextRemedeAt = -1;
		FString LastRemede;
	};
	FDiag& D() { static FDiag S; return S; }

	// Chronométrage de -[CAMetalLayer nextDrawable] : remplis sur le fil qui appelle (RHI), lus sur le fil du jeu.
	std::atomic<int64> NdCount{0}, NdNanos{0}, NdMaxNanos{0}, NdSlow{0};
	std::atomic<int32> NdW{0}, NdH{0};
	IMP OrigNextDrawable = nullptr;

	id TimedNextDrawable(id Self, SEL Cmd)
	{
		const double T0 = FPlatformTime::Seconds();
		id Drawable = reinterpret_cast<id (*)(id, SEL)>(OrigNextDrawable)(Self, Cmd);
		const int64 Ns = int64((FPlatformTime::Seconds() - T0) * 1e9);
		NdCount++;
		NdNanos += Ns;
		int64 Prev = NdMaxNanos.load();
		while (Ns > Prev && !NdMaxNanos.compare_exchange_weak(Prev, Ns)) {}
		const CGSize S = [(CAMetalLayer*)Self drawableSize];
		NdW = int32(S.width);
		NdH = int32(S.height);
		if (Ns > 100 * 1000 * 1000)
		{
			NdSlow++;
			UE_LOG(LogTemp, Display, TEXT("Strides mesure écran : nextDrawable lent %.0f ms, drawable %s, taille de la couche %.0f x %.0f"),
				Ns / 1e6, Drawable ? TEXT("obtenu") : TEXT("NUL"), S.width, S.height);
		}
		return Drawable;
	}

	void InstallTimer()
	{
		Method M = class_getInstanceMethod([CAMetalLayer class], @selector(nextDrawable));
		if (!M || OrigNextDrawable) return;
		OrigNextDrawable = method_setImplementation(M, reinterpret_cast<IMP>(&TimedNextDrawable));
	}

	void OnReconfig(CGDirectDisplayID Display, CGDisplayChangeSummaryFlags Flags, void*)
	{
		UE_LOG(LogTemp, Display, TEXT("Strides mesure écran : reconfiguration CoreGraphics écran %u drapeaux 0x%x (début %d, mode %d, forme du bureau %d, ajout %d, retrait %d)"),
			Display, (uint32)Flags, !!(Flags & kCGDisplayBeginConfigurationFlag), !!(Flags & kCGDisplaySetModeFlag),
			!!(Flags & kCGDisplayDesktopShapeChangedFlag), !!(Flags & kCGDisplayAddFlag), !!(Flags & kCGDisplayRemoveFlag));
	}

	CAMetalLayer* FindMetalLayer(CALayer* L, int Depth = 0)
	{
		if (!L || Depth > 4) return nil;
		if ([L isKindOfClass:[CAMetalLayer class]]) return (CAMetalLayer*)L;
		for (CALayer* S in L.sublayers) if (CAMetalLayer* R = FindMetalLayer(S, Depth + 1)) return R;
		return nil;
	}

	CAMetalLayer* FindMetalLayer(NSView* V, int Depth = 0)
	{
		if (!V || Depth > 4) return nil;
		if (CAMetalLayer* R = FindMetalLayer(V.layer)) return R;
		for (NSView* S in V.subviews) if (CAMetalLayer* R = FindMetalLayer(S, Depth + 1)) return R;
		return nil;
	}

	FCocoaWindow* GameCocoaWindow()
	{
		if (!GEngine || !GEngine->GameViewport) return nil;
		const TSharedPtr<SWindow> W = GEngine->GameViewport->GetWindow();
		if (!W.IsValid() || !W->GetNativeWindow().IsValid()) return nil;
		return StaticCastSharedPtr<FMacWindow>(W->GetNativeWindow())->GetWindowHandle();
	}

	// Lecture de la géométrie sur le fil principal (AppKit), journalisée quand elle change ou sur demande.
	void ReportGeometry(FCocoaWindow* Win, FIntPoint Vp, int32 Mode, bool bForce)
	{
		if (!Win) return;
		[Win retain];
		dispatch_async(dispatch_get_main_queue(), ^{
			const NSRect F = Win.frame;
			NSView* V = Win.contentView;
			const NSRect B = V ? V.bounds : NSZeroRect;
			NSScreen* Sc = Win.screen;
			const NSRect SF = Sc ? Sc.frame : NSZeroRect, SV = Sc ? Sc.visibleFrame : NSZeroRect;
			CAMetalLayer* L = FindMetalLayer(V);
			const CGSize DS = L ? L.drawableSize : CGSizeZero;
			const CGRect LB = L ? L.bounds : CGRectZero;
			const unsigned long Occ = (unsigned long)Win.occlusionState, AppOcc = (unsigned long)NSApp.occlusionState;
			const uint32 ScreenId = Sc ? [[Sc.deviceDescription objectForKey:@"NSScreenNumber"] unsignedIntValue] : 0;
			const int32 Reconf = MacApplication ? (MacApplication->IsDisplayReconfiguring() ? 1 : 0) : -1;
			const FString Etat = FString::Printf(TEXT(", occultation fenêtre 0x%lx application 0x%lx, écran n° %u (%d écran(s)), reconfiguration moteur %d, synchro %d, drawables max %lu"),
				Occ, AppOcc, ScreenId, (int32)NSScreen.screens.count, Reconf, L ? (int32)L.displaySyncEnabled : -1, L ? (unsigned long)L.maximumDrawableCount : 0ul);
			const FString G = FString::Printf(TEXT("fenêtre (%.0f, %.0f) %.0f x %.0f style 0x%llx, vue %.0f x %.0f, écran %.0f x %.0f zone utile (%.0f, %.0f) %.0f x %.0f, couche %s %.0f x %.0f drawable %.0f x %.0f échelle %.1f, viewport %d x %d, mode %d%s"),
				F.origin.x, F.origin.y, F.size.width, F.size.height, (unsigned long long)Win.styleMask, B.size.width, B.size.height,
				SF.size.width, SF.size.height, SV.origin.x, SV.origin.y, SV.size.width, SV.size.height, L ? TEXT("Metal") : TEXT("absente"),
				LB.size.width, LB.size.height, DS.width, DS.height, L ? L.contentsScale : 0.0, Vp.X, Vp.Y, Mode, *Etat);
			[Win release];
			FDiag& Dg = D();
			if (bForce || G != Dg.LastGeom)
			{
				Dg.LastGeom = G;
				UE_LOG(LogTemp, Display, TEXT("Strides mesure écran : %s"), *G);
			}
		});
	}

	void RunSimulation(FDiag& Dg)
	{
		FCocoaWindow* Win = GameCocoaWindow();
		UE_LOG(LogTemp, Display, TEXT("Strides mesure écran : SIMULATION %s (drapeaux 0x%x)"), *Dg.SimMode, Dg.SimFlags);
		const FString Mode = Dg.SimMode;
		const uint32 Flags = Dg.SimFlags;
		if (Win) [Win retain];
		dispatch_async(dispatch_get_main_queue(), ^{
			if (Mode == TEXT("cadre"))
			{
				if (Win && Win.screen) [Win setFrame:Win.screen.visibleFrame display:YES];
			}
			else
			{
				const CGDirectDisplayID Main = CGMainDisplayID();
				FMacApplication::OnDisplayReconfiguration(Main, kCGDisplayBeginConfigurationFlag, MacApplication);
				FMacApplication::OnDisplayReconfiguration(Main, (CGDisplayChangeSummaryFlags)Flags, MacApplication);
			}
			if (Win) [Win release];
		});
	}

	void ApplyRemedy(const FString& Name)
	{
		FCocoaWindow* Win = GameCocoaWindow();
		UE_LOG(LogTemp, Display, TEXT("Strides mesure écran : REMÈDE %s"), *Name);
		if (!Win) return;
		[Win retain];
		const FString N = Name;
		dispatch_async(dispatch_get_main_queue(), ^{
			CAMetalLayer* L = FindMetalLayer(Win.contentView);
			FString R = TEXT("appliqué");
			if (N == TEXT("sync") && L) { const BOOL B = L.displaySyncEnabled; L.displaySyncEnabled = !B; L.displaySyncEnabled = B; }
			else if (N == TEXT("drawables") && L) { const NSUInteger C = L.maximumDrawableCount; L.maximumDrawableCount = C == 3 ? 2 : 3; L.maximumDrawableCount = C; }
			else if (N == TEXT("avant")) { [Win orderFrontRegardless]; }
			else if (N == TEXT("rattache") && L)
			{
				CALayer* Sup = L.superlayer;
				if (Sup) { [L retain]; [L removeFromSuperlayer]; [Sup addSublayer:L]; [L release]; }
				else R = TEXT("non applicable (couche sans parent)");
			}
			else if (N == TEXT("fin") && MacApplication)
			{
				// Livre au moteur la fin de reconfiguration manquante, par son chemin public (même fonction que le rappel
				// CoreGraphics), sans début : relève l'état « reconfiguration d'écran en cours » avant et après.
				const bool bAvant = MacApplication->IsDisplayReconfiguring();
				FMacApplication::OnDisplayReconfiguration(CGMainDisplayID(), kCGDisplayDesktopShapeChangedFlag, MacApplication);
				R = FString::Printf(TEXT("appliqué (reconfiguration moteur %d -> %d)"), bAvant ? 1 : 0, MacApplication->IsDisplayReconfiguring() ? 1 : 0);
			}
			else R = TEXT("inconnu ou couche absente");
			UE_LOG(LogTemp, Display, TEXT("Strides mesure écran : remède %s : %s"), *N, *R);
			[Win release];
		});
	}

	bool Tick(float)
	{
		FDiag& Dg = D();
		const double Now = FPlatformTime::Seconds();
		FCocoaWindow* Win = GameCocoaWindow();
		FIntPoint Vp(0, 0);
		int32 Mode = -1;
		if (GEngine && GEngine->GameViewport)
		{
			if (GEngine->GameViewport->Viewport) Vp = GEngine->GameViewport->Viewport->GetSizeXY();
			const TSharedPtr<SWindow> W = GEngine->GameViewport->GetWindow();
			if (W.IsValid()) Mode = (int32)W->GetWindowMode();
		}
		const bool bReport = Now - Dg.LastReport >= 5.0;
		ReportGeometry(Win, Vp, Mode, bReport);
		if (bReport)
		{
			const int64 N = NdCount.exchange(0), Ns = NdNanos.exchange(0), Mx = NdMaxNanos.exchange(0), Sl = NdSlow.exchange(0);
			UE_LOG(LogTemp, Display, TEXT("Strides mesure écran : nextDrawable sur %.1f s : %lld appels, moyenne %.2f ms, max %.1f ms, %lld au-delà de 100 ms, drawable %d x %d"),
				Dg.LastReport > 0 ? Now - Dg.LastReport : Now - Dg.Start, N, N ? Ns / 1e6 / N : 0.0, Mx / 1e6, Sl, NdW.load(), NdH.load());
			Dg.LastReport = Now;
			// Présentation bloquée : au moins 3 appels au-delà de 100 ms sur 5 s (cas mesuré : 5 sur 9 ou 10).
			const bool bSlow = Sl >= 3;
			if (bSlow && Dg.SlowSince < 0) Dg.SlowSince = Now;
			if (!bSlow && Dg.SlowSince >= 0)
			{
				UE_LOG(LogTemp, Display, TEXT("Strides mesure écran : présentation rétablie (dernier remède : %s)"), Dg.LastRemede.IsEmpty() ? TEXT("aucun") : *Dg.LastRemede);
				Dg.SlowSince = -1;
				// Au blocage suivant, le remède qui a rétabli la présentation est rejoué en premier (reproductibilité).
				if (!Dg.LastRemede.IsEmpty()) { Dg.NextRemede = FMath::Max(0, Dg.Remedes.IndexOfByKey(Dg.LastRemede)); Dg.NextRemedeAt = -1; }
			}
			if (bSlow && Dg.NextRemede < Dg.Remedes.Num() && Now - Dg.SlowSince >= 20 && Now >= Dg.NextRemedeAt)
			{
				Dg.LastRemede = Dg.Remedes[Dg.NextRemede++];
				ApplyRemedy(Dg.LastRemede);
				Dg.NextRemedeAt = Now + 30;
			}
		}
		if (!Dg.bSimDone && Dg.SimAt >= 0 && Now - Dg.Start >= Dg.SimAt && Win)
		{
			Dg.bSimDone = true;
			RunSimulation(Dg);
		}
		return true;
	}
}

bool ShouldStart(const TCHAR* CommandLine)
{
	if (!CommandLine) return false;
	bool bOn = FParse::Param(CommandLine, TEXT("StridesDisplayDiag"));
	int32 V = 0;
	if (FParse::Value(CommandLine, TEXT("StridesDisplayDiag="), V)) bOn = V != 0;
	return bOn;
}

void Startup()
{
	if (GIsEditor || IsRunningCommandlet()) return;
	const TCHAR* Cmd = FCommandLine::Get();
	if (!ShouldStart(Cmd)) return;
	FDiag& Dg = D();
	Dg.Start = FPlatformTime::Seconds();
	float Sim = -1;
	if (FParse::Value(Cmd, TEXT("StridesSimEcran="), Sim)) Dg.SimAt = Sim;
	FParse::Value(Cmd, TEXT("StridesSimEcranMode="), Dg.SimMode);
	FString FlagsText;
	if (FParse::Value(Cmd, TEXT("StridesSimEcranFlags="), FlagsText)) Dg.SimFlags = (uint32)FCString::Strtoui64(*FlagsText, nullptr, 0);
	FString RemedeText;
	if (FParse::Value(Cmd, TEXT("StridesEcranRemede="), RemedeText)) RemedeText.ParseIntoArray(Dg.Remedes, TEXT("+"));
	InstallTimer();
	CGDisplayRegisterReconfigurationCallback(&OnReconfig, nullptr);
	Dg.Ticker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateStatic(&Tick), 0.5f);
	Dg.bActive = true;
	UE_LOG(LogTemp, Display, TEXT("Strides mesure écran : diagnostic actif (simulation à %.0f s, mode %s, %d remède(s))"), Dg.SimAt, *Dg.SimMode, Dg.Remedes.Num());
}

void Shutdown()
{
	FDiag& Dg = D();
	if (!Dg.bActive) return;
	FTSTicker::GetCoreTicker().RemoveTicker(Dg.Ticker);
	CGDisplayRemoveReconfigurationCallback(&OnReconfig, nullptr);
	Dg.bActive = false;
}

bool IsActive() { return D().bActive; }
}
#endif  // STRIDES_DISPLAY_DIAG
