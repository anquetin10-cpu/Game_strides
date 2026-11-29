#!/bin/bash
# Lot M2 : paquet iOS Development (ou Shipping) SANS signature, sans compte ni appareil (unreal/docs/livraison/ios.md).
#
# Pourquoi quatre étapes au lieu d'un BuildCookRun -package : sans équipe Apple, UE 5.8.4 (mode Xcode moderne) appelle
# xcodebuild pour finaliser le .app et s'arrête sur « Signing for "StridesGrandTour" requires a development team »
# (constaté le 29/11/2026, journal m2-ios-dev-bcr.log), et la mise en scène refuse ensuite de démarrer faute de reçu
# Binaries/IOS/StridesGrandTour.target. On contourne sans rien signer :
#   1. UBT avec UE_BUILD_FROM_XCODE=1 : compile et lie, écrit le reçu, saute la finalisation Xcode (signature) ;
#   2. BuildCookRun -skipbuild -cook (ou -skipcook) -stage -pak : cuisson et mise en scène hors dépôt ;
#      (son appel xcodebuild « Stage » échoue sur la même signature, sans effet : la mise en scène se termine, code 0) ;
#   3. xcodebuild build du projet généré avec CODE_SIGNING_ALLOWED=NO et UE_OVERRIDE_STAGE_DIR : .app non signé,
#      exécutable et données cuites recopiés dedans par la phase de script d'Unreal ;
#   4. contrôles : codesign (non signé), Info.plist, outils de dev (check-shipping-tools.py), Pixel Streaming.
#
# Usage : scripts/unreal/ios/paquet-sans-signature.sh [Development|Shipping] [--skipcook]
# Sorties : .ue-cache/travail/livraison/builds/${STRIDES_IOS_OUT:-ios-m2}/<config>/ ; journaux : .ue-cache/journaux/${STRIDES_IOS_LOG:-m2}-ios-*.log
# Une seule compilation ou cuisson à la fois sur le poste (règle du 28/11) : ne pas lancer pendant un autre UBT/éditeur.
set -euo pipefail
CONF="${1:-Development}"
COOK="-cook"; [[ "${2:-}" == "--skipcook" ]] && COOK="-skipcook"
R="$(cd "$(dirname "$0")/../../.." && pwd -P)"
E=/Volumes/Stockage-Qualification/Mac-Mini-Migration/Applications/UE_5.8
P="$R/unreal/StridesGrandTour/StridesGrandTour.uproject"
# Dossier de sortie : builds/${STRIDES_IOS_OUT:-ios-m2}/<config> (correction finale 2 : ios-cf2, l'ancien paquet M2 est gardé).
O="$R/.ue-cache/travail/livraison/builds/${STRIDES_IOS_OUT:-ios-m2}/$CONF"
J="$R/.ue-cache/journaux"
export DEVELOPER_DIR=/Applications/Xcode.app/Contents/Developer
mkdir -p "$O" "$J"
for d in /Users/julien "$R"; do
  libre=$(df -g "$d" | awk 'NR==2{print $4}')
  if (( libre < 8 )); then echo "PAUSE : moins de 8 Go libres sur $d ($libre Go)"; exit 2; fi
done
pgrep -f "MacOS/UnrealEditor( |-Cmd|$)|UnrealEditor-Cmd |UnrealBuildTool.dll" >/dev/null && { echo "Un éditeur ou UBT tourne déjà : une seule instance à la fois."; exit 3; }

echo "1/4 UBT $CONF (sans finalisation Xcode)"
UE_BUILD_FROM_XCODE=1 "$E/Engine/Build/BatchFiles/Mac/Build.sh" StridesGrandTour IOS "$CONF" -project="$P" -WaitMutex \
  > "$J/${STRIDES_IOS_LOG:-m2}-ios-$CONF-ubt.log" 2>&1
rg -m1 "Compiling with IOS SDK" "$J/${STRIDES_IOS_LOG:-m2}-ios-$CONF-ubt.log" || true

echo "2/4 cuisson ($COOK) et mise en scène"
"$E/Engine/Build/BatchFiles/RunUAT.sh" BuildCookRun -project="$P" -platform=IOS -clientconfig="$CONF" -skipbuild $COOK \
  -stage -pak -stagingdirectory="$O/staged" -unattended -utf8output -nop4 > "$J/${STRIDES_IOS_LOG:-m2}-ios-$CONF-stage.log" 2>&1

echo "3/4 .app non signé"
UBT_NO_POST_DEPLOY=true xcodebuild build \
  -workspace "$R/unreal/StridesGrandTour/Intermediate/ProjectFiles/StridesGrandTour_IOS_StridesGrandTour.xcworkspace" \
  -scheme StridesGrandTour -configuration "$CONF" -destination generic/platform=iOS SYMROOT="$O/xcode" EFFECTIVE_PLATFORM_NAME=IOS \
  UE_OVERRIDE_STAGE_DIR="$O/staged/IOS" CODE_SIGNING_ALLOWED=NO CODE_SIGNING_REQUIRED=NO CODE_SIGN_IDENTITY="" DEVELOPMENT_TEAM="" \
  -hideShellScriptEnvironment > "$J/${STRIDES_IOS_LOG:-m2}-ios-$CONF-xcode.log" 2>&1
APP=$(find "$O/xcode" -maxdepth 2 -name "*.app" -type d | head -1)
echo "  $APP"

echo "4/4 contrôles"
codesign -dv "$APP" 2>&1 | head -1 || true   # code 1 attendu : « code object is not signed at all »
du -sh "$APP" "$APP/cookeddata"
plutil -p "$APP/Info.plist" | rg "CFBundle(Identifier|DisplayName|ShortVersionString|Version)|ITSAppUsesNonExemptEncryption|MinimumOSVersion|Orientation"
python3 "$R/scripts/unreal/check-shipping-tools.py" "$APP" | tail -1 || true
echo "chaînes pixelstreaming dans l'exécutable : $(strings -a "$APP/$(plutil -extract CFBundleExecutable raw "$APP/Info.plist")" | grep -ci pixelstreaming || true)"
