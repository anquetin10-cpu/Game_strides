# iPhone / iPad — lot M2 « baseline iPhone » : paquet iOS sans signature

État vérifié le 29/11/2026 sur le Mac mini, code de `6776770f` (lot M1). Aucun compte Apple, aucun certificat,
aucun profil, aucun appareil, aucun envoi : rien n'a été signé ni installé. Relevé brut versionné :
`preuves/m2-20261129/releve-ios.txt` ; journaux complets hors dépôt : `.ue-cache/journaux/m2-ios-*.log`.

**Correction finale 2 (29/11, 14:16 à 14:48) : paquets reconstruits sur `398509da` + la correction finale 2** (mer
`Movable`, M3, M4, cuisson unique de la collision du relief), sorties `builds/ios-cf2/` ; **c'est ce paquet qu'il faut
installer sur l'iPhone** (section 3 bis). Les chiffres du lot M2 ci-dessous restent comme historique ; `builds/ios-m2`
est périmé et ne doit plus servir. Relevé brut : `preuves/cf2-20261129/releve-ios.txt`.

Niveaux de preuve : [C] compilé, [M] tests moteur, [P] paquet joué par l'agent, [H] validé par un humain.
**Ce lot ne contient aucun [P] ni [H] sur iOS** : le jeu n'a tourné sur aucun appareil ni simulateur.

## 1. Chaîne d'outils : acceptée

| Élément | Constaté |
|---|---|
| Xcode | 26.6 (17F113), `DEVELOPER_DIR=/Applications/Xcode.app/Contents/Developer` |
| SDK | iphoneos 26.5, iphonesimulator 26.5 (runtime Simulateur iOS 26.5 installé) |
| Unreal | 5.8.4 (CL 58902052), moteur installé (binaire du lanceur) |
| Plage Xcode admise par UE | `Engine/Config/Apple/Apple_SDK.json` : 15.2.0 à 27.9.0 (version de référence 26.1.1) |
| Compilateur | Clang 21.1.6 d'Xcode ; UBT : « Compiling with IOS SDK 26.5, minimum Target OS version 16.0 » |
| Signature | 0 identité (`security find-identity -v -p codesigning`), 0 profil, 0 appareil (`xcrun devicectl list devices`) |

UBT compile et lie la cible de jeu iOS arm64 en Development et en Shipping sans avertissement de version : **Xcode 26.6
et le SDK iOS 26.5 sont acceptés par UE 5.8.4** [C]. Le seul refus vient de la signature (section 2).

## 2. Ce qui bloque un `BuildCookRun -package` sans équipe, et le contournement

`BuildCookRun -platform=IOS -build -cook -stage -pak -package` échoue après l'édition de liens : en mode Xcode moderne,
UBT finalise le `.app` par `xcodebuild` en signature automatique et s'arrête sur
`error: Signing for "StridesGrandTour" requires a development team` (code 6, `m2-ios-dev-bcr.log`). Sans le reçu
`Binaries/IOS/StridesGrandTour.target` que cet échec n'écrit pas, la mise en scène s'arrête ensuite sur
`Stage Failed. Missing receipt` (code 103, `m2-ios-dev-cook.log`, la cuisson elle-même est réussie).

Contournement sans rien signer, scripté dans `scripts/unreal/ios/paquet-sans-signature.sh [Development|Shipping] [--skipcook]` :

1. UBT avec `UE_BUILD_FROM_XCODE=1` : compile, lie et écrit le reçu, sans finalisation Xcode ;
2. `BuildCookRun -skipbuild -cook|-skipcook -stage -pak -stagingdirectory=…` (l'appel xcodebuild « Stage » interne
   échoue sur la même signature sans effet : mise en scène terminée, code 0) ;
3. `xcodebuild build` du projet généré avec `CODE_SIGNING_ALLOWED=NO` et `UE_OVERRIDE_STAGE_DIR` : la phase de script
   d'Unreal recopie l'exécutable, `uecommandline.txt` et `cookeddata/` dans le `.app` ;
4. contrôles : `codesign`, Info.plist, chaînes d'outils, Pixel Streaming.

