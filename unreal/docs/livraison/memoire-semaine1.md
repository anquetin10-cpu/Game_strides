# Lot M1 — instrumentation mémoire (semaine 1, « mesurer avant de corriger »)

Date : 28/11/2026. Branche `claude/unreal-port`, base `23a4a5ad` (tag `vert-20261128`). Aucun comportement du jeu
n'est changé : la sonde est un outil de mesure, les interrupteurs du relief sont des diagnostics hors Shipping, le
défaut reste la construction actuelle. **Aucune correction n'est faite dans ce lot** (le correctif est pour le lot
suivant, maintenant que la cause est confirmée).

Niveaux de preuve : [C] code écrit et compilé ; [M] tests moteur ; [P] paquet lancé par l'agent ; [H] validation
humaine (jamais revendiquée ici). Les mesures sont faites dans le paquet Development Mac **sans aucune entrée** (le
jeu reste sur l'écran titre, le monde est construit derrière) : ce n'est pas une partie jouée.

## 1. Ce qui a été construit

| Élément | Fichiers | Preuve |
|---|---|---|
| Sonde `StridesMemoryProbe` : une ligne CSV par seconde + une ligne par repère de phase (démarrage, moteur prêt, début et fin du monde, **chaque tuile du relief**, relief lointain, fin du relief, cheval posé, début de jeu, carte chargée, arrêt). Colonnes : `phys_footprint` et `resident_size` (task_vm_info, Mac et iOS), mémoire disponible iOS (`os_proc_available_memory`), `FPlatformMemory` (utilisé, pic, virtuel, disponible), étiquettes LLM Strides (`Strides_Terrain`, `Strides_Collision`, `Strides_Monde`, `Strides_Cheval`) et du moteur avec `-llm`, statistiques de l'allocateur (Binned3 : `TotalAllocated` = utilisé, `TotalOSAllocated` = réservé), nombre de GC, temps d'image moyen/max sur la seconde, temps jeu/rendu/GPU | `Source/StridesGrandTour/Public/StridesMemoryProbe.h`, `Private/StridesMemoryProbe.cpp`, module `StridesGrandTour.cpp`, repères dans `StridesScenery.cpp`, `StridesWorldDirector.cpp`, `StridesGameMode.cpp` | [C] [M] [P] |
| Réglages en JSON : intervalle, étiquettes LLM du moteur, seuils iPhone 13, paramètres du classement | `Content/Data/mesure/memoire.json` | [C] [M] |
| Interrupteurs de **diagnostic** (hors Shipping) : `-StridesTerrainCollision=off` (relief sans collision), `=deferred` (tuiles créées sans collision, collision activée puis cuite **une seule fois** après la dernière tuile). Sans option : mode `normal`, construction identique à avant (même appel `CreateMeshSection(..., true)` tuile par tuile) | `AStridesScenery::AddTerrainSection`, `FinishTerrainCollision` | [C] [M] [P] |
| Analyse : courbes PNG, résumé JSON, classement par passe et par configuration ; autotest sur données synthétiques (dans la matrice) | `scripts/unreal/memoire/analyse.py` (`npm run unreal:memoire-analyse`, `unreal:memoire-autotest`) | autotest OK |
| Banc de mesure du paquet (une passe, aucune entrée, relevés `footprint` du système à 30/60/120/300/590 s, priorités des fils, capture de la seule fenêtre du jeu) et campagne | `scripts/unreal/memoire/mesure-paquet.sh`, `campagne.sh` | [P] |
| Contrôle Shipping : 4 chaînes de la sonde ajoutées à `check-shipping-tools.py` | | voir § 5 |

Activation : la sonde démarre d'elle-même dans tout jeu **Development / Test / Debug hors éditeur** (utile pour la
mesure iPhone M2, où passer une option est malcommode) ; `-StridesMemProbe=0` la coupe ; `-StridesMemProbeDir=`
choisit le dossier (défaut `<Saved>/Mesure`). Dans l'éditeur elle ne démarre que par les tests. **En Shipping, tout
est inerte** (fonctions vides en ligne, aucune option ni chaîne) : la mesure iPhone se fera avec un paquet Development
ou Test, et rien de la sonde n'est utile dans le Shipping (choix du lot, à revoir seulement si Julien veut une
télémétrie mémoire en production). Coût : une ligne CSV (~400 octets) par seconde, ~1,4 Mo/heure.

