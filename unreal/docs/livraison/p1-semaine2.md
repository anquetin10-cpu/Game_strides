# P1 de la semaine 2 — mesures et corrections

Niveaux de preuve : [C] code écrit et compilé, [M] tests moteur, [P] paquet joué ou observé par l'agent (aucune entrée
humaine), [H] validation humaine (jamais revendiquée ici). Heures : Europe/Paris, sauf mention « UTC » (journal du
moteur).

## S2 — Chute à ~2 i/s après reconfiguration de l'écran HDMI

Base `0f3b38f7`. Preuves légères : `preuves/s2-20261129/` ; complètes : `.ue-cache/travail/livraison/s2/` (paquets
`builds/s2`). Aucun réglage d'affichage ni du système n'a été touché : l'événement réel a été attendu, les simulations
se font dans le jeu (hors Shipping) ou sur la seule fenêtre du jeu.

### 1. Deuxième reproduction naturelle [P] (29/11, 22:08 à 22:38, paquet Development `builds/s1`)

Paquet lancé par `open` (plein écran par défaut, comme le joueur), à l'écran titre, sans entrée ni action sur la
fenêtre (`scripts/unreal/mesure/ecran-naturel.sh`), piles `sample` (outil macOS, lecture seule) du seul processus du
jeu avant et après.

