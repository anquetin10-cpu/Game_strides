# Étape A — animations du personnage (marche à pied, cavalier monté), 28/11/2026

Base `6a821329`, branche `claude/unreal-port`. Demande de Julien du 28/11 : cavalière figée à pied (bras du même côté,
poses identiques, bassin raide), cavalier fixe sur le cheval.

## Cause (audit vérifié dans le code et à l'image)

- À pied, la cavalière jouait en boucle `Rider_idle`, une **pose montée** (mains aux rênes, pieds aux étriers) :
  `StridesRider.cpp` (BeginPlay et Dismount). Aucune locomotion à pied, aucun clip de marche. Vu en paquet j4d (AVANT) :
  `planche-avant-a-pied-marche.jpg`, `extrait-avant-a-pied.mp4` (même pose pendant 25 s, le sol défile).
- Le web anime la marche en procédural (`src/entities/human/anim.js`, `locomotion`, `lockFoot`, `plantFoot`).
- En selle, la voie A (règles de monte du web) est bien active en paquet (journal : « règles de monte en selle ») ; le
  web garde lui-même le bassin collé au siège (roulis et tangage faibles).

## Ce qui est fait

| Point | État | Preuve |
|---|---|---|
| Port de la marche du web (`StridesCore/HumanLocomotion`, pose « walk » d'`animateHuman`) | **écrit, testé ctest** : rejeu de l'oracle (anim.js inchangé, hasard remplacé par mulberry32), 3 scénarios (rigs `rider_f` et `web_classic`, 3 388 images, images de 1/60 à 1/24 s), écart max 1,6e-8 (rotation), 9,4e-9 m (articulation) | ctest « marche », `scripts/unreal/export-human-locomotion.mjs`, `unreal/core/tests/oracles/marche/` |
| Cavalière posée à pied par cette marche sur le maillage posé de la voie A | **écrit, testé moteur, joué en paquet par l'agent** | `Strides.Rider.Marche`, `Strides.Monte.EnJeu` (attentes mises à jour : à pied, maillage posé visible) ; vidéos APRÈS |
| Course à pied (5,4 m/s clavier, 7,2 m/s sprint du web, déjà dans le contrôleur) | **joué en paquet** (course seulement, voir limites) | `planche-apres-a-pied-course-*.jpg`, `extrait-apres-a-pied-course.mp4` |
| Repli silencieux en selle | **supprimé** : échec de la règle à BeginPlay ou à la montée = `Error` dans le journal | `StridesRider.cpp` |
| Écart A1 « pieds stricts » (défaut) | **écrit, testé ctest et moteur, joué en paquet** | plan.md choix 44 |
| Écart A2 « bassin vivant » (option, défaut `web`) | **écrit, testé moteur, joué en paquet** | plan.md choix 45, `Strides.Rider.BassinVivant` |
| Relevé image par image des os (`-StridesAnimLog`, hors Shipping) et analyse | **écrit** | `scripts/unreal/analyse-animlog.py` |

## Mesures

Seuils de Julien : opposition ≥ 95 % des images de marche, aucune pose figée > 0,5 s en mouvement, pied posé ≤ 2 cm.
Opposition mesurée main gauche − main droite contre **genou** gauche − genou droit (le bras gauche avance avec la cuisse
droite) ; relevée aussi avec les pieds, dont le croisement vient plus tard dans la foulée du web.

| Source | Marche : opposition (genoux / pieds) | Course : corrélation | Pose figée max | Glissement pied posé max |
|---|---|---|---|---|
| ctest, web exact (rider_f) | 95,5–96,1 % / 95,8–95,9 % | −0,50 à −0,62 | 0,033 s | **12,3–13,4 cm** |
| ctest, pieds stricts (rider_f) | 95,8–96,8 % / 90,5–91,2 % | −0,62 à −0,66 | 0,020 s | **0,83–1,28 cm** |
| moteur `Strides.Rider.Marche`, pieds stricts (déplacement continu 1,69 puis 5,4 m/s) | 97,7 % / 90,6 % | −0,52 | 0 s | 0,93 cm |
| moteur `Strides.Rider.Marche`, web exact | 98,5 % / 96,3 % | −0,41 | 0 s | 23,5 cm |
| paquet Development (build `a`, avant le correctif d'arrêt brusque), course et transitions (agent) | marche non atteinte (voir limites) | −0,53 à −0,57 | 0 s | 2,1 cm (p95 0,29 cm) sur 328 appuis |
| paquet Development du commit `1967f6ed` (build `a2`), 76 s, départs, arrêts, virages, heurts (agent) | 91,1 % / 87,2 % sur 123 images **transitoires** (accélération, freinage, heurt) | −0,55 | 0,009 s | 4,5 cm max (p95 0,42 cm) sur 160 appuis |

En selle (paquet, relevé des os, bassin par rapport au siège, amplitude verticale) : pas 3,0 cm, trot 4,4–5,2 cm, galop
4,9–5,2 cm ; tête 3,1 / 4,3–4,9 / 8,9–9,7 cm ; mains 5,2 / 7–8 / 11–12 cm. Pose figée max en selle : 0,49 s au pas
(bassin web), 0,43 s (bassin vivant). Rotation ajoutée au bassin (vivant) : 3,1° au pas, 3,9° au trot, 3,5° au galop.

Automation Strides complet : 77 tests, 77 réussis (`.ue-cache/journaux/auto-complet-183248.log`). ctest : 21 cibles sur 21.

## Limites restantes (honnêtes)

- **Marche au pas en paquet non jouée** : au clavier du web la marche demande Alt (0,25 → 1,69 m/s) ; les règles du poste
  partagé imposent des modificateurs à 0 sur chaque événement injecté, donc l'agent ne joue que la course (5,4 m/s) et
  les transitions. La marche est prouvée par ctest et par `Strides.Rider.Marche` ; **à confirmer par Julien** (Alt + ZQSD
  ou manette).
- **Saut non joué en paquet** : la touche Espace hors parcours ne fait pas sauter le cheval ; pas de parcours joué à cette
  étape. Saut couvert par les tests existants des règles de monte (`Strides.Parite.RiderRules`, O2).
- **AVANT en selle** : non enregistré séparément ; le chemin en selle avec `-StridesBassin=web` est celui d'avant (règles
  inchangées, seul le reciblage a été factorisé), les vidéos « bassinweb » valent AVANT.
- AVANT course : la capture de 25 s a échoué (0,85 s enregistrées) ; seule la vidéo AVANT « marche » (25 s, en réalité à
  la vitesse de course, Alt ignoré) existe.
- Saut d'os résiduel à l'arrêt et au départ (pas forcé du web, pied qui se repose) : ≤ 6,1 cm au-delà d'un pied en
  suspension en ctest (web exact : 22 cm). Arrêt brusque contre un mur : lissage du web 0,25 s (relevé 23 cm en paquet avant
  ce correctif, non rejoué après).
- Cavalières concurrentes de l'hippodrome (`StridesRivalHorse`) : toujours les clips cuits (pas de sellerie par concurrent).
- Bassin vivant : phase de la bascule par rapport au dos du cheval à confirmer à l'œil par Julien ; défaut `web`.
- En paquet, sur les images transitoires (départ, freinage, heurt d'un mur : la vitesse traverse 0,5 à 2,2 m/s en
  quelques images), l'opposition mesurée est de 91 % (genoux) : sous le seuil de 95 %, **non atteint en paquet** ; la marche
  établie n'a pas pu être jouée (voir plus haut). Saut d'os de 25 cm relevé sur une image de 159 ms (à-coup du jeu) avec
  heurt (5,4 → 0,4 m/s). Glissement max 4,5 cm sur un appui (p95 0,42 cm) : au-dessus de 2 cm en transitoire.
- Shipping du commit : 0 des 22 chaînes d'outils (dont `StridesAnimLog=`, `StridesPieds=`, `StridesBassin=`) présentes,
  toutes présentes en Development (`.ue-cache/travail/livraison/builds/a2/check-shipping-tools.txt`).
- Images par seconde des vidéos : 29,5 à 32 (mesuré par ffprobe).