Tests moteur ajoutés (Automation, 2/2 verts dans `Strides.Mesure`, voir § 5) :
- `Strides.Mesure.MemoryProbe` : réglages lus dans `memoire.json`, en-tête attendu, repère et échantillon écrits, autant
  de champs que de colonnes, `phys_footprint` > 100 Mo, mode `normal`, ligne d'arrêt.
- `Strides.Mesure.TerrainCollisionDiag` : sans option → `normal` (ligne de commande de la matrice comprise) ; sur un vrai
  `UProceduralMeshComponent` dans un monde (4 tuiles à collision + 1 section lointaine, cuisson synchrone comme le
  relief) : `normal` et `deferred` → 4 traces verticales touchent, section lointaine jamais ; `off` → aucune.

## 2. Mesures (paquet Development Mac, 1280 × 720 fenêtré, 10 min sans entrée, 2 répétitions par configuration)

Paquet : `BuildCookRun -build -skipcook -stage -pak` de l'arbre de ce lot (contenu cuit inchangé depuis la cuisson du
28/11 01:19 ; les seuls fichiers de contenu modifiés depuis sont des JSON de `Content/Data`, mis en scène sans cuisson).
12 passes de 600 s, toutes arrêtées proprement (ligne `arret`), aucun arrêt anticipé, aucun `CrashReportClient`.
Pas d'App Nap pendant les passes (0 fil à la priorité ≤ 4 sur 46-47 à 300 s). Machine chargée par d'autres
programmes (charge moyenne ≈ 23 sur 8 cœurs pendant la campagne) : les temps d'image sont indicatifs, la mémoire non.

| Configuration | Pic phys_footprint (Mo) | Plateau médian 120-600 s (Mo) | Écart entre répétitions (pic / plateau) | Construction du relief : durée / hausse | Pente du plateau |
|---|---|---|---|---|---|
| `base` (jeu tel quel) | **6 381** | **6 306** | 4 / 2,5 Mo | **29,5 s / +3 437 Mo** | 12,0 Mo/min |
| `llm` (`-llm`) | 6 404 | 6 332 | 2 / 2 Mo | 37,2 s / +3 439 Mo | 12,8 Mo/min |
| `coll-off` | 3 020 | 2 946 | 1,5 / 4 Mo | 0,04 s / +70 Mo | 10,8 Mo/min |
| `coll-off` + `-llm` | 3 047 | 2 974 | 34 / 12,5 Mo | 0,06 s / +70 Mo | 11,2 Mo/min |
| `coll-deferred` | 3 091 | 3 025 | 80 / 84 Mo | 0,51 s / +122 Mo | 11,0 Mo/min |
| `coll-deferred` + `-llm` | 3 080 | 3 023 | 14 / 13,5 Mo | 0,56 s / +120 Mo | 10,8 Mo/min |

Détail du relief en mode `base` (144 tuiles de 5 000 triangles, 768 000 triangles en tout) : 14 ms et +3,2 Mo par tuile
pour les 10 premières, **417-423 ms et +44,2 Mo par tuile pour les 10 dernières** (courbe
`preuves/m1-20261128/empreinte-relief-tuiles.png` : parabole). En `deferred`, 0,2-0,4 ms et +0,46 Mo par tuile, puis
une seule cuisson finale.