- `pmset` : `WindowServer … PUIDS` et `coreaudiod` qui relâche la sortie audio de l'écran HDMI à **22:17:36**, à l'heure
  prévue par la période relevée en semaine 1 (paires toutes les 4 h, 30 min d'écart ; 21:47:34 juste avant).
- Journal : premier `Viewport Size Mismatch: Drawable W:1920 H:1080, Viewport W:1920 H:1050` à 22:17:39 (240 lignes),
  `Strides mesure fenêtre : viewport 1920 x 1050` à 22:17:40.
- Images par seconde (sonde, moyennes par 15 s, `nat2217-ips.txt`) : **34 à 37 i/s** avant ; **1,7 à 2,0 i/s** dès
  la tranche suivante et jusqu'à l'arrêt, 20 min plus tard (image max ~1 040 ms). Le jeu ne s'en remet pas seul.
- **Piles (`nat2217-piles-nextDrawable.txt`)** : avant l'événement, aucun échantillon dans `-[CAMetalLayer nextDrawable]`.
  25 s puis 100 s après, les fils de travail du moteur qui préparent la présentation passent **7 253 sur 7 499** puis
  **7 480 sur 7 812** échantillons (97 % et 96 % du temps) dans `-[CAMetalLayer nextDrawable]` →
  `CAMetalLayerPrivateNextDrawableLocked` → `_dispatch_sema4_timedwait`, appelé par
  `FMetalViewport::GetDrawableInternal` ← `FMetalSurface::GetDrawableTexture`.

**Établi [P]** : le temps perdu est l'**attente d'un drawable libre** de la couche Metal (attente bornée ; le plafond
d'environ 1 s par image est cohérent avec le délai d'attente de `nextDrawable`). L'hypothèse de la semaine 1
(« attente de présentation, `nextDrawable` ~1 s ») est confirmée pour le lieu du blocage. **Reste à établir** : pourquoi
les drawables ne reviennent plus après l'événement (géométrie exacte de la fenêtre, de la vue et de la couche au moment
de l'événement réel).

### 2. Instrumentation ajoutée (hors Shipping, inerte par défaut) [C][M]

`StridesDisplayDiag` (`Source/StridesGrandTour/Private/StridesDisplayDiag.mm`, Mac hors Shipping), démarré seulement par
`-StridesDisplayDiag` :
- durée de chaque `-[CAMetalLayer nextDrawable]` (méthode remplacée par une version chronométrée qui appelle
  l'originale), bilan toutes les 5 s, ligne immédiate au-delà de 100 ms ;
- rappels CoreGraphics de reconfiguration d'écran (écran, drapeaux) ;
- géométrie relevée sur le fil principal à chaque changement : cadre et style de la fenêtre, écran et zone utile, vue,
  couche Metal (limites, drawable, échelle), viewport du moteur, mode de fenêtre ;
- simulations : `-StridesSimEcran=<s>` rejoue à <s> secondes `FMacApplication::OnDisplayReconfiguration` (chemin de
  l'événement d'écran du moteur, drapeaux `-StridesSimEcranFlags=`, défaut 0x1008 = mode + forme du bureau) ;
  `-StridesSimEcranMode=cadre` ramène le cadre de la fenêtre à la zone utile de l'écran, comme AppKit.

Contrôles : test `Strides.Mesure.DisplayDiag` (inerte sans drapeau, simulation seule ne démarre rien, jamais dans
l'éditeur) ; `check-shipping-tools.py` cherche `StridesDisplayDiag=`, `StridesSimEcran`, `Strides mesure écran`,
`nextDrawable lent`, `diagnostic actif (simulation` : **0 sur 40 en Shipping**, et `nm` du Shipping : **0** symbole
`StridesDisplayDiag` (28 en Development). Le nom nu du fichier source figure dans la table de débogage du Shipping
(unité de compilation vide) : ce n'est pas du code, il n'est pas cherché.

### 3. Simulations [P] (paquet Development `builds/s2`, écran titre, aucune entrée)

| Essai | Géométrie relevée après | Mismatch | i/s | Reproduit ? |
|---|---|---|---|---|
| Référence (avant toute action) | fenêtre 1920 x 1080 en (0, 0), style 0x400f (dont plein écran natif 0x4000), zone utile 1920 x 1050, couche et drawable 1920 x 1080, viewport 1920 x 1080, mode 1 (plein écran fenêtré) | non | 37,0 | — |
| `-StridesSimEcran=60` (chemin CoreGraphics du moteur, 0x1008) | inchangée | non | 37,0 → 35,3 (nextDrawable 0,02 ms en moyenne) | **non** |
| `-StridesSimEcranMode=cadre` (cadre ramené à la zone utile) | fenêtre, vue, couche, **drawable** et viewport à 1920 x 1050 | non | 37,0 → 35,2 (nextDrawable 1 à 1,5 ms) | **non** : le drawable suit |
| Sortie du plein écran natif par l'API d'accessibilité (`ax-pleinecran.py`, seule fenêtre du jeu, garde de premier plan) | le moteur passe en fenêtré 1280 x 720, drawable = viewport | non | 37,0 → 41,7 (fenêtre plus petite) | **non** |

### 4. Événement réel instrumenté [P] (30/11, 01:35 à 02:40, paquet Development `builds/s2`, `-StridesDisplayDiag`)

Aucune entrée, aucune action sur la fenêtre sauf l'essai AX noté. Extraits : `nat0147-diagnostic.txt` (heures UTC du
moteur), `nat0147-ips.txt`, `nat0147-pmset.txt`, `nat0147-ax.log`.

- **01:48:05 (00:48:05 UTC)** : rappels CoreGraphics « début de configuration » pour l'écran 2 (le téléviseur) et un écran
  **162**, puis **ajout de l'écran 162** (drapeaux 0x1110 : ajout, forme du bureau). La fin de configuration de l'écran 2
  n'est jamais reçue. Pendant ~4 s, `Viewport Size Mismatch` (drawable 1 080, viewport 1 050) ; dès 00:48:10 UTC la
  géométrie est de nouveau **cohérente** : fenêtre, vue, couche, drawable et viewport tous à 1920 x 1050.
- **Mais la présentation reste bloquée** : `nextDrawable` dure **1 001 à 1 035 ms un appel sur deux** (bilans par 5 s :
  9 à 10 appels, 5 au-delà de 100 ms, moyenne ~500 ms ; avant : 170 à 190 appels, 0,02 ms). Débit : 34-36 → **1,9 à
  2,6 i/s**.
- **Essai discriminant (AX, seule fenêtre du jeu, garde de premier plan)** à 01:49:25 : sortie du plein écran (fenêtré
  1280 x 720, drawable = viewport), puis retour à 01:50:13 (1920 x 1080 cohérent) : **aucun effet**, toujours ~2 i/s.
- **02:18:11** : retrait des écrans 162 et 163, **ré-ajout de l'écran 2** (0x111e) : géométrie 1920 x 1080 cohérente,
  présentation **toujours bloquée** jusqu'à l'arrêt (02:40).
- Lecture externe (CGWindowList, lecture seule) : la fenêtre du jeu est marquée « à l'écran » par WindowServer.

**Établi [P]** : (1) le décalage de taille 1 080/1 050 n'est qu'un **transitoire** de ~4 s, pas la cause de la chute ;
(2) la chute est un **blocage durable de la couche Metal** : un drawable sur deux ne revient qu'à l'expiration du délai
de 1 s de `nextDrawable` ; (3) il naît du remplacement transitoire de l'écran (ID 2 → 162) et survit au retour de
l'écran d'origine, à un changement de mode de fenêtre et à un redimensionnement. Le jeu, lui, est innocent (fil du jeu
1 à 3 ms). **Hypothèse à confirmer** : la cadence de présentation de la couche (synchro d'affichage activée,
`displaySyncEnabled = 1`) reste liée à l'écran transitoire disparu. Remèdes d'essai (hors Shipping) lancés sur les
événements de 05:47 et 06:17 (`-StridesEcranRemede=sync+drawables+avant+rattache`).

Note : les simulations du § 3 ne reproduisent pas, ce que le § 4 explique : la chute ne vient ni de la taille ni du mode
de la fenêtre, mais du remplacement transitoire de l'écran, qu'aucune simulation dans le jeu ne peut produire.

### 5. Remèdes d'essai pendant deux événements réels [P] (30/11, paquet Development `builds/s2`)

Appliqués par le diagnostic (hors Shipping) une fois la présentation bloquée depuis 20 s, à 30 s d'intervalle, sans
aucune entrée. Extraits : `rem0547-diagnostic.txt`, `fin0617-diagnostic.txt` (heures UTC du moteur).

| Banc | Événement | Remède (heure de Paris) | Effet mesuré |
|---|---|---|---|
| `rem0547` | 05:48:36 : écran 164 ajouté, début de configuration de l'écran 2 sans fin | `sync` (bascule de `displaySyncEnabled`, 05:49:03) | aucun : 9 à 11 nextDrawable / 5 s dont 5 à ~1 s |
| | | `drawables` (bascule 3 → 2 → 3, 05:49:35) | aucun |
| | | `avant` (fenêtre ramenée au premier plan, 05:50:07) | aucun |
| | | `rattache` (couche retirée puis remise dans sa couche parente, 05:50:39) | aucun ; 35,6 → 2,1 i/s |
| `fin0617` | 06:18:37 : écran 165 ajouté, même séquence | `fin` (fin de reconfiguration livrée au moteur, 06:19:05) : état « reconfiguration d'écran en cours » du moteur **1 → 0** | aucun : 35,9 → 2,0 i/s jusqu'à l'arrêt (21 min) |

Relevés constants pendant le blocage : occultation fenêtre et application 0x2002 (visible), écran n° 2, une seule
`NSScreen`, synchro d'affichage 1, 3 drawables au plus, géométrie cohérente. Aucun régulateur d'images du moteur
(CVDisplayLink) dans les piles : la cadence est celle de la couche Metal elle-même.

**Hypothèses réfutées par la mesure** : décalage de taille drawable/viewport (transitoire de 4 s), mode ou taille de la
fenêtre (essai AX), état de reconfiguration du moteur resté à 1 (remède `fin`), synchro d'affichage, nombre de drawables,
ordre des fenêtres, rattachement de la couche, occultation (fenêtre visible).

### 6. Conclusion S2

- **Reproduit 4 fois sans action [P]** dans 4 lancements distincts (22:17, 01:48, 05:48, 06:18 ; toutes à l'heure
  prévue) : 34 à 36 → 1,9 à 2,1 i/s, durable jusqu'à l'arrêt (jusqu'à 52 min) ; le 2e événement de la paire (02:18,
  retour de l'écran d'origine) ne débloque pas. Le jeu ne s'en remet jamais seul. (`rem0547` a été arrêté par l'agent
  à 05:51, après les 4 remèdes, pour préparer le remède `fin`.)
- **Mécanisme localisé [P]** : au remplacement transitoire de l'écran HDMI par macOS (nouvel identifiant d'écran 162 à 165
  ajouté puis retiré, renégociation du téléviseur toutes les 4 h), la couche Metal de la fenêtre du jeu ne rend plus
  qu'un drawable par délai d'attente de `nextDrawable` (1 s) : le rendu, le jeu et le GPU restent rapides, tout le temps
  est perdu dans `-[CAMetalLayer nextDrawable]`. L'état bloqué survit au retour de l'écran d'origine.