Sorties (hors dépôt) : `.ue-cache/travail/livraison/builds/${STRIDES_IOS_OUT:-ios-m2}/{Development,Shipping}/xcode/IOS/*.app`
(correction finale 2 : `STRIDES_IOS_OUT=ios-cf2 STRIDES_IOS_LOG=cf2`, l'ancien paquet M2 est gardé tel quel).

## 3. Paquets obtenus [C]

| | Development (sonde M1 incluse) | Shipping |
|---|---|---|
| `.app` (du -sk, relevé du 29/11 à 01:09 et 01:23) | 522 268 Ko | 375 128 Ko |
| `.app` (du -sk, **remesuré** le 29/11 après contrôle : chiffre qui fait foi) | **513 748 Ko** (du -A 513 692 ; 26 fichiers) | **359 676 Ko** (du -A 359 621 ; 23 fichiers) |
| exécutable arm64, minOS 16.0 | 394 223 392 octets (376,0 Mo) | 236 651 384 octets (225,7 Mo) |
| exécutable sans symboles (`strip -S -x`, mesure seulement) | 213,4 Mo | 135,5 Mo |
| données cuites `cookeddata/` (pak + IoStore) | ~125 Mo | ~125 Mo |
| signature | « code object is not signed at all » | idem |
| chaînes `pixelstreaming` dans l'exécutable | 0 | 0 |

Correction finale 1 : la taille du premier relevé ne se retrouve pas (−8 520 Ko et −15 452 Ko), alors que l'exécutable
(même nombre d'octets), `cookeddata/` (127 952 et 127 756 Ko, identiques) et le reste du contenu sont inchangés et que
le `.app` n'a pas été modifié depuis (dates 01:09 et 01:22). L'écart vient donc de la mesure elle-même (allocation sur le
disque au moment du relevé, cause exacte **à confirmer**) ; le chiffre retenu est celui remesuré. Ce paquet date du lot
M2 : il ne contient ni M3, ni M4, ni la cuisson unique de la collision du relief (correction finale 1). **Reconstruit à
la correction finale 2 : voir la section 3 bis.**

L'exécutable du `.app` contient encore ses symboles : l'archive de distribution les retire (dSYM à part). La taille
téléchargée sur l'App Store n'est pas mesurée ici (à confirmer à l'archive signée).

Cuisson iOS complète : 1 385 paquets, 0 erreur, 0 avertissement, 59 min 41 s de commandlet (machine chargée par d'autres
processus, charge ~30), pic 4 064 Mo. Une attente « Waiting for ZenServer » franchie seule (aucun blocage). Le cuiseur a
fait une cuisson complète et a d'abord remplacé, de lui-même, l'ancienne sortie `Saved/Cooked/IOS` du 18/11 (114 Mo,
régénérée) : comportement normal de la cuisson, aucun cache Zen ni DDC touché.

Info.plist (identique dans les deux, sauf `CFBundleName`/`CFBundleExecutable` et le compteur `CFBundleVersion`) :

| Clé | Valeur |
|---|---|
| CFBundleDisplayName | Equestrian Tour |
| CFBundleIdentifier | com.strides.equestriantour |
| CFBundleShortVersionString | 1.0.0 |
| CFBundleVersion | 58902052.0.8 (Development), 58902052.0.10 (Shipping) : compteur automatique d'Unreal (`Build/IOS/StridesGrandTour.PackageVersionCounter`) préfixé du numéro de version du moteur ; à fixer avant tout envoi (P3, hors lot) |
| Orientation | UISupportedInterfaceOrientations = paysage gauche et droite ; UIInterfaceOrientation = paysage gauche ; pas de portrait |
| Appareils | UIDeviceFamily [1, 2] (iPhone et iPad), UIRequiredDeviceCapabilities arm64 et metal, UIRequiresFullScreen |
| ITSAppUsesNonExemptEncryption | false |
| MinimumOSVersion | 16.0 |
| UIFileSharingEnabled | false |
| Frameworks embarqués | MarketplaceKitWrapper.framework (ajouté par le moteur) |

Outils de développement absents du futur Shipping iOS : `check-shipping-tools.py` accepte maintenant un `.app` iOS ou Mac
(exécutable lu dans `CFBundleExecutable`). Résultat : **0 chaîne d'outils sur 26 dans le Shipping iOS**, 25 présentes dans
le témoin Development iOS (sonde mémoire, F8/captures, démonstration automatique, boutons SAUVER/CHARGER/MISSION…) ; la
26e, « Démo parcours », est absente des deux, ce témoin-là ne prouve donc rien. Ancien `.app` Shipping du 18/11
(`Builds/EquestrianTour-IOS-Unsigned`) contrôlé pour comparaison : 4 chaînes d'outils, il ne doit pas servir.

Matrice de fin de lot (`scripts/unreal/matrice.sh`, binaires iOS en argument) : oracles du web à jour, autotest de
l'analyse mémoire, ctest 21/21, Automation Strides 79/79 [M], Shipping iOS 0 chaîne d'outils sur 26 : verte.

## 3 bis. Paquets reconstruits à la correction finale 2 [C] (à installer sur l'iPhone)

Code : `398509da` (correction finale 1) + mer `Movable` de la correction finale 2 (même code que le commit de la
correction finale 2). Contrôlé dans l'exécutable Development : chaîne `pertile` présente (interrupteur de la correction
finale 1 : la collision du relief est cuite une seule fois par défaut), chaînes des relevés M3/M4 présentes.

| | Development (sonde M1 incluse) | Shipping |
|---|---|---|
| `.app` | `builds/ios-cf2/Development/xcode/IOS/StridesGrandTour.app` | `builds/ios-cf2/Shipping/xcode/IOS/StridesGrandTour-IOS-Shipping.app` |
| taille (du -sk / du -sAk) | 531 144 Ko / 513 851 Ko (26 fichiers) | 383 588 Ko / 359 650 Ko (23 fichiers) |
| exécutable arm64, minOS 16.0 | 394 380 808 octets | 236 675 824 octets |
| `cookeddata/` (du -sk) | 136 348 Ko | 136 184 Ko |
| signature | « code object is not signed at all » | idem |
| CFBundleVersion | 58902052.0.11 | 58902052.0.12 (P3 inchangé : à fixer avant tout envoi) |
| chaînes `pixelstreaming` | 0 | 0 |

Cuisson iOS complète (le cuiseur a supprimé et refait la sortie `Saved/Cooked/IOS` du lot M2, comportement normal) :
1 385 paquets, 1 342 cuits, 0 erreur, commandlet 64 s (caches chauds), pic 2 240 Mo ; Shipping mis en scène avec
`--skipcook` sur la même cuisson. Une attente « Waiting for ZenServer », franchie (0 blocage). Identifiant, nom affiché,
version 1.0.0, orientation paysage seule et `ITSAppUsesNonExemptEncryption = false` : inchangés.

**Outils absents du Shipping iOS, refait contre le témoin Development reconstruit** (`check-shipping-tools.py <Shipping>
<Development>`, relevé `preuves/cf2-20261129/check-shipping-ios.txt`) : **0 chaîne d'outils sur 33 dans le Shipping**,
**32 présentes dans le témoin Development**, dont les 7 chaînes ajoutées aux lots M3 et M4 (`StridesScenario=`,
`StridesScenarioRecord`, `Strides scénario`, `strides_scenario`, `Strides mesure mar`, `Strides mesure v`,
`Strides mesure fen`), absentes des deux binaires du lot M2. La 33e, « Démo parcours », est absente des deux : ce
témoin-là ne prouve toujours rien.

## 4. Simulateur iOS : impossible avec le moteur installé (prouvé)

Essai : `Build.sh StridesGrandTour IOS Development -architecture=iossimulator`. UBT accepte l'architecture et compile les
121 actions du projet pour `iossimulator`, puis l'édition de liens échoue :
`ld: library 'ThirdParty/PLCrashReporter/lib/lib-Xcode-16.2/iOS/Simulator/libCrashReporter.a' not found`.
Cause de fond : le moteur installé ne livre ses 272 modules précompilés que pour l'appareil
(`Engine/Intermediate/Build/IOS/arm64`, plateforme Mach-O 2 = iOS appareil, le simulateur est 7) ; l'édition de liens du
simulateur reprend 783 de ces objets d'appareil. Même avec la bibliothèque manquante, ils ne se lieraient pas pour le
simulateur. Voies sans dépense : moteur compilé depuis les sources (GitHub d'Epic : liaison de compte Epic-GitHub par
Julien, dizaines de Go et plusieurs heures de compilation, autre moteur à maintenir) ; non recommandé, l'appareil réel
mesure ce qui compte (mémoire, GPU, température) et le simulateur ne le mesure pas.

L'essai a laissé `Intermediate/Build/IOS/iossimulator` (2,2 Go, sortie de compilation, non supprimée) et un dossier vide
sous le moteur ; l'échec d'édition de liens avait retiré `Binaries/IOS/StridesGrandTour`, recopié depuis le `.app`
Development (même empreinte SHA-256).

## 5. Ce que Julien doit faire (minimum, gratuit)

1. Brancher l'iPhone 13 au Mac mini en USB, le déverrouiller, répondre « Faire confiance » à cet ordinateur.
2. Xcode > Réglages > Comptes > « + » > Apple ID : se connecter avec son identifiant Apple (compte gratuit suffisant ;
   Xcode crée l'équipe personnelle « Personal Team » et le certificat de développement). C'est la seule étape avec
   identifiant : l'agent ne la fait pas.
3. Sur l'iPhone : Réglages > Confidentialité et sécurité > Mode développeur > activer, redémarrer, confirmer
   (l'option apparaît après la connexion à Xcode).
4. Après la première installation : Réglages > Général > VPN et gestion de l'appareil > faire confiance au développeur.
5. Dire à l'agent que c'est fait (l'iPhone doit rester branché et déverrouillé pendant la mesure, batterie chargée).

Limites de l'équipe personnelle gratuite : profil valable 7 jours (réinstaller ensuite), 3 apps au plus sur l'appareil,
pas de TestFlight ni d'App Store. Identifiant d'app proposé : `com.strides.equestriantour.dev`, pour ne pas réserver
`com.strides.equestriantour` dans l'équipe personnelle (l'identifiant d'un compte payant éventuel resterait libre ;
à confirmer). La capacité « Increased Memory Limit » n'est pas demandée (à confirmer : son accès avec une équipe gratuite).

## 6. Commandes que l'agent lancera ensuite (après les étapes de Julien)

```sh
export DEVELOPER_DIR=/Applications/Xcode.app/Contents/Developer
R=/Volumes/Stockage-Qualification/Mac-Mini-Migration/Active-Projects/grand-tour-unreal
O=$R/.ue-cache/travail/livraison/builds/ios-cf2/Development
xcrun devicectl list devices                              # identifiant de l'iPhone (UDID) -> $DEV
security find-identity -v -p codesigning                  # « Apple Development: … » ; équipe -> $TEAM
# Signature : même projet généré, signature automatique de l'équipe personnelle, identifiant .dev.
UBT_NO_POST_DEPLOY=true xcodebuild build \
  -workspace $R/unreal/StridesGrandTour/Intermediate/ProjectFiles/StridesGrandTour_IOS_StridesGrandTour.xcworkspace \
  -scheme StridesGrandTour -configuration Development -destination "id=$DEV" -allowProvisioningUpdates \
  SYMROOT=$O/signe EFFECTIVE_PLATFORM_NAME=IOS UE_OVERRIDE_STAGE_DIR=$O/staged/IOS \
  DEVELOPMENT_TEAM=$TEAM CODE_SIGN_STYLE=Automatic PRODUCT_BUNDLE_IDENTIFIER=com.strides.equestriantour.dev
codesign -dv --verbose=2 $O/signe/IOS/StridesGrandTour.app   # vérifie équipe et profil
xcrun devicectl device install app --device $DEV $O/signe/IOS/StridesGrandTour.app
xcrun devicectl device process launch --device $DEV --terminate-existing com.strides.equestriantour.dev \
  -StridesMemProbe -csvCaptureFrames=18000 -csvGpuStats      # sonde M1 : drapeau obligatoire depuis le lot S1 (inerte sans)
# 10 min plus tard : arrêt, puis récupération des CSV de la sonde et du profileur CSV d'Unreal.
xcrun devicectl device copy from --device $DEV --domain-type appDataContainer \
  --domain-identifier com.strides.equestriantour.dev --source Documents --destination $R/.ue-cache/travail/livraison/preuves/m2-iphone/Documents
xcrun devicectl device copy from --device $DEV --domain-type appDataContainer \
  --domain-identifier com.strides.equestriantour.dev --source Library/Caches --destination $R/.ue-cache/travail/livraison/preuves/m2-iphone/Caches
# Instruments : empreinte mémoire et images, sans la sonde (contrôle croisé).
xcrun xctrace record --device $DEV --template "Game Performance" --time-limit 10m \
  --attach StridesGrandTour --output $R/.ue-cache/travail/livraison/preuves/m2-iphone/jeu.trace
python3 $R/scripts/unreal/memoire/analyse.py $R/.ue-cache/travail/livraison/preuves/m2-iphone --sortie $R/.ue-cache/travail/livraison/preuves/m2-iphone/analyse
```

À confirmer au premier essai, l'agent n'ayant pu en vérifier aucun sans appareil : le dossier exact où Unreal range
`Saved/` sur iOS (`Documents/` ou `Library/Caches/`, d'où les deux copies) ; la prise en compte de
`PRODUCT_BUNDLE_IDENTIFIER` (le gabarit `Info.Template.plist` ne fixe pas `CFBundleIdentifier`, l'identifiant vient
de ce réglage de compilation) ; l'option `-csvCaptureFrames` du profileur CSV ; le nom exact du modèle Instruments
(liste : `xcrun xctrace list templates`, « Game Performance » présent sur ce Mac) ; les arguments passés par
`devicectl … launch` (Unreal les ajoute à `uecommandline.txt`, d'après `IOSCommandLineHelper.h`).

## 7. Protocole de mesure baseline (iPhone 13, paquet Development)

- Préparation : batterie ≥ 80 %, sur secteur pour la baseline, mode Économie d'énergie coupé, luminosité fixe, appareil
  à température ambiante, applications fermées ; heure de début notée (Europe/Paris).
- Passe A « tel quel », 10 min : lancement, écran titre puis monde sans entrée pendant 10 min (comme au lot M1), sonde
  à 1 s, profileur CSV image par image (18 000 images à 30 i/s), Instruments en parallèle sur une seconde passe si la
  sonde et Instruments ensemble faussent les temps.
- Passe B, 10 min, **facultative** : depuis la correction finale 1, la collision du relief est cuite une seule fois
  **par défaut** (`-StridesTerrainCollision=deferred` donne désormais le comportement normal : A et B seraient
  identiques). L'ancien comportement s'obtient par `-StridesTerrainCollision=pertile` (hors Shipping) ; ne le lancer que
  pour chiffrer sur l'appareil le gain du correctif, avec un risque élevé de fermeture mémoire. Borne basse possible :
  `-StridesTerrainCollision=off` (relief sans collision, diagnostic seulement).
- Deux répétitions par passe. Fermeture par le système (jetsam) : relevé `xcrun devicectl device copy from
  --domain-type systemCrashLogs` (fichiers `JetsamEvent-*.ips`) et heure de la fermeture.
- Chiffres à produire : pic et plateau de `phys_footprint_mb`, `ios_available_mb` minimal (marge restante donnée par
  `os_proc_available_memory`), pente du plateau (Mo/min), temps d'image p50/p95/p99 par le profileur CSV (la sonde ne
  donne que la moyenne et le maximum par seconde), GPU et fils de jeu et de rendu, temps de chargement jusqu'à
  `carte_chargee`.

Seuils iPhone 13 du plan (stratégie du 28/11, aussi dans `Content/Data/mesure/memoire.json`) :

| Mesure | Seuil | Objectif |
|---|---|---|
| Plantage ou fermeture mémoire | 0 sur 30 min sur batterie | — |
| Images | 30 i/s, p95 ≤ 33,3 ms | p99 ≤ 50 ms |
| `phys_footprint` | pic ≤ 1,5 Gio et marge ≥ 400 Mo | stable ≤ 1,3 Gio |
| Zone libérée | ≤ 20 Mo retenus | — |
| Scénario J4 | vert | — |

Attendu, à confirmer par la mesure : le P0 de la collision du relief est corrigé (sur Mac, pic 3 040 Mo au lieu de
6 381, plateau 2 983 au lieu de 6 306, `memoire-semaine1.md` §6), mais le plateau Mac reste deux fois au-dessus du
seuil iPhone (1,5 Gio), dont ~1 Go réservé par le pilote Metal propre au Mac. Une fermeture mémoire sur iPhone 13 reste
donc possible ; ce serait une mesure utile en soi (heure, empreinte au moment de la fermeture). La croissance lente
(~8 à 12 Mo/min sur Mac, cause non identifiée) est à relever sur la pente du plateau. La session de 30 min sur batterie
vient après, quand le plateau sera sous le seuil.

## 8. Reste hors de ce lot

Signature, installation, mesure sur appareil (actions de Julien en section 5) ; archive de distribution, TestFlight et
App Store (interdits sans décision explicite de Julien). Le correctif de la collision du relief est fait (correction
finale 1) et inclus dans `builds/ios-cf2`.
