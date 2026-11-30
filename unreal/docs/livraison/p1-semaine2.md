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