- **Cause racine non prouvée** : elle se situe sous le jeu (Core Animation / WindowServer pour cette couche, ou le RHI
  Metal du moteur, binaire installé dont les sources ne sont pas fournies). Ni le jeu ni ses réglages n'y sont pour rien
  (fil du jeu 1 à 3 ms).
- **Aucun correctif** (consigne : seulement une cause prouvée). Le seul remède encore plausible — recréer le viewport RHI
  de la fenêtre, donc une nouvelle couche Metal — exige de détruire la ressource que le viewport de scène garde en
  référence (API Slate sans recréation propre) : risque de plantage avec boîte système sur le poste de Julien, et hors du
  « plus petit endroit ». Non tenté ; à arbitrer par le directeur technique.
- **Portée** : Mac relié à cet écran HDMI seulement. Pas d'écran externe ni de reconfiguration de ce type sur iPhone ou
  iPad : **non applicable à la cible iOS** (à confirmer sur appareil, J6). Jeu web : non comparé (Chrome/WebGL n'a pas été
  lancé pendant un événement) — à confirmer si utile.
- **Contournement opérateur possible** (non appliqué : réglage du poste, hors mandat) : empêcher la renégociation
  périodique du téléviseur (veille HDMI / CEC du téléviseur ou de macOS), ou relancer le jeu après l'événement.

## S3 — Mur 5 et obstacle 1 (J4) : « cheval dans l'obstacle »