LLM (passes `-llm`, fin de passe) : `Strides_Terrain` = **3 425 Mo** en `base` (toute la construction du relief, cuisson
comprise, puisque la cuisson Chaos n'a pas d'étiquette propre), 68,8 Mo en `off`/`deferred` (géométrie de rendu seule) ;
`Strides_Collision` = **46,7 Mo** en `deferred` (la cuisson unique des 144 tuiles) ; `Strides_Monde` 4,6 Mo ;
`Strides_Cheval` 0 Mo (l'apparition du cheval n'alloue presque rien sur le fil du jeu ; ses ressources sont chargées
ailleurs : étiquette sans information, à revoir). Les colonnes `llm_total` et `llm_trackedtotal` lues par nom donnent
des valeurs absurdes (~500 000 Mo) : **inutilisables**, ignorées (lecture par `FName` d'une étiquette de synthèse, à
corriger dans la sonde au lot suivant). Les colonnes `alloc_*_calls_mb` sont des nombres d'appels divisés par 2^20,
pas des Mo : à ignorer.

Relevés du système (`footprint`, 590 s, `base-r1`, fichier versionné) : 3 823 Mo « app-specific tag 2 » (tas de
l'allocateur du moteur), 1 185 Mo `IOAccelerator (graphics)`, **1 029 Mo « Owned physical footprint (unmapped)
(graphics) »** (513 Mo à 30 s, 1 029 Mo dès 60 s, identique dans les 12 passes), 192 Mo `MALLOC_SMALL`.

## 3. Classement du pic, avec la preuve chiffrée de chaque conclusion

1. **Cause du pic de ~6,3 Go : la collision du relief, confirmée par la mesure.** Couper la collision retire 3 360 Mo
   du plateau (6 306 → 2 946 Mo) ; la cuire une seule fois en fin de construction retire 3 282 Mo (→ 3 025 Mo) avec la
   même collision (test moteur). Le coût réel d'une cuisson unique des 768 000 triangles est ~47 Mo (`Strides_Collision`)
   à ~52 Mo (hausse `deferred` − `off` : 122 − 70 Mo). Les ~3,4 Go en trop viennent donc de la cuisson tuile par tuile.
2. **Nature : rétention, pas pic transitoire ni fragmentation.** Pic − plateau = 75 Mo seulement (le pic n'est pas un
   éclat pendant le chargement : la mémoire reste prise) ; l'allocateur réservé − utilisé = 35-38 Mo (pas de
   fragmentation) ; `TotalAllocated` du moteur reste à ~3 756-3 774 Mo pendant 10 min malgré 10 GC, et ne tombe à 126 Mo
   qu'à la destruction du monde (ligne `arret` de l'essai). La hausse par tuile croît linéairement (3,2 → 44 Mo) : chaque
   nouvelle tuile recuit toutes les précédentes **et les données des cuissons intermédiaires restent vivantes** jusqu'à
   la fin du monde (≈ 52 millions de triangles cuits pour 768 000 utiles, comme l'analyse en lecture le prévoyait).
   Mécanisme exact de rétention dans le moteur (corps de collision intermédiaires gardés ?) : **à confirmer**, sans
   importance pour le correctif, qui supprime les cuissons intermédiaires.
3. **Temps de chargement** : la même cause coûte 29,5 s de construction (37 s avec LLM) contre 0,5 s en cuisson unique.
4. **Artefacts écartés** :
   - Suivi LLM : +23 Mo de pic, +26 Mo de plateau, +7,7 s de construction ; ne change aucune conclusion.
   - Tas graphiques propres au Mac : 1 029 Mo « unmapped (graphics) » constants dès 60 s (deux fois 512 Mo plus quelques
     Mo, conforme aux deux tas de 512 Mo vus à `RHIInit` par l'analyse en lecture) ; `IOAccelerator` ~1,18 Go (ressources
     GPU au niveau de qualité Mac). Leur équivalent iPhone n'est pas mesurable ici : **à confirmer au lot M2**.
   - Outils : la sonde elle-même est négligeable (pas de différence mesurable hors LLM) ; aucun outil de capture actif.
5. **Croissance lente, nouvelle constatation, cause non confirmée** : dans **toutes** les configurations, ~11 Mo/min
   pendant 10 min à l'écran titre (pente 10,0 à 13,4 Mo/min). Répartition (60 → 590 s, 12 passes) : `MALLOC_SMALL`
   (malloc du système, hors allocateur du moteur) +68 à +81 Mo, allocateur du moteur +15 à +19 Mo, empreinte +88 à
   +169 Mo. Indépendante de la collision. Sur 30 min cela ferait ~+330 Mo : à mesurer sur 30-60 min et à attribuer
   (`malloc_history` sur `MALLOC_SMALL`) avant toute correction — **à confirmer** (lot M4 ou suite de M1).

Projection iPhone, prudente : sans le surcoût de collision, le paquet Mac est à ~2,95-3,0 Go, dont ~1 Go de tas
graphiques propres au Mac et ~1,2 Go de ressources GPU au niveau Mac. Le seuil iPhone 13 (pic ≤ 1,5 Gio) **n'est pas
démontré atteignable** par ces chiffres : il faut la mesure réelle (M2). La collision du relief est en revanche
établie comme un P0 certain pour iOS (3,4 Go à elle seule).

## 4. Ce qui n'est pas fait, et pourquoi

- **Correctif** : non fait (lot M1 = mesure seulement). Correctif recommandé, chiffré par le mode `deferred` :
  activer la collision des 144 tuiles puis une seule cuisson (ou un composant par tuile) ; gain mesuré ≈ 3,28 Go et
  29 s de chargement, collision identique selon le test moteur. Décision et vérification en paquet au lot suivant.
- **Budget triangles et GPU de `claude/wip-j5-ciel`** : non mesuré. Le mesurer exige d'ouvrir les 248 `.uasset` de la
  branche dans un éditeur, donc soit de les sortir dans l'arbre principal (interdit), soit de compiler un second arbre
  (deuxième compilation lourde, interdit en parallèle et ~1 h de plus sur un poste chargé). **À confirmer en semaine 2.**
  Seul chiffre disponible, non revérifié : ~1 069 504 triangles d'architecture d'après le script de l'agent J5
  (`j5c/arch/reduc.json`), contre 118 357 en repli Nanite.
- **iPhone** : aucune mesure (M2).

## 5. Vérifications de fin de lot

Matrice complète sur l'arbre de ce lot (`scripts/unreal/matrice.sh`, 28/11 23:00-23:35) : **verte** — oracles du web à
jour ; autotest de l'analyse OK ; ctest **21/21** ; Automation Strides **79/79** (77 + les 2 tests `Strides.Mesure`),
EXIT CODE 0 ; Shipping **0 chaîne d'outils sur 26** (dont les 4 de la sonde, présentes dans le témoin Development).
Paquet Shipping lancé 60 s avec `-StridesMemProbeDir=/tmp/nope -StridesTerrainCollision=off` : il démarre, n'écrit aucun
CSV, et l'option de diagnostic est ignorée (empreinte 6 071 Mo à 60 s, donc relief construit avec sa collision).
Incidents de banc, notés pour les lots suivants :
- **L'éditeur `-nullrhi` se bloquait au démarrage** (6 blocages ce soir, 0 % de processeur ; piles : attente de tâches
  dans `InitializeShaderTypes`, ou vidage du journal dans `RunSmokeTests`). Cause constatée : **App Nap** (éditeur sans
  fenêtre, fils à la priorité 3-4) sous une charge de ~23 ; ce n'est pas le ZenServer (une seule attente « Waiting for
  ZenServer », franchie). Remède sans changer la configuration de la machine : argument `-NSAppSleepDisabled YES`
  (domaine d'arguments de NSUserDefaults, ce processus seulement), ajouté à `matrice.sh`. Ne **pas** le passer au jeu
  empaqueté : il prend « YES » pour une carte à ouvrir (constaté).
- **Le paquet Mac est sous App Sandbox** (conteneur `com.strides.equestriantour`) : ni `-abslog` ni la sonde ne peuvent
  écrire hors du conteneur. Le banc écrit dans le conteneur puis déplace les fichiers sur le disque externe.
- Captures d'écran : seule la fenêtre du jeu (`screencapture -l`), via le python autorisé du banc de partie.

Preuves versionnées (`preuves/m1-20261128/`, 664 Ko) : `empreinte-temps.png`, `empreinte-relief-tuiles.png`,
`temps-relief-tuiles.png`, `classement.md`, `llm-r1-memoire.csv`, relevés `footprint` à 590 s (`base-r1`,
`coll-deferred-r1`), capture de la fenêtre du jeu à 90 s (`base-r1`). Données complètes (12 passes : CSV, journaux du
jeu, footprint, vmmap, captures) : `.ue-cache/travail/livraison/m1/mesures/`, analyse `.ue-cache/travail/livraison/m1/analyse/`.

Reproduire : `zsh scripts/unreal/memoire/campagne.sh <StridesGrandTour.app Development> <dossier> 600 2` puis
`/usr/bin/python3 scripts/unreal/memoire/analyse.py <dossier>` (Pillow présent dans le python de macOS pour les PNG).

## 6. Correction finale 1 (29/11/2026) : collision du relief cuite une seule fois, vocabulaire du classement

**Correctif appliqué au jeu** (P0 à cause confirmée, permis par le gel) : `AStridesScenery::BuildTerrain` crée les tuiles
sans collision, puis active la collision des 144 tuiles et la cuit **une seule fois** (ancien mode de diagnostic
`deferred`, devenu le mode `normal` ; Shipping compris, puisque la sonde y renvoie `normal`). L'ancienne cuisson tuile par
tuile reste un diagnostic hors Shipping : `-StridesTerrainCollision=pertile` (`deferred` est accepté comme ancien nom du
mode du jeu). Collision identique : [M] `Strides.Mesure.TerrainCollisionDiag` (Normal et PerTile : 4 tuiles touchées,
section lointaine sans collision ; Off : aucune).

**Mesure [P]** (paquet Development reconstruit, `builds/cf1`, 10 min à l'écran titre, aucune entrée, 1 passe ; machine
chargée : charge ~25, swap ~9,3 Go utilisé, processus d'autres agents) :

| | avant (lot M1, base, 2 passes) | après (cf1, base-r1) |
|---|---|---|
| pic phys_footprint | 6 381 Mo | **3 040 Mo** |
| plateau | 6 306 Mo | **2 983 Mo** |
| construction du relief | 29,5 s / +3 437 Mo | **0,46 s / +118,6 Mo** |
| pente du plateau | ~12 Mo/min | 8,3 Mo/min (cause toujours à confirmer) |
| tas graphiques Mac (`unmapped (graphics)`, 590 s) | 1 029 Mo | 1 029 Mo |

Gain mesuré ≈ 3,3 Go et 29 s de chargement, conforme à la mesure `coll-deferred` du lot M1 (3 091 / 3 025 Mo). Une seule
passe : l'écart entre répétitions n'est pas mesuré pour cette version. Le seuil iPhone 13 (1 536 Mo) reste **non
démontré** : 2 983 Mo sur Mac, dont ~1 Go de tas graphiques propres au Mac ; mesure sur l'appareil à faire (M2, Julien).
Preuves : `preuves/cf1-20261129/memoire-*` ; données complètes `.ue-cache/travail/livraison/cf1/mesures/`.

**Vocabulaire du classement (contrôle adverse).** Le classement automatique de `analyse.py` décrit la **forme** de la
courbe d'une passe ; il appelait « rétention » une pente du plateau ≥ 2 Mo/min, alors que ce rapport appelle
« rétention » les ~3,3 Go gardés sans utilité (un plateau constant, donc un niveau stable au sens du classement). Deux
notions portaient le même nom. Désormais : classe **« croissance lente »** (pente ≥ `croissance_mo_par_min`, ancienne
classe « rétention ») et **« niveau stable »** ; « rétention » est réservé à la mémoire gardée sans utilité, établie par
différence entre configurations. Les tableaux des §2 et 3 et `preuves/m1-20261128/classement.md` gardent l'ancien nom
(lire « croissance lente » pour la colonne « classe »).
