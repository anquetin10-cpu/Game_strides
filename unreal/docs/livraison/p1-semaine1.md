# Lot M4 — mesure des autres P1 (semaine 1, « mesurer avant de corriger »)

Date : 29/11/2026. Branche `claude/unreal-port`, base `e92a1a5b`. **Aucune correction dans ce lot** : seulement de
l'instrumentation hors Shipping (relevés au journal), deux tests moteur et un ctest qui **caractérisent l'état actuel**
(ils devront être inversés par la correction de la semaine 2), et des bancs de mesure. Le comportement du joueur est
inchangé.

Niveaux de preuve : [C] code écrit et compilé ; [M] tests moteur (Automation ou ctest) ; [P] paquet lancé par l'agent ;
[H] validation humaine (jamais revendiquée ici). Aucune entrée clavier ou souris n'a été injectée dans ce lot : les
lancements du paquet sont faits sans entrée, les seules actions sur la fenêtre du jeu sont des redimensionnements par
l'API d'accessibilité (pid du jeu seulement, garde du poste partagé avant chaque action).

Paquet utilisé : Development Mac construit à partir de l'arbre de ce lot (`BuildCookRun -build -skipcook -stage -pak`,
contenu cuit inchangé ; seul le code des relevés diffère de `e92a1a5b`), hors dépôt :
`.ue-cache/travail/livraison/builds/m4/staged-Development/Mac/StridesGrandTour.app`.

## Synthèse

