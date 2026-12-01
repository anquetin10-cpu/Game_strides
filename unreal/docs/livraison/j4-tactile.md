# J4 tactile préparée sans appareil — semaine 3, lot T3 (30/11/2026)

Base : `b7b901f3` (fin du lot T1). Lot d'**audit et de préparation** : aucun code du jeu modifié, aucun correctif.
Outils hors jeu ajoutés : `scripts/unreal/tactile/geometrie-tactile.py` (géométrie des commandes) et
`scripts/unreal/tactile/derby-sans-boost.py` (modèle simplifié du Derby). Journal du disque :
`.ue-cache/travail/livraison/t3/disque.log`.

Niveaux de preuve : [C] code relu ou écrit et compilé, [M] tests moteur, [P] paquet joué par l'agent, [H] validation
humaine (jamais revendiquée ici). Dans ce lot, **rien n'a été lancé dans Unreal** (voir Blocage) : tout ce qui suit est
[C] (lecture du code et calculs hors moteur), sauf les rappels des lots précédents, marqués avec leur niveau d'origine.

## Blocage du lot

- Disque interne (`/System/Volumes/Data`) à **5,3 Go libres** de 18:31 à la fin du lot (relevé chaque minute dans
  `disque.log`), sous le seuil de 8 Go du mandat ; swap à 8,9 Go sur 10 Go. Les fichiers de swap vivent sur ce même
  disque : lancer un paquet de 2 à 3 Go de mémoire pouvait faire grossir le swap et réduire encore la place. **Aucun
  éditeur, aucune compilation, aucun paquet lancé.** Rien n'a été supprimé.
- Conséquence : la vérification sur Mac (souris en toucher simulé dans le paquet Development, captures des zones
  tactiles en 844 × 390) n'est **pas faite**. La recette est prête plus bas (§ 5), à jouer dès que le disque repasse
  au-dessus de 8 Go.

## 1. Inventaire comparé (web = source de vérité)

Sources web : `src/core/input.js` (joystick, caméra, boutons), `src/ui/hud.js:44-127, 248-380` (boutons et modes),
`src/styles.css:84-97, 120-134, 210-276, 988-992` (places, tailles, mode concours). Portage :
`StridesTouchControls.cpp` (widget), `StridesPlayerController.cpp:156-158, 426-473, 615-650, 1188-1227` (gestes et
effets), `StridesCore/CsoInput.cpp` (même logique que `input.js`).

| Commande | Web (tactile) | Portage | Parité |
|---|---|---|---|
| Joystick flottant | zone x < 45 % et y > 30 % de l'écran, rayon 58 px, base 124 px au repos (opacité 0,55), bouton 54 px ; la base suit le doigt | `CsoInput::pointerDown/Move` : mêmes seuils, même rayon ; base et bouton relevés dans le navigateur (`cso_controls_style.json`) | identique [C] ; joué au toucher simulé en J1 (`Strides.Scenario.PoleGuided`, doigts par `InputTouch`) [M] |
| Caméra | glisser ailleurs, gain 1,25 au doigt | idem (`lookPtr`, 1,25) | identique [C] |
| Allures à cheval | joystick : peu = pas, à fond = galop ; cadence gardée en concours | idem (commandes de concours partout, choix n° 30) | identique [C] |
| SAUT | 84 px (104 px en épreuve), anneau et signe d'aide à l'appel | relevé du web, mêmes états (`cso_jump_style.json`) | identique [M] (`Strides.Cso.Aids`) |
| Pause | 44 × 48 px en haut à droite (38 × 42 sous 420 px de haut) | relevé du web | identique [M] |
| BOOST / Courir (tenu) | 68 px ; à cheval grand galop 14 m/s avec jauge d'endurance ; à pied « Courir » 7,2 m/s | **absent** : à sa place « ALLURE + » (clic, `ChangeGait(+1)`) | **écart P0** (§ 2) |
| Sifflet | 50 px, à pied près du cheval | absent ; « ALLURE − » à sa place (choix n° 41) | écart documenté |
| Action | 72 px, libellé contextuel | « MONTER » ou libellé de l'action (Chrono…) | identique [M] |
| Action secondaire (mener en main, rampe, Defender) | 70 px, `action2` | absente (au clavier aussi : touche L non portée) | écart de fonction, hors gel |
| Téléphone | 48 × 48 px, icône, pastille | « TÉLÉPHONE », 76 × 48 px, texte, sans pastille | écart visuel P3 (PARITE.md:408) |
| Mini-carte | toucher = carte du téléphone | dessinée, **pas touchable** (`InputTouch` ne la teste pas) | écart P2 |
| Bandeau d'objectif | toucher = ouvre l'app indiquée | texte iOS « Prochaine étape · touche pour ouvrir » (`StridesProgressionSubsystem.cpp:172`) mais **aucun toucher traité** | écart P2 |
| Ligne de vie (heure, énergie) | toucher = fiche Énergie | non portée | écart P3 |
| Téléphone ouvert | toucher, glisser, pincer la carte, balayer la barre d'accueil | toucher seulement (`PhoneTapAt`) ; toucher hors du téléphone = fermeture | partiel, à confirmer à l'œil |
| Cartes (Pause, épreuve, Grand Prix) | boutons | `UButton` et `CardTapAt` | identique [M] (premier clic corrigé en J1c) |
| Prénom | clavier du système | pas de clavier à l'écran : « Alex » par défaut (choix n° 31, J6) | écart documenté P2 |
| Portrait | invite à tourner l'appareil | paysage seul imposé (`DefaultEngine.ini:30-33`) | équivalent |
| Outils du portage | — | SAUVER, CHARGER, MISSION : ni construits ni visibles en Shipping (J3) | hors chemin joueur [C] |

