# Lot S5 — Paris comme pilote de streaming (semaine 2, mesure d'abord)

30/11/2026, base `b7da6f28`. Sans World Partition, sans réduire l'ambition graphique, sans fonction nouvelle (gel).
Niveaux de preuve : [C] code écrit et compilé, [M] test moteur, [P] paquet joué par l'agent (ici : scénario rejoué,
**aucune entrée injectée au niveau macOS**), [H] validation humaine (aucune revendiquée).

## Conclusion

**Paris n'est pas un candidat au streaming aujourd'hui : il ne charge rien et ne coûte presque rien.** La condition du
mandat pour écrire un chargement/déchargement (« Paris référencé en dur et retenu ») n'est pas remplie : aucune ressource
propre à Paris n'existe, la zone est construite en blocs procéduraux à chaque partie, pour environ 1,7 Mo et 8 ms dans le
paquet. **Aucun code de streaming n'a été écrit** ; le plan chiffré ci-dessous dit quand il le deviendra.

## Inventaire (lecture du code et comptes mesurés)

| Ce qui fait Paris | Où | Ressources chargées | Compte mesuré |
|---|---|---|---|
| Arène (dalle, parvis, salle, piste, lice, tribunes, paddock, tentes, parking) | `AStridesParisVenue::Build`, appelé par `AStridesWorldDirector::BuildWorld` à chaque partie | `/Engine/BasicShapes/Cube` et `BasicShapeMaterial` (moteur, partagés avec tout le monde du jeu), par `LoadObject` | 76 blocs, 76 matériaux dynamiques, 8 lumières ponctuelles sans ombre |
| Obstacles du Sprint, du Grand Prix et du paddock | `AStridesCourse::BuildParis` | pièces d'obstacle communes à tous les parcours | 18 obstacles (7 + 9 + 2) |
| Collisions de la salle pour le cheval | `AStridesCourse::RebuildColliders` (boîtes du cœur) | aucune | boîtes en mémoire du cœur |
| Relief aplani sous la dalle | `AStridesScenery` (fonction de hauteur du relief commun) | aucune (même maillage de relief) | 0 objet propre |
| Données | `Content/Data/paris_gp.json` | 1 fichier JSON lu au démarrage | — |

Aucune texture, aucun maillage, aucun niveau, aucun `uasset` propre à Paris (`find Content -iname '*paris*'` : seul
`paris_gp.json`). Rien n'est donc « référencé en dur » au sens d'un chargement de paquet.

## Mesures

### [M] Test moteur `Strides.Mesure.ParisInventaire` (éditeur `-nullrhi`, sans GPU)

Construit l'arène et les 18 obstacles dans un monde de test, compte, détruit, passe le ramasse-miettes ; 3 cycles.
Journal : `preuves/s5-20261130/automation-paris-inventaire.txt`.

| Cycle | Arène | 18 obstacles | Objets créés | Mémoire du processus à la construction | Après destruction + GC |
|---|---|---|---|---|---|
| 1 | 18,7 ms | 51,7 ms (premier chargement des pièces) | 340 (142 composants de maillage, 76 matériaux, 8 lumières) | +0,2 Mo | +0,3 Mo |
| 2 | 2,7 ms | 2,0 ms | 340 | +0,3 Mo | +0,3 Mo (cumul +0,7 Mo) |
| 3 | 2,8 ms | 2,0 ms | 340 | +0,2 Mo | +0,2 Mo (cumul +0,9 Mo) |

Libération : **0 objet de Paris vivant** après destruction et ramasse-miettes, comptes de composants et de matériaux
revenus au départ, à chaque cycle. Le cumul de +0,9 Mo sur 3 cycles est sous la résolution du relevé (bruit de
l'éditeur) ; il n'est pas attribué.

### [P] Paquet Mac Development, scénario `s5-paris-zone`, 3 exécutions

`-llm -StridesMemProbe`, pas fixe 1/30 s, banc `scripts/unreal/memoire/mesure-paquet.sh` (SCENARIO=s5-paris-zone),
analyse `scripts/unreal/memoire/paris-zone.py`. Le cheval part 135 m à l'ouest de la zone de Paris (`site.bounds` : x 3785
à 4072, z −92 à 92), longe la salle par le nord au galop (8 m/s) et sort à l'est : 20 s avant, 36 s dans la zone, 24 s
après. Rejeu identique 3 fois sur 3 (`compare.py` : écart physique 0, journal identique image par image).

| Mesure | Exéc. 1 | Exéc. 2 | Exéc. 3 |
|---|---|---|---|
| Construction de l'arène (repères `paris_arene_*`) | 4 ms, +1,0 Mo | 4 ms, +1,1 Mo | 5 ms, +1,1 Mo |
| Construction des 18 obstacles (`paris_obstacles_*`) | 4 ms, +0,7 Mo | 4 ms, +0,6 Mo | 3 ms, +0,6 Mo |
| LLM `Strides_Monde` pendant ces deux constructions | +0,21 Mo | +0,21 Mo | +0,22 Mo |
| phys_footprint à la fin du segment « avant » | 3 044,3 Mo | 3 044,6 Mo | 3 044,3 Mo |
| Écart à l'entrée (fin « dans » − fin « avant ») | +7,7 Mo | +8,8 Mo | +3,8 Mo |
| **Retenu après la sortie** (fin « après » − fin « avant ») | **−9,9 Mo** | **+10,6 Mo** | **−7,2 Mo** |
| Temps jeu / rendu / GPU, médianes avant | 2,6 / 22,8 / 22,1 ms | 2,4 / 22,4 / 22,3 ms | 2,5 / 23,0 / 22,1 ms |
| idem dans la zone | 2,5 / 22,6 / 22,2 ms | 2,5 / 22,4 / 22,1 ms | 2,6 / 22,1 / 22,2 ms |
| idem après | 2,7 / 21,2 / 21,4 ms | 2,6 / 21,3 / 20,8 ms | 2,3 / 20,6 / 21,0 ms |