Base `94be51a0`. Consigne du directeur technique : aucune correction de règle ou de physique du parcours sans
reproduction déterministe (scénario rejoué au moins 3 fois à l'identique, cause mesurée). Preuves légères :
`preuves/s3-20261130/` ; complètes : `.ue-cache/travail/livraison/s3/` (balayage, simulateur de trajet, exécutions du
moteur `s3/moteur/`, paquets `builds/s3`).

### 1. Relevé de l'étape P (28/11, `preuves/p2-20261128/journal-jeu-partie-n.log`)

- **Mur 5** : 3 refus du 5, **tous en sens −1** (abordé par le côté réception) : 11:55:00, 11:59:29, 12:02:49. Après
  chacun, le cheval reste en (318-320 ; −222 à −225), c'est-à-dire contre l'extrémité sud du mur (mur centré en
  (320,03 ; −223,78), axe de saut vers l'ouest, 3,8 m de long du nord au sud), environ 70 s, 20 s et 55 s, jusqu'à ce que
  l'agent agisse. L'abord venait du sud (z −204 → −222, x 318 → 320, ~4,3 m/s) : presque parallèle au mur.
- **« Oxer 1 »** : l'obstacle 1 du Prix STRIDES est un **vertical** (`cso_course_pole.json` : `["J", "1", "v"]`), pas un
  oxer ; le rapport de l'étape P l'appelait oxer. Un seul refus, 12:19:47, **en sens 1 sur l'obstacle attendu** (compté
  4 pts), abord par l'est (cap ~ouest, 45° de l'axe de saut) ; cheval arrêté en (313,2 ; −211,6) environ 16 s, puis
  reparti quand l'agent a tourné.

### 2. Balayage dans le cœur (`s3/balayage`, 45 s de calcul, aucun moteur)

Simulation du cœur seul (`csoHorseStep` puis `csoFencesUpdateHorse`, ordre de `AStridesHorse::TickCso`) sur le vrai tracé
(départ du tracé recalé à 1 mm près sur `run.start`) avec la règle de l'épreuve du web (refus compté et cadence remise à
0 seulement face à l'obstacle attendu, sens 1). Pour chacun des deux obstacles : sens ±1, 15 angles (0 à ±70°), 9
décalages latéraux (0 à ±2,2 m, ailes comprises), 7 vitesses (1,5 à 7,5 m/s), 7 appels (pas de SAUT, ou SAUT à 0,3 à
8 m de la face), refus compté ou non : **39 690 abords**, 10 s sans touche puis demi-tour (gauche 4 s) et reprise (avant
6 s). Plus 2 037 abords presque parallèles du mur 5 par le sud (x 316,5 à 323, cap π ± 0,35, 2,5 à 6 m/s).

| Obstacle, sens, règle | Refus sans saut | Boucle de cabrés | Non sorti après demi-tour + reprise | Nez au-delà de la face (max) |
|---|---|---|---|---|
| 1, sens 1, compté | 4 093 | 560 (refus sur un autre obstacle) | **0** | 0,671 m |
| 1, sens 1, non compté | 4 093 | 2 733 | 1 220 | 0,733 m |
| 1, sens −1 (jamais compté) | 3 995 | 2 509 | 1 228 | 0,733 m |
| 5, sens 1, compté | 3 621 | 95 (refus sur un autre obstacle, ou en reprise) | **0** | 0,671 m |
| 5, sens 1, non compté | 3 621 | 1 917 | 944 | 0,733 m |
| 5, sens −1 (jamais compté) | 3 523 | 1 987 | 913 | 0,733 m |

Lecture : **le seul mécanisme qui garde le cheval contre un obstacle est le refus non compté** (cadence gardée, comme le
web). Un refus compté arrête le cheval (cadence 0) ; il ressort toujours après demi-tour et reprise. Le nez ne dépasse
la face que de l'`OVERRUN` du web (0,6 m, `obstacles.js:33`) plus au plus une poussée d'image : le garde-fou ne joue que
si le cheval avance (> 0,5 m/s), à l'arrêt il ne repousse pas (même code au web). Après un refus compté très oblique
(50 à 70° de l'axe, au bord de l'obstacle), les épaules peuvent finir dans la boîte de l'obstacle (≥ 1 s : 386 abords du
mur 5, au plus **0,19 m** dans ses 0,6 m d'épaisseur ; 103 abords du 1, au plus 5 mm) : même code qu'au web, le cheval en
ressort toujours au demi-tour. Classé **P3 visuel, à confirmer** (non reproduit dans le moteur, non corrigé).

### 3. Reproduction déterministe dans le moteur [M] (éditeur `-game`, `-UseFixedTimeStep -FPS=30`, 3 exécutions chacun)

Deux scénarios préparés par simulation du cœur (`s3/trajet` : mêmes touches, même départ que `j4-p1-6b`, du poteau, E,
présentation, Entrée en piste ; ligne de départ franchie, obstacle attendu : 1), sans aucune pose après le départ :