## 2. Écarts de parité tactile, par priorité

**P0 — BOOST tenu impossible au toucher : Derby hors d'atteinte, histoire bloquée sur iPhone** [C]
- Preuve de code : aucun chemin tactile n'appelle `ButtonDown("gallop")` (seuls `jump` et `pause`,
  `StridesTouchControls.cpp:344-347`) ; `gallop` n'est tenu que par Maj (`CsoInput.cpp:111`). La manette n'a pas de
  BOOST non plus (gâchettes = allure ±, choix n° 40).
- Effet : à la course de l'hippodrome, le grand galop à 14 m/s (choix n° 30, `StridesHorse.cpp:823-828`) est
  inaccessible ; la cadence plafonne à 9,72 m/s. Les adversaires du web vont à 67-76 % de 14 m/s (9,2 à 10,9 m/s), avec
  rattrapage (+6 %) et pointe finale (+6 % sur les 220 derniers mètres).
- Modèle simplifié (`derby-sans-boost.py`, hypothèses favorables au joueur, **pas une reproduction du jeu**) : sans
  BOOST, **5e sur 6** pour les trois tirages d'adversaires (arrivée 86,5 s) ; avec BOOST tenu, 1er en 61,0 s. Le Derby
  exige le top 3 et la Qualificative CSI 3★ exige le Derby (`story.js:672, 692`).
- Niveau : cause prouvée au code ; conséquence **très probable mais à confirmer [M]** (scénario du Derby rejoué sans
  Maj). Le web n'a pas ce défaut : son bouton BOOST est visible en course (classe `cso-ctl` absente).
- Correctif recommandé, **non appliqué** (aucune compilation possible dans ce lot) : rendre au bouton placé à la place
  de BOOST son rôle du web, appui tenu → `ButtonDown("gallop")`, relâché → `ButtonUp("gallop")`, libellé « BOOST » à
  cheval et « COURIR » à pied (`hud.js:345-349`). C'est une parité, pas une fonction nouvelle. Test attendu : Derby
  sans Maj, bouton tenu par à-coups → top 3 possible ; boutons tactiles inchangés en Shipping ; matrice complète.

**P1** — aucun écart tactile prouvé de ce niveau.