Lecture : l'écart « retenu » change de signe d'une exécution à l'autre (−9,9 ; +10,6 ; −7,2 Mo) et reste dans
l'amplitude de la mémoire pendant un même segment (30 à 50 Mo entre le minimum et le maximum) : **c'est du bruit, pas une
rétention.** Le seuil du mandat (≤ 20 Mo retenus après la sortie) est tenu de toute façon : tout Paris pèse ~1,7 Mo.
Le GPU ne change pas en entrant dans la zone (22 ms). Le temps d'image moyen de la sonde n'est pas utilisable ici (pas
fixe : 33,33 ms par construction) ; ce sont les temps du jeu, du rendu et du GPU qui comptent.

Limites : Mac seulement (iPhone et iPad à confirmer, report de Julien) ; la zone est traversée au nord de la salle, pas
dans l'arène (le cœur ne charge rien de plus à l'intérieur, mais le coût de rendu vu de la piste n'est pas mesuré) ; la
colonne `llm_total_mb` de la sonde affiche ~507 000 Mo en valeur absolue (écarts cohérents) : unité ou étiquette du
moteur à confirmer, non utilisée ici.

## Décision

Aucun chargement/déchargement écrit pour Paris : il n'y a rien à charger, et décharger 1,7 Mo pour un risque de régression
sur `Strides.Events.Paris` (obstacles portés par l'acteur du parcours, collisions du cœur) n'a pas de rapport coût/bénéfice.
Le plus petit changement possible est donc **aucun** changement du jeu ; seuls des repères de mesure et un test ont été
ajoutés.

## Plan chiffré (quand Paris deviendra un vrai candidat)

Déclencheur : la silhouette provisoire de Paris (choix n° 35 : blocs aux cotes du web) est remplacée par de vrais
maillages et textures (toit, projecteurs, écrans, public), ou la mesure d'une zone dépasse ~50 Mo sur iPhone.

1. **Données** (½ jour) : `Content/Data/streaming.json` — zones (Paris : `site.bounds` + marge), rayon d'entrée et de
   sortie avec hystérésis, liste de chemins d'actifs en `TSoftObjectPtr` (chaînes), seuil de rétention 20 Mo.
2. **Sous-système** (1 jour) : `UStridesZoneStreamer` (C++), distance du joueur à chaque zone ; à l'entrée,
   `FStreamableManager::RequestAsyncLoad` des actifs de la zone puis construction ; à la sortie, destruction de l'acteur
   de décor et libération du `FStreamableHandle`. Logique de décision (hystérésis, état) dans `StridesCore`, testée par
   ctest.
3. **Séparer décor et jeu** (½ jour) : l'acteur d'arène est seul déchargé ; les obstacles de Paris et les collisions du
   cœur restent permanents (déroulé de la mission et tests `Strides.Events.Paris` inchangés).
4. **Tests et mesure** (1 jour) : Automation (entrée, sortie, 0 objet vivant après GC, réentrée), scénario `s5-paris-zone`
   rejoué 3 fois avant/après en paquet avec les repères `paris_*`, puis iPhone (M2) avec `-StridesMemProbe`.

Total estimé : ~3 jours, à ne lancer qu'après le déclencheur (le gel jusqu'au 26/12 n'est pas en cause : ce n'est pas une
fonction pour le joueur, mais il n'y a aujourd'hui rien à gagner).

## Changements de ce lot

- [C][M] Repères de la sonde `paris_arene_debut/fin` (`StridesWorldDirector.cpp`) et `paris_obstacles_debut/fin`
  (`StridesCourseParis.cpp`) ; repère `scenario` toutes les 30 images dans l'exécuteur de scénario (hors Shipping).
  Inertes sans `-StridesMemProbe`, fonctions vides en Shipping ; `check-shipping-tools.py` cherche `paris_arene_debut`
  et `paris_obstacles_debut` (0 attendu en Shipping).
- [M] Automation `Strides.Mesure.ParisInventaire` ; `s5-paris-zone` ajouté aux fichiers livrés vérifiés (ctest
  `scenario`, `Strides.Scenario.RunnerFiles`).
- Scénario `Content/Data/scenarios/s5-paris-zone.json`, analyse `scripts/unreal/memoire/paris-zone.py`.
- Aucun changement de règle, de physique, d'affichage ni du jeu web.

Preuves légères : `preuves/s5-20261130/` ; complètes (CSV de la sonde, journaux, relevés footprint) :
`.ue-cache/travail/livraison/preuves/s5-20261130/`.

Observation P3, non traitée : dans l'éditeur (`-game`), chaque bloc de l'arène produit l'avertissement « AttachTo: Root is
not static, cannot attach » (blocs statiques sous une racine mobile) ; absent du journal du paquet ; rendu correct.
