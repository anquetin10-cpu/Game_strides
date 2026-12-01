# Scénarios déterministes (lot M3, 29/11/2026)

Outil de développement **absent du Shipping** (`STRIDES_SCENARIO` = `!UE_BUILD_SHIPPING`, contrôlé par
`scripts/unreal/check-shipping-tools.py` : chaînes `StridesScenario=`, `StridesScenarioRecord`, `Strides scénario`,
`strides_scenario`). Ce n'est ni l'autopilote (F8) ni une partie jouée : c'est un rejeu d'entrées horodatées, pour
reproduire un défaut à l'identique et prouver qu'une boucle de jeu arrive au bout.

## Format (`Content/Data/scenarios/<id>.json`, lu par `StridesCore/Scenario`)

| Champ | Sens |
|---|---|
| `schema` | `strides.scenario/1` |
| `id`, `doc`, `recordedBy` | nom, description, provenance des entrées (écrit à la main, ou enregistré par le guide) |
| `seed` | graine (`FMath::RandInit`, `SRandInit`) |
| `dt` | pas de temps fixe (1/30 s) ; t = image × dt |
| `maxFrames` | images au plus |
| `stop`, `endWait` | arrêt : `result` (bilan ouvert), `quit` (bilan quitté, épreuve finie), `frames` ; images jouées ensuite |
| `start` | condition de départ, **la seule pose** : `pole-post` = partie neuve dans l'emplacement `strides_scenario` (jamais `strides_main`), sauvegarde automatique coupée, réglages d'une sauvegarde neuve, cavalier en selle, cheval à l'arrêt en (x, z) au cap h (repère du web) |
| `tolerance` | tolérance de la physique de l'état final (`pos` m, `heading` rad, `speed` m/s) |
| `inputs` | `[image, code de touche du web, 1 appui / 0 relâché]` |

Chaque entrée est passée, au début de son image et avant les commandes du contrôleur (`AddTickPrerequisiteActor`), à
`AStridesPlayerController::FeedKey` : le point d'entrée où le préprocesseur Slate du jeu envoie le clavier. Aucune
téléportation, aucun `PlaceAt` après le départ, aucun autopilote.

## Lancement

```
UnrealEditor <uproject> -game -StridesScenario=j4-prix-strides -StridesScenarioOut=<dossier> -StridesScenarioRun=<n> \
  -StridesScenarioQuit -UseFixedTimeStep -FPS=30 -windowed -resx=1280 -resy=720 -nosound
```
(paquet Development : mêmes options après `open -n <app> --args`.)

**Pas fixe** : `-UseFixedTimeStep -FPS=30` est obligatoire. Mesuré le 29/11 : le pas réglé en cours de partie par
`FApp::SetUseFixedTimeStep` reste sans effet (pas du moteur de 0,0218 à 0,0269 s, exécution non reproductible) ; avec
l'option de ligne de commande, 2 189 images sur 2 189 au pas de 0,033333 s. L'exécuteur compte et signale toute image hors
du pas (« exécution NON déterministe »).

Sorties : `<id>-<n>.csv` (une ligne par image : position, cap, vitesse, cadence, saut, refus en cours, freinage, cabré,
allure, étape de l'épreuve, obstacle attendu, départ, arrivée, élimination, points, refus, obstacle le plus proche avec
position locale s / u, nez, distance, dedans, contacts du monde cumulés, événements du cheval et des obstacles, touches
passées, pas du moteur), `<id>-<n>.final.json` (état final), lignes « Strides scénario : … » au journal du jeu, dont
« cheval contre l'obstacle … » (détecteur : 5 s à moins de 1 m de la boîte d'un obstacle sans avancer de 1 m, cadence
retenue non nulle). Comparaison de plusieurs exécutions : `python3 scripts/unreal/scenario/compare.py <scénario> <dossier>`.

`-StridesScenarioRecord` : **outil d'écriture, pas une preuve**. Un guide en boucle fermée (tracé vert du parcours à 6 m
devant, cadence 6,2 m/s, 7 avant un oxer, SAUT quand la marge prévue de la zone « bonne » commence à baisser, Entrée sur
les cartes, bilan 3 s puis « Quitter l'épreuve ») choisit les touches, les passe par le même `FeedKey` et écrit
`<id>.recorded.json`. Le scénario livré `j4-prix-strides.json` en est issu ; sa preuve est son rejeu sans guide.

## Égalité et tolérance

Cœur (étape, départ, arrivée, élimination, points, refus, pénalités de temps, obstacle attendu, manche, chrono à la
milliseconde, bilan, récompense, crédits, réputation, record, épisodes contre un obstacle, journal des obstacles, images) :
**égalité stricte**. Physique (x, z, cap, vitesse) : tolérance du scénario (0,05 m, 0,01 rad, 0,05 m/s). La simulation du
cheval est celle du cœur (`csoHorseStep`, `horseCollide`, `csoFencesUpdateHorse`), sans Chaos : la tolérance est une
marge écrite, l'écart mesuré figure dans le rapport du lot M3 (`plan.md`).

## Scénarios livrés

- `j4-prix-strides` : Prix STRIDES de bout en bout (poteau, E, présentation, Entrée en piste, cloche, départ, 8 obstacles
  dont deux doubles, arrivée, bilan, Quitter l'épreuve).
- `j4-p1-6b` : reproduction du P1 de l'étape P (oxer 6B abordé à rebours à l'entrée en piste ; 30 s sans toucher, gauche
  10 s, cadence réduite, gauche 10 s, avant 2 s).
- `j4-s3-mur5` (lot S3) : reproduction du P1 « arrêté contre le mur 5 » de l'étape P (mur 5 abordé à rebours par le sud,
  presque parallèlement ; refus non compté, cadence gardée : boucle de cabrés ; rien jusqu'à l'image 1000, puis comme
  `j4-p1-6b`).
- `j4-s3-vertical1` (lot S3) : reproduction du « nez entre les barres de l'obstacle 1 » (vertical abordé de face sans SAUT ;
  refus compté, arrêt ; rien 10 s, puis gauche 4 s et avant 2 s).
- `s5-paris-zone` (lot S5) : traversée de la zone de Paris au galop, au nord de la salle, d'ouest en est (mesure du pilote
  de streaming avec `-StridesMemProbe` : repère « scenario » toutes les 30 images ; `streaming-paris.md`).

Tests : ctest `scenario` (format, curseur, enregistreur, état final, détecteur, boucle de refus mesurée dans le cœur, fichiers
livrés, rejeu dans le cœur de `j4-s3-mur5` et `j4-s3-vertical1`), Automation `Strides.Scenario.RunnerFiles`, `Strides.Scenario.RunnerReplay`, `Strides.Scenario.RefusAReboursCadence`.

Limite : les fichiers `Content/Data/scenarios/*.json` sont mis en scène avec `Content/Data` dans tous les paquets, Shipping
compris (données inertes : rien ne les lit sans l'exécuteur, absent du Shipping).