**P2**
- ALLURE + et ALLURE − **sans effet durable** [C] : `ChangeGait` change `GaitIndex`, recalculé depuis la vitesse à
  chaque image (`StridesHorse.cpp:978`, dans `TickCso` ; `bCsoControls` vaut vrai par défaut, `StridesHorse.h:55`) ; à pied, `OnGaitUp` ne s'applique qu'au cheval.
  Deux boutons visibles qui ne font rien. À confirmer [M] (le test `Strides.Cso.Controls` ne lit l'allure qu'avant
  l'image suivante).
- Courir à pied (7,2 m/s) inaccessible au toucher : même cause que le P0.
- Mini-carte non touchable (le web ouvre la carte du téléphone).
- Bandeau « touche pour ouvrir » sur iOS sans effet au toucher (le bouton TÉLÉPHONE reste disponible).
- Prénom non saisissable au toucher (choix n° 31).
- Action secondaire (`action2`) absente du portage, au clavier comme au toucher.
- Téléphone : ni défilement ni pincement de la carte trouvés dans le code ; à vérifier à l'œil.

**P3**
- TÉLÉPHONE rectangulaire et textuel (76 × 48) au lieu de l'icône 48 × 48, sans pastille.
- Espacement de 3,2 à 3,4 pt entre SAUT et MONTER / ALLURE + à 844 × 390 (tailles conformes, marge étroite pour un
  pouce).
- SAUVER, CHARGER, MISSION en 76 × 36 pt (sous 44 pt) : outils hors Shipping, absents du jeu publié.
- Ligne de vie non touchable.

## 3. Géométrie sur iPhone 13 (844 × 390 points, encoche en paysage)

`python3 -I scripts/unreal/tactile/geometrie-tactile.py` recalcule les boîtes avec les mêmes données que le widget
(relevé 844 × 390 du web, constantes de `Build()`, `strides::safeAreaShift`, mini-carte de `DrawMinimap`). Insets
d'iOS supposés 47 / 0 / 47 / 21 pt (gauche, haut, droite, bas ; **à confirmer sur appareil**). Résultat [C] :

| Élément (Shipping) | x | y | taille (pt) |
|---|---|---|---|
| SAUT | 700,2 | 270,4 | 91,5 × 91,5 |
| MONTER / action | 707 | 195 | 72 × 72 |
| ALLURE + | 629 | 297 | 68 × 68 |
| ALLURE − | 633 | 227 | 56 × 56 |
| TÉLÉPHONE | 669 | 10 | 76 × 48 |
| Pause | 753 | 10 | 44 × 48 |
| Joystick au repos | 77 | 215 | 124 (zone du doigt : x < 380, y > 117) |
| Mini-carte | 693 | 66 | 104 |

- Toutes les cibles du joueur **≥ 44 pt**, dans la zone sûre, sans chevauchement entre elles, ni avec le joystick, ni
  avec la mini-carte (iPhone 13, iPhone 13 sans insets, iPhone 13 mini 812 × 375). Seuls défauts : SAUVER, CHARGER,
  MISSION (Development) sous 44 pt.
- Cohérent avec `Strides.Mobile.TouchLayout` [M, J5], qui contrôle déjà 6 formats dont 844 × 390 avec des insets de
  59 pt (îlot dynamique), plus contraignants que les 47 pt de l'encoche de l'iPhone 13.
- Limites : la conversion des zones sûres d'iOS (`TitleSafePaddingSize` ramené au viewport) et le facteur 1,5
  (`r.MobileContentScaleFactor`, borné à 3) ne sont vérifiables que sur appareil ; sur Mac les insets valent 0.

## 4. Options de simulation et Shipping

- `-TouchControls` (`StridesPlayerController.cpp:156-158`) : affiche le HUD tactile sur Mac ; lu dans toutes les
  configurations, Shipping compris. C'est un mode d'affichage (aucune triche), mais il reste une option de ligne de
  commande active en Shipping : **à trancher par Tom** (la passer sous `!UE_BUILD_SHIPPING` ou l'accepter comme mode).
- Sans autre option, un clic de souris est un pointeur « souris » : il tourne la caméra et **ne pilote pas le
  joystick** (règle du web, `pointerType !== 'mouse'`). Pour un toucher simulé, le moteur offre `-faketouches`
  (Slate : souris gauche = doigt 0, `SlateApplication.h:2150`) et `bUseMouseForTouch` (`InputSettings`). Le code Slate
  n'est pas livré avec ce moteur binaire : présence de `-faketouches` en Shipping **à confirmer** ; ce n'est pas un
  outil du jeu et il ne change rien sans l'option.
- Un seul doigt simulé : le geste « pouce gauche tenu + SAUT » (deux doigts) n'est pas simulable à la souris. Il est
  couvert au moteur par `Strides.Scenario.PoleGuided` (doigts par `InputTouch`) [M] et reste à valider sur iPhone [H].
- Le texte iOS du bandeau (« touche pour ouvrir ») n'existe pas sur Mac (`PLATFORM_IOS`) : non visible en simulation.

## 5. Recette Mac prête (à jouer quand le disque dépasse 8 Go)

1. `df -h /Users/julien` ≥ 8 Go et `sysctl vm.swapusage` ≤ 8 Go ; aucun autre processus lourd de l'agent.
2. Paquet Development de `builds/t1/staged-Development` (construit sur `458b0926`, mêmes sources de jeu que `b7b901f3`)
   lancé directement avec `-windowed -ResX=844 -ResY=390 -TouchControls -faketouches -abslog=…/t3/jeu.log`,
   sauvegarde de Julien protégée comme en T1 (`chflags uchg` puis md5 avant / après).
3. Entrées au **seul pid du jeu** (`CGEventPostToPid`), garde `garde <pid>` avant chaque rafale, modificateurs à 0 ;
   événements souris (`kCGEventLeftMouseDown/Dragged/Up`) en coordonnées de la fenêtre. **Non essayé** : il faut
   d'abord vérifier que le moteur lit la position d'un événement souris adressé au pid (le curseur du système ne bouge
   pas). Si ce n'est pas le cas, ne rien injecter au flux global : noter « à confirmer ».
4. Captures de la seule fenêtre (`screencapture -l`) : hors épreuve à pied, à cheval, en épreuve, téléphone ouvert ;
   vérifier à l'œil les boîtes du § 3 (sans insets) et le journal (« Strides téléphone : touché … »).

## 6. Protocole J4 tactile pour Julien (15 à 20 min)

Prérequis : un build iOS installé sur l'iPhone 13 (jalon J6, pas encore disponible) ; partie neuve (la sauvegarde du
Mac n'est pas concernée). Tenir l'iPhone en paysage, son activé. Noter l'heure de début. Pour chaque étape, répondre
OK ou KO et, si KO, faire une capture (bouton latéral + volume haut).

| # | Durée | Faire | Regarder | Attendu |
|---|---|---|---|---|
| 1 | 1 min | Lancer le jeu, toucher « Jouer » | Rien sous l'encoche ni dans les coins arrondis ; boutons lisibles | écran titre complet |
| 2 | 1 min | Choisir la cavalière ou le cavalier, toucher « C'est parti » | Le prénom ne se tape pas (connu) | « Alex » par défaut |
| 3 | 2 min | À pied : pouce gauche posé n'importe où dans le bas gauche, glisser ; pouce droit glissé ailleurs | La base du joystick vient sous le pouce et le suit ; la caméra tourne ; rien ne reste « collé » au relâché | marche, course légère si poussé à fond |
| 4 | 1 min | Joystick à fond, puis doigt tenu sur COURIR (T3b) ; toucher ALLURE − | COURIR tenu : course plus rapide ; ALLURE − : connu, aucun effet (P2) | course à 7,2 m/s tant que COURIR est tenu |
| 5 | 2 min | Toucher le bandeau d'objectif, puis la mini-carte, puis TÉLÉPHONE | Connu : bandeau et mini-carte sans effet (P2) ; TÉLÉPHONE ouvre | téléphone ouvert |
| 6 | 3 min | Dans le téléphone : Strides, accepter « Premiers pas » ; toucher hors du téléphone | Taille des cibles (doigt sans viser), un seul toucher suffit, défilement possible ou non | mission lancée, téléphone fermé |
| 7 | 2 min | Rejoindre le cheval, toucher MONTER ; joystick peu poussé puis à fond | Pas, trot, galop au joystick ; SAUT apparaît | allures sans bouton |
| 8 | 4 min | App Activités → défi du Pôle → « Règles et départ » ; diriger au pouce gauche, SAUT au pouce droit **sans lever le pouce gauche** | SAUT réagit pendant que le joystick est tenu ; couleur et signe du SAUT (Trop loin / Saute ! / Trop près) ; pause « II » pendant le parcours puis « Reprendre » | parcours fini ou éliminé, résultat affiché |
| 9 | 1 min | « Recommencer » puis « Quitter » | Un seul toucher par bouton | retour au monde |
| 10 | 1 min | Pendant que le pouce tient le joystick, glisser la barre d'accueil d'iOS (sortir), revenir | Le cheval ou le personnage ne repart pas seul | aucune commande collée |
| 11 | 1 min | Pause, quitter, relancer le jeu | « Continuer » proposé, partie reprise | sauvegarde reprise |

Ne pas chercher le Derby : en partie neuve il n'est pas accessible en 20 min. (Le BOOST tactile manquant, P0 du § 2, est
corrigé au lot T3b, § 8.)

**Comment rapporter** (vocal ou message à Tom, une ligne par étape) : « étape 8 : KO, SAUT sans effet quand le pouce
gauche est posé, P0, capture 14:32 ». Ajouter : impression générale (taille des boutons, pouce gêné, chaleur,
fluidité), et toute boîte de dialogue d'iOS apparue. Tom classe P0 à P3 et marque [H] les étapes validées.

## 7. Critères du lot

| Critère | Statut | Preuve |
|---|---|---|
| Audit des commandes tactiles comparé au web | atteint [C] | § 1 |
| Écarts de parité tactile classés P0 à P3 | atteint [C] | § 2 ; P0 à confirmer [M] |
| Vérification sur Mac (toucher simulé, paquet Development, captures) | non atteint | disque à 5,3 Go ; recette § 5 |
| Cibles ≥ 44 pt | atteint [C] (calcul) ; [M] J5 | § 3, `Strides.Mobile.TouchLayout` |
| Zones sûres iPhone 13 | atteint [C] (calcul, insets à confirmer) | § 3 |
| Correction d'un écart prouvé | non fait | P0 prouvé au code ; aucune compilation ni matrice possible |
| Protocole J4 tactile pour Julien | atteint | § 6 |
| Validation humaine | à confirmer par Julien [H] | — |

## 8. Lot T3b — BOOST tactile porté et vérifié (30/11/2026 au soir, base `7b7bf961`)

SSD interne 43 Go libres pendant tout le lot, swap 8,8 à 9,0 Go (un seul processus lourd à la fois). La fenêtre
`UserNotificationCenter` n'était plus affichée : la garde a accepté toutes les rafales.

**Écart prouvé des deux côtés.**
- Web : `src/ui/hud.js:119-121` (bouton `btn-gallop`, entrée `gallop`, libellé « Boost », anneau d'endurance),
  `:268-275` (état `boosting` au grand galop, `empty` essoufflé), `:344-349` (masqué au volant, « Boost » à cheval,
  « Courir » à pied) ; `src/core/input.js:134-152` (`bindButton` : tenu tant que le doigt est posé) ;
  `src/styles.css:255-266` (68 px, à 100 / 4 px du coin du bloc d'actions), `:986-989` (masqué seulement en concours,
  `.cso-ctl`) ; la course du Derby (`courses.js:684-800`) ne pose pas `controls: 'cso'` : BOOST visible, et l'astuce de la
  course dit « Maintiens BOOST par à-coups ».
- Portage avant correctif [M] : `Strides.Events.DerbyTouchBoost` écrit d'abord et lancé sur l'arbre non corrigé
  (journal `t3b/journaux/automation-avant.log`) : boutons visibles à cheval pendant le Derby « Jump, Pause, Interact,
  GaitUp, GaitDown, Phone, Save, Load, Mission », **aucun BOOST**, appui sans effet, 5e, **échec**.

**Effet sur le Derby confirmé au moteur [M]** (`Strides.Events.DerbyNoBoost`, graine des adversaires fixée par
`AStridesCourse::EventSeedForTest`, inerte hors des tests ; course pilotée par les entrées du joueur : Z tenu, Q / D) :

| Graine | Sans BOOST | Avec BOOST (Maj) | Avec BOOST tactile (après correctif) |
|---|---|---|---|
| 7, 4242, 99991 (identiques) | **5e sur 6**, 88,33 s, 9,72 m/s max, mission échouée « Tu termines 5e » | 1er, 73,37 s, 14,00 m/s | 1er, 73,37 s, 14,00 m/s, « Victoire ! » |

Le modèle simplifié de T3 annonçait 5e (86,5 s) sans BOOST : la place est confirmée, le temps diffère de 1,8 s (le
modèle n'était pas une reproduction). Les trois graines donnent le même classement (écart des adversaires de ±2 %).

**Correctif (parité, pas de fonction nouvelle) [C] [M] [P]** — `StridesTouchControls.cpp` : le bouton placé à la place de
BOOST (choix n° 41) reprend le rôle du web : appui → `ButtonDown("gallop")`, levée → `ButtonUp("gallop")` (Slate, même
construction que les autres boutons du portage) ; libellé BOOST à cheval, COURIR à pied ; masqué au volant et en épreuve
(`.cso-ctl`) ; fond doré pendant le grand galop tenu, estompé (0,55) quand le cheval est essoufflé ; appui rendu si le
bouton disparaît. L'« allure + » tactile du portage disparaît (sans effet durable, P2 de T3) ; l'allure ± reste au
clavier (Maj / Ctrl) et à la manette (choix n° 40) ; ALLURE − reste à la place du sifflet.
Écarts restants, **choisis et signalés** : (1) place et taille : 68 px en (660 ; 308) en 844 × 390, celles retenues au
choix n° 41 ; le web l'affiche réduit à 0,88 en (680 ; 317), 59,8 px, mais le SAUT du portage garde hors épreuve sa taille
d'épreuve et le recouvrirait : choix le plus simple, ne pas déplacer (P3) ; (2) anneau d'endurance du web non porté (P3) ;
(3) hors de la course, le grand galop à cheval reste celui du portage (BOOST lu par la course de l'hippodrome seulement,
comme Maj avant ce lot) : inchangé, gel fonctionnel.

**Vérification sur Mac, paquet Development `builds/t3b` (même arbre que le commit), joué par l'agent [P].**
Lancement : `-windowed -ResX=844 -ResY=390 -TouchControls -faketouches` (fenêtre de 844 × 390 points, aucun réglage
d'écran touché), sauvegarde de Julien protégée (`chflags uchg`, md5 `8d46a855…` identique avant et après), entrées au
**seul pid du jeu** (`CGEventPostToPid`, modificateurs à 0), garde avant chaque rafale, captures de la seule fenêtre.
Outils : `scripts/unreal/tactile/jouer-tactile.sh` et `toucher-simule.py`.
- **Limite trouvée** : un événement souris adressé au pid est bien reçu (`Strides souris : bouton LeftMouseButton
  enfoncé`), mais le moteur prend la position du **curseur du système** (960 ; 540), pas celle de l'événement. Déplacer
  le curseur partagé du poste a été écarté (règles du poste partagé). Contournement sans effet de bord : la fenêtre du
  jeu est ouverte par `-WinX=266 -WinY=198` pour que COURIR tombe sous le curseur (journal : « sous le pointeur SButton »,
  fenêtre à (266 ; 198)). Un seul point touchable par lancement : les autres zones n'ont pas été touchées, seulement vues.
- **COURIR tenu au toucher simulé, à pied, Z tenu** (positions du journal du jeu toutes les 5 s) : sans doigt
  26 m en 5 s = **5,2 m/s** ; doigt posé sur COURIR 36 m puis 36 m en 5 s = **7,2 m/s** (valeur du web) ; doigt levé
  27 m en 5 s = **5,4 m/s**. Journal et captures : `preuves/t3b-20261130/`.
- **Zones tactiles vues en 844 × 390** (capture `paquet-dev-224724-monde-a-pied.jpg`, relevé à l'œil ±1 pt) :
  COURIR 67 × 68 en (660 ; 308), ALLURE − 56 × 55, MONTER 72 × 71, TÉLÉPHONE 76 × 47, pause 44 × 48, SAUT absent à pied
  (comme le web) : toutes ≥ 44 pt ; SAUVER, CHARGER, MISSION 76 × 36 (outils hors Shipping).
- **Non fait au paquet** : BOOST à cheval (cheval hors de portée de la reprise de la sauvegarde ; à cheval hors course,
  BOOST ne change pas la vitesse dans le portage) ; deux doigts (joystick + BOOST) impossibles à la souris : couverts au
  moteur seulement. 0 erreur ni assertion au journal du jeu.

Niveaux : écart et effet [M] ; correctif [C] [M] [P] (COURIR) ; BOOST à cheval [M] seulement ; [H] à confirmer par
Julien (iPhone, protocole § 6 : l'étape « ALLURE + » devient « COURIR tenu : course plus rapide »).