| P1 | Reproduit | Cause | Preuve | Correction proposée (semaine 2) |
|---|---|---|---|---|
| (a) Plantage au lancement (`FMallocBinned3` → `FLLMTracker::PopTag`) | **non** en 60 lancements (20 sans `-llm`, 20 avec, 20 relances rapides sans `-llm`) [P] | **Confirmée par les piles du rapport du 28/11** : course entre le fil de jeu qui **vide le traceur LLM** (`FLLMGlobals::ProcessCommandLineInner` → `Clear`, car `-llm` est absent) et le fil principal Cocoa qui alloue sous une portée LLM pendant `_handleAEOpenEvent`. Moteur, pas code Strides | rapport `.ips` analysé, [P] 0 plantage sur 60 | Ne plus compiler le traceur LLM dans le paquet de jeu Development hors mesure (ou le garder actif dès le départ, `-llm`, pour les paquets de mesure) ; P1 rétrogradé en P2 (rare, Development seulement) |
| (b) ~1,9 i/s après `Viewport Size Mismatch 1920 × 1050` | **oui, sans aucune action** [P] : jeu plein écran pendant la reconfiguration d'écran prévue de 09:46 ; 2 essais de redimensionnement sans effet | **Déclencheur confirmé** : reconfiguration de l'écran HDMI (WindowServer, toutes les 4 h par paires) ; la fenêtre plein écran est ramenée à la zone utile (1920 × 1050) et la surface Metal reste à 1 080. **Temps perdu hors jeu, rendu et GPU** (1,2 / 34 / 35 ms pour 533 ms par image) : attente de présentation, mécanisme exact à confirmer | [P] 37 → **2,0 i/s** de 09:46:02 jusqu'à l'arrêt (5 min 40 s) ; `pmset`, journal, captures | Réaligner viewport et surface à chaque changement d'écran (réappliquer le mode de fenêtre et la résolution) |
| (c) Voiture qui avance seule après un passage en R | **oui** : cœur, web et moteur | **Confirmée** (mécanisme) : le frein moteur est signé par le **rapport** et non par le **sens de la vitesse** ; une vitesse de sens contraire au rapport (≥ 3 m/s) est accélérée sans touche, jusqu'à 70 à 121 km/h en R. **Même règle dans le jeu web** (`truckPhysics.js:386-388`). Déclencheur de l'incident du 28/11 : **non confirmé** (aucun choc au journal) | [M] ctest `vehicules_sens` (portage = web à 5e-7 près, défaut compris) ; [M] `Strides.Mesure.VehicleSens` (clavier du jeu, route de l'incident : 3,5 → 11,35 m/s en 20 s en R) | Frein moteur opposé au sens de la vitesse, et seulement quand rapport et sens concordent (écart au web, à valider par Julien) |
| (d) Mer `Static` déplacée par la marée | **oui** | **Confirmée** : le moteur refuse de déplacer un composant `Static` d'un acteur commencé ; **la marée ne bouge pas la mer** | [P] paquet : mer relue à 0,0 cm pour une marée demandée de +111 à −375 cm, 9 004 avertissements en 3 min 53 s, presque tous sur le même composant ; [M] `Strides.Mesure.SeaMobility` | Mer (et étang) `Movable` à la création, ou mobilité changée avant BeginPlay. **Corrigé à la correction finale 2** (mer `Movable`, [M] et [P], voir (d)) |

## (a) Plantage au lancement

**Reproduction [P] : non obtenue en 60 lancements.** Paquet Development, lancé comme le joueur par `open`
(LaunchServices : le plantage du 28/11 est survenu dans `_handleAEOpenEvent`, donc par ce chemin), aucune entrée, puis
SIGTERM (`scripts/unreal/mesure/lancements.sh`) :

| Série | Lancements | Plantages | Rapports `.ips` nouveaux | Conditions |
|---|---|---|---|---|
| sans `-llm`, 40 s à l'écran titre | 20 | 0 | 0 | swap 8,0 Go, charge 18 à 22 |
| avec `-llm` (LLM actif vérifié au journal : `LLM enabled`), 40 s | 20 | 0 | 0 | swap 8,0 à 8,1 Go ; 1 arrêt par SIGKILL (jeu encore vivant 30 s après SIGTERM) |
| sans `-llm`, 10 s puis relance immédiate (comme la relance 2 du 28/11, 13 s après l'arrêt du précédent) | 20 | 0 | 0 | swap 9,5 à 12,5 Go (autres processus du poste), charge 18 à 29 ; 2 arrêts par SIGKILL |

Total : **0 sur 60**, contre 1 sur 7 le 28/11 ; sur 67 lancements connus, 1 plantage (1,5 %). Avec 0 sur 60, la
fréquence actuelle est inférieure à 5 % (borne à 95 %). `~/Library/Logs/DiagnosticReports` : seul le rapport du
28/11 13:45:43 existe pour ce jeu (aucun supprimé, aucun nouveau). Relevés : `preuves/m4-20261129/a-lancements-*.txt`.

**Cause : confirmée par le rapport du 28/11, pas par une reproduction.** Lecture des piles de tous les fils
(`scripts/unreal/mesure/piles-ips.py`, `preuves/m4-20261129/a-plantage-20261128-piles.txt`) : lancement 13:45:27.05,
plantage 3,6 s plus tard.

- Fil principal (Cocoa) : `_handleAEOpenEvent` → `_LSCopyApplicationInformation` → `operator new` →
  `FMallocBinned3::Malloc` → `PushNewPoolToFront` (portée `FLLMScope`) → `FLLMTracker::PopTag` →
  `RaiseException` à l'adresse 0x3 : c'est un **arrêt volontaire du moteur** (vérification LLM échouée), pas un accès
  mémoire au hasard.
- Fil de jeu, au même instant : `FEngineLoop::PreInitPreStartupScreen` → `FLLMGlobals::ProcessCommandLineInner` →
  `FLLMGlobals::Clear` → `FLLMTracker::Clear` → `LLMFree` → `munmap` : sans `-llm`, le traceur LLM, actif par défaut au
  démarrage du Development, **se désactive et libère ses tables** pendant que le fil principal est dans une portée LLM.

C'est une **course dans le moteur** (UE 5.8.4, traceur LLM compilé en Development, fil de jeu séparé du fil principal
sur Mac), sans code Strides en cause. Elle ne peut se produire que **sans `-llm`** (avec `-llm`, pas de `Clear`) et dans
une fenêtre de quelques millisecondes ; une machine chargée (swap 7,9 Go le 28/11) l'élargit sans doute (à confirmer).
Le Shipping n'a pas de LLM : non concerné (mesuré par `nm` sur les binaires de ce lot : 0 symbole `FLLMTracker` en Shipping, 167 en Development). Les
deux plantages Development du 26/11 (07:12, 07:18) ont une autre cause (`VerifyGlobalShaders`, erreur fatale de
shaders globaux) et ne sont pas ce P1.

**Correction proposée (semaine 2).** Le joueur n'utilise jamais le Development, mais l'agent et Julien y jouent les
preuves : (1) paquets Development **de jeu** sans traceur LLM compilé (réglage de la cible `StridesGrandTour.Target.cs`
pour le Development hors mesure ; le nom exact du réglage de cible UE 5.8 est à vérifier dans `TargetRules`), la sonde
M1 gardant ses étiquettes LLM vides comme en Shipping ; (2) paquets **de mesure** lancés avec `-llm` (traceur jamais
vidé au démarrage : 0 plantage sur 20 ici) ; (3) aucun correctif moteur (moteur non modifiable). Preuve de la
correction : 60 lancements par le même banc, 0 plantage, et `LLM` absent du binaire de jeu (`nm`). Classement proposé :
**P2** (rare, Development seulement, aucun effet sur le Shipping).

## (b) Chute à ~1,9 image/s après redimensionnement en 1920 × 1050

**Incident du 28/11 relu (journal du paquet, heures UTC du moteur).** Images par seconde d'après le compteur
d'images du journal (`scripts/unreal/mesure/images-journal.py`) : 32 à 36 i/s jusqu'à 12:43:21, puis 6,4 puis
**1,9 / 1,9 / 1,8 i/s** jusqu'à l'arrêt. Première ligne à 12:43:26.135 :
`LogMetal: Viewport Size Mismatch: Drawable W:1920 H:1080, Viewport W:1920 H:1050` (144 lignes en 3,8 s, la dernière à
12:43:29.886). Au démarrage, le moteur avait relevé l'écran `Beyond TV, Resolution: 1920x1080, WorkArea: (0, 90) ->
(1920, 1050)` : **1 050 est la hauteur de la zone utile de l'écran** (barre des menus déduite), pas une taille choisie.
La fenêtre de jeu plein écran (1920 × 1080) a donc été réajustée à la zone utile, alors que la surface Metal
(drawable) est restée à 1 080.

**Déclencheur (relu dans `pmset`, puis reproduit, voir plus bas).** `pmset -g log` (lecture seule) montre à
**13:43:25 heure de Paris** (12:43:25 UTC), **1 s avant** le premier mismatch : `WindowServer … Created PreventSystemSleep
"com.apple.WindowServer.PUIDS"` et, à la même seconde, `coreaudiod` qui relâche tous ses contextes audio, dont la sortie
de l'écran HDMI (contexte `506C5396-…`) : signature d'une **reconfiguration de l'écran HDMI** (réveil ou renégociation du
téléviseur), sans action de l'agent. Ces événements reviennent **par paires toutes les 4 h, à 30 min d'écart**
(28/11 : 05:42, 06:12, 09:42, 10:12, 13:43, 14:13, 17:43, 18:13, 21:44, 22:14 ; 29/11 : 01:44, 02:15, 05:45, 06:15),
ce qui est cohérent avec « 3e occurrence de la journée » relevé le 28/11. 

**Essais de reproduction [P] (paquet Development du lot, aucune entrée, sonde M1 : temps d'image par seconde).**

| Essai | Action sur la seule fenêtre du jeu | Viewport relu | Mismatch | Images/s avant → après |
|---|---|---|---|---|
| Plein écran par défaut (`open`) | taille 1920 × 1050 demandée par l'API d'accessibilité (`ax-taille.py`) : acceptée sans erreur, **ignorée** par le jeu (fenêtre relue 1920 × 1080) | 1920 × 1080 | non | 34 à 37 → 35 à 38 (pas de changement) |
| Fenêtré 1920 × 1080 (`-windowed`) | redimensionnée par l'API : 1809 × 1050 (rapport d'aspect gardé) | 1809 × 1018 | non | 33 à 34 → 35 à 38 |

Un redimensionnement de fenêtre « ordinaire » ne reproduit donc **pas** le P1 : la surface Metal suit le viewport.
Le seul déclencheur compatible relevé est la reconfiguration de l'écran : il a été attendu et reproduit.

**Reproduction naturelle [P] (29/11, 09:43:15 à 09:51:48, `scripts/unreal/mesure/ecran-naturel.sh`).** Paquet
Development du lot lancé par `open` (plein écran par défaut, comme le joueur), à l'écran titre, **aucune entrée et aucune
action sur la fenêtre** ; captures de la seule fenêtre du jeu toutes les 30 s.

- `pmset` : `WindowServer … PUIDS` créé à **09:46:01** et 09:46:04 (heure prévue d'après la période relevée).
- Journal du jeu : premier `Viewport Size Mismatch: Drawable W:1920 H:1080, Viewport W:1920 H:1050` à **09:46:02.549**
  (318 lignes jusqu'à 09:46:06.159), puis `Strides mesure fenêtre : viewport 1920 x 1050` à 09:46:06.216.
- Sonde M1 (moyennes par 15 s) : **35 à 37 i/s** avant (image 27 à 29 ms ; jeu 0,5, rendu 28, GPU 28 ms) ; transition
  (image max 1 292 ms) ; puis **2,0 à 2,4 i/s** jusqu'à l'arrêt, 5 min 40 s plus tard : image **533 ms** en moyenne,
  max ~1 040 ms, alors que jeu = 1,1 à 2,7 ms, rendu = 31 à 37 ms, GPU = 32 à 38 ms. **Le temps perdu n'est ni dans le
  jeu, ni dans le rendu, ni dans le GPU** : il est dans l'attente de présentation. Le plafond régulier d'environ 1 s
  évoque le délai d'attente d'une surface (`nextDrawable` de la couche Metal, 1 s) une image sur deux : **mécanisme
  probable, non prouvé** (à confirmer par une trace Metal ou Instruments en semaine 2).
- Captures : avant (t = 120 s, fenêtre plein écran) et après (t = 180 s : la fenêtre a pris un cadre titré de
  1920 × 1050) : `preuves/m4-20261129/b-ecran-0946-avant-t120.jpg`, `b-ecran-0946-apres-t180.jpg` ; relevé complet
  `b-reproduction-naturelle-0946.txt`.

**Conclusion (b).** Reproduit sans aucune action de l'agent ; le déclencheur est la reconfiguration de l'écran HDMI du
Mac mini (périodique ici, toutes les 4 h par paires) ; la fenêtre plein écran est ramenée à la zone utile sans que la
surface Metal suive, et la présentation bloque ~0,5 s par image. Le jeu ne s'en remet pas seul. Les sessions longues
de l'agent ou de Julien sur ce poste en seront affectées tant que ce n'est pas corrigé.

**Instrumentation ajoutée (hors Shipping).** `StridesMemoryProbe` : à chaque redimensionnement du viewport
(`FViewport::ViewportResizedEvent`), repère `viewport` dans le CSV (index = largeur × 10 000 + hauteur) et ligne
`Strides mesure fenêtre : viewport L x H` au journal ; avec les colonnes déjà présentes (temps d'image, jeu, rendu, GPU),
la prochaine occurrence dira si la chute est côté GPU, rendu ou attente de présentation.

**Correction proposée (semaine 2).** (1) Sur notification de changement des
paramètres d'écran (`NSApplicationDidChangeScreenParametersNotification`, ou à la détection d'un viewport différent
de la surface pendant plus d'une image), réappliquer le mode de fenêtre et la résolution (`UGameUserSettings::
ApplyResolutionSettings`) pour réaligner viewport et surface ; (2) si le moteur ne le permet pas, lancer le jeu Mac en
fenêtré sans bord de la taille de la zone utile, ce qui supprime l'écart de 30 px ; (3) test : le banc `ecran-naturel.sh` pendant une reconfiguration d'écran (heures prévisibles), avant et
après, avec la sonde M1 (critère : retour à plus de 30 i/s en moins de 2 s, viewport = surface). Hors iPhone (pas de fenêtre ni d'écran
externe sur iOS) : P1 du Mac seulement.

## (c) Voiture qui avance seule après un passage en R

**Incident du 28/11 (étape P, relu).** P3008 prise à (100 ; −170), cap 1,571 (est) ; elle part vers l'est jusqu'à 559
(jusqu'à ~18,6 m/s d'après les positions du journal à 5 s d'intervalle, 67 km/h ; l'agent avait relevé 77 km/h au HUD),
s'arrête ~20 s, puis repart vers l'ouest jusqu'à 341 (`preuves/p3-20261128/extrait-trajet-p3008.txt`). **Aucune ligne
« Strides véhicule : choc »** dans ce trajet : aucun choc au-delà de 2,5 m/s n'a été journalisé. Les entrées de l'agent
n'étaient pas journalisées à la touche près : la séquence exacte n'est pas reconstituable.

**Mécanisme mesuré.** `TruckSim::sub` (`StridesCore/Private/Vehicle.cpp`, port ligne à ligne de
`src/entities/truckPhysics.js:297-388`) : sans gaz, au-dessus du ralenti + 80 tr/min, le couple de frein moteur
`Te = −(engineBrake…)` est multiplié par `(gear < 0 ? −1 : 1)` : **signé par le rapport**. Tant que la vitesse a le
sens du rapport, c'est un frein ; si elle est de **sens contraire** (R en roulant vers l'avant, D en roulant vers
l'arrière), c'est une **poussée** qui croît avec le régime (rétroaction positive). Le frein de maintien ne s'applique
qu'en dessous de 0,25 m/s ; la règle « pas de changement de signe » ne joue que si `Tw == 0`.

Mesures (pas de 1/30 s, P3008, route, aucune touche après la séquence) :

| Cas | Web (`vehicule-sens.mjs`) | Portage (ctest) | Moteur (Automation) |
|---|---|---|---|
| R posé, roule vers l'avant à 1 ou 2 m/s | s'arrête | identique | — |
| R posé, roule vers l'avant à 3 / 4 / 6 / 8 / 12 m/s | 70,9 / 81,2 / 96,1 / 106,5 / 120,7 km/h au maximum en 30 s, **R affiché** | identique (écart 5e-7) | — |
| D posé, roule vers l'arrière à 3 / 8 / 12 m/s | jusqu'à 25,3 / 34,4 / 43,9 km/h en arrière | identique | — |
| S tenue 6 s (R, 50 km/h), choc arrière `impact(−0,25)`, puis rien | repart vers l'avant à 3,5 m/s, 42,7 km/h à 20 s, R | identique | P3008 de l'incident au clavier du jeu (`FeedKey`) sur la route de l'incident : 3,48 → 4,56 m/s à 5 s → **11,35 m/s (41 km/h) à 20 s, R**, 128 m parcourus, aucun choc ensuite |
| Avant à ~70 km/h, choc avant, puis rien | recule seule jusqu'à 25 km/h, D2 | identique | — |

La correspondance avec l'incident (vitesse vers l'avant, R affiché, sans touche, 67 à 77 km/h ; puis recul vers
l'ouest « sans gaz » après un passage en D) est celle de ce mécanisme. **Le déclencheur n'est pas confirmé** : la seule
voie mesurée qui inverse le sens sans touche est le choc (`impact(−0,25)`, au-delà de 2,5 m/s, ligne journalisée), absent
du journal du 28/11. À confirmer avec le relevé ajouté (ci-dessous) lors d'une prochaine conduite en paquet.

Instrumentation (hors Shipping, `StridesVehicle.cpp`) : au volant, une ligne par seconde
`Strides mesure véhicule : <modèle>, entrée (x ; y), gaz, frein, rapport, vx, régime, pente, contacts légers, chocs`, et
une ligne immédiate à chaque passage en **« SENS CONTRAIRE AU RAPPORT »** / « sens rétabli ». Vérifiée dans le moteur
(`preuves/m4-20261129/c-d-automation.txt`). Non jouée en paquet dans ce lot : [P] à faire.

Tests : ctest `vehicules_sens` (`unreal/core/tests/test_vehicule_sens.cpp`, oracle
`unreal/core/tests/oracles/vehicule_sens.json` produit par `scripts/unreal/mesure/vehicule-sens.mjs`, contrôlé par
`npm run unreal:oracles`) ; Automation `Strides.Mesure.VehicleSens`. Tous deux **affirment le défaut** (état actuel) :
ils échoueront quand la correction sera faite, c'est voulu.

**Correction proposée (semaine 2, choix à valider : écart au web).** Dans `TruckSim::sub`, frein moteur seulement
quand le sens de la vitesse concorde avec le rapport, et toujours **opposé à la vitesse** :
`Tw = Te × transmit × rt × eff × sgn(vx)` pour `Te < 0`, ou frein moteur nul si `sgn(vx) ≠ sens du rapport`. Le web a la
même faute : le web ne tranche donc pas ; le plus simple est ce signe. Test de non-régression : inverser les attentes du
ctest (`R` + vitesse vers l'avant sans touche → s'arrête) et de `Strides.Mesure.VehicleSens` ; garder l'oracle web pour
toutes les séquences où le sens concorde (le ctest `vehicules` existant doit rester à l'identique).

## (d) Mer `Static` déplacée par la marée

**Question : la marée bouge-t-elle la mer à l'image ? Réponse mesurée : non.**

- [P] Paquet Development, scénario `j4-prix-strides` (emplacement `strides_scenario`, jamais `strides_main`), journal du
  jeu : toutes les 10 s, `Strides mesure marée` relève la hauteur demandée par la marée du web et la hauteur relue sur le
  composant. De 7,000 h à 10,787 h de jeu, marée demandée de **+111,3 cm à −374,6 cm**, mer relue **0,0 cm** à chaque
  relevé, mobilité `Static`, monde de jeu. **9 004 avertissements** « Mobility … has to be 'Movable' » : 9 003 sur le
  même composant (la mer), 1 sur un autre au démarrage (`preuves/m4-20261129/d-maree-paquet.txt`).
- [M] `Strides.Mesure.SeaMobility` : mer construite comme `AStridesScenery::AddMesh` (racine `Static`, plan `Static`),
  monde de jeu commencé (BeginPlay) : marée 3,33 m puis −3,75 m → relue 0,0 cm ; témoin `Movable` → 333,0 cm puis
  −374,5 cm. Sans BeginPlay, le moteur accepte le déplacement : c'est pourquoi `Strides.World.DayNight` (mer `Movable`
  créée par le test, sans BeginPlay) est vert sans représenter le jeu.
- Cause : `AStridesScenery::AddMesh` (`StridesScenery.cpp:91`) crée tout en `Static`, dont la mer (`BuildWater`) ;
  `AStridesWorldClock::Apply` (`StridesWorldClock.cpp:137-141`) la déplace à chaque image.

**Correction proposée (semaine 2).** Dans `BuildWater`, `Sea->SetMobility(EComponentMobility::Movable)` (et l'étang si
son niveau doit suivre ; il ne bouge pas aujourd'hui). Conséquences à vérifier : la mer ne porte pas d'ombre
(`bShadow = false`) et n'a pas de collision, donc pas de coût de lumière statique perdu ; mesurer le temps GPU avant et
après (sonde M1). Inverser l'attente de `Strides.Mesure.SeaMobility` (mer du jeu → suit la marée) et faire construire la
mer du test par `AStridesScenery::BuildWater` lui-même. Effet visible pour le joueur : la mer montera et descendra de
±3,7 m ; vérifier l'estran (sable mouillé à altitude fixe de 1,6 m, `M_WorldTerrain`) et la règle d'eau du cheval
(absente, `PARITE.md` `cheval.eau`) : marée basse = plage plus large, marée haute = eau sur le sable mouillé. Captures
avant / après à deux heures de marée.

**Corrigé à la correction finale 2 (29/11, cause confirmée ci-dessus, conforme au web `water.js:182`).**
`AStridesScenery::BuildWater` crée la mer `Movable` (`AddMesh` prend la mobilité, `Static` par défaut pour tout le reste ;
l'étang reste fixe, comme au web). [M] `Strides.Mesure.SeaMobility` construit désormais la mer par `BuildWater` lui-même :
mer du jeu `Movable`, marée 3,33 m puis −3,75 m relue à l'identique ; le témoin `Static` garde le mécanisme de l'ancien
défaut. [P] paquet Development `builds/cf2`, partie du 29/11 : 32 relevés `Strides mesure marée` de 23,08 h à 29,09 h de
jeu, mer relue = mer demandée de −362,8 à +328,6 cm, écart 0,0 cm, mobilité `Movable` ; 1 seul avertissement de
mobilité, au démarrage, sur un autre composant (comme au lot M4), contre 9 004 avant
(`preuves/cf2-20261129/maree-paquet.txt`). Restent **à confirmer** : l'aspect de l'estran à marée haute et basse
(captures non faites) et le coût GPU (non mesuré) ; le comportement est celui du web dans les deux cas.

## Fichiers du lot

- Instrumentation hors Shipping : `StridesWorldClock.cpp` (marée), `StridesVehicle.cpp` / `.h` (véhicule au volant),
  `StridesMemoryProbe.cpp` (repère « viewport » dans le CSV et ligne `Strides mesure fenêtre` à chaque redimensionnement).
  Chaînes ajoutées au contrôle Shipping (`check-shipping-tools.py`).
- Tests : `Private/Tests/StridesMesureM4Tests.cpp` (`Strides.Mesure.SeaMobility`, `Strides.Mesure.VehicleSens`),
  `unreal/core/tests/test_vehicule_sens.cpp` (ctest `vehicules_sens`), oracle `vehicule_sens.json`.
- Bancs : `scripts/unreal/mesure/lancements.sh` (N lancements par `open`, sans entrée), `redim.sh` + `ax-taille.py`
  (redimensionnement de la seule fenêtre du jeu), `ecran-naturel.sh` (jeu plein écran sans action pendant une
  reconfiguration d'écran), `images-par-phase.py` (temps d'image de la sonde), `images-journal.py` (images/s d'un journal),
  `piles-ips.py` (piles d'un rapport de plantage),
  `vehicule-sens.mjs` (oracle web).
- Preuves légères : `unreal/docs/livraison/preuves/m4-20261129/` ; complètes : `.ue-cache/travail/livraison/m4/`.

## Matrice de fin de lot

`zsh scripts/unreal/matrice.sh` sur l'arbre du lot (éditeur et paquets reconstruits) : oracles du web à jour (dont le
nouvel oracle `vehicule_sens`) ; autotest de l'analyse mémoire ; **ctest 23/23** ; **Automation Strides 84/84** (dont
`Strides.Mesure.SeaMobility` et `Strides.Mesure.VehicleSens`) ; **Shipping : 0 chaîne d'outils sur 33** (les 3 chaînes
des relevés M4 comprises ; témoin Development : présentes). 1 attente « Waiting for ZenServer » dans la matrice,
franchie (aucun blocage). Le Shipping Mac du lot ne contient pas le traceur LLM (0 symbole `FLLMTracker`).