- **`j4-s3-mur5`** : gauche, cadence, droite ; le cheval aborde par le sud l'extrémité du mur 5, côté réception.
  **Refus `5` sens −1 à l'image 295**, non compté (épreuve : `started 1`, `next 1`, 0 refus, 0 point), cadence **5,55 m/s
  gardée** ; puis **17 cabrés avant la première touche (image 1000), 23 sur l'exécution**, un toutes les ~1,45 s ; à
  0,08-0,10 m de la face arrière, épaules toujours dehors, nez dans l'épaisseur du mur 1 à 3 images par cabré (24 images
  avant l'image 1000) ; le cheval glisse le long du mur (u 2,0 → 0,1 m) jusqu'en **(319,3824 ; −223,3655) à l'image
  999**, soit la position relevée à l'étape P (319 ; −223). Détecteur « contre l'obstacle 5 depuis l'image 291 ». Gauche
  tenue à l'image 1000 : sorti à l'image 1265 (8,8 s). **3 exécutions IDENTIQUES** image par image (écart 0 m, 0 rad ;
  `compare.py`).
- **`j4-s3-vertical1`** : gauche, cadence, gauche ; abord du 1 par l'est (cap −1,45 rad), sans SAUT. **Refus `1` sens 1 à
  l'image 314, compté** (4 points, 1 refus), cadence 0, un seul cabré ; cheval arrêté en **(313,2988 ; −212,2848)** (étape
  P : 313,2 ; −211,6), épaules devant la barre, **nez 0,637 m au-delà de la barre** (s 0,577 pour une face à −0,06), dans
  la largeur (u 0,70) : c'est le « nez entre les barres » de la capture 06 de l'étape P. Immobile jusqu'à la première
  touche (image 614) ; gauche 4 s puis avant 2 s : demi-tour et sortie sans autre refus. **3 exécutions IDENTIQUES**.
- Démarrages de l'éditeur : 7 lancés, 1 bloqué (journal figé à `ShaderTypesReady`, 0,2 % de CPU, App Nap probable : arrêté
  par l'agent, relancé avec `-NSAppSleepDisabled YES`) ; aucun blocage « Waiting for ZenServer » (une attente de 55 s levée
  seule).
- Le cœur seul (`s3/trajet`) donne exactement les mêmes positions que le moteur à 10⁻⁴ m près (images 295, 314, 999) : la
  simulation du cheval est bien celle du cœur ; ctest `scenario` rejoue désormais les deux scénarios dans le cœur et en
  vérifie les chiffres (`testS3Replays`).

### 4. Cause et comparaison au web

- **Mur 5 : cause prouvée = règle du web, choix n° 46.** `courses.js:243-245` ignore un refus à rebours (`dir < 0`) ou
  sur un obstacle autre que l'attendu ; seule la branche du refus compté remet la cadence à 0 (`courses.js:265`) ; pendant
  le refus et le cabré la cadence ne se règle pas et le cheval ne tourne pas. Le portage est identique
  (`CsoRun.cpp:402-403` ; refus, garde-fou du nez et glissade de `CsoFences.cpp:272-325` relus contre `obstacles.js:377-480`). C'est le même mécanisme que
  l'oxer 6B du lot M3. Avec l'option n° 46 (tout refus remet la cadence à 0, **non appliquée**), le cœur donne 1 cabré et
  le cheval arrêté (ctest). **Décision reportée par Julien : aucune correction** ; comportement du web conservé.
