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

Conclusion provisoire : ni le chemin d'écran du moteur, ni un redimensionnement de la fenêtre, ni la sortie du plein
écran ne reproduisent la chute. Le mécanisme dépend de ce que fait l'événement réel (retrait et remise de l'écran,
renégociation HDMI) : **à mesurer par l'instrumentation pendant l'événement réel suivant** (attendu vers 01:47 et 02:17).

**Aucun correctif à ce stade** : la cause exacte (pourquoi le drawable reste à 1 080 et pourquoi la couche ne rend plus
ses drawables) n'est pas prouvée.
