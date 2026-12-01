# Endurance Mac mesurée — semaine 3, lot T1 (30/11/2026)

Base : `458b0926` (fin de semaine 2). Lot de **mesure seulement** : aucun code du jeu modifié, aucun correctif.
Preuves légères : `preuves/t1-20261130/` ; complètes : `.ue-cache/travail/livraison/t1/` (sessions, traces Instruments,
attribution) et paquets `.ue-cache/travail/livraison/builds/t1/`.

Niveaux de preuve : [C] code écrit et compilé, [M] tests moteur, [P] paquet lancé et mesuré par l'agent, [H] validation
humaine (jamais revendiquée ici).

## Résumé

| Critère (seuil du plan, iPhone 13, donné pour référence sur Mac) | Mesuré sur le Mac mini | Niveau | Statut |
|---|---|---|---|
| 0 plantage / fermeture sur 30 min | **0 sur 4 sessions de 30 min** (2 Development, 2 Shipping) et 5 essais courts ; aucun `.ips` nouveau, aucun `CrashReportClient` lié au jeu, arrêt par le banc (code 0) | [P] | atteint |
| Au moins 2 sessions de 30 min **en jeu** | Development : **2 × 30 min en jeu** (Prix STRIDES rejoué en boucle, 28 arrivées identiques par session). Shipping : **2 × 30 min à l'écran titre** (survol de Deauville), **pas en jeu** : entrées bloquées par une fenêtre système (voir Blocage) | [P] | partiel |
| i/s moyen ≥ 30 | Development en jeu : 32,4 et 33,4 i/s (journal, moyenne par minute) ; 32,1 i/s (Instruments, 1 fenêtre). Shipping titre : 36,7 i/s (Instruments, 2 fenêtres de 12 s) | [P] | atteint (Mac) |
| p95 ≤ 33,3 ms | Development en jeu 48,9 ms ; Shipping titre 48,1 ms (Instruments, échantillons) | [P] | **non atteint** sur Mac (P2, cause non prouvée) |
| p99 ≤ 50 ms | Development en jeu 192,9 ms ; Shipping titre 85,2 ms | [P] | **non atteint** sur Mac (P2, cause non prouvée) |
| Pic mémoire (phys_footprint ≤ 1,5 Gio, marge ≥ 400 Mo) | Shipping titre 2 959 Mo ; Development en jeu 3 537 Mo (sans Instruments) | [P] | non comparable (rendu SM6 de bureau, fenêtre Retina) ; à mesurer sur iPhone |
| Pente mémoire (stable) | Shipping titre **2,28 Mo/min** ; Development en jeu **12,1 Mo/min** (sans Instruments) | [P] | connu (S1 : RHI Metal du moteur), aucun correctif |
| Zone libérée ≤ 20 Mo retenus | Par boucle du Prix STRIDES : médiane **13,2 Mo** (= pente du moteur × 1 min de boucle), rien de plus | [P] | atteint au sens du seuil ; voir § Mémoire |
| Batterie | Mac mini sur secteur : **condition sans objet** sur ce poste (seuil iPhone) | — | sans objet |
| Reconnexion HDMI | **Aucune** pendant les 4 sessions (`pmset` : aucun événement d'affichage ; journaux Development : 0 `Viewport Size Mismatch`) : rien à exclure | [P] | — |

## Paquets

- **Shipping** et **Development** Mac reconstruits sur `458b0926` (`RunUAT BuildCookRun -build -skipcook -stage -pak`,
  comme les lots S1 à S5 : contenu cuit le 28/11 à 01:19, aucun `.uasset`/`.umap` ni configuration Mac changé depuis ;
  seules les données JSON non cuites ont bougé). Shipping 14:24, code 0 ; Development 14:40, code 0 au 2e essai
  (1er essai : `fatal error: cannot open file …/AnimCurveMetadata.h: Operation not permitted`, fichier du moteur lisible
  juste après : accès refusé passager du disque externe, non reproduit).
- `check-shipping-tools.py` : **0 chaîne d'outils sur 45** dans le Shipping.

## Méthode

- Banc `scripts/unreal/mesure/endurance.sh` (nouveau, mesure seulement) au-dessus de `memoire/mesure-paquet.sh` :
  binaire lancé directement, fenêtre 1280 × 720 points (2560 × 1504 pixels Retina), un seul paquet à la fois,
  `footprint` toutes les 60 s, `vmmap --summary` toutes les 600 s, charge du poste toutes les 60 s (`charge.txt`),
  lignes `pmset` d'affichage de la période.
- **Development en jeu** : `-StridesScenario=j4-prix-strides -StridesScenarioLoop` (outil hors Shipping, emplacement
  `strides_scenario`, jamais la sauvegarde du joueur), pas fixe `-UseFixedTimeStep -FPS=30`, sonde `-StridesMemProbe`.
  Attention : en pas fixe, la sonde écrit le temps **simulé** (30 images et 33,3 ms à chaque seconde, constaté) ; elle
  ne sert pas au temps d'image. Le temps d'image réel vient du journal du jeu (`images-journal.py`, par minute) et
  d'Instruments.
- **Shipping** (aucun outil dans le jeu) : mesure **externe** seulement. Mémoire : `footprint`/`vmmap`. Temps d'image :
  Instruments gratuit de Xcode, instrument « Metal Application » attaché au pid du jeu, table
  `ca-client-present-request` (une ligne par présentation d'un `CAMetalDrawable` du jeu), extraite par
  `scripts/unreal/mesure/xctrace-images.py` ; bilan par `scripts/unreal/mesure/endurance.py`.
  Les modèles « Game Performance » (enregistrement fenêtré de 5 s : 9 présentations retenues), « Game Performance
  Overview » (tables par image vides), « Display », « Frame Lifetimes / Hitches » (échanges de l'écran entier, pas du
  processus) ont été essayés et écartés (essais `essai-*`).
- **Sauvegarde de Julien** : pendant les sessions Shipping, `strides_main.sav` copiée puis rendue non modifiable
  (`chflags uchg`) ; md5 `8d46a855…` identique avant et après les deux sessions, drapeau retiré (banc.log).
- Partie Shipping : plan d'entrées (`joueur-sur.py`, entrées au **seul pid du jeu** par `CGEventPostToPid`, garde avant
  chaque rafale, modificateurs à 0) prêt et lancé dans les deux sessions ; **aucune entrée n'est partie** (garde).

## Sessions

| Session | Paquet, contenu | Durée | Instruments | Pic | Pente (≥ 120 s) | i/s | p50 / p95 / p99 (ms) | Charge du poste (moy. 1 min) |
|---|---|---|---|---|---|---|---|---|
| `dev-scenario-r1` | Development, Prix STRIDES en boucle, 28 arrivées identiques (2 049 images, 16 pts, 55,133 s, « 15e place ») | 1 800 s | 3 fenêtres de 30 s (1 exploitable après 120 s : 1 040 images) | 3 765 Mo | **19,2 Mo/min** | 32,1 (Instr.) ; journal 32,4 | 25,9 / 48,9 / 192,9 | 15,4 |
| `dev-scenario-r2` | Development, idem, 28 arrivées | 1 800 s | aucun | 3 537 Mo | **12,1 Mo/min** (13,4 après 300 s) | journal 33,4 (min. 23,0) | — | 15,0 |
| `ship-r1` | Shipping, écran titre (aucune entrée : garde) | 1 800 s | aucun | 2 959 Mo | **2,28 Mo/min** | — | — | 13,6 |
| `ship-r2` | Shipping, écran titre (aucune entrée : garde) | 1 800 s | 3 fenêtres de 10 s (2 exploitables : 878 images) | 3 060 Mo | 5,01 Mo/min | 36,7 (Instr.) | 24,5 / 48,1 / 85,2 | 14,0 |

Swap du poste pendant les sessions : 9,4 à 14,2 Go (autres programmes) ; un seul paquet du jeu à la fois, jamais
d'éditeur en parallèle. Aucune App Nap (priorités des fils relevées : pas de majorité à 4).

## Mémoire

- **Pente sans Instruments** : Shipping titre 2,28 Mo/min (S1 : 2,2) ; Development en jeu 12,1 Mo/min (S1 : 12,6).
  Attribution `analyse.py --attribution` : 1re catégorie `MALLOC_SMALL` dans les quatre sessions (Development
  r2 : 8,7 Mo/min), cohérent avec le lot S1 (objets Objective-C du RHI Metal d'Unreal 5.8.4 jamais libérés, plus
  l'allocateur du moteur). **Aucune nouvelle cause, aucune pile du jeu : aucun correctif** (consigne).
- **Instruments gonfle la pente** : avec « Metal Application » attaché, +7 Mo/min en Development (19,2 contre 12,1) et
  +2,7 Mo/min en Shipping (5,0 contre 2,3) : les sessions avec Instruments ne servent pas à la pente mémoire.
- **Retenu après sortie de zone** : la boucle du Prix STRIDES (piste du Pôle, ~58 s) laisse une médiane de **13,2 Mo**
  par boucle à partir de la 3e (29 boucles, `dev-scenario-r2`), soit la pente du moteur sur une boucle : aucune
  rétention propre au parcours mesurable. Paris : mesuré au lot S5 (bruit ±10 Mo). Une paire de pointes ±287 Mo d'une
  boucle à l'autre (transitoire, revenue) est notée, non expliquée.
- **Pic** : 2,9 à 3,8 Go sur Mac (rendu SM6, fenêtre Retina 2560 × 1504) : sans rapport avec le budget iPhone de
  1,5 Gio, qui reste à mesurer sur l'appareil (lot M2, reporté par Julien).

## Temps d'image

- Moyenne ≥ 30 i/s partout. Les centiles hauts dépassent les seuils iPhone sur ce Mac : p95 ≈ 48 ms, p99 85 à 193 ms.
- **Cause non prouvée, aucun correctif.** Facteurs de mesure confirmés : (1) le poste est chargé par d'autres
  programmes pendant toutes les sessions (charge moyenne 13,6 à 15,4 ; deux navigateurs et l'application de bureau à
  ~100 % de CPU, `charge.txt`) ; (2) Instruments lui-même : le traitement d'une fenêtre de 30 s dure ~7,5 min pendant
  que le jeu tourne ; mais des minutes à 22-27 i/s (contre 34-37 i/s ailleurs) apparaissent **aussi sans Instruments**
  (`dev-scenario-r2` : 25,6 ; 23,4 ; 27,2 ; 23,1 i/s ; `ips-journal-par-minute.txt`), donc les chutes ne lui sont pas
  imputables seul ; leur cause (poste, moteur ou jeu) n'est pas établie ; (3) l'échantillon est court (2 fenêtres de 10 à
  30 s par session). Le p99 de Development est aussi celui d'un paquet Development avec étiquettes Metal.
- Classement : **P2** (saccades visibles, jeu jouable), sur Mac seulement et sous charge ; à remesurer sur un poste
  au repos ou, mieux, sur iPhone (le seuil vise l'iPhone 13).

## Écarts classés

| Priorité | Écart | Preuve | Décision |
|---|---|---|---|
| P2 | p95/p99 du temps d'image au-dessus des seuils iPhone sur Mac (≈ 48 ms / 85 à 193 ms) | `bilan.json` de `dev-scenario-r1`, `ship-r2` ; `intervalles.csv` | cause non prouvée (poste chargé, Instruments) : à confirmer, aucun correctif |
| P2 (connu S1) | Croissance mémoire lente : 12,1 Mo/min Development en jeu, 2,28 Mo/min Shipping | `bilan.json`, `attribution.md` | moteur (RHI Metal 5.8.4), pas le jeu : aucun correctif |
| P3 (outil) | `xctrace record` reste bloqué (« ending recording », 0 % CPU) au 3e enregistrement d'une session, 2 fois sur 2 | `xctrace.log` | banc : arrêt de SON xctrace 10 min après la fin du jeu ; hors jeu |
| — | Aucun plantage, aucune fermeture, aucune chute HDMI | `banc.log`, `pmset` | — |

## Blocage

- **Parties Shipping en jeu non jouées** : deux fenêtres `UserNotificationCenter` (304 × 334, couche 8) sont affichées
  sans interruption de 14:42 au moins jusqu'à la fin du lot ; la garde du poste partagé refuse alors toute entrée.
  Aucune fenêtre touchée ; sonde toutes les 10 min environ (14:42, 15:15, 15:52, 16:02, 16:12, 16:21, 16:34-17:03 en
  continu par la garde, 17:04-17:44 idem, 17:46, 17:55). Le plan d'entrées est prêt
  (`.ue-cache/travail/livraison/t1/outils/plan-endurance.txt`) : `PROTEGE=1 PLAN=… zsh scripts/unreal/mesure/endurance.sh
  <Shipping.app> <dossier> ship-jeu-r1 1800`. **Session Shipping en jeu : à confirmer.**
- Jeu à la main par Julien : à confirmer [H].

## Changé

- `scripts/unreal/mesure/endurance.sh` (banc), `endurance.py` (bilan), `xctrace-images.py` (temps d'image externe) ;
  `scripts/unreal/partie-manuelle/joueur-sur.py` : `STRIDES_PID` (le Shipping s'appelle
  `StridesGrandTour-Mac-Shipping`, introuvable par `pgrep -x StridesGrandTour`, vérification que le pid est le jeu)
  et `STRIDES_PATIENCE`. Outils de mesure hors du jeu ; aucun fichier du jeu, aucune donnée, aucun réglage changé.
- Parité web : `git diff --quiet HEAD -- src public tests` vrai.

## Matrice (arbre du commit, Shipping reconstruit sur ce même arbre)

`zsh scripts/unreal/matrice.sh` : oracles à jour ; autotest de l'analyse mémoire OK ; ctest **23 / 23** ; Automation
`Strides` **87 / 87** (0 échec) ; Shipping **0 chaîne d'outils sur 45** ; « matrice verte » (`.ue-cache/travail/livraison/t1/matrice/matrice.log`).

## Lot T4b — taux d'arrivée du pilote v5 et Shipping en jeu (30/11 au 01/12/2026, base `07b212af`)

Lot de **mesure seulement** : aucun code du jeu modifié. Paquets du lot T3b (`builds/t3b`, construits à 22:45 et 22:58
sur l'arbre de `07b212af` ; dernières sources modifiées à 22:17). Preuves légères : `preuves/t4b-20261130/` ; complètes :
`.ue-cache/travail/livraison/t4b/` (série, sessions, matrice). Toutes les entrées sont **injectées par l'agent** au seul
pid du jeu (`CGEventPostToPid`, garde avant chaque rafale, modificateurs à 0 sauf Alt) ; aucune console, ni F8, ni
autopilote, ni `-StridesScenario`. La partie à la main par Julien reste **à confirmer [H]**.

Poste pendant tout le lot : SSD interne **43 Go libres** (`/System/Volumes/Data`, avant et après chaque étape), disque
externe 471 à 476 Go ; swap **8,6 à 8,8 Go** (au-dessus du seuil de 8 Go : **pas d'Instruments**, un seul processus lourd
à la fois) ; charge moyenne sur 1 min **11,2 à 16,2** (deux navigateurs et l'application de bureau à ~100 % de CPU chacun,
`charge.txt`). Aucune fenêtre système : la garde a accepté toutes les rafales (0 attente). Aucun rapport de plantage
nouveau (`DiagnosticReports` : dernier `.ips` à 21:13 le 30/11, avant le lot). Sauvegarde de Julien : md5 `8d46a855…`
identique avant, pendant (après chaque partie) et après le lot.

### (1) Taux d'arrivée au Prix STRIDES, pilote v5 — [P]

`serie-t4.sh` (pilote `pilote-t4.py`, plan `plan-t4.txt`), paquet Development `builds/t3b` (option nouvelle
`STRIDES_PAQUET` de `relancer-t4.sh`, défaut inchangé `builds/t1`), sauvegarde de l'étape P (en selle près du Pôle), `-llm`.

| Partie | Résultat (journal du jeu) | Passages nets / fautes / refus dans l'épreuve | Chrono (bilan − 4 × fautes) | Charge 1 min début → fin |
|---|---|---|---|---|
| 1 | **arrivée**, « 15e place » | 6 / 4 / 0 | 58,21 s (lu aussi sur la carte de bilan) | 11,2 → 14,9 |
| 2 | **arrivée**, « 15e place » | 6 / 4 / 0 | 58,55 s | 14,3 → 15,0 |
| 3 | **arrivée**, « 15e place » | 6 / 4 / 0 | 58,37 s | 15,0 → 14,8 |
| 4 | **arrivée**, « 15e place » | 4 / 6 / 0 | 58,47 s | 14,8 → 14,1 |
| 5 | **arrivée**, « 15e place » | 5 / 5 / 0 | 58,93 s | 14,1 → 14,9 |
| 6 | **arrivée**, « 15e place » | 5 / 5 / 0 | 58,89 s | 14,9 → 16,2 |

- **Taux d'arrivée : 6 sur 6** (référence v3 : 4 sur 5). Aucune élimination, aucun abandon du pilote, 10 appuis SAUT par
  partie, lancement → bilan 77,3 à 78,0 s.
- **Ce que la série ne prouve pas** : les mécanismes propres au v5 n'ont **jamais servi** (relevé figé 0 fois, 0 reprise
  sur refus, 0 reprise sur arrêt) : aucun refus dans l'épreuve. Les 2 à 5 « obstacle:refusal » comptés par `serie-t4.sh`
  sont tous **avant** le lancement de l'épreuve (cheval placé contre l'oxer 6B par la sauvegarde, dégagement du plan) :
  ils ne comptent pas. Le gain sur le v3 n'est donc pas attribuable au v5 ; il est compatible avec le dégagement du plan
  cf2 et un poste moins chargé que lors de l'échec v3 (charge ~26). « fin None » au journal du pilote : la commande
  `course` s'arrête au bout du tracé, 2 s avant l'écriture du bilan, lu ensuite par `until_log_plan` (attendu).
- Le score enregistré (`meilleur temps cso_train`, 74,21 à 82,47 s) = chrono + fautes, comme `activities.js:113-127` :
  conforme ; il est écrit dans la copie de la sauvegarde de l'étape P, jamais dans celle de Julien.
- **Temps d'image du jeu pendant la série** (colonne `dt` du relevé `-StridesAnimLog`, Development, vidéo de la fenêtre
  enregistrée pendant la course, 50 404 images) : **37,4 i/s, p50 25,0 ms, p95 32,0 ms, p99 55,8 ms** (par partie : p95
  31,8 à 32,2 ; p99 49,7 à 69,9 ; 80 à 114 images > 50 ms ; max 201 à 328 ms). Méthode différente de T1 (Instruments) :
  à ne pas comparer directement. Sous la charge ci-dessus.

### (2) Session Shipping de 30 min en jeu — [P]

`PROTEGE=1 SONDE=0 FP_S=60 RELEVE_S=600 PLAN=t1/outils/plan-endurance.txt zsh scripts/unreal/mesure/endurance.sh
<Shipping t3b> t4b/sessions ship-jeu-r2 1800`. Entrée en jeu depuis l'écran titre (Entrée), puis 28 cycles de marche
(avant, gauche, droite, arrière ; 168 appuis tenus) dans Deauville avec la sauvegarde de Julien (protégée `uchg` : le
jeu ne peut pas l'écrire). Captures : en jeu à pied du début à la fin (`shipping-*.jpg`), sans surcouche de développement.

| Mesure | ship-jeu-r2 (Shipping, en jeu) | Rappel T1 Shipping écran titre |
|---|---|---|
| Durée, fin | 1 800 s, arrêt par le banc, code 0 ; 0 plantage, 0 fermeture | idem |
| Footprint début → pic → fin | 2 890 → **3 288** → 3 243 Mo (32 relevés) | 2 959 Mo (pic) |
| Pente (≥ 120 s, `endurance.py`) | **3,21 Mo/min** | 2,28 Mo/min |
| Pente (≥ 300 s, `analyse.py --attribution`) | **2,88 Mo/min**, 1re catégorie `MALLOC_SMALL` | `MALLOC_SMALL` |
| Temps d'image | **non mesuré** : swap 8,6 Go > 8 Go, Instruments interdit par la règle du lot ; le Shipping n'a aucun outil interne | 36,7 i/s, p95 48,1 ms (Instruments) |
| Affichage (`pmset`) | aucune reconnexion HDMI ; lignes = assertions du jeu et de `caffeinate` | — |

- **Pente en jeu** : 2,9 à 3,2 Mo/min, du même ordre que le titre (2,28) et que S1 (2,2) ; la montée de 2 890 à 3 136 Mo
  dans les 2 premières minutes est le chargement du monde. Même signature (`MALLOC_SMALL`) que le RHI Metal du moteur :
  **aucune cause nouvelle, aucune pile du jeu, aucun correctif** (P2 connu).
- **Session r1 écartée de la pente** (`ship-jeu-r1`, 23:39-00:09) : erreur de l'agent, lancée sans `SONDE=0 FP_S=60` ;
  le banc n'a fait que 5 relevés (30 à 590 s : 2 892 → 3 237 Mo). Elle reste une 2e demi-heure Shipping en jeu sans
  plantage (28 cycles joués, garde 0 attente, sauvegarde inchangée). Effet de bord utile : `-StridesMemProbe=1` passé au
  Shipping n'a créé **aucun** dossier de sonde, cohérent avec l'absence des outils dans le Shipping.

### Écarts après T4b

| Priorité | Écart | Preuve | Décision |
|---|---|---|---|
| P2 (connu) | Croissance mémoire lente en Shipping **en jeu** : 2,9 à 3,2 Mo/min | `ship-jeu-r2-bilan.json` | moteur (S1), aucun correctif |
| P2 (connu) | p99 au-dessus de 50 ms en Development sous charge (55,8 ms ; pointes 200 à 328 ms) | `serie-pilote-v5.txt` | cause non prouvée, à remesurer sur poste au repos ou iPhone |
| à confirmer | Temps d'image du Shipping en jeu | — | à mesurer quand le swap repasse sous 8 Go (Instruments, `TMPDIR` et sortie sur le disque externe) |
| outil (clos) | Taux d'arrivée du pilote | 6 / 6 | mesuré ; v5 non sollicité par un refus |