- **Obstacle 1 : conforme au web.** Refus compté, arrêt, nez au plus à `OVERRUN` (0,6 m) au-delà de la face, plus ce que
  la dernière image de freinage ajoute (0,037 m ici), comme au web (même garde-fou, même condition de vitesse). Le
  cheval ne reste pas coincé : il attend le demi-tour demandé par le message du web (« Fais demi-tour, reprends ta
  cadence »). Ce n'est pas un P1 ; l'aspect (tête au-delà de la barre d'un vertical) est classé **P3 visuel, à confirmer
  par Julien**, sans correction (la changer serait un écart au web).
- Jeu web non joué dans le navigateur pour ces deux abords : comportement déduit du code identique et du cœur porté contre
  ses oracles (**à confirmer** dans le navigateur si utile).

### 5. Paquet [P]

Paquet Development `builds/s3` (cet arbre, `-UseFixedTimeStep -FPS=30`, **aucune entrée injectée** : rejeu du scénario,
sorties dans le conteneur de l'application sandboxée puis recopiées) : `j4-s3-mur5` et `j4-s3-vertical1` **identiques à
l'éditeur image par image** (`compare.py` : écart 0 m, 0 rad, journal identique ; `compare-paquet-*.txt`). Captures de la
fenêtre non obtenues (`screencapture -l` refusé à ce processus : « could not create image from window ») ; les preuves sont
les relevés image par image. Jeu à la main par Julien : **à confirmer**.

### 6. Pilote d'arrivée injectée

Non modifié : les preuves de S3 sont des rejeux déterministes, pas des parties injectées. Le pilote `cso/pilote-cf2.py`
mesure déjà la fraîcheur du relevé (« fresh » : temps mural depuis la dernière ligne neuve) ; le rendre bloquant
(attendre une ligne neuve avant de décider) reste une amélioration possible, **non faite** faute d'usage dans ce lot.

### 7. Conclusion S3

- **Reproduits 3 fois à l'identique [M], et une fois de plus à l'identique dans le paquet Development [P]** : mur 5 (boucle de 17 cabrés en 23 s sans touche, cheval contre la face
  arrière, cadence 5,55 m/s gardée) et obstacle 1 (refus compté, nez 0,637 m au-delà de la barre, arrêté).
- **Aucun écart au web** : mur 5 = règle du refus non compté (choix n° 46, décision reportée, non corrigé) ; obstacle 1 =
  `OVERRUN` du web, pas un défaut de collision. **Aucune correction du jeu** dans ce lot.
- Le P1 « cheval dans l'obstacle » de l'étape P est donc entièrement expliqué par le choix n° 46 (6B et mur 5) ; il ne
  sera levé que par la décision de Julien sur ce choix.

## S4 — Plantage rare au lancement (`FMallocBinned3` → `FLLMTracker::PopTag`)

Base `eb2a2c7d`. Paquets Development `builds/s3` (séries sans interrupteur) et `builds/s4` (interrupteur de diagnostic),
Shipping `builds/s4` (contrôle). Tous les lancements sont faits par `open` (LaunchServices, même chemin que le plantage),
**sans aucune entrée**, un seul processus à la fois. Banc : `scripts/unreal/mesure/lancements.sh`, rattachement des rapports
par pid : `scripts/unreal/mesure/ips-lancements.py`. Preuves légères : `preuves/s4-20261130/` (relevés CSV, piles
décodées, bilans de l'interrupteur) ; complètes : `.ue-cache/travail/livraison/preuves/s4-20261130/` (journaux du jeu,
copies des `.ips`).

### 1. Relecture des rapports existants

- `~/Library/Logs/DiagnosticReports` : un seul plantage de ce type avant ce lot, le 28/11 à 13:45:27 (pid lancé 3,6 s
  plus tôt). Fil principal : `_handleAEOpenEvent` → `_sendFinishLaunchingNotification` → `_LSCopyApplicationInformation` →
  `operator new` → `FMallocBinned3::PushNewPoolToFront` → `FLLMScope::DestructInTheOpen` → `FLLMTracker::PopTag` →
  `RaiseException` (adresse 0x3). Fil de jeu : `PreInitPreStartupScreen` → `FLLMGlobals::ProcessCommandLineInner` →
  `FLLMGlobals::Clear` → `FLLMTracker::Clear` → `LLMFree` → `__munmap`. Lecture refaite sur toutes les piles du rapport,
  conforme à la semaine 1. Les deux plantages Development du 26/11 sont une autre cause (`VerifyGlobalShaders`).
- **Correction d'une prémisse du mandat** : le chemin `FLLMGlobals::Clear` n'est pris que **sans** `-llm` (le traceur,
  actif par défaut au démarrage d'un Development, se désactive et se vide). Avec `-llm`, il n'est jamais vidé. Le
  plantage ne concerne donc que le Development **lancé sans `-llm`**, pas « avec `-llm` seulement ».
- Moteur (en-têtes publics, `LowLevelMemTracker.h:726-731`, `ApplePlatform.h:26`) : sur Apple,
  `PLATFORM_HAS_MULTITHREADED_PREMAIN = 1`, et le verrou d'état du traceur ne protège que les crochets d'allocation
  (`OnLowLevelAlloc`…), pas les portées `FLLMScope`. Les sources `.cpp` du traceur ne sont pas livrées avec le moteur
  installé.
- Désassemblage du paquet : `-[UEAppDelegate applicationDidFinishLaunching:]` appelle `RunGameThread`. Le fil de jeu
  démarre donc **dans** `_sendFinishLaunchingNotification`, et le fil principal continue ensuite ce même traitement (en
  allouant), pendant que le fil de jeu commence son pré-démarrage.

### 2. Lancements en série sans interrupteur [P]

| Série | Paquet | Options | Lancements | Plantages LLM | Autres plantages | Conditions |
|---|---|---|---|---|---|---|
| `a-llm` (interrompue) | s3 | `-llm`, arrêt à 12 s | 17 | 0 | 2, pendant l'arrêt (§ 5) | swap 8,6 à 9,8 Go, charge 20 à 23 |
| `a2-llm` | s3 | `-llm`, arrêt 8 s après « Starting Game » | 100 | 0 | 0 | swap 8,6 à 9,9 Go, charge 19 à 25 |
| `b-sans-llm` | s3 | aucune, idem | 100 | 0 | 0 | swap 8,4 à 11,7 Go, charge 19 à 29 |

« LLM enabled » figure dans les 100 journaux de `a2-llm` et dans aucun de `b-sans-llm` (vérifié par `rg`). Aucune charge
artificielle n'a été ajoutée : le poste partagé tournait déjà à une charge de 19 à 29 (8 cœurs) et à plus de 8 Go de swap,
et une condition « sans charge » n'a pas pu être obtenue. Le mécanisme ayant ensuite été reproduit de façon certaine
(§ 3), une série chargée n'aurait pas changé la conclusion.

**Fréquence naturelle, toutes séries connues** : sans `-llm`, 1 plantage LLM sur 147 lancements (7 le 28/11, 40 le
29/11, 100 ce jour), soit environ 0,7 % ; avec `-llm`, 0 sur 150 (20 le 29/11, 17 + 100 + 13 ce jour).

### 3. Reproduction déterministe du mécanisme [P] (interrupteur `-StridesCourseLLM`, hors Shipping)

Il n'est pas possible d'insérer du code du jeu dans le pré-démarrage du moteur. L'interrupteur agit donc sur le fil
principal, au seul endroit où le jeu peut agir avant le moteur : un initialiseur statique du module de jeu lit `argv`
brut. Il est compilé sur Mac hors Shipping, l'initialiseur est absent de l'éditeur, et il est **inerte sans le
drapeau**. Quatre réglages ont été essayés, dans l'ordre ; chaque échec a montré où se trouve la fenêtre :

| Essai | Ce que fait le fil principal | Lancements sans `-llm` | Plantages | Ce que l'essai a appris |
|---|---|---|---|---|
| `r1` | rafales d'allocations sur une minuterie de la boucle d'événements | 3 | 0 | la minuterie ne tire qu'une fois : le fil principal ne sert pas sa boucle pendant la fenêtre (il est dans l'événement d'ouverture) |
| `r2` | rafales dans un observateur de `NSApplicationDidFinishLaunchingNotification` | 3 | 0 | traceur actif pendant les 3 s de la boucle, vidé ~24 ms après : l'observateur passe **avant** le délégué, donc avant le démarrage du fil de jeu ; un lancement est resté figé 2,5 min à l'initialisation de Slate (arrêt par SIGKILL, cause à confirmer) |
| `r3`, `r4` | rafales juste **après** `applicationDidFinishLaunching:` (méthode enveloppée), petites puis grandes tailles | 3 + 10 | 0 | fenêtre naturelle mesurée : le traceur est désactivé 2 à 4 ms après le démarrage du fil de jeu (11 ms une fois, 13 mesures) ; 1 à 6 rafales y tombent sans plantage : la portée de `PushNewPoolToFront` ne dure que quelques microsecondes |
| `m2-sans-llm` (mode 2, `-StridesCourseLLM=2`) | en plus, une portée LLM ouverte avant le démarrage du fil de jeu et refermée 50 ms après la désactivation du traceur | **3** | **3** | mécanisme reproduit 3 fois sur 3 |
| `m2-temoin-llm` (mode 2 avec `-llm`) | idem | 13 avec `-llm` | **0** | témoin : le traceur n'est jamais désactivé (bilan « inactif vu à -1 » dans les 10 journaux conservés), la portée se ferme sans erreur |

Piles des 3 reproductions (`preuves/s4-20261130/piles-s4.txt`) :
- lancements 1 et 2 : fil principal en faute dans `FLLMTracker::GetState` ← `PopTag` ← `FLLMScope::Destruct` ←
  enveloppe de `applicationDidFinishLaunching:` ← `_postDidFinishNotification` ← `_sendFinishLaunchingNotification` ←
  `_handleAEOpenEvent` (adresse 0xc) ; fil de jeu déjà après le vidage (`FMacApplication::UpdateScreensArray`, en attente
  du fil principal) : la portée est fermée **après** le vidage ;
- lancement 3 : **pile identique à celle du 28/11** : `RaiseException` (adresse 0x3) ← `PopTag` ← `FLLMScope::DestructInTheOpen`
  ← `FMallocBinned3::PushNewPoolToFront` ← `FMallocBinned3::Malloc`, sur le fil principal dans `_sendFinishLaunchingNotification`,
  pendant que le fil de jeu est dans `__munmap` (vidage **en cours**).

**Cause prouvée** : une course dans le moteur Unreal 5.8.4. Sans `-llm`, le fil de jeu désactive puis vide le traceur LLM
2 à 11 ms après son démarrage. Pendant ce temps, le fil principal Cocoa termine `_sendFinishLaunchingNotification` et
alloue. Toute portée LLM du fil principal ouverte avant la désactivation et fermée pendant ou après le vidage fait
échouer `PopTag`. Naturellement, seule la portée de `PushNewPoolToFront` (quelques microsecondes) peut tomber dans cette
fenêtre, d'où une fréquence d'environ 0,7 %. Aucun code Strides n'est en cause dans le plantage naturel.

### 4. Correction : aucune dans le jeu, un contournement documenté

- **Pas de correction dans le code du projet** : la course est dans le moteur (`LowLevelMemTracker.cpp`, binaire
  installé). Le jeu ne peut pas empêcher AppKit d'allouer pendant la fin du lancement. `LLM_ENABLED_IN_CONFIG` est
  figé par le moteur installé (le changer imposerait un environnement de compilation unique, impossible avec un moteur
  installé), et aucun réglage de `TargetRules` ne désactive le LLM. Toucher au délégué du moteur dans le jeu livré, ou
  au moteur lui-même, est exclu (stratégie du 28/11).
- **Contournement** : lancer les paquets Development avec `-llm` quand ils doivent tenir (parties de preuve, bancs) :
  0 plantage LLM sur 150 lancements, et 0 sur 13 même avec la portée forcée du mode 2, contre 3 sur 3 sans `-llm`. Le
  coût mémoire et processeur de `-llm` n'a pas été mesuré dans ce lot (à confirmer). Les lancements sans `-llm` gardent
  un risque d'environ 0,7 % par lancement.
- **Shipping non concerné** : 0 symbole `FLLMTracker` dans le Shipping s3 (1 017 937 symboles, 64 `FMallocBinned3`),
  167 dans le Development ; même constat sur le Shipping s4. L'interrupteur est absent du Shipping :
  `check-shipping-tools.py` cherche `-StridesCourseLLM` et `Strides course LLM`, 0 trouvé ; témoins présents dans le
  Development.
- **Classement : P2** (Development seulement, environ 0,7 % des lancements sans `-llm`, contournement prouvé, joueur
  final non concerné). iOS : le Shipping iOS n'a pas de LLM ; un Development iOS lancé sans `-llm` n'a pas été mesuré
  (à confirmer en J6, sur l'appareil).

### 5. Autres constats du banc

- **Plantages pendant un arrêt demandé avant la fin de l'initialisation** [P] : avec un arrêt fixe à 12 s, sur une
  machine chargée, 3 lancements sur 17 n'avaient pas fini l'initialisation du moteur au SIGTERM, et 2 ont planté à
  l'arrêt : `FAudioDevice::~FAudioDevice` → `FSubsystemCollectionBase::Deinitialize` (pointeur nul, 27,4 s après le
  lancement) et `UGameplayTagsManager::InitializeManager` (vérification échouée, 14,4 s). C'est du code du moteur. Ces
  plantages n'apparaissent qu'avec un arrêt demandé pendant le chargement. Le joueur peut-il les déclencher en quittant
  pendant les premières secondes du Shipping ? À confirmer (non essayé, pour ne pas ouvrir d'autres boîtes de plantage sur
  le poste). Classement proposé : P3. Le banc attend maintenant « Starting Game » (`STRIDES_PRET`) : 0 plantage de ce
  type sur les 232 lancements suivants (hors les 3 plantages volontaires du mode 2).
- **Défauts du banc corrigés** : (1) un rapport `.ips` arrive jusqu'à environ 45 s après le plantage, et le banc, qui
  n'attendait que 6 s, ne voyait pas ces 2 plantages : le rattachement se fait désormais après la série, par pid
  (`ips-lancements.py`) ; (2) la colonne `unc_ouverte` comptait des lignes de description (6) au lieu des fenêtres (1).
- **Boîtes système** : les 5 plantages de ce lot (2 à l'arrêt, 3 reproductions volontaires) ont ouvert des fenêtres
  « StridesGrandTour a quitté de manière imprévue » (`UserNotificationCenter`, 2 fenêtres ouvertes à la fin du lot).
  Elles sont laissées intactes, à fermer par Julien.

### 6. Conclusion S4

- **Cause prouvée** [P] : course du traceur LLM du moteur au démarrage du Development lancé sans `-llm`. Elle est
  reproduite de façon certaine, 3 fois sur 3, par un interrupteur hors Shipping, et l'une des piles est identique à
  celle du 28/11. Le témoin avec `-llm` donne 0 plantage sur 13.
- **Aucune correction du jeu** : la cause est dans le moteur. Contournement : `-llm` sur les paquets Development qui
  doivent tenir. **P2**. Shipping non concerné, vérifié dans le binaire.
- **Changé [C][M]** : interrupteur `-StridesCourseLLM` (`StridesLancementDiag.h/.mm`, Mac hors Shipping, inerte par
  défaut), Automation `Strides.Mesure.LancementDiag`, chaînes ajoutées à `check-shipping-tools.py`, banc
  `lancements.sh` (attente de l'état prêt, comptage des fenêtres), `ips-lancements.py`.
