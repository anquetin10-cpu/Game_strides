# Plan de livraison J1 à J6 — Strides Grand Tour / Equestrian Tour sur Unreal

Écrit le 26/11/2026 à partir de `audit.md` (base `357defd0`). Le jeu web (`src/`, `public/`, `tests/`) reste la source de
vérité quand une fonction y existe. Quand il ne tranche pas, le choix le plus simple est pris et écrit ici dans
« Choix non tranchés par le web » ; il est signalé à Julien.

## Règles communes à tous les lots

- Ordre de correction : P0, puis P1, puis P2, puis P3.
- Logique pure dans StridesCore (C++20 sans type Unreal), testée par ctest ; branchement moteur testé par Automation `Strides.*` ;
  boucles de jeu testées par un scénario fonctionnel (Automation latente ou Gauntlet simple).
- **Preuve de jeu** = partie manuelle par entrées système (`scripts/unreal/partie-manuelle/`), sur un **paquet** Mac (Development
  pour jouer, Shipping pour prouver l'absence des outils), jamais F8, autopilote, `-StridesShots` ni console. Captures
  horodatées et journal du jeu sous `.ue-cache/travail/livraison/preuves/`, sélection < 5 Mo dans
  `unreal/docs/livraison/preuves/`. Toujours écrit : « entrées injectées par l'agent ; jeu à la main par Julien à confirmer ».
- Mode rapide pendant un lot (tests ciblés, une ou deux captures) ; **matrice complète en fin de jalon** : ctest toutes cibles,
  Automation `Strides` complet, scénarios, captures G5 du CSO si le périmètre CSO est touché, paquet Mac Shipping lancé.
- Fin de jalon : commit clair en français sur `claude/unreal-port`, push sans force.
- Disque : `df -h` des deux volumes avant toute cuisson ; sous 8 Go libres : pause et blocage signalé.

## J1 — Tranche jouable manuelle (priorité absolue)

Objectif : depuis un paquet Mac, un joueur va de l'écurie au Pôle, lance le parcours du Pôle, saute, fait tomber une barre,
termine, voit chrono, pénalités, résultat et record, met en pause, sauvegarde et retrouve le record au relancement.

| Lot | Contenu | Critères d'acceptation vérifiables | Tests prévus | Preuves attendues | Dépend de |
|---|---|---|---|---|---|
| J1-A (P0) | Paquet Mac qui démarre : trouver pourquoi `FXRCubemapPS` manque (piste : `PixelStreaming2` activé sur Mac depuis `9ab9126f`, greffon XRBase) et corriger la configuration, sans toucher au cache Zen | Paquets Mac Development **et** Shipping de HEAD : fenêtre de jeu ouverte, monde visible, 0 `Fatal error` dans le journal sur 3 lancements | BuildCookRun Dev + Shipping ; lancement ×3 chacun ; contrôle `rg "Fatal\|appError"` du journal | captures de l'écran d'ouverture des deux paquets, journaux | — |
| J1-B (P0) | Départ de l'épreuve visible et utilisable au clavier : poteau « Chrono » avec maillage (`marker` du web, cso_activity.json) et invite « E · Chrono » dans le HUD hors tactile quand `ActionLabel()` n'est pas vide | À ≤ 6 m du départ, le HUD affiche le libellé ; E lance l'activité ; à 7 m, rien | Automation `Strides.Cso.ActivityPrompt` (nouveau : invite visible/masquée selon la distance et la mission) ; ctest inchangé (règle `csoActivityAvailable` déjà testée) | partie manuelle : approche, invite, E, écran d'entrée | J1-A |
| J1-C (P1) | Orientation : mini-carte dans le sens du web (z vers le bas) et flèche de cap juste ; mesure instrumentée de la vitesse réelle du cheval contre le HUD (B5) et correction de l'écart s'il est confirmé | Virage à droite → flèche tourne à droite ; marqueur du Pôle placé comme sur la carte du web (capture côte à côte) ; écart vitesse affichée / déplacement mesuré ≤ 5 % au pas, trot, galop | Automation `Strides.Hud.MinimapFrame` (projection de 4 points connus) ; scénario latent : 10 s de galop, distance parcourue / vitesse HUD | captures web / Unreal de la mini-carte au même point, relevé de vitesse | J1-A |
| J1-D (P1) | Aller à l'épreuve sans tâtonner : cible GPS vers le Pôle quand aucune mission n'est active et que le joueur ouvre « Événements » ou se trouve hors du Pôle (choix simple, voir plus bas), balise visible | Depuis l'écurie, en suivant la cible, arrivée au départ en < 2 min de jeu sans essai à l'aveugle | Automation `Strides.World.PoleTarget` (cible posée, distance décroissante en suivant le cap) | partie manuelle chronométrée | J1-C |
| J1-E (P1) | Parcours complet joué : entrée, cloche, départ, 8 obstacles dont deux doubles, barre tombée, refus éventuel, arrivée, chrono, pénalités, carte de résultat, classement, record | Une partie manuelle complète ; résultat cohérent avec les règles du web (barème A, temps accordé 350 m/min) ; record écrit puis relu après relancement du paquet | scénario fonctionnel `Strides.Scenario.PoleRun` (entrées simulées au niveau du contrôleur, pas l'autopilote) ; tests existants Strides.Cso.* verts | vidéo ou suite de captures + journal ; fichier de sauvegarde avant / après | J1-B, J1-D |
| J1-F (P1) | Outils hors chemin Shipping : `AStridesShots` et lecture des options `-Strides*` de débogage compilés seulement hors Shipping (`#if !UE_BUILD_SHIPPING`), F8 / F5 / F9 / N non liés en Shipping, ligne « Démo parcours : F8 » retirée du HUD Shipping | Recherche de chaînes UTF-32 dans le binaire Shipping : `StridesShotsDir`, `Démo parcours`, `StridesPerfSansCapture` absentes ; F8 sans effet ni texte | Automation inchangée (outils de test toujours compilés en Development) ; script de contrôle des chaînes du binaire Shipping ajouté à `package.json` ou à la matrice | sortie du script de chaînes | J1-A |
| J1-G (P2) | Pause et sauvegarde joueur : Échap → carte Pause, reprendre ; sauvegarde automatique à la fin d'épreuve (au lieu de F5) | Pause gèle le chrono ; record conservé après fermeture brutale du paquet | Automation existante (pause) + scénario de relance | captures | J1-E |
| J1-H (P0 latent) | SIGBUS `FStridesHorseAnimProxy::Evaluate` : reproduire hors capture (30 min de jeu cumulé) ; si reproduit, copier l'état du proxy au lieu de partager `Set`/couches avec l'évaluation parallèle | 0 plantage sur 30 min cumulées de partie et sur 10 lancements du paquet | test de charge latent (évaluation parallèle forcée) | journaux sans `Critical error` | J1-A |

Sortie de J1 : matrice complète verte, partie manuelle complète sur paquet Development, contrôle des chaînes sur paquet Shipping.

### État J1 au 26/11/2026 (étape « Tranche jouable manuelle », base `c21918c5`)

Légende : **écrit** (code), **compilé**, **testé moteur** (Automation), **joué par l'agent** (paquet lancé, entrées système
injectées par l'agent : CGEvent via `scripts/unreal/partie-manuelle/`). Le jeu à la main par Julien reste **à confirmer**.
Captures citées : `unreal/docs/livraison/preuves/j1-20261126/` (sélection) ; toutes les captures horodatées, plans d'entrées et
journal du jeu : `.ue-cache/travail/livraison/preuves/j1-20261126/partie/`.

| Lot | État | Preuve |
|---|---|---|
| J1-A paquet qui démarre | **fait, joué par l'agent** : paquet Development mis en scène lancé 2 fois, paquet Shipping lancé 1 fois (monde visible, données chargées), 0 `Fatal error` ; les 3 lancements par paquet du critère ne sont pas tous faits. Trois causes : (1) l'étape `-archive` de BuildCookRun recopie `unreal/StridesGrandTour/Binaries/Mac/StridesGrandTour.app`, qui contient des **paks du 17/11** (binaire neuf, contenu ancien) → on lance le paquet **mis en scène** (`-stage`, `staged-*/Mac/StridesGrandTour.app`), jamais l'archive ; (2) la cuisson n'écrit pas les shaders globaux de XRBase (`FXRCubemapPS` absent de `Saved/Cooked/Mac/Engine/GlobalShaderCache-METAL_SM6.bin`, vérifié) alors que Pixel Streaming 2 charge XRBase → `PixelStreaming2` limité à la cible **Editor** (`TargetAllowList`, choix n° 6) ; (3) `AndroidFileServer` désactivé dans le .uproject mais monté quand même par le jeu empaqueté, module absent → boîte « Plugin failed to load » puis sortie → entrée retirée (défaut du moteur, comme le 17/11). Manques de contenu corrigés : JSON de `Content/World/Cso` mis en scène, `rider_rules.json` / `monte_rider_f.json` lus par `FFileHelper` (pak) et non `std::ifstream`, `/Game/Audio` cuit (ces deux derniers : dans le paquet Shipping, pas dans le paquet Development joué) | `j1-01-monde-paquet-dev.jpg`, `j1-11-shipping-lancement.jpg` |
| J1-B invite au clavier | **fait, testé moteur, joué par l'agent** : bulle « E · Chrono » en bas au centre hors tactile ; E lance l'activité dans le paquet | `Strides.Cso.ActivityPrompt` ; `j1-03-invite-chrono.jpg`, `j1-04-presentation.jpg` |
| J1-C mini-carte | **sens corrigé, testé moteur, joué** (z vers le bas, `src/ui/minimap.js:9-11`) ; flèche de cap effilée (l'ancienne se lisait dans les deux sens, constaté en partie). Vitesse (B5) : au pas 2,8 m/s affiché pour 2,9 mesuré, au galop 6,7 affiché pour 6,4 à 6,9 mesuré sur la distance du guidage : **B5 non reproduit** | `Strides.Hud.MinimapFrame` ; relevés OCR de `drive.log` |
| J1-D guidage | **fait (choix n° 5), joué** : sans mission, « Chrono du Pôle · 563 m · à gauche / tout droit / à droite / demi-tour » + repère de mini-carte. Écurie → poteau en 9 min de jeu par entrées injectées (latence de l'agent comprise), sans essai à l'aveugle | `j1-02-monte-guidage.jpg` |
| J1-E parcours | **partiel** : joués en paquet : entrée, présentation, « Entrer en piste », annonce, cloche, départ lancé à 45 s, barre tombée au 3 (journal `railFall`), élimination « Temps limite dépassé », bilan, « Recommencer » (manche 2 remise à zéro : 0 pt, ▸1, barres remises), 2e bilan, « Quitter l'épreuve », retour au monde. **Pas obtenus en partie réelle** : saut franchi, refus compté, erreur de parcours comptée, arrivée, 2e partie relancée au poteau (défauts P1 ci-dessous ; partie interrompue quand Julien a repris la main sur l'écran). Boucle complète **testée moteur** : `Strides.Scenario.PoleLoop` (faute, refus, erreur de parcours, arrivée, élimination à 2 refus, Recommencer ×2, nouvelle partie, état remis à zéro champ par champ, meilleur temps écrit sans F5) | `j1-05` à `j1-10` |
| J1-F outils hors Shipping | **écrit, compilé** : `AStridesShots` vide en Shipping, options `-Strides*` ignorées, F5 / F9 / F8 non liés, lignes F8 / F5 du HUD retirées ; contrôle `scripts/unreal/check-shipping-tools.py` : **0 chaîne sur 13 dans le binaire Shipping**, 13 sur 13 dans le témoin Development | `j1-20261126/check-shipping-tools.txt` |
| J1-G pause, sauvegarde auto | inchangé ; meilleur temps écrit en fin d'épreuve sans F5 (vérifié par `Strides.Scenario.PoleLoop`) | — |
| J1-H SIGBUS | **non traité** ; 0 plantage pendant ~25 min de paquet Development | journal du jeu |

Défauts trouvés en partie réelle, à traiter avant de clore J1 :

- **P1** le cheval traverse un obstacle en biais sans refus ni saut puis reste coincé dedans (le « 3 », manche 1), et n'en sort
  qu'après « Recommencer » (`j1-06-traverse-obstacle-3.jpg`).
- **P1** en épreuve, rien ne retient le cheval dans la carrière : il sort de la piste jusqu'en ville (240 m) sans élimination
  (règle du web à vérifier : clôture de carrière ou sortie de piste).
- **P1** en épreuve, aucun repère visible de l'obstacle suivant (mini-carte masquée comme au web, aides « repère vert » non vues) :
  la navigation par entrées injectées n'a pas atteint le 1.
- **P2** texte du HUD peu lisible sur fond clair ; saut hors obstacle refusé « TROP TÔT » (conforme au web : à confirmer).
- **P3** sons `neigh` sans WAV, animation `Rider_jump_gallop` introuvable.
- Dépôt : l'éditeur ajoute à `Config/DefaultEngine.ini` une section `AndroidFileServerRuntimeSettings` avec un `SecurityToken`
  depuis que le greffon n'est plus désactivé : section **retirée avant commit**, à ne jamais versionner (`bIncludeInShipping=False`).
- Banc de test : une touche injectée va à l'application au premier plan ; le garde-fou `front <nom>` d'`entrees.py` arrête
  désormais un plan si le jeu n'est plus devant (un « e » parti dans l'app Claude de Julien à 09:34 a été effacé aussitôt, rien
  n'a été envoyé).

### Correction après contrôle adverse (26/11 après-midi, base `e29b18a5`)

Légende inchangée. Preuves : sélection `unreal/docs/livraison/preuves/fix-j1-20261126/` (12 captures, extrait du journal du
jeu) ; toutes les captures, journaux du jeu et `drive.log` : `.ue-cache/travail/livraison/preuves/fix-j1/`.

Cause du « cheval qui traverse les obstacles » : la règle des barres et des refus du cœur était juste (rejouée au clavier
dans `Strides.Scenario.PoleRun` : refus, saut, barre, erreur de parcours), mais **le portage n'avait aucun des colliders du
web** : ni la lice de la carrière (`world.js` `rectFence(POLE.arena, …, 's', 7, 0.5)`), ni les chandeliers et ailes des
droits et oxers (`obstacles.js` `add`). Un cheval abordant en biais passait entre l'aile et la barre ; il sortait de la
carrière. Second défaut trouvé en partie : hors épreuve, un refus relançait le cheval sans fin contre la barre (cadence
gardée, cabré sans virage), d'où le cheval « coincé » dans le 3, le 5, le 8.

| Point | État | Preuve |
|---|---|---|
| Colliders du web (lice du Pôle, ailes) | **écrit, testé (ctest + moteur), joué** : `StridesCore/Colliders` (portage de `colliders.js`, `fence`, `rectFence`, ailes, résolution de `horse.js:344-360`), appliqués dans `AStridesHorse::TickCso` | ctest « colliders » 597 vérifications contre l'oracle du web ; `Strides.Scenario.PoleRun` (lice, aile) ; en partie : le cheval reste dans la carrière, bloqué par la lice et par les obstacles abordés de dos (refus « sens -1 » au journal) |
| Refus hors épreuve : cadence à 0 | **écrit, testé moteur, joué** | `Strides.World.PoleTarget` (refus, cadence 0, demi-tour possible) ; avant / après : `10-avant-correctif-coince-au-3.jpg` |
| Événements d'obstacle au journal du jeu | **écrit, joué** : chaque `obstacle:clear / fault / refusal` est écrit | `journal-partie-finale.txt` |
| Guidage en épreuve (choix n° 7) | **écrit, testé moteur, joué** : pastille « Ligne de départ / Obstacle n / Arrivée · m · direction » ; abord passé, la cible devient l'obstacle | `PoleRun` ; captures `06`, `07` |
| J1-D écurie → poteau | **testé moteur** : `Strides.World.PoleTarget`, en ne suivant que le mot du guidage : **100,2 s de jeu, 0 contact** (< 2 min). **Joué** : 2 min 32 s de l'apparition à l'invite (16:04:41 → 16:07:13), latence de l'agent comprise, par le joueur de l'agent qui lit la ligne du HUD ; essais précédents 7 à 8 min (défauts du guidage corrigés entre-temps : aller-retour à l'entrée de la lice, lecture OCR). Balise au poteau, lignes du HUD sur fond sombre | `01-invite-chrono-poteau.jpg` |
| Cartes au clavier / à la manette (choix n° 8) | **écrit, testé moteur, joué** : Entrée / E / F / X = bouton choisi ; gauche / droite (flèches, A / Q / D, stick) changent de bouton, liseré vert | `PoleRun` (« Recommencer » au clavier) ; captures `04`, `12` ; journal « bouton « cso-retry » au clavier » |
| N et croix haut (J1-F) | **écrit, compilé, vérifié en paquet Shipping** : liés seulement hors Shipping ; Shipping de `b60f8c02` lancé, N puis F8 tapés : « Aucune mission active » inchangé, aucune démonstration ; contrôle des chaînes : **0 sur 13** dans le Shipping, 13 sur 13 dans le Development | `13-shipping-N-F8-sans-effet.jpg`, `check-shipping-tools.txt` |
| Scénarios | **testé moteur** : `Strides.Scenario.PoleRun` (parcours conduit au clavier, obstacles réels : refus au 1 sans traversée, 1 sauté, barre au 2, erreur de parcours, doubles enchaînés, arrivée, « Recommencer » ×2 avec état remis à zéro champ par champ, élimination à deux refus, lice, aile), `Strides.World.PoleTarget` ; `Strides.Scenario.PoleLoop` gardé | Automation `Strides` 47/47, EXIT CODE 0 ; ctest 9/9 (nouveau : « colliders ») |

Partie réelle (paquet Development de `b60f8c02`, plein écran par défaut, **entrées injectées par l'agent** : touches CGEvent,
joueur de l'agent `scripts/unreal/partie-manuelle/suivre.py` qui lit la pastille par reconnaissance de texte ; ni F8, ni
console, ni `-StridesShots` ; jeu à la main par Julien **à confirmer**) :

- **obtenus** : écurie → poteau, invite, présentation (E), « Entrer en piste » au clavier, entrée, cloche, départ ;
  **refus au 1 compté** (bilan « 4 pts : refus au 1 », capture `03`, `04`) ; **le 1 sauté** (`obstacle:clear 1`, marge
  0,23 m, chrono reparti vers le 2, `06`) ; éliminations « Temps limite dépassé » (barème du web : double du temps
  accordé), trois bilans ; **« Recommencer » deux fois** (manches 2 et 3, état neuf : 0 pt, ▸ 1, `07`) ; « Quitter
  l'épreuve », **retour au monde** (`08`) ; **deuxième partie** relancée au poteau, état neuf (`09`) ; 0 `Fatal error`
  sur 4 lancements du paquet Development.
- **pas obtenus en partie réelle** : barre tombée, arrivée et record (ils le sont dans `PoleRun`). Le parcours complet en
  moins de 128 s n'a pas été tenu par le joueur de l'agent : une lecture d'écran toutes les 1,5 à 2 s ne suffit pas à
  tenir les courbes au galop entre obstacles rapprochés ; il bute dans des obstacles pris de dos (refus « sens -1 »).
  **À confirmer par Julien à la main.**
- **défauts restants** : (P1, à confirmer) en plein écran, le **clic souris** sur les boutons du bilan est resté sans
  effet sur 4 essais (clics injectés), alors que le clic sur « Entrer en piste » de la présentation a marché ; le
  relâchement de la capture de souris à l'ouverture des cartes n'a pas suffi ; contournement livré : clavier / manette.
  (P2) le liseré du bouton choisi restait sur le bouton choisi au bilan précédent (corrigé après la partie, voir
  commit suivant). (P2) le guidage vers le poteau mène tout droit, à travers les obstacles sur le chemin (le cheval
  refuse puis il faut les contourner).

### 2e correction après contrôle adverse (26/11 soir, base `4754d020`)

Légende inchangée : **écrit**, **compilé**, **testé moteur**, **joué par l'agent** (paquet lancé, entrées injectées par
l'agent : touches CGEvent, joueur de l'agent `scripts/unreal/partie-manuelle/pilote.py` qui lit la pastille, le tableau, la
ligne d'allure et le libellé du bouton SAUT par captures d'écran ; ni F8, ni autopilote, ni `-StridesShots`, ni console).
Le jeu à la main par Julien reste **à confirmer**. Sélection : `unreal/docs/livraison/preuves/fix2-j1-20261126/` (12 captures,
journal des événements du jeu, contrôle des chaînes) ; tout le reste : `.ue-cache/travail/livraison/preuves/fix2-j1/`.

| Point du contrôle | État | Preuve |
|---|---|---|
| Guidage à travers les obstacles (bloquait J1-D et la boucle) | **écrit, testé (ctest + moteur), joué** : `StridesCore/CsoGuide` (choix n° 7 révisé) : grille de 1 m, chemin A* autour de la lice, des ailes et des obstacles (marge 1,8 m ; cœur à 0,5 m jamais traversé, même depuis la marge) ; abord d'un axe : poursuite de l'axe dans le couloir (16 m), centre dans les 3 derniers mètres s'il y va, sortie à 18 m après un refus ou dos à l'obstacle, sinon abord à 12 m par le chemin. Branché sur la pastille d'épreuve et la ligne « Chrono du Pôle » (distance = longueur du chemin) | ctest « guidage » 28 vérifications (dont le bout de lice relevé en partie) ; `Strides.Scenario.PoleGuided` : arrivée → poteau en 26,4 s, **0 refus** en chemin ; `Strides.World.PoleTarget` 100,4 s, 0 contact. Partie : écurie → invite en **2 min 11 s** (20:08:58 → 20:11:09), 2 min 2 s au 1er essai |
| Joystick tactile et manette non testés | **testé moteur** : `Strides.Scenario.PoleGuided`, trois parcours complets conduits **seulement d'après la pastille et le bouton SAUT**, sans aucun placement entre l'entrée et le bilan : clavier (refus voulu au 1, barre voulue au 2, arrivée, 91,2 s, 36 pts), **manette** (rappels Enhanced Input Move/Jump, arrivée 61,1 s, 0 pt), **joystick tactile** (doigts par `InputTouch`, bouton SAUT tactile, arrivée 62,8 s, 0 pt) ; Recommencer ×2, Quitter, meilleur temps écrit. **Pas joué** : sans manette physique ni écran tactile sur le Mac mini (aucun moyen gratuit d'injecter une manette virtuelle) ; limite du test : sans joueur local, la correspondance touche de manette → action n'est pas rejouée. **À confirmer par Julien** sur manette et iPad | journal `.ue-cache/journaux/fix2-g6.log` |
| Carte Pause qui piège le clavier | **écrit, testé moteur, joué** (choix n° 9) : Échap referme la pause (reprise, sans pause relancée), Entrée / E / F / X = bouton choisi, « Reprendre » d'office, gauche / droite / stick changent de bouton avec liseré | `Strides.Cso.PauseKeys` ; paquet : captures `08` à `10`, journal « Strides pause : Échap, reprise », « bouton choisi « share » », « bouton « resume » au clavier » |
| Premier clic absorbé | **écrit (NoCapture posé après le mode GameAndUI, aussi pour la pause), non résolu en partie** : dans le paquet du soir, **aucun** clic souris injecté n'a eu d'effet, ni sur le bilan ni sur « Reprendre » (2 clics chacun, capture `11`), alors que le journal montre la vue en `NoCapture`. Une alerte système de confidentialité était ouverte pendant ces essais (voir blocage) : cause **à confirmer** ; P2, clavier et manette suffisent pour jouer | `11-pause-clics-souris-sans-effet.jpg` |
| Contrôle Shipping hors matrice | **fait** : `npm run unreal:shipping-outils` et `npm run unreal:matrice` (`scripts/unreal/matrice.sh` : ctest, Automation `Strides` complet, chaînes du Shipping contre le Development) | `check-shipping-tools.txt` : 0 / 13 dans le Shipping de `e1cea4af`+, 13 / 13 dans le Development |
| Jeton AndroidFileServer réécrit | **corrigé** : section figée dans `DefaultEngine.ini` (greffon désactivé, jeton public sans objet) ; après 6 lancements de l'éditeur et une cuisson complète, `DefaultEngine.ini` inchangé (shasum `15b62b1a…`) | `git status` propre après cuisson |
| J1-A 3 lancements Shipping | **fait, joué** : paquet Shipping de ce soir lancé 3 fois (21:11, 21:12, 21:14), monde affiché, monte, N et F8 sans effet (« Aucune mission active », pas de démonstration, pas de ligne « Démo parcours ») ; Development lancé 3 fois, 0 `Fatal error` / `Critical error` | `12-shipping-N-F8-sans-effet.jpg` |
| J1-H SIGBUS | **non reproduit, non traité** : 0 plantage sur ~1 h 05 de jeu continu du paquet Development (20:08 → 21:03, 15 manches) et 6 lancements de paquets ; le critère de 10 lancements n'est pas atteint | journal du jeu |
| J1-E record relu après relancement, J1-G record après fermeture brutale | **non faits en paquet** (aucune arrivée obtenue en partie réelle) ; meilleur temps écrit sans F5 vérifié moteur (`PoleGuided`, `PoleLoop`) | — |

Partie réelle de ce soir (paquet Development de `e1cea4af`, entrées injectées par l'agent) : écurie → poteau, invite, E,
présentation, « Entrer en piste » au clavier, **15 manches** et **14 « Recommencer »** au clavier (gauche ×2, F), **8 obstacles
franchis** (1, 2, 3, 4A en une manche), **5 barres tombées** (dont « barre au 1 » et « barre au 2 » au bilan de la manche 7,
cause « saut trop court »), **45 refus** comptés (« Refus au 1 · +4 » à l'écran), 15 bilans « Éliminé » (deux refus, ou temps
limite), pause ouverte et refermée au clavier. **Pas obtenu : l'arrivée** (donc ni bilan d'un parcours fini, ni record en
paquet). Le joueur de l'agent lit l'écran 3 à 5 fois par seconde : il tient les lignes droites et le guidage, mais rate le
plus souvent la zone d'appel (fenêtre de 0,1 à 0,2 s) ou arrive de biais ; deux refus éliminent (règle du web). Avec la
capture ScreenCaptureKit (une lecture en ~0,25 s), il a franchi 1, 2, 3 et 4A d'affilée ; macOS a ensuite ouvert une demande
d'accès direct à l'écran pour python3.11 que l'agent n'a pas le droit d'accorder, d'où le repli sur `screencapture`, plus lent.
**Arrivée et parcours complet à la main : à confirmer par Julien.** Le parcours complet conduit d'après la pastille seule est
prouvé dans le moteur (`PoleGuided`, trois arrivées).

Sortie de J1 : **non atteinte** (arrivée en partie réelle, record relu après relance, J1-H).

### J1b « stabilité et points autonomes » (26/11 nuit, base `3fbb3253`)

En attente de la décision de Julien sur l'arrivée jouée (lui-même, ou lecture rapide de l'écran par python3.11), tout ce qui
ne dépend pas de lui. Légende inchangée ; entrées injectées par l'agent (CGEvent), jeu à la main par Julien **à confirmer**.
Sélection : `unreal/docs/livraison/preuves/j1b-20261126/` ; tout le reste : `.ue-cache/travail/livraison/preuves/j1b/`.

| Point | État | Preuve |
|---|---|---|
| J1-H SIGBUS `FStridesHorseAnimProxy::Evaluate` | **cause trouvée, corrigée, testée moteur** : les deux SIGBUS (25/11 14:30 et 26/11 01:10, même adresse `0x2000001f3`) sont des clips libérés par le ramasse-miettes puis lus par le mélangeur. Le 1er est le défaut corrigé par `fe5701f9` (clips de la vue retenus) ; le 2e est la **mutation volontaire** de ce correctif (`-StridesShotsTag=gc`, journal `ctrl-final-s4/journaux/ms2-gc.log`, plantage « vers la 32e seconde » noté dans `parite/monte/README.md`). Reste un trou de même nature : les sources des clips miroir n'étaient retenues que par la vue du web ; avec la main du web seule (vue refusée ou `-StridesHorseView=jeu`), 6 sources sur 11 étaient libérables. Corrigé : `AStridesHorse::MirrorClipRefs` (UPROPERTY) rempli par `EnableWebLead` | `Strides.Monte.MirrorRetention` (nouveau : retire `RF_Standalone` des sources comme dans un jeu cuit, passe le ramasse-miettes) : vert ; **mutation** (remplissage retiré) : rouge, « 11 sources, 6 libérées » (`.ue-cache/journaux/j1b-mirror-retention-mutation.log`) |
| Plantage du 26/11 18:28 (`+0x1bb03c`) | **expliqué, sans correction de jeu** : le journal du rapport le symbolise déjà : SIGSEGV (adresse `0x70`) dans `FStridesScenarioPoleGuidedTest::RunTest`, le test alors en cours d'écriture (non commité à 18:28, commité à 19:07 dans `eebd9cfe`). Chemin de test seulement, pas de jeu. Ligne exacte **non récupérable** : la bibliothèque de 18:28 a été reconstruite, aucun dSYM conservé (`atos` sans objet). `PoleGuided` passe depuis (matrices de 21:20 et de ce soir) | rapport `CrashReport-UE-StridesGrandTour-pid-74033-*/StridesGrandTour.log` |
| J1-H 10 lancements, 30 min | **joué par l'agent** : paquets de HEAD+correctifs, **10 lancements** (3 Shipping, 7 Development), **0 plantage** (0 `Critical error` / `Fatal error`, aucun rapport de plantage nouveau). Development : **36,5 min** monde chargé (40,0 min de processus), dont un `kill -9` voulu ; joueur de l'agent : écurie → poteau (≈ 2 min à chaque fois), 4 bilans « Éliminé », 21 refus, 2 obstacles franchis, aucune arrivée | `journaux-j1b.txt`, journaux `j1b-dev01..07.log` (conteneur du jeu) |
| Premier clic absorbé | **conclusion fausse, invalidée par le contrôle de J1b, corrigée en J1c (voir plus bas)** : le protocole mettait une autre fenêtre au premier plan avant le clic, ce qui fait notifier à macOS le déplacement de la fenêtre et masquait le défaut ; un clic absorbé à 22:22:32 (`j1b-dev01.log`, (1730, 885)) manquait à l'extrait. Texte d'origine : un seul clic, le jeu n'étant pas au premier plan, déclenche le bouton : « Entrer en piste » (fenêtre `focuswin` de l'agent au premier plan) et « Recommencer » (alerte système au premier plan, non touchée) ; dans l'éditeur `-game`, « Reprendre » de la pause, jeu actif puis inactif. Le correctif est celui de la 2e correction (NoCapture posé après GameAndUI) ; l'échec du soir précédent tenait à l'alerte ouverte. Tactile non rejoué ici | `02-…`, `04-…`, `journaux-j1b.txt` (« Strides souris », « bouton … cliqué ou touché ») |
| `AndroidFileServer` dans `DefaultEngine.ini` | **corrigé proprement** : greffon limité aux cibles de jeu (`TargetAllowList` Game/Client/Server dans le .uproject) : l'éditeur et la cuisson ne chargent plus son module d'éditeur, qui écrivait le jeton ; jeton fixe retiré de l'ini, serveur éteint en jeu. Le désactiver tout à fait casse le paquet Mac (J1). Aucun module de ce greffon ne vise iOS : rien de perdu | `DefaultEngine.ini` identique (shasum `c4b69e26…`) après un lancement de l'éditeur, une cuisson complète et 7 lancements ; paquet : « Mounting Engine plugin AndroidFileServer », aucun « Plugin failed to load » |
| J1-E record relu après relancement | **fait (record issu d'un scénario, déclaré)** : meilleur temps `cso_train` = 62,967 s écrit par `Strides.Scenario.PoleGuided` (matrice de ce soir), fichier copié tel quel en `strides_main` du paquet ; relancement : « emplacement strides_main lu, 1 meilleur(s) temps cso_train = 62.967 s » (journal ajouté à la lecture) | `journaux-j1b.txt` |
| J1-G record après fermeture brutale | **partiel (preuve faible, reprise en J1c)** : le paquet n'avait rien écrit avant le `kill -9`, le fichier venait d'une copie ; `kill -9` du paquet en épreuve, fichier inchangé (shasum `604cc7cc…`), relancement : record relu. **Non fait** : écriture par le paquet juste avant la fermeture (réglage de la pause) : la ligne de réglage était sous l'alerte système, que l'agent ne touche pas | idem |
| `check-shipping-tools.py` | **dans `package.json` et la matrice** (fait en 2e correction, vérifié ce soir) ; chaîne « Strides souris » ajoutée : 0 / 14 dans le Shipping, 14 / 14 dans le Development | `check-shipping-tools.txt` |
| Incident « Note rapide » | **trouvé et corrigé dans les outils de l'agent** : une touche F injectée (F8) laissait le drapeau Fn posé ; la touche Q injectée ensuite (A du clavier QWERTY) valait Globe+Q et ouvrait Notes au premier plan, deux fois ; le garde-fou « premier plan » a coupé le joueur avant toute touche dans Notes. Drapeaux remis à zéro sur chaque touche (`entrees.py`, `pilote.py`, `suivre.py`). Capture d'écran qui montrait Notes mise à la corbeille, aucune conservée. Notes est resté ouvert sur l'écran de Julien | `dev01/drive.log` |
| Blocages « Waiting for ZenServer » | **3, tous causés par l'agent** : éditeur `-game` lancé sans `-unattended`, donc boîte « Attendre ZenServer ? » en attente ; avec `-unattended` : 0 blocage. Zen et son cache non touchés | `.ue-cache/travail/livraison/j1b/zen-blocages.txt` |

Matrice de fin d'étape : ctest **10 / 10**, Automation `Strides` **50 succès, 0 échec** (`MirrorRetention` en plus), Shipping
**0 / 14** chaînes d'outils. Restent à Julien : arrivée jouée à la main (ou autorisation de lecture rapide de l'écran),
manette et tactile sur appareil, choix n° 9 et 10.

### J1c, correction après contrôle adverse de J1b (27/11 nuit, base `307e4cce`)

Entrées injectées par l'agent (CGEvent, `scripts/unreal/partie-manuelle/`), jeu lancé normalement et **resté au premier
plan** depuis le lancement (plus de passage par une autre fenêtre avant un clic). L'alerte de confidentialité python3.11
est restée à l'écran, non touchée, pendant tous les essais. Jeu à la main par Julien : **à confirmer**.
Sélection : `unreal/docs/livraison/preuves/j1c-20261127/` ; tout le reste : `.ue-cache/travail/livraison/j1c/`.

| Point | État | Preuve |
|---|---|---|
| Premier clic sur les cartes (P1) | **cause trouvée, corrigée, testée moteur, jouée par l'agent en paquet Development**. Cause (journal de diagnostic hors Shipping) : en plein écran fenêtré, la fenêtre native rend une position périmée, **(0, 2159)** au lieu de (0, 0) sur l'écran 1920 x 1080 (`GetFullScreenInfo` compris), et Slate la garde. La recherche du widget sous le pointeur ne trouve alors **rien** : aucun bouton ne répond, quel que soit le nombre de clics, jusqu'à une sortie de l'espace plein écran suivie d'un retour, qui fait notifier le déplacement. La capture de la souris n'y est pour rien (« capture non », haute précision 0). Correction : `ResyncGameWindowPosition`, appelée à chaque image de Slate (Tick du préprocesseur, avant le dessin) et avant chaque clic. Elle recale la fenêtre plein écran sur l'écran du pointeur (règle pure `StridesCore/WindowFit`, ctest `fenetre`, 10 vérifications ; mutation « sans contrôle de taille » : 3 échecs). Un recalage au clic seul ne suffisait pas : le clic courant cherche dans la grille de l'image d'avant (essai `fix2`, constaté). Après correction, lancement neuf, **un seul clic** à chaque fois : « Entrer en piste », « Reprendre » (deux fois), bascule « Tracé au sol », « Recommencer » du bilan « Éliminé ». Shipping : voir la ligne suivante. Tactile sur appareil : non rejoué | `01-…` (avant : 2 clics sans effet), `02-…` à `07-…`, `journaux-j1c.txt` |
| Shipping, premier clic | **joué par l'agent** : paquet Shipping de ce code, lancement neuf, jeu au premier plan, Échap puis **un seul clic** sur « Reprendre » : la carte Pause se ferme (contrôle J1b : elle restait ouverte). Outils absents du Shipping : 0 / 14 chaînes | `09a-…`, `09-…`, `check-shipping-tools.txt` |
| Bande noire de 30 px en haut | **vu une fois, cause à confirmer** : pendant `g1`, 77 s après le lancement, la fenêtre est passée à 1920 x 1050 en (0, 30) (`Viewport Size Mismatch` au journal) ; les clics restaient justes. Rien de tel en `g2` (6 min 30 de monte, même paquet), ni dans les 7 journaux `j1b-dev*` (ancien paquet). P3, suivi | `08-…` |
| J1-G record après fermeture brutale | **fait, écriture par le paquet** : en épreuve, pause, un clic sur « Tracé au sol » ; le paquet réécrit `strides_main.sav` (shasum `604cc7cc…` → `eb824670…`, `courseLine` « false », meilleur temps 62,967 s conservé), puis `kill -9` 6 s plus tard. Relance : « emplacement strides_main lu, 1 meilleur(s) temps cso_train = 62.967 s ». La même bascule donne alors `courseLine` « true » (`74e0ad71…`) : le « false » écrit avant la fermeture brutale a donc bien été relu. Le record lui-même vient toujours d'un scénario (déclaré) : l'arrivée jouée reste à Julien | `journaux-j1c.txt` |
| Texte de la carte Pause coupé en bas (P3) | **infondé, conforme au web** : le corps de la carte défile (`.card-body { overflow-y: auto }`, `src/styles.css:350`) ; le web coupe « sifflet. » au même endroit (`unreal/docs/parite/cso/cmd-pause-844x390-web.png`) ; la molette et le glisser font défiler | parité CSO |
| Matrice de fin d'étape | **verte** : ctest **11 / 11** (`fenetre` en plus), Automation `Strides` **50 succès, 0 échec**, Shipping **0 / 14** chaînes d'outils ; `DefaultEngine.ini` inchangé (`c4b69e26`) après l'éditeur de la matrice | `matrice.txt` |
| `Samples/PixelStreaming2/` non suivi | **ignoré** : scripts copiés par le greffon Pixel Streaming 2 (`Engine/Plugins/Media/PixelStreaming2/Resources/WebServers/get_ps_servers.*`) au lancement de l'éditeur ; ajouté au `.gitignore` | `.gitignore` |

## J2 — Gameplay équestre fiable

| Lot | Contenu | Critères | Tests | Preuves | Dépend de |
|---|---|---|---|---|---|
| J2-A | Allures, cadence, arrêt lisibles : comportement du web conservé (cadence gardée en concours), arrêt et ralentissement documentés dans le HUD | Pas / trot / galop / grand galop atteints et quittés au clavier et au tactile en < 2 s | ctest `csoRideStep` existant ; Automation de contrôle d'allure | captures | J1 |
| J2-B | Saut : appel, trajectoire, réception, refus, dérobé, barre effleurée / tombée conformes au modèle du web (jumpModel.js) | Oracle existant vert ; 20 sauts manuels : résultats conformes à la règle (marge affichée) | ctest oracles, Strides.Parite.CsoRun, scénario | captures avant / après | J2-A |
| J2-C | Monter / descendre, collisions avec décor et tribunes (B9) | Plus de traversée des tribunes ; descente refusée au-dessus de 2,5 m/s comme le web | Automation collisions sur 5 points connus | captures | J1 |
| J2-D | Entraînement à l'abord au paddock du Pôle (vertical + oxer, explications de saut) | Activité lançable, explications en cm comme le web | ctest + scénario | partie manuelle | J2-B |
| J2-E | Commandes tactiles sur iPhone / iPad simulées (844 × 390 et iPad) | Tous les boutons atteignables, zones sûres | Strides.Cso.Controls + captures | captures | J1 |

### État J2 au 27/11/2026 (étape « Gameplay équestre fiable », base `f61faf8d`)

Légende : **écrit**, **compilé**, **testé (ctest / moteur)**, **joué par l'agent** (paquet Development lancé normalement,
entrées injectées par l'agent : touches CGEvent, joueur de l'agent `pilote.py` qui lit l'écran ; ni F8, ni autopilote, ni
`-StridesShots`, ni console). Jeu à la main par Julien : **à confirmer**. Sélection : `unreal/docs/livraison/preuves/j2-20261127/`
(5 captures, extrait du journal du jeu) ; tout le reste : `.ue-cache/travail/livraison/preuves/j2/`.

Audit d'entrée (réel, pas les README) : le jugement des barres, refus, chutes, vibrations et sons était déjà porté et prouvé
(tranche T3, `CsoFences`) ; **écart P1 trouvé** : le cheval du jeu est affiché en vue du web (WildMesh) par défaut, et le web
juge alors les **membres visibles** (`Obstacles._limbJudged`, `PjlHorse._limbContacts`) ; le portage passait
`limbJudged = false` et ne détectait aucun contact. Conséquence mesurée sur l'oracle : avec une marge de trajectoire de
+0,02 à +0,04 m, le web fait tomber la barre (antérieur à 2,3 cm dans la barre, faute) là où le portage annonçait « franchi » ;
même chose pour un postérieur (j2-effleurement, 9,1 cm). Résultat faux : P1. Aucun oracle existant ne contenait de contact
(canal `lc` vide partout) : la règle de `csoLimbContact` n'était donc pas prouvée non plus.

| Point | État | Preuve |
|---|---|---|
| Contacts membres / barres (port de `_limbContacts`, `limbContact.js`) | **écrit, testé ctest, testé moteur, joué** : `StridesCore/LimbContact` (géométrie, choix de l'obstacle jugé ou visé à 4 m, pose précédente, balayage 6 pas, contact le plus profond par barre, au-delà de 1 cm, barre en chute ignorée) ; branché dans `AStridesHorse::PostPoseView` sur la pose finale (replis et bascule compris), contact passé à `csoLimbContact` (barre, faute, cause), son et faute vus par l'épreuve ; `limbJudged` vrai quand la vue du web est active | ctest `limb` : 1 149 cas de `limb_contact.json`, 0 écart (≤ 1e-12) ; ctest `fences` : 10 scénarios `j2-*` exportés du jeu web avec pose des membres (canal `lb`), contacts recalculés identiques au web (5 contacts, écart ≤ 3e-17 m), rejeu complet sans écart |
| Jugement épaules / postérieurs, résultat différé | **testé** : résultat annoncé après le passage des postérieurs (2,2 m) ou 1,2 s, comme le web (témoin « résultat différé » 179 images) | ctest `fences` |
| Saut propre, postérieur qui touche, antérieur qui touche, barre qui tombe, effleurement sans chute, refus, saut en virage | **oracle exporté du web** (`export-cso-runs.mjs --only=j2-…`, cheval WildMesh) et **rejoué** (ctest) ; **scénarios moteur** `Strides.Scenario.Jump.Oracle` pilotés par les entrées du joueur (Espace, manette pour le virage), pose réellement évaluée : **10 / 10** abords avec le même résultat que le web (événements, barres tombées, tintements) ; contacts : **9 / 10** identiques au web, membre compris ; écart de pose déclaré sur `j2-posterieurs` (antérieur à 6,0 cm au web, aucun ici ; barre tombée sous les postérieurs 12 images plus tard : faute, cause et barre identiques) | journal `.ue-cache/journaux/j2-jump-3.log` |
| Sons et annonces de faute | **testé moteur** `Strides.Scenario.Jump.InCourse` : épreuve lancée au poteau (E), « Entrer en piste », cloche, 1 sauté trop loin à l'Espace : toast « Barre au 1 · +4 · Appel trop loin », 4 points, journal d'épreuve, son `railFall`, barre à terre ; **joué en paquet** : toast identique après un contact du postérieur droit (7,1 cm) | capture `040954-…`, `journal-partie-j2.txt` |
| Refus ; dérobés | refus : déjà portés (T3), rejoués avec le cheval WildMesh (`j2-refus-lent`) et 29 refus comptés en partie ; **dérobés : absents du jeu web** (aucune règle dans `src/`), non ajoutés | — |
| Collisions des obstacles | déjà portées (chandeliers, ailes, lice : `horseCollide`, J1) ; inchangées ; rien de neuf constaté en partie | — |
| Trajectoire et calage visuel du saut | inchangés (vue du web, ctest « monte-vue », `Strides.Parite.HorseView`) ; les contacts mesurés sur la pose montrent le calage : 9 / 10 contacts identiques au web | ci-dessus |
| Mutations | `mutations-limb-contact.py` : **26 mutations, 24 détectées**, 2 attendues (cheval d'un autre cavalier ; changement d'obstacle en moins de 0,1 s), raisons écrites ; `mutations-cso-fences.py` : la mutation « profondeur minimale » est désormais détectée (liste corrigée), raisons des deux autres mutations « membres » réécrites ; relancé : **55 mutations, 39 détectées, 16 attendues, code 0** | `.ue-cache/travail/livraison/mutations-fences-2.log` |
| Matrice de fin d'étape | **verte** : ctest **11 / 11**, Automation `Strides` **52 succès, 0 échec** (`Jump.Oracle`, `Jump.InCourse` en plus ; 1 attente « Waiting for ZenServer » résolue seule, aucun arrêt d'éditeur), paquets Development et Shipping de ce code (`-skipcook` : contenu inchangé), Shipping **0 / 14** chaînes d'outils ; captures CSO G5 non refaites (aucun visuel du CSO touché) | `check-shipping-tools.txt`, `.ue-cache/journaux/j2-matrice-automation.log` |
| Partie en paquet (Development, entrées injectées) | **jouée par l'agent** : écurie → poteau, invite « E · Chrono », E, « Entrer en piste » au clavier, 8 manches, 7 « Recommencer » au clavier ; **1 obstacle franchi** (1, marge 0,26 m), **4 fautes** dont **2 par contact d'un membre** (postérieur droit 7,1 cm, postérieur gauche 9,5 cm : « Barre au 1 · +4 »), 29 refus, 8 bilans « Éliminé », 0 `Fatal` / `Critical error`. Option `rafale=<m>` ajoutée au joueur de l'agent (SAUT toutes les 0,2 s dès <m> m). **Pas obtenu : parcours complet** (même limite qu'en J1 : zone d'appel ratée, refus) ; à confirmer par Julien | `journal-partie-j2.txt`, captures |

Écarts déclarés :
- **ordre dans l'image** : le web mesure les membres pendant `horse.update`, avant `Obstacles.updateHorse` ; le portage après
  l'animation (après `updateHorse` de la même image). Effet seulement si un contact et l'annonce différée tombent sur la même
  image (non vu dans les 10 scénarios ni en partie).
- **P1 candidat, à confirmer** : en partie (manche 8), une faute « au 2, saut trop court » a été annoncée à l'abord du 1, avec
  « Erreur de parcours : ce n'est pas le 1 », alors que le cheval venait de l'autre côté de la carrière (capture `041240-…`).
  Lecture : un passage de l'oxer 2 resté ouvert (épaules entrées sans ressortir, refus contre l'oxer) est annoncé à l'abord
  suivant, comme le prévoit `_judge` du web (« résultat précédent encore en attente »), et « Recommencer » ne remet pas
  `horse._pass` à zéro, ni au web ni ici. Code porté ligne à ligne : défaut probablement **commun au web**. Non corrigé
  (le web tranche) ; à reproduire au web puis à décider (voir décision demandée).
- les refus comptés juste après « Recommencer » quand le cheval est resté devant un obstacle (manches 7 et 8) : même
  comportement que le web (pas de remise en place au recommencement) ; à confirmer.

### État J2b au 27/11/2026 (étape « J2 suite : faute fantôme et lots restants », base `bcafa138`)

Même légende que J2 (**écrit**, **compilé**, **testé ctest / moteur**, **joué par l'agent** avec entrées injectées ; jeu à
la main par Julien : **à confirmer**). Sélection : `unreal/docs/livraison/preuves/j2b-20261127/` ; reste :
`.ue-cache/travail/livraison/j2b/` et `.ue-cache/travail/livraison/preuves/j2b/`.

**Faute fantôme (P1 candidat de J2) : reproduite au web et dans Unreal, corrigée dans le portage (option b).**

- Cause relevée dans le code du web : `horse._pass` (passage d'obstacle en cours) n'est remis à zéro que par
  `horse.setPosition` ; « Recommencer » (`courses.js:428-431`) et l'entrée en piste (`courses.js:446-466`) ne touchent pas
  au cheval. Un passage resté ouvert (épaules entrées dans l'oxer au sol après un appel bien trop tôt, cheval arrêté entre
  les barres, sortie jamais franchie) survit à la manche et est annoncé au premier saut suivant (`_judge` : « résultat
  précédent encore en attente »).
- **Reproduit au web** (lecture seule, Playwright sur Vite 5178) : scénario `j2b-fantome` ajouté au banc
  `scripts/unreal/export-cso-runs.mjs` (canal `ps` = `horse._pass` à chaque image ; actions `ride` et `noPlace` qui ne
  posent pas le cheval, puisque `setPosition` oublierait le passage) : le 1 franchi, l'oxer 2 sauté à 7,5 m (passage
  ouvert, faute `short`, image 308), temps limite, « Recommencer », chevauchée jusqu'au 1 sauté : à l'appel du 1,
  `obstacle:fault 2 (marge −0,85, short)` et toast « Erreur de parcours : ce n'est pas le 1 » (image 6795). Oracle hors
  index : `.ue-cache/travail/livraison/j2b/web-oracle/`.
- **Même trace qu'en partie** (J2, manche 8 : « obstacle:fault 2, marge −0,85 m, cause short » puis « Erreur de
  parcours ») et **reproduit dans le moteur** : `Strides.Scenario.Jump.Fantome`, passe « comportement du web » (remise
  désactivée par un réglage de test absent du Shipping) : faute du 2 et « Erreur de parcours » à l'abord du 1.
- **Gravité revue : P2, pas P1.** Mesuré au web et dans Unreal : 0 point compté (la faute d'un autre obstacle ne passe
  que par `wrongCourse` : toast, astuce et son de faute) ; le 1 reste franchi. Une variante P1 n'existerait que si le
  passage ouvert était sur l'obstacle 1 (le premier saut de la manche suivante le continuerait) ; le 1 du Pôle est un
  droit, dont l'entrée et la sortie se franchissent dans la même image : non atteignable sur ce parcours.
- **Correction (option b de l'arbitrage, remise à zéro, pas une nouvelle règle)** : `strides::csoEntryResetPass`
  (StridesCore/CsoFences) appelé par `AStridesHorse` à chaque remise des barres de l'entrée en piste (première manche et
  « Recommencer ») ; dernier refus et dernier saut gardés ; option c (fermeture à 8 m) **non appliquée**. Écart volontaire
  au web, documenté (choix n° 11 ci-dessous).
- Tests : ctest `fantome` (cœur : sans remise, faute du 2 annoncée à l'abord du 1 comme au web ; avec remise, rien ;
  mutation « remise vide » détectée : 2 échecs) ; Automation `Strides.Scenario.Jump.Fantome` (moteur, entrées du joueur :
  Espace, S tenu, bouton « Recommencer », manche 2 conduite au stick sans pose) : web → défaut reproduit ; portage →
  aucune « Erreur de parcours », aucune faute du 2, le 1 franchi, 0 point, prochain obstacle 2.

**Lots J2 restants.**

| Lot | État | Preuve |
|---|---|---|
| J2-A allures au clavier | **testé moteur** `Strides.Ride.Gaits` (W tenu, S tenu, ligne droite de la carrière) : pas 0,07 s, trot +1,37 s, galop +1,37 s, grand galop +1,27 s (7,02 m/s) ; retour galop 0,00 s (seuil 7,0 m/s), trot +1,27 s, pas +1,37 s, arrêt +1,37 s : chaque changement **< 2 s** ; cadence gardée sans touche (7,02 m/s après 1 s, comportement du web en concours). Pas de nouvel affichage d'aide (B8 reste P2). Tactile : non mesuré ici (voir J2-E) | journal `.ue-cache/journaux/j2b-tests-2.log` |
| J2-C tribunes (B9) | **écrit, testé ctest et moteur** : tribunes du Pôle pleines comme au web (`world.js buildStands` : boîte « stands » w × d sans sommet) — cheval : `strides::addStands` dans les colliders du parcours ; cavalier à pied : boîte invisible qui ne bloque que les pions (ni caméra ni visibilité). Oracle `colliders.json` régénéré par `export-colliders.mjs` avec les tribunes et 3 abords (dont un en saut) : ctest `colliders` 637 vérifications, 0 échec ; `Strides.World.Stands` : 5 abords au galop, 0 image dans l'emprise, contact sur les 5 ; piéton arrêté au bord ; la caméra traverse la boîte | idem |
| J2-C descente | **déjà porté** (player.js:225 : « Descendre » proposé sous 2,5 m/s hors saut) ; **testé moteur** dans `Strides.World.Stands` : E refusé à 3 m/s, descente à l'arrêt | idem |
| J2-C caméra collée au mur au départ | **non reproduit** : aucune trace précise dans l'audit ni dans les captures de J1/J2 ; la caméra de concours garde sa sonde portée en T6 (`t6-tribunes`, `t6-mat`). À décrire (lieu, vue) pour être traité ; à confirmer par Julien | — |
| J2-D entraînement au paddock | **fait en J2c (voir plus bas)** ; état J2b : non fait : activité `cso_warmup` du web (`activities.js:145` : paddock d'échauffement, vertical et oxer, explication de chaque saut, barres remontées) absente du portage ; le bouton « S'entraîner » du bilan existe mais ne lance pas cet entraînement | — |
| J2-E tactile | **partiel, inchangé** : `Strides.Cso.Controls` couvre 844 × 390 et 667 × 308 (relevés du web) ; format iPad non relevé ; appareil réel : J6 | — |
| Partie en paquet (Development, entrées injectées par l'agent) | **jouée par l'agent** : écurie → poteau (pilote), E, « Entrer en piste », 3 manches, 2 « Recommencer » au clavier. Manche 2 : refus contre l'oxer 2 en fin de manche, passage resté ouvert ; à l'entrée en piste de la manche 3, journal « entrée en piste, passage resté ouvert oublié (obstacle 2, faute 1) » ; premier saut de la manche 3 (le 1) : seulement « Barre au 1 · +4 · Barre touchée par les postérieurs » (contact réel du postérieur droit, 9,1 cm), **aucune faute du 2, aucune « Erreur de parcours »** (0 dans tout le journal), 0 `Fatal` / `Critical error`. Pas de parcours complet (mêmes limites du joueur de l'agent qu'en J2). Tribunes : **non jouées en paquet** (prouvées en ctest et dans le moteur seulement). Jeu à la main par Julien : à confirmer | `journal-partie-j2b.txt`, `055247-manche3-barre-au-1-sans-erreur.jpg` |
| Matrice de fin d'étape | **verte** : ctest **11 / 11** (bancs `fantome` et `colliders` étendus), Automation `Strides` **55 succès, 0 échec** (`Jump.Fantome`, `Ride.Gaits`, `World.Stands` en plus ; 0 attente Zen sur ce passage, 1 attente résolue seule sur chacun des deux passages ciblés, aucun éditeur arrêté), paquets Development et Shipping de ce code (`-skipcook` : contenu inchangé), Shipping **0 / 14** chaînes d'outils (le réglage de test `bEntryPassResetForTest` n'existe que sous `WITH_DEV_AUTOMATION_TESTS`) ; captures CSO G5 non refaites (aucun visuel du CSO touché) | `check-shipping-tools.txt`, `.ue-cache/journaux/j2b-matrice-automation.log` |

Alerte macOS : une deuxième alerte de confidentialité (python3.11, enregistrement de l'écran) est passée au premier plan
pendant la partie, bouton « Autoriser » en surbrillance ; le garde-fou `front` du plan a arrêté les touches ; le jeu a été
remis au premier plan par `open`, l'alerte **n'a pas été touchée**.


### État J2c au 27/11/2026 (correction de J2b après contrôle adverse, base `126d2493`)

Même légende. Sélection : `unreal/docs/livraison/preuves/j2c-20261127/` ; reste : `.ue-cache/travail/livraison/preuves/j2c/`
et `.ue-cache/travail/livraison/j2c/`.

**J2-D entraînement au paddock (problème majeur du contrôle) : fait.**

- **Web relevé** (lecture seule, Playwright sur Vite 5178) : `scripts/unreal/export-cso-training.mjs` lance l'activité
  `cso_warmup` comme le bouton « S'entraîner » (`startTraining`) dans le jeu web réel, relève l'objectif à 9 positions
  (loin, à pied, 60 / 50 / 47 / 19 m, dans le paddock), puis transmet aux écouteurs 8 événements d'obstacle (marges 8,5 /
  31 / 11,5 / 0,4 cm, faute avec et sans cause, refus, obstacle du parcours ignoré) et « Terminer » : appels de
  l'interface, son notify, mode de concours, action « Terminer », carte de fin. Oracle `unreal/core/tests/oracles/cso_training.json`
  (français et anglais).
- **Cœur** `strides::CsoTraining` (C++20 sans Unreal) : ctest `entrainement` **286 vérifications, 0 échec** ; mutation
  « rayon du goto 13 m » détectée (2 échecs).
- **Monde** : vertical (1,10 m) et oxer (1,00 m) du paddock exportés du web (`cso_fences.json « warmup »`, 11 maillages
  ajoutés par `import-cso-fences-add.py`, aucun maillage existant réimporté) ; lice du paddock (`rectFence 'e', 6 m`) dans
  les colliders du cheval et dans l'oracle `colliders.json` (ctest `colliders` **686 vérifications, 0 échec**, 3 abords du
  paddock ajoutés) ; poteau « Chrono » de l'activité au paddock (`a.start + 3 m`).
- **Jeu** : « S'entraîner » au bilan lance l'entraînement 300 ms après la fin de l'épreuve ; « Rejoins le paddock… ·
  distance » puis, dans le paddock, astuce de 7 s, mode de concours (caméra, commandes, bouton SAUT et zone d'appel),
  toasts « Sans faute · N cm de marge » / « Barre · cause » / « Refus : trop près… », barres remontées 2,5 s après,
  « Terminer » (E / X / bouton Action, priorité 2), fin. L'épreuve du Pôle ne voit plus que la course « cso »
  (resetRails, capacité, événements).
- **Testé moteur** : `Strides.Scenario.Training` (entrées du joueur : E, S tenu, bouton « S'entraîner », stick, Espace) :
  épreuve éliminée, « S'entraîner », entraînement lancé en 9 à 30 images, paddock atteint au stick par l'ouverture est,
  vertical sauté (« Sans faute · 31 cm de marge »), oxer sauté en zone loin (« Barre · Appel trop loin », barre remontée),
  refus au trot (« Refus… »), « Terminer » par E (« Entraînement terminé », « 1 saut sans faute sur 2. »), poteau du Pôle de
  nouveau proposé, barres du parcours intactes ; poteau du paddock : E lance un second entraînement.
- **Joué par l'agent dans le paquet Development** (entrées injectées CGEvent, captures système ; journal
  `journal-partie-j2c.txt`) : écurie → poteau du Pôle (pilote), E, « Entrer en piste », S tenu jusqu'à l'élimination,
  bilan, **« S'entraîner » au clavier** → « ENTRAÎNEMENT À L'ABORD », objectif « Rejoins le paddock d'échauffement du Pôle ·
  100 m » et ligne « Paddock du Pôle · 136 m » (capture `083025-entrainement-lance.jpg`) ; paddock atteint en suivant la
  ligne (capture `083227-etat-paddock.jpg`, vertical visible) ; **un refus** sur un obstacle du paddock avec le toast
  « Refus : trop près, appelle plus tôt » ; « Terminer » au clavier → « Entraînement terminé · 0 saut sans faute sur 0 ».
  **Aucun saut franchi dans le paquet** : le joueur de l'agent n'a pas de repère pour viser dans le paddock (pas de
  pastille au web pendant l'entraînement) et le jeu a perdu le premier plan 6 fois en 2 minutes (application Claude passée
  devant, garde-fou `front`) ; les sauts sont prouvés dans le moteur seulement. 0 `Fatal` / `Critical` / `Ensure`.
  Jeu à la main par Julien : à confirmer.

**Autres points du contrôle.**

| Point | État | Preuve |
|---|---|---|
| Tribunes (mineur) | **mutation ajoutée** : `Strides.World.Stands` retire le collider « stands » et vérifie que le premier abord entre alors dans l'emprise (test vert = mutation détectée). Piéton : toujours un balayage de capsule, pas un pion qui marche ; tribunes non jouées en paquet | journal `.ue-cache/journaux/j2c-stands.log` |
| Faute fantôme en paquet (mineur) | inchangé : cas non provoqué par le contrôle ; preuves moteur et ctest de J2b | — |
| J2-A / J2-E (mineur) | inchangés (clavier seulement, iPad et appareil non relevés) | — |
| Alertes macOS (mineur) | toujours présentes (4 alertes python3.11 superposées au centre de l'écran pendant toute la partie) ; **aucune touchée** ; à traiter par Julien | captures |

**Matrice de fin d'étape : verte.** ctest **12 / 12** (nouveau banc `entrainement`, `colliders` étendu) ; Automation
`Strides` **56 succès, 0 échec** (`Strides.Scenario.Training` en plus ; 1 attente Zen résolue seule, aucun éditeur
arrêté ; tests `Parite.CsoScenery`, `Scenario.PoleLoop`, `Scenario.PoleRun` adaptés : ils comptent désormais les obstacles
du parcours seuls, les deux du paddock suivant) ; paquet Development cuit (nouveaux maillages) puis reconstruit sur le
commit, paquet Shipping (`-skipcook`) : **0 / 14** chaînes d'outils (`check-shipping-tools.txt` ; le réglage
`SetStandsForTest` n'existe que sous `WITH_DEV_AUTOMATION_TESTS`). Captures CSO G5 non refaites (carrière du Pôle non
modifiée ; paddock vu dans les captures de la partie).

Choix nouveaux : n° 12 et 13 ci-dessous.

### État J2d au 27/11/2026 (correction de J2c après contrôle adverse, base `126d2493`)

Même légende. Sélection : `unreal/docs/livraison/preuves/j2d-20261127/` ; reste : `.ue-cache/travail/livraison/preuves/j2d/`
(captures horodatées, `drive.log` des entrées injectées, journaux `j2d-g1..g3.log` du paquet) et `.ue-cache/travail/livraison/j2d/`.

**HUD de l'entraînement au paddock (problème majeur du contrôle) : corrigé, vu à l'écran dans le paquet.**

- **Cause confirmée** : `AStridesHUD::DrawHUD` sortait tôt dès que le modèle du HUD masquait la minicarte (classe
  `cso-ctl`), et l'interface UMG d'épreuve n'a ni objectif ni bouton d'action. Le web ne masque la télémétrie et le bouton
  d'action que sous `cso-sober` (`kind === 'cso'`, `hud.js:390-392`, `styles.css:988-995`) et l'objectif que sous
  `cso-on` (tableau d'épreuve).
- **Code** (`4b1d8317`) : `RaceOverlay` / `DrawRaceOverlay` dessinent en mode concours l'objectif (haut gauche), la
  télémétrie « allure · km/h » (bas centre, km/h arrondis comme `hud.js:252`) et l'invite « E · Terminer », chacun selon
  le masque du modèle ; en épreuve (`cso-sober`, `cso-on`) la surcouche reste vide. Le modèle décide aussi pour un
  entraînement lancé au poteau du paddock sans épreuve préalable. La ligne d'objectif identique à la ligne d'état n'est
  plus répétée (doublon « Rejoins le paddock… », P3 du contrôle).
- **Testé moteur** : `Strides.Scenario.Training` appelle `DrawHUD` sur une toile 844 × 390 et lit le texte rendu :
  « Entraînement : 0 saut sans faute sur 0 », « PAS · 11 km/h », « E  ·  Terminer » ; « 1 saut sans faute sur 1 » après
  le vertical ; même rendu au poteau du paddock. `Strides.Cso.RunInGame` : surcouche vide en épreuve. Avant correction,
  le même test échouait (télémétrie et invite vides, journal `j2d-hud-1.log`).
- **Vu dans le paquet Development** (entrées injectées par l'agent, CGEvent, captures système) : `121743-paddock-hud.jpg`
  montre en même temps l'objectif « Entraînement : 0 saut sans faute sur 0 », « E · Terminer » et « PAS · 2 km/h » ;
  `123004-terminer.jpg` : « Terminer » par E (invite lue à l'écran, plus à l'aveugle) → « Entraînement terminé · 0 saut
  sans faute sur 0 » ; `guidage-carriere-…jpg` : objectif affiché une seule fois.

**Guidage « Paddock du Pôle » (défaut trouvé en jouant, P2 corrigé).** La ligne visait le centre du paddock en ligne
droite : cheval arrêté contre la lice nord du paddock, puis contre la lice ouest de la carrière (l'entraînement part du
bilan, cheval dans la carrière). `PaddockGuideAim` (`58c53baf`) : sortie de la carrière par son ouverture sud (autour des
obstacles), coin sud-ouest, allée, ouverture est du paddock, centre. Testé moteur (la ligne suivie au stick : depuis la
lice ouest de la carrière en 2 679 images, depuis le nord du paddock en 686) ; **joué en paquet** : bilan → « S'entraîner »
au clavier → ligne suivie par le joueur de l'agent (`suivre.py`) jusqu'au paddock (« 173 m · demi-tour » puis 19 m, étape
d'entraînement atteinte). Choix signalé n° 14 ci-dessous (le GPS du web n'est pas porté).

**Saut franchi au paddock dans le paquet (mineur) : toujours non obtenu.** Joueur `viser.py` (cercle à main droite,
tout droit si le bouton SAUT s'allume, SAUT au vert) : 555 lectures sur 3 essais, 0 bouton allumé détecté, 2 refus
(toasts « Refus : trop près, appelle plus tôt » au journal à 11:24:42 et 11:24:47 UTC) ; puis conduite pas à pas sur
captures : vertical manqué à droite. Les sauts sans faute et les barres avec cause restent prouvés dans le moteur seulement
(scénario qui pose le cheval à 13 m, comme relevé par le contrôle). À confirmer par Julien au clavier.

**Environnement de la partie (à connaître pour rejouer).** Le poste est partagé : boîte du trousseau « security veut
utiliser… » ouverte à répétition par le gateway OpenClaw (`security find-generic-password`, Chrome Safe Storage puis
`strides-ai-backoffice-session`), qui prend le premier plan et masque le haut-centre de l'écran (zone des toasts et de
l'astuce de 7 s : **non vérifiables à l'écran dans cette partie**) ; une touche S injectée est arrivée une fois dans son
champ (6 caractères, jamais validés ; aucune touche Entrée envoyée, aucun bouton touché). Chrome piloté par le gateway
(ports 18804-18806) a pris le premier plan deux fois. Deux clics souris dans le jeu à 11:14-11:15 (heure de Paris) ne
viennent pas de l'agent (bilan quitté). Mémoire saturée (swap 11,5 Go sur 12) : deux `CrashReportClient -Unattended`
bloqués à 100 % CPU depuis 17 h et 2 jours (anciens plantages d'éditeur) ont été arrêtés ; les rapports restent sur
disque, les deux autres (fenêtres) n'ont pas été touchés. Aucune alerte de confidentialité touchée.

| Point du contrôle | État | Preuve |
|---|---|---|
| HUD d'entraînement (majeur) | **corrigé, vu en paquet** | `121743-paddock-hud.jpg`, `123004-terminer.jpg`, `Strides.Scenario.Training` |
| Saut franchi en paquet (mineur) | **non obtenu** ; moteur seulement | `122446-viser-0080.jpg` (refus, cheval dans l'oxer), journal |
| Objectif en double (mineur) | **corrigé** | `guidage-carriere-…jpg` |
| Alertes et fenêtres système (mineur) | toujours présentes, aucune touchée ; trousseau ajouté à la liste | captures |

**Matrice de fin d'étape.** ctest **12 / 12** ; Automation `Strides` **56 succès, 0 échec** (sur `4b1d8317`, 1 attente
Zen résolue seule, aucun éditeur arrêté) ; `Strides.Scenario.Training` et `Strides.Cso.RunInGame` repassés verts sur
`58c53baf` ; paquets Development (cuisson complète puis `-skipcook` sur chaque commit) et Shipping reconstruits sur `58c53baf` :
**0 / 14** chaînes d'outils dans le Shipping (`check-shipping-tools.txt`). Captures CSO G5 non refaites (carrière du Pôle non modifiée).

## J3 — Monde vivant de Deauville

| Lot | Contenu | Critères | Tests | Preuves | Dépend de |
|---|---|---|---|---|---|
| J3-A | Circulation (src/gameplay/npcs.js:73 `Car`, :323 `TrafficFx`) sur les 8 routes | Voitures sur les routes, arrêt devant le cheval, pas de collision bloquante | ctest de la logique de suivi de route (portée dans StridesCore) | captures, vidéo | J1 |
| J3-B | PNJ piétons et ambiance (npcs.js:16 `WalkAI`, :421 `Ambient`) | Densité et zones du web | ctest | captures | J3-A |
| J3-C | Jour / nuit, météo, marées (src/world/weather.js, game.js:824) | Heure du jeu suit le web ; ciel et lumière changent | ctest des fonctions de weather.js portées | captures à 4 heures | J1 |
| J3-D | Lieux et intérieurs utiles (sellerie, clinique, cafés), boutiques (shops.js:38), fers d'or (collectibles.js:16) | Chaque POI a une entrée ou une action | ctest | captures | J3-A |
| J3-E | Performance du monde vivant sur Mac et budget iOS mesuré (dessin, triangles, mémoire) | Valeurs mesurées et écrites | -StridesShots=perf **hors Shipping** | relevé | J3-A à J3-D |

### État J3 au 27/11/2026 (étape « Monde vivant de Deauville », base `d6c08ee7`)

Légende : **écrit** (code), **compilé**, **testé moteur** (Automation ou ctest), **joué par l'agent** (paquet, entrées
système injectées par l'agent : CGEvent, captures `screencapture` ; jeu à la main par Julien : **à confirmer par Julien**).
Sélection : `unreal/docs/livraison/preuves/j3-20261127/` (1,7 Mo) ; reste : `.ue-cache/travail/livraison/preuves/j3/`
(captures horodatées, `drive.log`, journaux `j3-g1.log`, `j3-g2.log`, `j3-perf-844*.log`, sauvegardes avant / après).
Actifs définitifs, provisoires et hors V1 : [`actifs.md`](actifs.md).

**Ordre suivi : chemin principal d'abord.**

| Lot | État | Preuve |
|---|---|---|
| Mini-carte dans le sens du web (tournée selon le regard, ronde, portée selon la vitesse, repères au bord, flèche, N) | **testé moteur, joué** | ctest « monde-vivant » (90 images du web, écart < 5e-7) ; `Strides.Hud.MinimapRotation` (flèche en haut, N en bas en regardant le sud, à gauche en regardant l'est) ; captures `144105`, `144623` |
| GPS : guidage « GPS · lieu · distance · direction » vers la mission, balise, itinéraire sur la carte (direct à cheval, comme `gps.js`) ; « Itinéraire » de l'app Activités vers le chrono du Pôle | **testé moteur, joué** | `Strides.Phone.MissionFlow` ; paquet : mission « Trouver un professionnel » suivie au GPS de l'Écurie du Val à Deauville City (451 → 23 m, `suivre.py` mode gps), « Premier concours » jusqu'au Pôle International |
| Téléphone : 12 apps de l'accueil du web, app Strides (offres, demande, « Accepter la mission » en deux touchers ≥ 350 ms, rangé 1,3 s après), Activités (Itinéraire), Carte plein écran, autres apps « pas encore portée » ; clavier, souris, doigt | **testé moteur, joué au clavier** | `Strides.Phone.MissionFlow` ; journal `j3-g1.log` : `offer:tuto` → `accept` ×2 → `career start: tuto (téléphone)` |
| Missions et progression : 4 missions acceptées au téléphone et terminées en paquet (tuto, m1, m2, m3) : 440 crédits, 490 réputation | **joué par l'agent** | `journal-parties-g1-g2.txt` |
| Sauvegarde automatique (12 s, acceptation, fin de mission) et reprise au lancement ; mission en cours rechargée en point de reprise « REPRISE » (le web ne relance pas une mission seul) | **testé moteur, joué** | paquet relancé : « reprise au lancement faite », `offer:m3` en tête, acceptée puis terminée au Pôle ; Shipping relancé : 440 crédits, 490 réputation, offre suivante « Groom du matin » (`1559-shipping-reprise.jpg`) |
| J3-A circulation : 7 voitures du web (`Car` porté : voie de droite, 50 / 70 km/h, cheval croisé à 20 km/h, arrêt 5 m avant l'obstacle, klaxon devant un piéton, priorité à droite, demi-tour) | **testé (ctest + moteur), vu en paquet** | ctest (4 scénarios du web, écart < 1e-6 m) ; `Strides.World.AmbientLife` (2 voitures arrêtées derrière le cheval, klaxon devant le piéton) ; paquet : voiture arrêtée à 5,0 m du cheval, 0 klaxon (`perf-voiture-arretee-devant-cheval.jpg`) |
| J3-B passants et foule : 24 passants (ville, Planches, palefreniers) et 8 spectateurs du Pôle, séparation des passants, arrêt face au joueur | **testé, vu en paquet** | ctest ; `perf-passants-planches.jpg` |
| J3-C jour / nuit, météo, marées | **non fait** | hors de cette étape (voir actifs.md) |
| J3-D intérieurs, boutiques, fers d'or | **non fait** | idem |
| J3-E coût du monde vivant à 844 × 390 (paquet Development, Metal, Mac mini) | **mesuré** | `perf-monde-844.json` : jeu 1,52 → 1,96 ms (médiane, + 0,44 ms), GPU 14,6 → 14,4 ms, image 16,7 ms (60 i/s tenues), mémoire 3 065 → 3 084 Mo (+ 19 Mo) ; 170 pièces (≤ 170 appels de dessin), 80 544 triangles au LOD 0 (test moteur). Appels de dessin du RHI : compteur resté à 0 dans le paquet, **à confirmer** ; valeurs iPhone : **à confirmer sur appareil (J6)** |

**Défauts trouvés en jouant.** Corrigés : « rejoindre town » (identifiant du lieu au lieu de son nom, P3) ; têtes en
sphères trop coûteuses (109 216 triangles, P2) ; **une mesure `-StridesShots` a écrasé la sauvegarde** (outil avec
sauvegarde automatique, P1 côté outil, jamais côté joueur) : la sauvegarde de la 2e partie a été restaurée depuis la copie
gardée, et le mode capture n'écrit plus la sauvegarde (vérifié par empreinte md5 avant / après une mesure). Ouverts : HUD
et mini-carte trop grands à 844 × 390 (P2, J5-A) ; le téléphone dessiné est petit sur grand écran (P3) ; voitures et
passants provisoires (P2, actifs.md) ; touches SAUVER / CHARGER masquées mais textes présents dans le binaire Shipping
(P3, non comptés par le contrôle des 14 chaînes).

**Environnement des parties.** La boîte du trousseau « security veut utiliser… strides-ai-backoffice-session » est restée
ouverte au centre de l'écran toute la partie 1 et 2 (elle masque le haut du téléphone sur les captures ; le journal du jeu
fait foi pour les écrans) ; puis une boîte « CrashReportClientEditor a quitté de manière imprévue » pendant la partie
Shipping. Aucune n'a été touchée ; aucune touche n'est arrivée dans le champ du trousseau (premier plan vérifié avant chaque
groupe de touches, clic dans le jeu d'abord). Aucune alerte de confidentialité touchée.

**Matrice de fin d'étape** (sur `0e9566a6`) : ctest **13 / 13** ; Automation `Strides` **59 succès, 0 échec** ;
paquets Development (cuisson complète puis `-skipcook`) et Shipping reconstruits : **0 / 14** chaînes d'outils dans le
Shipping, et `perf-monde` absent du Shipping. Attentes « Waiting for ZenServer » : 6 lancements d'éditeur sur 7 en ont eu une, toutes résolues seules ; aucun éditeur arrêté.

### Correction de J3 après contrôle adverse (27/11 soir, base `d6c08ee7`)

Légende inchangée (écrit, compilé, testé moteur, joué par l'agent avec entrées système injectées par l'agent ; jeu à la
main par Julien : **à confirmer par Julien**). Preuves : `.ue-cache/travail/livraison/preuves/j3c/` (captures
horodatées, `drive.log` par dossier, journaux du jeu `j3c-g1.log` à `j3c-g3.log` en heure UTC, `journal-carriere.txt`,
sauvegardes avant / après) ; sélection versionnée : `preuves/j3c-20261127/`.

| Problème du contrôle | Verdict | Ce qui a été fait | Preuve |
|---|---|---|---|
| Missions et progression inventées (titres, lieux, gains de m1 à m3, fugueur, plage, csi3, gp) | **fondé, P1, corrigé** | Liste écrite à la main le 17/11 retirée de `world_architecture.json`. `scripts/unreal/export-missions.mjs` importe les modules du web sous Node (`story.js` `STORY`, `story2.js`, `parisGP.js`, `config.js` `REPUTATION`) et calcule les offres avec la vraie `MissionManager.refreshOffers` → `Content/Data/story_missions.json` et oracle. `StridesCore/Career` (offres, verrou de palier, acceptation, paiement unique, paliers) | ctest « carriere » 225 vérifications (m1 « Deux écuries, une matinée » 90 € / 60, m3 150 € + dotation / 200, fugueur 160 / 200, csi3 500 / 450, 23 relevés d'offres du web) ; tests moteur `Strides.Career.Story`, `Strides.World.CareerGraph` (somme du web 4 130 € / 5 510 points) |
| Tuto et m1 terminés 0,1 s après l'acceptation | **fondé, corrigé** | Chaque mission suit un **itinéraire relevé dans les étapes du web** (positions, textes, rayons) : tuto = entrée de la carrière du Val, 5 anneaux, Camille (7 étapes) ; m1 option Val (boxes, Iris, Narval, Camille) ; m2 option seul·e (obstacles 1 à 5 du Pôle, retour, Opale) ; m3 (parking des camions du Pôle, secrétariat, **épreuve du Pôle**, équipe) ; groom (foin ×4) ; transport (Haras, Pôle, Manon). Les 10 autres : lieu du web, déroulé J4-C. Étapes d'action non portées listées dans `skipped` | Paquet Development, entrées injectées : tuto acceptée au téléphone à 17:10:56 (UTC), 1re étape franchie à 17:11:58, payée à la 7e à 17:17:22 (+50 €, +60) ; m1 acceptée 17:18:31, payée 17:28:26 (+90 €, +60 ; total 140 € / 120) ; `journal-carriere.txt` |
| Voiture arrêtée devant le cheval vue seulement dans l'outil perf-monde | **fondé** | Critère J3-A ramené à **partiel** : arrêt prouvé par ctest et Automation, vu dans l'outil de mesure ; **aucune partie par entrées injectées ne l'a montré** (ni celles du contrôle, ni celles-ci) | — |
| GPS « direct à cheval » dans les façades et contre la lice | **fondé (P2), non corrigé** | Règle du web gardée (`gps.js` : direct à cheval). M3 passe désormais par le parking des camions et le secrétariat, hors de la lice. Reconnaissance de m2 : le cheval bute contre l'oxer n° 1 (le web la fait à pied ; le portage n'a pas de marche à pied utilisable, voir plus bas) → rayon 7 m au lieu de 4,5 (choix n° 20) | captures `m2/`, `m2d/` |
| Clavier du téléphone perdu après « Retour arrière » ; fuite des touches vers le cheval | **cause trouvée, corrigé ; fuite infondée** | Le Retour arrière (kVK_Delete) n'avait **aucun code** dans la table des touches : il n'arrivait jamais au jeu, et l'Entrée suivante touchait l'élément « ‹ Retour » de l'écran (ligne `back (écran map)` du journal du contrôle). Ajouté avec l'Entrée du pavé ; ctest. La « fuite » : la capture `g2-itin` est prise **après** « Itinéraire », qui range le téléphone (journal du contrôle : `itinerary:cso_train` puis `fermé` à 15:50:55) ; les touches suivantes vont légitimement au cheval | ctest « oracles » (codes physiques) ; `ctrlJ3-g2.log` lignes 1003-1051 |
| Plantage `AStridesHUD::DrawHUD` sous `-nullrhi` non signalé, boîte du rapport de plantage | **fondé, déjà corrigé avant 2ebc5a34, désormais signalé** | Plantage du 27/11 14:17 (pendant le développement de J3) : `AHUD::DrawRect` sans `FCanvas` sur une toile de test ; les enveloppes `DrawRect` / `DrawText` / `DrawLine` gardées par `Canvas->Canvas` sont entrées dans `2ebc5a34` (14:26). Le `CrashReportClient` 10899 resté ouvert a été arrêté (SIGTERM) ; la boîte système « CrashReportClientEditor a quitté » a été fermée par « Ignorer » | `Strides.Hud.MinimapRotation` vert (2 matrices) |
| J3-E : appels de dessin à 0, triangles comptés par test | **fondé, reste partiel** | Non repris dans cette correction | — |
| SAUVER, CHARGER, MISSION dans le binaire Shipping ; clic souris non prouvé en Shipping | **fondé, corrigé (libellés) ; clic à confirmer** | Les trois boutons ne sont plus construits en Shipping ; ajoutés au contrôle `check-shipping-tools.py` (17 chaînes) | contrôle du Shipping ci-dessous |
| J3 incomplet (voitures garées, véhicules pilotables, cavaliers et chevaux d'ambiance, commerces, intérieurs, jour/nuit, météo, marées) | **fondé** | **14 véhicules garés du web** (tracteur et Duster du Val, 12 places de la ville ; `export-voitures-garees.mjs`), infranchissables (collision de `vehicle.js`). Le reste : **non fait**, voir actifs.md | `Strides.World.AmbientLife` (14 garées, 14 collisions, cheval repoussé) ; journal du paquet « 7 voitures, 14 garées, 24 passants, 8 spectateurs » |

**Parties de l'agent (paquet Development, entrées injectées par l'agent, aucune console, ni F8, ni -StridesShots).**
Sauvegarde précédente mise de côté (copie et empreinte dans `sauvegardes-avant/`), partie neuve : « Premiers contrats ·
0 crédits · 0 réputation ». Tuto et m1 **acceptées au téléphone et terminées par tout leur itinéraire** (ci-dessus). m2
acceptée, étapes 1 à 6 sur 7 franchies (5 obstacles reconnus à cheval au rayon 4,5 m, retour au Val), la 7e (Opale, 3,4 m)
non atteinte avant l'incident ci-dessous. **Relance du paquet** : « reprise au lancement faite », 140 crédits, 120 points,
m2 reproposée « REPRISE », acceptée de nouveau (repart de l'étape 1, choix n° 17). **m3 et son étape d'épreuve n'ont pas
été jouées en paquet** (testées moteur seulement). Joué à la main par Julien : **à confirmer**.

**Incident pendant la 1re partie (non résolu, à surveiller).** 25 s après l'acceptation du tuto, le paquet est tombé de
33 à ~2 images/s, et son empreinte mémoire a atteint **42 Go, dont 39 Go d'IOSurface (5 246 régions)** au bout de 55 min
(`footprint`) ; macOS a mis en pause Claude, Chrome, Terminal et TextEdit (boîte « Forcer des applications à quitter »,
laissée telle quelle). Au même moment, une alerte de confidentialité macOS (« python3.11 … contourner le sélecteur de
fenêtre privée ») est apparue : **jamais touchée** ; le joueur de l'agent a cessé de pouvoir capturer pendant 11 min.
Relancé ensuite à l'identique (même paquet, même sauvegarde, mêmes entrées et captures toutes les secondes) : **24 Mo
d'IOSurface stables, 27 à 31 images/s** pendant 20 min. Cause **à confirmer** ; le jeu n'alloue aucune surface par image
dans le code de J3 (HUD dessiné au canevas, pièces posées une fois).

**Limites trouvées en jouant (ouvertes).** À pied, le joueur ne se déplace presque pas et la direction du guidage ne suit
pas la marche (P2, antérieur à J3) : la reconnaissance « à pied » du web est faite à cheval. Le joueur de l'agent tourne
autour des points de 4 m au galop (ralenti ajouté dans `suivre.py`, outil hors jeu). Libellé de l'étape doublement
numéroté « (4/5) (5/7) » (P3).

### Deuxième correction de J3 après contrôle adverse (27/11 soir, base `d6c08ee7`, commits depuis `d559d6be`)

Légende inchangée : **écrit**, **compilé**, **testé moteur** (Automation ou ctest), **joué par l'agent** (paquet,
entrées système injectées par l'agent : CGEvent, captures `screencapture`). Jeu à la main par Julien : **à confirmer
par Julien**. Preuves : `.ue-cache/travail/livraison/preuves/j3d/` (dossiers `g1` à `g10`, `s1`, `s2`, `drive.log`,
journaux du jeu `j3d-g2.log`, `j3d-g3-relance.log`, sauvegardes avant / pendant / après) ; sélection versionnée :
`preuves/j3d-20261127/` (0,6 Mo).

| Problème du contrôle | Verdict | Ce qui a été fait | État et preuve |
|---|---|---|---|
| Partie sauvegardée à pied : cheval perdu à la reprise (P1) | **fondé, corrigé** | La sauvegarde garde la position et le cap du cheval (`game.js` `_storePositions` `pos.horse`) ; la reprise à pied le repose (`game.js:1063`). Repère « Cheval » sur la mini-carte quand le joueur est à pied (`game.js:1382`, ramené au bord) ; aussi pour une ancienne sauvegarde sans position du cheval | **testé moteur** (`Strides.Save.HorseOnFoot` : cheval laissé à 345 m, relu à < 0,5 m, repère, remonté ; ctest « oracles ») ; **joué par l'agent en paquet Development** : descendu, éloigné de 8,6 m, sauvegarde automatique (`pose-sauvegardee-a-pied.json` : joueur (13,4 ; 486,2), cheval (9,4 ; 478,7)), paquet arrêté puis relancé : « Partie reprise », **cheval à côté du joueur et repère sur la mini-carte** (`g3-221315-demi-tour.jpg`). Shipping relancé sur l'ancienne sauvegarde du contrôle : repère « Cheval » au bord de la mini-carte (`s2-222900-ship2.jpg`). **Remonter après la reprise : non obtenu par entrées injectées** (10 plans : la marche à pied du portage ne se dirige pas au clavier de façon fiable, P2 antérieur à J3 ; le joueur est passé à 4,1 m du cheval) ; prouvé dans le moteur seulement |
| « Missions et progression conformes au web » exagéré : 10 missions payées à l'arrivée (P1) | **fondé, corrigé pour 7 sur 10** | `export-missions.mjs` relève les étapes du web de livraison, fugueur, plage, fer, pension, csi3, gp ; `StridesCore/Career` porte le compte à rebours et l'échec du web (`missions.js:226-228`, `fail`, `timeoutText`) et les règles de résultat de csi3 et du Grand Prix. Choix n° 23 et 24 | **testé** (ctest « carriere » : 105 s de la selle, échec « Trop tard : l’épreuve a commencé sans la selle. », rien payé, reproposée ; 9 pénalités refusées, 8 acceptées ; Van Dijk battu ou non ; moteur `Strides.Career.Story`). **Non joué en paquet** (ces missions demandent le palier 2 et la fin de groom). **Restent réduites : cross, derby, gpparis** (épreuves non portées) : décision demandée à Julien |
| J3 incomplet (véhicules, chevaux et cavaliers d'ambiance, J3-C, J3-D, J3-E) | **fondé** | **J3-C** : heure, soleil, météo et marée du web (`StridesCore/WorldClock`, oracle `export-meteo.mjs`, ctest « meteo » : 780 relevés de météo, 236 de marée, 97 de soleil, écarts < 1e-12) ; `AStridesWorldClock` : lumière, nuit, brouillard, mer à la marée ; heure gardée dans la sauvegarde, arrêtée téléphone ouvert ; HUD « 7:35 · Éclaircies · 13 °C ». **J3-D** : 20 fers d'or du web (`export-fers.mjs`, `StridesCore/Collectibles`) : 2,6 m, +25 €, +500 € à 20, sauvegardés, repères à 70 m | **testé moteur** (`Strides.World.DayNight` : soleil à 52,3° à 14 h, nuit à 23 h, marnage du jour 0 de −3,74 à 3,33 m, 1 200 s = un jour, heure relue ; `Strides.World.Horseshoes`) ; **vu en paquet** : heure qui avance (7:35 → 13:52 en 18 min réelles, relances comprises), aube, matin, Shipping (`g1`, `g2`, `g3`, `s2`). Fers d'or : **non ramassés en paquet**. **Restent non faits** : véhicules pilotables, chevaux et cavaliers d'ambiance, commerces et intérieurs, discussions, pluie visible et éclairage nocturne, J3-E (appels de dessin) |
| actifs.md range des lots en « Hors V1 » sans arbitrage | **fondé, corrigé** | Section renommée « Non faits », chaque ligne marquée **J3 à faire**, **jalon Jx** ou **à arbitrer** | `actifs.md` |
| m3 et son épreuve jamais jouées en paquet | **fondé, toujours vrai** | non rejoué dans cette correction | moteur seulement |
| Incident mémoire de 42 Go | **non reproduit** | sessions de cette correction : 2,89 à 3,24 Go pour le paquet Development, 2,97 à 4,99 Go pour le Shipping (au chargement), relevés dans le panneau système | cause à confirmer |
| Panneau « Forcer des applications à quitter » ; touche fn collée ; note de Notes | **constaté** | panneau toujours ouvert (non touché ; le premier plan a été vérifié avant chaque touche, aucune touche perdue au journal) ; joueur avec drapeaux à 0 (aucune touche N ni A envoyée) ; Notes non ouverte | **à signaler à Julien : un secret serait stocké en clair dans une note rapide de Notes (relevé du contrôle, non vérifié ici)** |
| Forme noire au poteau Chrono (P3) | **non traité** | — | ouvert |

**Défaut trouvé en jouant (corrigé)** : à l'aube (7 h 37 de jeu, soleil à 4°), la première version de l'éclairage
laissait la scène presque noire (`g1-215917-fin.jpg`) ; l'exposition suit désormais la lumière reçue au sol (choix n° 22)
(`g3-221315-demi-tour.jpg`, 8 h 48). **Défauts ouverts** : la marche à pied (P2, antérieur) ; au démarrage d'une partie
neuve (7 h, soleil à −1°) la lumière est celle de l'aube (fidèle à l'heure du web, à confirmer à l'œil par Julien).

**Matrice** (sur `7b3b6d4f` puis le réglage d'exposition) : ctest **15 / 15** (dont « meteo » nouveau) ; Automation `Strides`
**63 / 63** (62 succès sur la matrice complète, `Strides.World.Horseshoes` corrigé dans son test puis repassé ; les 14 tests
`Strides.World`, `Save`, `Career`, `Phone`, `Hud` repassés après le réglage) ; une attente « Waiting for ZenServer » par
lancement d'éditeur (6), toutes résolues seules, aucun éditeur arrêté. Paquets Development et Shipping reconstruits
(`-skipcook`, données `Content/Data` mises en scène) : **0 / 17** chaînes d'outils dans le Shipping
(`check-shipping-tools.txt`). Sauvegarde du joueur remise à l'identique après les parties (md5 `8d46a855…`).

### J3b « J3 suite : monde vivant, reste du périmètre » (27/11 nuit, base `7302f52e`)

Légende inchangée : **écrit**, **compilé**, **testé moteur** (ctest ou Automation), **vu en paquet** (lancé sans
aucune entrée), **joué par l'agent** (entrées système injectées par l'agent). Jeu à la main par Julien : **à confirmer
par Julien**. Preuves : `.ue-cache/travail/livraison/preuves/j3b/` ; sélection versionnée : `preuves/j3b-20261127/`.

| Lot | État | Preuve |
|---|---|---|
| Missions cross, derby, gpparis : « À venir » (choix n° 25, arbitrage provisoire de Tom) | **testé** | ctest « carriere » : offres identiques au web (23 relevés), acceptation refusée « À venir : … », carrière complète jusqu'à pension, csi3 acceptée si le derby était fait |
| Véhicules pilotables du web : 14 garés + camion de l'écurie (`truckPhysics.js`, `vehicle.js`, `truck.js`) | **testé moteur, vu en paquet ; non joué** | ctest « vehicules » (4 379 vérifications contre la vraie `TruckSim` du web, écart < 7e-7 m) ; `Strides.World.Vehicles` : E à la portière, Z 4 s → 31,9 m et 56 km/h en D2, S jusqu'à l'arrêt, E → à pied à la portière, boîte de collision déplacée ; contre une Golf garée : arrêtée à 4,38 m (2 chocs) ; camion : cheval embarqué, 9,2 m, déchargé 6,7 m derrière ; sauvegarde au volant relue |
| Camion des missions (m3, transport) | **écrit et testé moteur** : le camion se conduit et emporte le cheval (choix n° 26) ; les étapes du web restent franchies au lieu, en camion ou à cheval | `Strides.World.Vehicles` § 6 |
| Phares la nuit (`lightK`) | **testé moteur** | `Strides.World.Vehicles` § 5 |
| Pluie, étoiles, lune (`rain.js`, `sky.js`) | **testé, vu en paquet** : à 1 h 06 de jeu, les étoiles apparaissent, mais **le ciel de nuit reste clair** (atmosphère d'Unreal et exposition relevée du choix n° 22) et elles se détachent en gris sur ce fond (**P2 ouvert**, `paquet-dev-nuit-etoiles.jpg`) ; pluie non vue (pas d'averse pendant le lancement) | ctest « ciel » (hash13 du web, 1 693 étoiles, gouttes) ; `Strides.World.NightSky` |
| Marche à pied dirigeable (P2) | **testé moteur ; non joué** | `Strides.World.FootSteering` : 5,4 m/s au clavier, 7,2 m/s en sprint, Z + D en avant à droite de la caméra, caméra recentrée à 77° en 1 s sur un marcheur à 90° (camera.js) |
| Fer d'or ramassé | **testé moteur** (au volant : +25 € après 2,6 s) ; **non joué en paquet** | `Strides.World.Vehicles` § 8 |
| Nuages, halos des lampadaires | **non faits** : proposés en J5 (actifs.md) | — |
| Chevaux et cavaliers d'ambiance | **non faits** : proposés en J5 (actifs.md) | — |
| Commerces, intérieurs, discussions | **non faits** : achats proposés en J4, intérieurs **hors V1 PROPOSÉ**, discussions en J4 (actifs.md) | — |
| J3-E appels de dessin du RHI | **bloqué par le moteur** : le profileur CSV du paquet Development (`-csvCaptureFrames`) relève aussi `RHI/DrawCalls` = 0 et toutes les catégories `DrawCall/*` = 0 : le RHI Metal de cette version ne remplit pas ces compteurs. Même relevé : image 28,9 ms, jeu 1,7 ms, GPU 28,6 ms, 3,1 Go (Mac mini, 1920 × 1080). Mesure à reprendre sur iPhone avec la capture GPU de Xcode (J6) | `preuves/j3b/passif/profil-csv-dev.csv` |
| Forme noire au poteau Chrono (P3) | **non corrigé, cause non trouvée** : ce n'est ni la balise du Pôle (cachée à moins de 12 m) ni le repère des aides (cône de 30 cm) d'après le code ; à reproduire en jouant | — |

**Partie manuelle en paquet : BLOQUÉE.** La fenêtre système « Forcer des applications à quitter » (processus
`loginwindow`, 392 × 455 en (1500 ; 466)), ouverte depuis l'incident mémoire de J3, est toujours affichée et garde le
premier plan. Les règles du poste partagé interdisent toute entrée injectée tant qu'elle est ouverte, et interdisent d'y
toucher. Le nouvel outil `scripts/unreal/partie-manuelle/joueur-sur.py` (entrées au seul processus du jeu par
`CGEventPostToPid`, `garde.swift` avant chaque rafale, captures de la seule fenêtre du jeu) attend donc sans rien taper.
Non joués en paquet : mission au téléphone suivie au GPS puis reprise, véhicule conduit, fer d'or ramassé, remonte
après une reprise. Le paquet Development a été lancé **sans aucune entrée** : il démarre, reprend la partie et affiche
le HUD à pied avec « Monter en voiture : E à la portière ».

**Matrice** : ctest **17 / 17** (« vehicules » et « ciel » nouveaux) ; Automation `Strides` **66 / 66**, EXIT CODE 0, une
attente « Waiting for ZenServer » résolue seule ; paquets Development (cuisson complète, 12 min) et Shipping (`-skipcook`)
reconstruits : **0 / 17** chaînes d'outils dans le Shipping.

## J4 — Boucle produit

| Lot | Contenu | Critères | Tests | Preuves | Dépend de |
|---|---|---|---|---|---|
| J4-A | Écran titre, création du personnage (screens.js:32, :45), langue | Première partie guidée | Automation écrans | captures | J1 |
| J4-B | Téléphone interactif (phone.js:23) : Missions, Événements, Carte plein écran (minimap.js:372), Trophées, Profil, Réglages | Chaque app ouvre un écran utile ; GPS posé depuis la carte | Automation par app | captures | J1-D |
| J4-C | Missions à étapes du web (missions.js:11 `makeSteps`, :256) et histoire (story.js:49), progression crédits / réputation / rangs | 3 premières missions du web jouables de bout en bout | ctest des étapes ; scénario | partie manuelle | J4-B |
| J4-D | Défis (challenge.js:15-87, challengeRun.js:31) et records par défi, classement | Défi Pôle V1 jouable, record enregistré | ctest + scénario | partie manuelle | J1-E |
| J4-E | Sauvegarde complète (save.js:129 version 2, migration) et reprise | Relance du paquet : tout l'état revient | Strides.Core.Save étendu | fichiers avant / après | J4-C |

### État J4 au 28/11/2026 (étape « Boucle produit », base `3cb3e07f`)

Légende inchangée : **écrit**, **compilé**, **testé moteur** (ctest ou Automation), **vu en paquet** (lancé sans
aucune entrée), **joué par l'agent** (entrées système injectées par l'agent). Jeu à la main par Julien : **à confirmer
par Julien**. Preuves : `.ue-cache/travail/livraison/preuves/j4/` ; sélection versionnée : `preuves/j4-20261128/`.

| Lot | État | Preuve |
|---|---|---|
| Cross de Saint-Gatien (`courseSteps` kind « xc », mission `cross`) | **testé moteur** ; mission déverrouillée (choix n° 25 révisé) | ctest « epreuves » : la vraie MissionManager du web dans une partie factice (`export-epreuves.mjs`), 6 scénarios (sans faute, touché et temps dépassé, 3 refus au même obstacle, 4e refus, erreur de parcours puis cavalier descendu, temps limite) rejoués image par image : étape, objectif, état, appels `hud.*` / `audio.*`, issue et paiement ; `Strides.Events.Cross` (10 obstacles fixes sautés par le cœur, Espace en bonne zone, 320 € + pourboire 32 €, +350) et `Strides.Events.CrossRefusals` (3 refus au trot : « 3e refus sur le même obstacle : éliminé du parcours. », rien payé, offre rendue) |
| Derby de la Touques (`raceSteps`, mission `derby`) | **testé moteur** ; mission déverrouillée | ctest « epreuves » : 6 scénarios (victoire, 4e, 3e, 6e, sortie de piste, cavalier descendu) avec les 5 adversaires (PathAI du web) à 2e-3 m près ; `Strides.Events.Derby` : stalles, 5 adversaires affichés, course au clavier (Z, Q / D, Maj par à-coups), grand galop 14 m/s, victoire 420 € + 42 €, +400 |
| Grand Prix de Paris Indoor (`parisGP.js`) | **partiel : logique seule, testée** ; mission toujours « À venir » | ctest « epreuves » : `parisRivals`, `sprintField`, `rankSprint`, `gpField`, `barrageField` identiques au web sur 4 graines. Non porté : arène couverte de Paris (`paris.js`, région à part), trajet A13, Sprint et Grand Prix jouables, podium. Reste à faire (J4 suite) |
| J4-A Écran titre, création du personnage | **testé moteur** | `Strides.Scenario.Career` : « Jouer » sans sauvegarde, « Qui monte en selle ? », prénom effacé puis « Julie », « C'est parti » → partie neuve écrite ; relance : « Continuer » choisi d'office → reprise. Langue FR / EN non portée (choix n° 31) |
| Premier lancement : objectif clair | **testé moteur** | objectif d'accueil « Prochaine étape · P pour ouvrir le téléphone · Une mission t’attend sur Strides » (missions.js update, choix n° 32) |
| J4-C Missions, récompenses | **testé moteur** | 15 missions sur 16 jouables jusqu'au Grand Prix CSI 5★ (ctest « carriere » : 273 vérifications) ; pourboire de 10 % à 5 étoiles porté pour le cross et le derby (note du web calculable sur l'épreuve seule) |
| J4-D Défis et records | **testé moteur** | défi du Pôle v6 du web (`challenge.js`) : ctest « defis » (179 vérifications contre le vrai module : résultats, comparaisons, record par version, doublons) ; `Strides.Challenge.Pole` : app Activités → « Règles et départ », parcours sauté → « Nouveau record · 0 pt · … s » écrit dans la sauvegarde ; 2e tentative éliminée : record gardé, 2 tentatives. Défi de Paris refusé (« À venir ») |
| Erreurs et éliminations | **testé** | cross (refus, temps limite, descendu, erreur de parcours), derby (descendu, hors top 3, « Course terminée sans toi… »), défi (élimination = résultat, comme `challengeRun`) |
| J4-E Sauvegarde et reprise | **testé moteur** | `Strides.Scenario.Career` : titre → personnage → « Premiers pas » par le téléphone → m1, m2 → cross → récompense → sauvegarde → 2e monde (relance) → « Continuer » : prénom, 612 €, 2 010 points, 11 missions, position à 1 m près, derby proposé |
| Pause | inchangée (J1, carte Pause) ; l'écran titre met aussi le jeu en pause et coupe la sauvegarde automatique | `Strides.Scenario.Career` |
| Partie de 15 minutes en paquet par entrées injectées | **BLOQUÉE** : panneau « Forcer des applications à quitter » toujours ouvert (voir plus bas) | — |

**Vu en paquet (sans aucune entrée)** : paquets Development (cuisson complète, 16 min 36 s, code 0) et Shipping
(`-skipcook`, code 0) de cette étape ; lancés par `open`, ils s'ouvrent sur l'écran titre (« Continuer » choisi d'office,
« Nouvelle partie », pied de page du clavier ; journal : `Strides écran titre : ouvert`). Premier lancement : le HUD
de débogage restait visible derrière le titre (`titre-paquet-dev-hud-visible-avant-correction.jpg`), corrigé (HUD masqué
tant que le titre est ouvert, `titre-paquet-shipping.jpg`). **P2 ouvert** : derrière le titre, la caméra du cavalier à
pied est collée à son corps (gros plan du jean). Sauvegarde de Julien du paquet (`strides_main.sav`, md5 `8d46a855…`)
inchangée après les lancements (aucun choix fait sur le titre, sauvegarde automatique coupée).

**Partie manuelle en paquet : BLOQUÉE.** La fenêtre système « Forcer des applications à quitter » (`loginwindow`, 392 × 455
en (1500 ; 466)) est restée ouverte pendant toute l'étape (vérifiée à 23 h 57, 0 h 48, 1 h 09, après chaque paquet et à 2 h 20) ; les règles
du poste partagé interdisent toute entrée injectée tant qu'elle est affichée. Ni la session de 15 minutes de J4, ni les
vérifications en paquet de J3b (mission au téléphone, GPS, reprise, véhicule conduit, fer d'or) n'ont pu être jouées :
**à confirmer**. Le parcours joueur complet est couvert dans le moteur par `Strides.Scenario.Career`.

**Matrice** : ctest **19 / 19** (« epreuves » 51 385 vérifications, « defis » 179, « carriere » 273, nouveaux ou étendus) ;
Automation `Strides` **71 / 71**, EXIT CODE 0, une attente « Waiting for ZenServer » résolue seule. Le premier passage
complet a révélé que des tests et le surlignage du Pôle cherchaient les obstacles par numéro sans filtrer le parcours
(les obstacles du cross portent aussi 1 à 10) ; un test (`Strides.Scenario.Jump.Oracle`) faisait tomber l'éditeur. Corrigé
(`course == "cso"`), puis matrice verte. Shipping : **0 / 17** chaîne d'outils. Jeu web intact (`export-epreuves`,
`export-defis`, `export-missions` `--check` : inchangés).

### Correction de J4 après contrôle adverse (28/11 matin, base `3cb3e07f`, commits depuis `d2305bdb`)

Le contrôle a relevé : Grand Prix de Paris non porté (critère du jalon non atteint) ; aucune partie en paquet par entrées
injectées ; critère « missions, récompenses, erreurs, pause, sauvegarde et reprise » déclaré atteint sur la foi de
`Strides.Scenario.Career` (téléportations, missions marquées faites, « relance » = 2e monde dans le même éditeur) ; HUD
partiellement visible sous l'écran titre ; paquets antérieurs au dernier commit. Les cinq points sont fondés.

| Lot | État | Preuve |
|---|---|---|
| Grand Prix de Paris Indoor : logique (`PARIS_MISSION` de `parisGP.js`) | **testé (ctest)** contre le web | `export-paris.mjs` fait jouer la **vraie** `MissionManager` du web dans une partie factice (trajet A13, chargement, accréditation, échauffement, Sprint, présentation à 20 h, Grand Prix, barrage, podium, dotation, note, pourboire) ; ctest « paris » : 5 scénarios (victoire avec trajet complet et barrage, barres, double élimination, temps dépassé, barrage avec une barre) rejoués image par image : type d'étape, objectif, état de la manche, grands messages, toasts, dialogues, **cartes** (en-tête, titre, lignes, classement), issue : **18 814 vérifications, 0 écart** ; tracés du Sprint et du Grand Prix retracés par le cœur = obstacles posés par `Obstacles` du web |
| Arène de Paris, A13, manches jouables, podium | **compilé, testé moteur** (test fonctionnel), **vu dans le moteur** | `AStridesParisVenue` (salle, piste 86 × 46 m, lice, tribunes, paddock, tentes, parking, projecteurs provisoires, choix n° 35) ; obstacles du Sprint / du Grand Prix / du paddock sur l'acteur du parcours ; `Strides.Events.Paris` : mission acceptée → Margot (E ×3) → descendre, monter au volant (cheval embarqué) → bretelle → carte « Direction Paris » (Entrée) → +2 h 10, −46 l → descendre → accréditation (E) → monter → 2 sauts au paddock → Sprint (présentation, cloche, départ, 7 obstacles, arrivée) → classement → présentation des 40 cavaliers à 20 h → Grand Prix (dialogue de l'entraîneur : Comète plafonne sous 1,60 m) → podium → mission payée (+1 500 réputation). **Test fonctionnel** : cheval posé devant chaque obstacle et ligne (`PlaceAt`), Espace au moment calculé ; ce n'est pas une partie jouée. Captures du moteur (`-StridesShots=paris`, outil hors Shipping) : `preuves/j4c-20261128/paris-arene.jpg`, `paris-exterieur.jpg` |
| Mission gpparis déverrouillée | **testé** | `story_missions.json` : étape « event » `gpparis`, plus aucune mission « À venir » ; ctest « carriere » : les 16 missions se terminent |
| Défi de Paris (app Activités) | **non porté** (choix n° 33 inchangé) | l'arène existe désormais ; le défi rejouable de Paris reste à brancher (J5) |
| HUD sous l'écran titre | **compilé, à revoir en paquet** | interface d'épreuve UMG et commandes tactiles (bouton « II ») masquées tant que le titre est ouvert (`SyncTitleHud`) ; le gros plan sur le jean du cavalier (P2) reste |
| Missions, récompenses, erreurs, pause, sauvegarde et reprise | **partiel** (révisé) | `Strides.Scenario.Career` est un **test fonctionnel** (téléportations, 7 missions intermédiaires marquées faites, relance simulée par un 2e monde dans le même processus) : il prouve l'enchaînement et la sauvegarde, **pas** une partie jouée ni la reprise après une vraie relance du paquet : **à confirmer** |
| Partie de 15 minutes en paquet par entrées injectées ; reprise après vraie relance | **BLOQUÉE** | fenêtre système « Forcer des applications à quitter » (`loginwindow`, 392 × 455 en (1500 ; 466)) toujours ouverte (relevés de 02:21 à 04:37 : `ctrl-J4/panneau.log`, `ctrl-J4c/panneau.log`, et contrôles avant chaque étape) ; les règles du poste partagé interdisent toute entrée tant qu'elle est affichée ; elle n'est pas de l'agent et n'a pas été touchée |

**Paquets de HEAD** : Development et Shipping refaits **après** le commit de code `c425ca7e` (04:20:17) : binaires
Development 04:29:26 et Shipping 04:35:24 (`-skipcook` : seuls le code et les données JSON non cuites ont changé ; le
commit suivant ne change que des commentaires et le plan), sorties `.ue-cache/travail/livraison/builds/j4c/`, BuildCookRun
code 0 pour les deux. Shipping : **0 / 17** chaîne d'outils (`check-shipping-tools.txt`) ; le mode `-StridesShots=paris`
est dans le code compilé hors Shipping. Paquet Shipping lancé sans aucune entrée : fenêtre de jeu 1920 × 1080 ouverte,
puis fermée par l'agent (son propre processus) ; sauvegarde de Julien (`strides_main.sav`, md5 `8d46a855…`) inchangée.
**Capture de l'écran titre en paquet non refaite** : la session n'a pas le droit « Enregistrement de l'écran »
(`screencapture -l` : « could not create image from window », outil `oeil` : refus) ; le masquage du HUD sous le titre est
donc **compilé, non vu** : à confirmer.

**Matrice** : ctest **20 / 20** (nouveau : « paris ») ; Automation `Strides` **72 / 72**, EXIT CODE 0, repassée à HEAD après le dernier changement de code (`j4c-matrice-3.log`) (nouveau :
`Strides.Events.Paris` ; `Strides.Parite.CsoScenery` et `Strides.World.Stands` comptaient les obstacles et tribunes sans
ceux de Paris : comptes corrigés), attentes « Waiting for ZenServer » résolues seules (0 blocage). Jeu web intact
(`export-paris`, `export-epreuves`, `export-missions`, `export-defis` `--check` : inchangés).

### 2e correction de J4 après contrôle adverse (28/11, base `3cb3e07f`, commits depuis `25e4f433`)

Le 2e contrôle a relevé quatre points. Ils sont tous fondés. Trois sont corrigés. Le quatrième reste bloqué.

| Point | État | Preuve |
|---|---|---|
| Aides au sol des manches de Paris et du cross (courses.js:188 `CourseAids(game, courseId)`, courseAids.js:45) | **compilé, testé moteur** | `UpdateAids` couvre trois cas : le Pôle, la manche de Paris en cours et le cross. Paris : tracé `PARIS_COURSES[courseId].line`, repère, zone d'appel. Cross : repère et zone, sans tracé, car le web n'a pas de ligne pour `'xc'`. Le cœur expose `strides::parisAidLine`. Le ctest « paris » vérifie cette ligne point par point contre la `line` exportée du web, plus les `lineS` des obstacles : 18 834 vérifications, soit 20 de plus. `Strides.Events.Paris` vérifie, pour chaque manche, les aides en place (course `paris_sprint` / `paris_gp`), les tirets vers l'obstacle 1 et le repère. Il vérifie aussi que la zone d'appel affichée suit le calcul `takeoffZone`. `Strides.Events.Cross` vérifie la course « xc », le repère, la zone, l'absence de tracé et le retrait des aides en fin d'épreuve |
| Sortie de piste au pas après l'arrivée à Paris (courses.js:309) | **compilé, testé moteur** | Avant, la cadence calculée par la manche était jetée. Elle est maintenant relue dans le cheval (`CsoCadenceNow`), passée à `TickParis`, puis réécrite (`SetCsoCadence`). Un refus compté pendant une manche la remet aussi à 0 par ce chemin. `Strides.Events.Paris` : après l'arrivée, la cadence descend de 1,6 m/s² vers 1,9 m/s. L'écart à la formule du web est vérifié sous 0,1 m/s |
| `export-paris.mjs` absent de `package.json` | **corrigé** | Ajout de `unreal:oracles-paris` et de `unreal:oracles`, qui lance les quatre `--check`. La matrice (`scripts/unreal/matrice.sh`) commence désormais par ces quatre contrôles. Les quatre passent, et les fichiers sont inchangés |
| Écran titre : HUD masqué non vu en paquet ; gros plan du jean ; miniature en bas d'écran | **compilé, testé moteur, vu dans le moteur** (voir plus bas) | La cause du gros plan et de la miniature : la caméra restait sur le personnage. Le web, lui, survole Deauville sous le titre (game.js:1416-1422 `updateTitle`). Ce survol est porté : orbite autour de (60 ; −330), à 46 ± 6 m de haut, avec un champ vertical de 60°. La caméra du personnage revient à la fermeture du titre. `Strides.Scenario.Career` vérifie la caméra créée sur l'orbite du web, le regard vers (60 ; 6 ; −370), l'interface masquée et la caméra retirée à la fermeture. Dans un monde de test sans joueur local, le gestionnaire de caméra n'applique pas la cible. La vue réelle est donc vérifiée en jeu (`-StridesShots=titre`, outil hors Shipping). **Défaut trouvé en jeu** : le premier passage a écrit « HUD masqué 0, caméra de survol 0 ». Le titre met le jeu en pause, et en pause le moteur n'appelle pas `PlayerTick`. Le masquage de la 1re correction n'avait donc **jamais** lieu en jeu. Correction : `TickActor` en pause appelle `SyncTitleHud`. Au 2e passage, le HUD était masqué mais la vue restait figée (`titre-moteur-avant-camera-en-pause.jpg`) : en pause, le monde ne recalcule pas le point de vue. Le gestionnaire de caméra est maintenant mis à jour sous le titre. 3e passage : « HUD masqué 1, caméra de survol 1 ». Deauville est vue d'en haut, avec la mer, et la vue change entre les deux captures prises à 8 s d'écart (`preuves/j4d-20261128/titre-moteur-survol-1.jpg`, `-2.jpg`). Il n'y a plus de bouton « II », de mini-carte, de miniature ni de gros plan. **Vu dans le moteur** (éditeur en `-game`). **Relevé en paquet Development** (lancé par `open`, aucune entrée), par le journal du jeu : « titre ouvert 1, HUD masqué 1, caméra de survol 1 » sur les deux relevés (`preuves/j4d-20261128/paquet-titre-et-shipping.txt`). Ce sont des lignes de journal, pas des images : le bac à sable du paquet refuse d'écrire les PNG hors de son conteneur, et la session n'a pas le droit de capture de l'écran |
| Partie de 15 minutes en paquet par entrées injectées ; reprise après vraie relance ; vérifications de J3b en paquet | **BLOQUÉE** (inchangé) | La fenêtre « Forcer des applications à quitter » (`loginwindow`, couche 8, 392 × 455 en (1500 ; 466)) est toujours ouverte. Relevés de cette correction : 05:17:46 et 05:38:25, à la suite de `ctrl-J4/panneau.log`. Elle n'est pas de l'agent : l'agent ne l'a pas touchée et n'a rien injecté |

**Paquets de HEAD (`57a2aab4`, dernier commit de code)** : Development (binaire 06:11:24) et Shipping (06:16:54).
`BuildCookRun -skipcook` rend le code 0 pour les deux, sorties dans `.ue-cache/travail/livraison/builds/j4d/`. Shipping :
**0 / 17** chaîne d'outils, et le mode `-StridesShots=titre` en est absent. La sauvegarde de Julien du paquet
(`strides_main.sav`, md5 `8d46a855…`) est inchangée après le lancement.

**Matrice (mode rapide puis complet)** : oracles du web à jour (les quatre `--check`). ctest **20 / 20** (« paris » :
18 834 vérifications). Automation `Strides` **72 / 72**, EXIT CODE 0, à la version finale du code (`j4d-matrice-2.log`).
Il y a eu une attente « Waiting for ZenServer » par lancement, résolue seule : 0 blocage. Valeurs mesurées dans le moteur :
Sprint et Grand Prix, aides `paris_sprint` / `paris_gp`, 7 tirets vers l'obstacle 1, zone d'appel calculée. Pour le cheval
du test (Comète, qui plafonne sous ces hauteurs), aucune distance ne passe : pas de bande, comme au web. La bande affichée
est prouvée sur le cross. Sortie de piste : cadence de 5,50 à 4,70 m/s en 0,5 s, attendu 4,70.

Ce qui reste à confirmer : toute la boucle J4 côté joueur (missions, cross, derby, Grand Prix de Paris, récompenses,
sauvegarde, reprise après vraie relance) n'est prouvée que par des tests fonctionnels (`PlaceAt`, relance simulée par un
2e monde). La partie jouée en paquet attend la fermeture du panneau système. Le jeu à la main par Julien est à confirmer.

### Étape P : preuves jouées en paquet de J3b et J4 (28/11, 09:32 à 11:13, base `9086e57f`)

Panneau « Forcer des applications à quitter » fermé par Julien (aucune fenêtre `loginwindow` au relevé de 09:30). Paquet
Development **déjà construit** de J4 (`builds/j4d/staged-dev`, depuis `57a2aab4`), lancé par `open`, **sans reconstruction**.
Entrées **injectées par l'agent** au seul processus du jeu (`CGEventPostToPid`, garde avant chaque rafale, modificateurs à
0), regard par captures de la seule fenêtre du jeu et OCR ; positions lues dans le journal du jeu. Aucune console, ni F8, ni
autopilote, ni `-StridesShots`. Outils de l'étape hors dépôt (`.ue-cache/travail/livraison/outils-p/` : copie de
`joueur-sur.py` avec un mode « à pied »). Le jeu à la main par Julien reste **à confirmer**. Preuves :
`preuves/p-20261128/` (13 captures, `journal-partie.txt`) ; complètes dans `.ue-cache/travail/livraison/preuves/p-20261128/`.

| Vérification | État | Preuve |
|---|---|---|
| Partie suivie d'au moins 15 min, sans console ni F8 | **joué par l'agent** : partie C de **30 min** d'un seul tenant (09:50:14 → 10:19:59), puis partie D de 52 min après relance | `journal-partie.txt` |
| Nouvelle partie (écran titre, création du personnage) | **joué** : « Nouvelle partie » → « C'est parti » ; départ à l'Écurie du Val, 0 crédit | `05-nouvelle-partie-creation.jpg` |
| Mission lancée au téléphone, suivie au GPS, terminée (J3b) | **joué** : `tuto` (P, Strides, accepter, confirmer) suivie au GPS à cheval → « Mission réussie · Premiers pas · +50 € · +60 réputation » en 3 min 40 ; `m1` → « Mission réussie · Deux écuries, une matinée · +90 € · +60 réputation » (140 crédits, 120 réputation) | `06`, `07`, `08`, `09-*.jpg` |
| Récompense et sauvegarde | **joué** : crédits et réputation affichés après chaque mission ; sauvegarde automatique écrite toutes les 12 s (`Strides sauvegarde : écrite …`) | journal du jeu |
| Vraie relance et reprise au même point | **joué, 3 fois** : arrêt propre par SIGTERM (`Engine exit requested (reason: Mac GracefulTerminationHandler)`), relance par `open`, « Continuer » : même position (215,4 ; −482,1 avant comme après), mêmes 140 crédits / 120 réputation / 2 missions terminées, heure du jeu conservée ; relance 3 : reprise à cheval au Pôle, 140 / 120 | `02`, `04`, `11-*.jpg` |
| Fer d'or ramassé (J3b) | **joué** (à pied) : « Fer d'or 1/20 · +25 € », 165 crédits ; journal : `fer d'or : n°11 ramassé (1/20, +25 crédits, total 165)` | `13-fer-d-or-ramasse.jpg` |
| Véhicule conduit (J3b) | **non atteint** : arrivé à pied à 6 m de la place de la voiture de l'écurie au web (−84 ; 146), aucune voiture dans la capture ; E sans effet ; aucune voiture montée (emplacement dans le portage à vérifier) | — |
| Une épreuve (cross, derby ou Paris) | **non atteint** : le cross exige 10 missions avant lui (`fer`) ; la partie s'est arrêtée dans `m2` | — |
| Arrivée de parcours au Pôle | **non atteint** (reconnaissance des 5 obstacles de `m2` faite, à cheval puis à pied ; pas d'épreuve chronométrée) | — |

**Défauts trouvés (non corrigés : aucun n'est petit, ou il touche des fichiers du travail J5 en cours)**

- **P1 (Mac)** : après un redimensionnement de la fenêtre par macOS (`Viewport Size Mismatch … Viewport 1920 × 1050`,
  à 09:42:55 puis 10:12:56, la seconde fois sans action de l'agent sur la fenêtre), le jeu tombe de **33 à 1,8 image/s**
  et ne s'en remet pas ; seule une relance le rétablit. Fenêtre par défaut 1920 × 1080 sur un écran de 1920 × 1080
  points : le moteur garde un drawable de 1080 de haut. Sans effet sur iOS ; à traiter en J5 (taille de fenêtre par défaut
  ou recalage du drawable).
- **P1** : hors épreuve, un cheval mené au pas dans l'oxer n° 2 du Pôle se retrouve **entre les barres** ; chaque pression
  donne `obstacle:refusal 2` et le cheval reste à l'arrêt ; il faut descendre. Comportement du web à vérifier
  (`obstacles.js`), puis empêcher l'entrée dans l'obstacle.
- **P2** : la sauvegarde de Julien place le joueur à pied à (215 ; −482), au pied d'un talus que le personnage ne monte
  pas, à 280 m de l'obstacle n° 1 ; le cheval est resté à l'écurie (−104 ; 168). Le GPS indique la ligne droite à travers
  le talus. 13 min sans atteindre l'objectif.
- **P2** : à pied, le personnage reste pris dans la lice de la carrière du Val (glisse le long de z = 200) ; il en sort
  par un saut (Espace).
- **P2** : le personnage peut marcher jusqu'à (−753 ; 985), loin du monde du web ; limites à comparer au web.
- **P2** : `StridesScenery` déplace chaque image un composant statique (`has to be 'Movable'`), ~2 000 avertissements par
  minute dans le journal.
- **P3** : reprise d'une mission après relance : `m2` repart à l'étape 1/7 (au web : point de reprise à vérifier) ;
  caméra dans la croupe du cheval au départ d'une nouvelle partie ; posture « mains sur les genoux » à pied.

Images par seconde mesurées (journal, 1920 × 1080, paquet Development) : 30 à 34 en jeu normal. Sauvegarde de Julien
(`strides_main.sav`) remise à l'identique (md5 `8d46a855…`), `Config/Mac` inchangé ; `Saved/SaveGames` du projet intact
(`fc4b403e…`).

### Étape P, correction après contrôle adverse (28/11, 12:38 à 13:50, base `d7bb55d7`)

Même paquet Development **déjà construit** de J4 (`builds/j4d/staged-dev`, depuis `57a2aab4`), lancé par `open`, **sans
reconstruction** (l'arbre de travail contient le travail J5 non commité d'un autre agent : non touché, ni stash ni checkout).
Entrées **injectées par l'agent** au seul processus du jeu (`CGEventPostToPid`, garde avant chaque rafale, modificateurs à
0), regard par captures de la seule fenêtre du jeu (`screencapture -l`) et OCR ; positions lues dans le journal du jeu.
Aucune console, ni F8, ni autopilote, ni `-StridesShots`. Le jeu à la main par Julien reste **à confirmer**. Outils hors dépôt
(`.ue-cache/travail/livraison/outils-p2/` : pilote de parcours qui suit le tracé vert au sol et la pastille de guidage, OCR
d'une zone, outil de pas à pied). Preuves : `preuves/p2-20261128/` (12 captures, `journal-partie.txt`) ; complètes dans
`.ue-cache/travail/livraison/preuves/p2-20261128/` (330 captures, journaux du jeu, rapport de plantage, sauvegardes).

| Vérification | État | Preuve |
|---|---|---|
| Partie suivie d'au moins 15 min, sans console ni F8 | **joué par l'agent** : partie N de **49 min** d'un seul tenant dans un seul processus (12:40:25 → 13:29:35) : nouvelle partie, `tuto`, sept manches du Prix STRIDES | `journal-partie.txt` |
| Mission lancée au téléphone, suivie au GPS, terminée (J3b) | **joué** : `tuto` acceptée au téléphone, suivie au GPS à cheval, « Mission réussie · Premiers pas · +50 € · +60 réputation » en 5 min 35 (journal : `career complete: tuto credits=50 reputation=60`) | `02-tuto-reussie-recompense.jpg` |
| Une épreuve jouée jusqu'au bilan | **partiel** : le **Prix STRIDES du Pôle** (épreuve CSO, barème A, 8 obstacles, 64 s), ouvert dès la nouvelle partie, a été **joué 7 fois** jusqu'au bilan : 7 fois « Éliminé · Temps limite dépassé », récompense « aucune (éliminé) ». **Aucune arrivée de parcours**. Le cross, le derby et Paris restent hors d'atteinte d'une partie neuve (10 missions avant le cross au web, `story.js:562`) | `03`, `04`, `05`, `06-*.jpg` ; journal : 7 bilans |
| Arrivée de parcours au Pôle | **non atteint** : meilleur essai, départ franchi et abord de l'obstacle 1 sur le tracé, saut demandé sur la zone d'appel, **refus** (1er refus, 4 pts), cheval arrêté nez entre les barres de l'oxer 1 | `06-refus-obstacle-1-cheval-entre-les-barres.jpg` |
| Vraie relance et reprise au même point | **joué** : arrêt propre (SIGTERM, `Engine exit requested (reason: Mac GracefulTerminationHandler)`), relance par `open`, « Continuer » : même position (sauvegarde 327,6 ; −170,0, relue 328 ; −170 au journal), 50 crédits, 60 réputation, 1 mission terminée, à pied, cheval replacé à sa place sauvegardée (322,1 ; −187,6) | `07-reprise-apres-vraie-relance.jpg` |
| Véhicule conduit (J3b) | **joué** : à pied jusqu'à la P3008 garée du web (100 ; −169,8), E à la portière (côté conducteur, au nord, `vehicleDoor` : 100,4 ; −171,5), **au volant** (journal `véhicule : au volant (p3008)`), D2 à **52 km/h** vers l'est, puis arrêt et **descendu** en (340,9 ; −171,5) : environ 680 m parcourus d'après le journal (100 → 559 → 341) | `08-au-volant-p3008.jpg`, `09-voiture-52-kmh.jpg`, `p3-20261128/extrait-trajet-p3008.txt` |
| Fer d'or ramassé (J3b) | **joué à l'étape P** (10:36, `fer d'or : n°11 ramassé (1/20, +25 crédits, total 165)`), non rejoué ici | `preuves/p-20261128/13-fer-d-or-ramasse.jpg` |
| Sauvegarde de Julien remise à l'identique | voir la fin de l'étape (md5) | — |

**Réponses au contrôle adverse.** (1) Épreuve : jouée cette fois (Prix STRIDES), mais **sans arrivée** : critère non atteint
et dit tel quel. (2) Véhicule : le relevé de l'étape P était faux sur la cause : la portière conducteur de la Duster est au
nord de la voiture (`doorX` 1,652 à gauche du cap), à 2,6 m au plus ; l'agent était à 6 m. La voiture existe bien (15
véhicules) ; conduite prouvée ici avec la P3008. Pas de défaut de portage. (3) Cheval dans les obstacles : **reproduit 3 fois
en épreuve** (oxer 6B à l'entrée en piste, mur 5, oxer 1). (4) Chute d'images : **reproduite** (3e fois) sans action de
l'agent sur la fenêtre. (5) Arrivée au Pôle : tentée 7 fois, non obtenue. (6) GPS à travers la lice et étape 7/7 de `m2` :
non rejoués (la partie neuve n'est pas allée jusqu'à `m2`) ; classés P2 d'après le contrôle. (7) Voile blanc de la création
et panneau ENTRÉE : relevés (P3 et P2 ci-dessous). (8) Rapport tronqué : corrigé.

**Défauts (aucun corrigé : rien n'est petit, et toute correction exige un paquet reconstruit, interdit à cette étape ; à
traiter en J5)**

- **P1** : le cheval entre dans un obstacle et y reste. En épreuve : à l'entrée en piste, Comète avance dans l'oxer 6B voisin
  du départ (refus 6B, puis immobile jusqu'au temps limite) ; nez entre les barres de l'oxer 1 après un refus ; arrêté contre
  le mur 5. Le garde-fou du web (`obstacles.js` : nez au plus à `OVERRUN` au-delà de la face) est porté dans `CsoFences.cpp`
  (l. 303-313) ; à vérifier : pourquoi le pivot sur les hanches ne dégage pas le cheval (boîte de collision de l'obstacle ?).
  « Recommencer » rejoue sur place (comme le web, `courses.js:428`) : avec ce défaut, la manche suivante repart dans
  l'obstacle. Bloque de fait l'arrivée de parcours pour l'agent.
- **P1 (Mac)** : chute à ~1,9 image/s après `Viewport Size Mismatch … 1920 × 1050` (12:43:26 UTC, sans action de l'agent sur
  la fenêtre ; 3e occurrence de la journée). Voiture devenue impilotable ; seule une relance rétablit.
- **P1 (à confirmer)** : **plantage au lancement** (relance 2, 13:45:43) : `EXC_BAD_ACCESS` dans `FMallocBinned3::Malloc` →
  `FLLMTracker::PopTag` (traceur mémoire LLM, actif en Development), pendant `_handleAEOpenEvent` ; swap à 7,9 Go sur 9,2.
  Une occurrence sur 7 lancements du paquet ce jour (4 à l'étape P, 3 ici). Rapport : `.ue-cache/…/preuves/p2-20261128/StridesGrandTour-2026-11-28-134543.ips`.
  La fenêtre système de plantage (UserNotificationCenter) est restée ouverte : l'agent n'y a pas touché.
- **P1 (à confirmer)** : voiture qui **avance seule** : après un freinage jusqu'à l'arrêt (passage en R), la P3008 a pris
  77 km/h **sans touche tenue** en allant vers l'est (cap 1,571, donc vers l'avant alors que R est affiché), puis, après un
  freinage en D1, 50 km/h vers l'ouest sans gaz. Positions du journal : 100 → 559 puis 559 → 341. Une seule séquence,
  relevée à 5 s près ; cause à chercher dans le portage de `truckPhysics.js` (signe de la vitesse au passage par zéro).
- **P2** : pas de **sifflet** pour appeler le cheval (web : `KeyQ`/`KeyR` → `whistle`, `input.js:160`) ; après une descente
  loin du cheval, il faut le chercher à pied.
- **P2** : à pied, caméra qui reste face au personnage (visage à l'écran) après un recul ou une reprise ; les directions
  deviennent difficiles à lire.
- **P2** : HUD du paquet Development : « Démo parcours : F8 » affiché au joueur (attendu hors Shipping ; l'absence en Shipping
  a été vérifiée à l'étape P, `ctrl-P/shipping.txt`, non rejouée ici).
- **P2** (d'après le contrôle) : GPS de « Rentre à l'Écurie du Val » en ligne droite à travers la lice du Pôle ; étape 7/7
  de `m2` difficile à valider à 20 m.
- **P2** : portique ENTRÉE du Pôle déformé (déjà localisé en J5 : import Unreal).
- **P3** : voile blanc sur la moitié gauche de l'écran de création du personnage (dégradé de l'écran titre laissé sous la
  carte centrée).

Bilan honnête : **J3b est prouvé joué** (téléphone, GPS, mission terminée, véhicule conduit, fer d'or), **J4 l'est en
partie** (nouvelle partie, mission, récompense de mission, sauvegarde, vraie relance et reprise ; épreuve jouée jusqu'au
bilan mais **sans arrivée ni récompense d'épreuve**). Le P1 « cheval dans l'obstacle » est la première correction à faire
en J5 avant de rejouer l'arrivée.

### Étape P, 2e correction après contrôle adverse (28/11, 15:08 à 15:13, base `d7bb55d7`, commits depuis `5ad0efbc`)

**Partie rejouée : non, bloquée par une fenêtre système.** Le panneau « Forcer des applications à quitter » est bien fermé
(loginwindow sans fenêtre). En revanche, la boîte de plantage du jeu laissée par la relance 2 de 13:45:43 est **toujours
ouverte** : UserNotificationCenter, fenêtre 67593, 304 × 334 en (830 ; 188), couche 8, avec « StridesGrandTour a quitté de
manière imprévue · Relancer · Ignorer · Signaler… ». Elle a été relevée ouverte à 15:08, 15:11 et 15:12:53. Les règles du poste partagé interdisent toute rafale tant qu'une fenêtre
UserNotificationCenter est ouverte (règle 2) et interdisent d'y toucher (règle 4). « Signaler… » enverrait en outre un rapport
à Apple. Le garde `outils/garde` la refuse. L'agent n'a donc injecté **aucune entrée** et n'a pas lancé le paquet. La
partie de 15 min, la vraie relance, les vérifications J3b et l'arrivée au Pôle **restent celles de l'étape P corrigée**
ci-dessus, non rejouées par le contrôle. **Action minimale demandée à Julien : cliquer « Ignorer » dans cette boîte.**
Copie de la boîte (fenêtre seule, non versionnée) : `.ue-cache/…/preuves/p3-20261128/sys/unc.png`.

**Réponses au contrôle adverse (2e).**

- (1) J4 sans arrivée ni récompense d'épreuve, et (2) les P1 ouverts : **exact**, rien de neuf joué. Ils restent ouverts et
  en tête de J5. Aucun de ces P1 n'est petit : chacun exige un paquet reconstruit, interdit à cette étape.
- (3) Contrôle non rejouable : **exact**. La cause est la boîte de plantage ci-dessus, pas une décision de l'agent.
- (4) « Fautes 0 » malgré le refus 6B : **infondé, conforme au web**. Le refus de 11:50:28 est journalisé `obstacle:refusal
  6B (sens -1, …)` : il est pris à rebours, alors que l'obstacle attendu au départ est le 1. Le web l'ignore
  (`src/gameplay/courses.js:243-245` : `dir < 0` → rien ; `obstacle !== expected` → rien), et le portage aussi
  (`StridesCore/Private/CsoRun.cpp:402-403`). Le refus de l'oxer 1 compté 4 pts (capture 06) était, lui, en sens 1 sur
  l'obstacle attendu.
- (5) Le point 559 n'est pas traçable : **infondé sur le fond, corrigé sur la forme**. Le journal brut contient bien
  `vie ambiante : joueur (559 ; -170)` à 12:41:44 et 12:42:04 UTC (lignes 22592 et 23333 de `journal-jeu-relance1.log`). Le
  contrôle n'a dû trouver que les numéros d'image. Le relevé est désormais versionné :
  `preuves/p3-20261128/extrait-trajet-p3008.txt` (lignes 20773 à 26323, montée à 100, 559, 511, descente à 340,9).
- (6) Avertissements Mobility : **plus grave que relevé**. On compte 25 153 lignes en 14 min 51 (12:30:23 → 12:45:14 UTC),
  de **32 à 38 par seconde**, soit une par image, et non une toutes les 30 s. Elles portent toutes sauf une sur le même
  composant. La cause est lue dans le code : la marée de `StridesWorldClock.cpp:139-143` déplace à chaque image la mer
  (`StridesScenery.cpp:267-271`), qui est créée `Static` par `AddMesh` (l. 89). Dans un monde de jeu, UE refuse de
  déplacer un composant `Static` : **la marée ne bouge probablement pas la mer** (à confirmer à l'image). Classé **P2**, à
  corriger en J5 en rendant la mer `Movable`. `StridesWorldClock.cpp` fait partie du travail J5 non commité : la correction
  n'est pas faite ici.

**Défauts ajoutés pour J5.** P2 : mer `Static` déplacée à chaque image (marée sans effet, journal Development saturé).
Les autres défauts sont inchangés (liste de l'étape P corrigée).

Sauvegarde de Julien : `strides_main.sav` md5 `8d46a855da75b737ad19ac36f8ce6bde`, non touchée (le jeu n'a pas été lancé).

## J5 — Finition et performance

| Lot | Contenu | Critères | Tests | Preuves | Dépend de |
|---|---|---|---|---|---|
| J5-A | Interface : lisibilité du HUD (B9), textes, sons | Contraste lisible sur fond clair, 0 texte de développement | revue de captures | captures | J4 |
| J5-B | Performance mobile : rendu mobile, ombres, LOD, arbres ; budget iPhone | Cible mesurée sur Mac en résolution iPhone ; valeurs iOS à confirmer sur appareil (J6) | perf hors Shipping | relevé | J3-E |
| J5-C | Stabilité : 60 min de jeu cumulé sans plantage, mémoire stable | 0 plantage | test d'endurance | journaux | J1-H |
| J5-D | Matrice complète et contrôle des chaînes Shipping | tout vert | matrice | rapport | J5-A à J5-C |

### État J5 au 28/11/2026 (étape « Finition et performance », base `a5333ffd`)

Légende : **écrit** (code), **compilé**, **testé moteur** (Automation ou ctest), **vu dans le moteur** (éditeur en `-game`,
outil de capture hors Shipping), **joué par l'agent** (entrées injectées). Aucune partie jouée dans cette étape : le panneau
« Forcer des applications à quitter » est resté ouvert (relevés de 06:26 à 08:01, `preuves/j5-20261128/panneau-releves.txt`).

| Lot | État | Preuve |
|---|---|---|
| J5-B profil mobile | **écrit, testé moteur** : `Config/DefaultDeviceProfiles.ini` ramène `IOS_Epic` et `IOS_High` (iPhone 15 à 18, iPad récents) au réglage « Strides mobile » (choix n° 39) : rendu 1,5x les points (comme le web en tactile, `game.js` `applyQuality`), distance de vue 0,8, une cascade d'ombre de 1024 à 0,7, post-traitement 1, effets 1, herbe 1, textures 2. Verrou à **30 i/s** (`FrameRateLock=PUFRL_30`). Foule du web inchangée | `Strides.Mobile.DeviceProfiles` (iPhone15Pro, iPhone16, iPhone17Pro, iPhone18ProMax, IOS_High : 10 réglages chacun ; plus de rendu 2x) |
| Mesures sur le Mac mini (pas un iPhone) | **mesuré** (voir le tableau des budgets) : aperçu du rendu mobile (`-FeatureLevelES31 -DeviceProfile=iPhone15Pro`, Metal ES3_1, profil actif lu au journal) en 1266 × 585, rue principale de Deauville, 300 images après 60 de chauffe. Appels de dessin **mesurés autrement** : compteur du moteur de rendu `STAT_MeshDrawCalls` (« stat scenerendering », lu par l'outil `perf-monde`) ; le RHI Metal rend toujours 0 | `perf-monde-apercu-mobile-iphone15pro.json`, `perf-monde-bureau-1266x585.json`, `profil-paquet-dev-resume.txt` |
| Facteur de pixels iOS (**P1 trouvé**) | **écrit, testé moteur (règle), à confirmer sur appareil** : sur iOS, `PixelRatio()` rendait 1 ; avec un rendu à 1,5x, SAUT, pause et joystick auraient été dessinés à 2/3 de leur taille du web. Il vaut maintenant `r.MobileContentScaleFactor` borné par l'écran (`strides::iosContentScale`) | ctest « fenetre » (14 vérifications) |
| J5 tactile | **écrit, testé moteur, vu dans le moteur** : boutons du portage dans le calque en px CSS, aux places et tailles des boutons du HUD du web (action 72 px, allure + à la place de BOOST, allure − à la place du sifflet, téléphone à gauche de la pause ; choix n° 41) ; zones sûres d'iOS comme le web (`max(16 px, inset)`, `strides::safeAreaShift`) ; mini-carte à la taille du web (132 / 104 px), sous la pause. Le nouveau test a d'abord **échoué** sur de vrais défauts (TÉLÉPHONE sur le joystick en iPhone SE, chevauchements), corrigés | `Strides.Mobile.TouchLayout` : 6 formats (iPhone 844 × 390 et 932 × 430 avec îlot dynamique, SE 667 × 375, iPad mini, Air, Pro 13) × à pied / à cheval : tous les boutons dans la zone sûre, ≥ 44 pt, sans chevauchement entre eux, avec le joystick ni avec la mini-carte ; SAUT décalé de (−43 ; −11) par l'encoche. `Strides.Cso.Controls` inchangé (doigts par `InputTouch`). Captures `moteur-tactile-iphone-844x390.jpg` (avant : `…-avant-correction.jpg`), `moteur-tactile-ipad-1180x820.jpg`, `moteur-tactile-iphone-epreuve.jpg` |
| J5 manette | **écrit, testé moteur** (choix n° 40, le web n'a pas de manette) : Menu = pause (comme Échap, aussi jeu suspendu), Vue = téléphone, gâchettes hautes = allure ± ; A saut, X action, sticks inchangés. **Pas jouée** : aucune manette sur le Mac mini | `Strides.Mobile.Gamepad` (correspondances relues dans le contexte d'entrée, pause puis reprise) |
| Ciel de nuit clair, étoiles grises (P2 de J3b) | **corrigé, testé moteur, vu dans le moteur** : cause, le brouillard gardait sa couleur de jour la nuit, relevée de +2 IL par l'exposition. Il prend maintenant la couleur de nuit du web (`sky.js` `nightHor` 0,004 ; 0,007 ; 0,016, `strides::sky::fogColor`). À 23 h, ciel bleu nuit, étoiles blanches, lanternes allumées | ctest « ciel » (+5 vérifications, 1 708), `Strides.World.DayNight` (brouillard < 0,02 à 23 h, couleur du jour à 14 h) ; `moteur-nuit-ciel-mer.jpg`, `moteur-nuit-ville-lanternes.jpg` (mode `-StridesShots=nuit`, hors Shipping) |
| Forme noire au poteau Chrono | **cause localisée, non corrigée** : c'est le portique de l'entrée de piste (`world.js:607-617` : deux poteaux de 0,32 m, poutre de 9 m, panneau). Dans Unreal il est **déformé** : poteaux larges et penchés, grands pans, pointes noires (`moteur-portique-*-deforme.jpg`). Le `.glb` exporté du web est juste (poteaux 0,32 m, poutre de 325,5 à 334,5 à 6,3 m, relu triangle par triangle). Le défaut vient de l'import Unreal : 56 des 206 maillages d'architecture sont concernés d'après les comptes de triangles (à confirmer : le compte du moteur peut ne porter que sur une section). Piste « attributs partagés entre primitives » essayée et **réfutée** (réimport d'essai dans un dossier temporaire, supprimé : mêmes comptes). Prochaine étape : comparer les sommets du maillage Unreal à ceux du `.glb` | — |
| Nuages, halos des lampadaires | **hors V1, PROPOSÉ** (choix n° 42) : les lanternes brillent la nuit (matériau émissif, vu) ; ni flaques de lumière au sol ni nuages. Nuages volumétriques trop coûteux sur iPhone ; flaques : positions des lanternes à exporter du web et matériau à créer | `moteur-nuit-ville-lanternes.jpg` |
| Défi de Paris (choix n° 33), chevaux d'ambiance | **hors V1, PROPOSÉ** (choix n° 43) : non portés, le budget de l'étape est allé au profil mobile, au tactile et au ciel | — |
| J5-C stabilité 60 min | **non fait** : exige une partie en paquet (panneau ouvert) | — |
| J5-D matrice et Shipping | voir plus bas | — |

**Budgets mobiles (iPhone récent, objectif 30 i/s = 33,3 ms) et mesures sur ce Mac.** L'aperçu ES3_1 tourne sur le GPU du Mac
mini, bien plus rapide que celui d'un iPhone : ces chiffres servent à comparer des réglages, pas à prédire l'iPhone.

| Poste | Budget iPhone (écrit) | Mesuré sur le Mac, aperçu mobile, profil iPhone15Pro, 1266 × 585 | Mesuré sur le Mac, rendu de bureau SM6, 1266 × 585 |
|---|---|---|---|
| Image | ≤ 33,3 ms (30 i/s verrouillés) | 16,7 ms (synchronisation 60 Hz), p95 25,4 ms | 23,9 ms, p95 24,5 |
| GPU | ≤ 25 ms | **9,7 ms**, p95 13,0 | 23,0 ms, p95 23,3 |
| Fil de jeu | ≤ 8 ms | 4,6 ms (ville vivante), p95 9,8 | 3,7 ms |
| Fil de rendu | ≤ 12 ms | 12,0 ms, p95 24,6 | 23,9 ms |
| Appels de dessin (moteur de rendu) | ≤ 1 000 | **750**, p95 819 | 1 215 |
| Triangles (maillages statiques et animés) | ≤ 500 000 | 297 000, p95 357 000 | 309 000 |
| Mémoire | ≤ 2 Go pour le jeu (à confirmer sur appareil) | non mesurable ici (éditeur : 5,3 Go). Paquet Development de bureau : 6,3 Go relevés par le profileur CSV à l'écran titre (3,1 Go en J3b, en jeu ; écart non expliqué, à confirmer) | — |
| Taille | ≤ 1 Go pour l'`.ipa` (à confirmer en J6) | `.app` Mac Shipping **790 Mo**, dont contenu 349 Mo (`.ucas`) ; Development 948 Mo | — |

Le fil de rendu de l'aperçu mobile au p95 (24,6 ms) et le GPU de l'iPhone restent les deux risques : **à mesurer sur
appareil en J6** (Xcode, capture GPU). Chauffe : J6.

**Paquets de ce code** : Development et Shipping (`BuildCookRun -skipcook`, contenu inchangé, code 0) dans
`.ue-cache/travail/livraison/builds/j5/`. Shipping : **0 / 19** chaîne d'outils (deux de plus : le mode « nuit » et le relevé
des appels de dessin). Ta sauvegarde du paquet (`strides_main.sav`, md5 `8d46a855…`) est inchangée après le lancement du
profil CSV.

**Matrice de fin d'étape (code final, binaires de 08:13 et 08:16)** : **verte**. Oracles du web à jour ; ctest **20 / 20** ;
Automation `Strides` **75 / 75** (72 + `Mobile.DeviceProfiles`, `Mobile.TouchLayout`, `Mobile.Gamepad`), EXIT CODE 0, une
attente « Waiting for ZenServer » résolue seule, 0 blocage ; Shipping **0 / 19**. Paquet Shipping lancé par `open` (processus
vivant à 45 s, arrêté par l'agent, aucun rapport de plantage) ; sauvegarde inchangée. Captures CSO G5 non refaites : en
épreuve, seuls SAUT et pause s'affichent et leur place sur Mac est inchangée (`Strides.Cso.Controls` relit les boîtes du
relevé : identiques). Ce qui reste à confirmer : tout ce qui touche l'iPhone (30 i/s, mémoire, zones sûres réelles, taille
de l'`.ipa`) en J6, la partie en paquet de J4 / J3b et l'endurance de 60 min (panneau), le jeu à la main par Julien.

## J6 — Build iOS réel

| Lot | Contenu | Critères | Tests | Preuves | Dépend de |
|---|---|---|---|---|---|
| J6-A | Paquet iOS Shipping non signé de HEAD (`.app` arm64, archive) sans Pixel Streaming dans iOS | BuildCookRun IOS vert ; `codesign` : non signé ; greffon PixelStreaming2 absent de la cible iOS | script de contrôle du paquet | rapport | J5 |
| J6-B | **Signature et installation sur appareil : exige Julien** (voir ci-dessous) | Jeu lancé sur un iPhone ou iPad réel, partie J1 jouée | partie manuelle sur appareil (Julien) | vidéo de l'appareil | J6-A + actions de Julien |
| J6-C | TestFlight / App Store : **hors mandat actuel**, interdit sans décision explicite de Julien | — | — | — | — |

## Actions minimales qui exigeront Julien

| Action | Quand elle devient incontournable | Alternative gratuite étudiée |
|---|---|---|
| Accepter l'accord Apple Developer en attente (état à confirmer, non visible sans connexion) | début de J6-B, pas avant | Compte Apple gratuit + signature « Personal Team » d'Xcode : installation possible sur ses propres appareils pour 7 jours, sans TestFlight ; à confirmer pour un projet Unreal |
| Choisir l'équipe de signature (Personal Team gratuite ou compte payant existant) et créer le certificat de développement dans Xcode (connexion Apple ID par Julien) | début de J6-B | Personal Team (gratuit) |
| Brancher et faire confiance à un iPhone / iPad (mode développeur activé) | J6-B | — |
| Jouer la tranche J1 à la main et dire si le ressenti est bon | fin de J1 (recommandé), fin de J2 | aucune : seul Julien peut confirmer le jeu à la main |
| Toute dépense (programme Apple, service payant) | jamais pré-autorisée ; ne bloque aucun jalon J1 à J5 | voir ci-dessus |

## Choix non tranchés par le web (le plus simple, signalé)

1. **Paquet de preuve sur Mac** : le web n'a pas de paquet ; la preuve de jeu se fait sur le paquet Mac (le jeu iOS n'est
   jouable par l'agent qu'après J6-B).
2. **Invite du poteau au clavier** : le web affiche une bulle d'interaction commune clavier / tactile ; Unreal ne l'a qu'en
   tactile. Choix : la même bulle dans le HUD clavier (J1-B).
3. **Cible GPS vers le Pôle hors mission** (J1-D) : le web passe par l'app Activités ou la carte pour poser un repère ; en
   attendant le téléphone interactif (J4-B), la cible vers le Pôle est posée par l'app « Événements » du téléphone, rien de plus.
4. **Sauvegarde automatique en fin d'épreuve** (J1-G) : le web sauvegarde de lui-même ; F5/F9 deviennent des outils hors Shipping.

5. **Guidage vers le chrono du Pôle sans mission** (J1-D, 26/11) : le plus simple a été retenu — la ligne de guidage et le repère de
   mini-carte sont affichés dès qu'aucune mission ni épreuve n'est en cours, sans passer par l'app « Événements ». Écart assumé
   avec le web, à valider par Julien.
6. **Pixel Streaming 2 retiré des paquets Mac** (J1-A, 26/11) : limité à l'éditeur (`TargetAllowList: Editor`), parce que la
   cuisson n'emporte pas les shaders de XRBase. Le paquet Mac avec Pixel Streaming n'a jamais démarré depuis le 18/11 ; rien de
   ce qui marchait n'est perdu. Réversible en une ligne du .uproject.

7. **Guidage en épreuve** (26/11, correction J1) : le web masque la minicarte en concours et ne montre que le numéro vert
   de l'obstacle attendu et les repères au sol ; le contrôle a constaté qu'on s'y perd. Choix : une pastille sous le
   chrono avec la cible du GPS de l'étape de parcours du web (abord du départ, abord de l'obstacle attendu, arrivée),
   distance et direction ; abord passé, l'obstacle lui-même. Écart assumé, à valider par Julien.
8. **Cartes au clavier et à la manette** (26/11, correction J1) : le web n'offre que le clic / toucher (boutons HTML,
   focalisables au clavier dans un navigateur). Choix : bouton principal choisi d'office, gauche / droite pour changer,
   Entrée / E / F / X pour valider.
9. **Carte Pause au clavier et à la manette** (26/11 soir, 2e correction J1) : le web ne referme pas la pause par Échap
   (Échap reste en attente et reprend effet à la reprise). Choix : Échap referme la pause (Reprendre) sans relancer la
   pause, Entrée / E / F / X déclenchent le bouton choisi, « Reprendre » choisi d'office. Écart assumé, à valider par Julien.
10. **Guidage qui contourne** (26/11 soir) : le choix n° 7 est révisé : abord à 12 m de la face (et non 7 m), chemin autour des
   obstacles, ailes et lice, « demi-tour » vers une sortie à 18 m après un refus. Toujours sans équivalent au web.
11. **Faute fantôme : passage d'obstacle oublié à l'entrée en piste** (27/11, J2b, arbitrage de Tom dans le mandat de
   Julien « recommencer une partie proprement ») : le web garde `horse._pass` d'une manche à l'autre (défaut du web, non
   reproduit dans le portage) ; Unreal l'oublie à chaque entrée en piste. Remise à zéro seulement, aucune règle de jugement
   changée (pas de fermeture d'un passage à 8 m). Effet mesuré au web : une « Erreur de parcours » et un son de faute
   injustifiés, 0 point.

12. **Fin de l'entraînement** (27/11, J2c) : le web ouvre la carte de fin de mission (`screens.missionResult` : titre,
   kicker, texte, +15 réputation) ; le portage n'a pas encore cette carte ni la réputation des missions (comme pour
   l'épreuve du Pôle) : titre et texte en grand message de 3,5 s. À reprendre avec la boucle produit (J4).
13. **Refus pendant l'entraînement** (27/11, J2c) : la règle du portage hors épreuve (un refus remet la cadence à 0,
   contrôle J1 : cheval « coincé » contre la barre) s'applique aussi à l'entraînement ; le web n'a pas d'écouteur qui
   remet la cadence pendant l'entraînement. Guidage « Paddock du Pôle » pendant l'étape « rejoindre le paddock » (même
   ligne que le choix n° 5, le GPS du web n'étant pas porté).

14. **Guidage vers le paddock** (27/11, J2d) : le web guide l'étape « rejoindre le paddock » par son GPS (non porté) ;
    le portage trace la ligne « Paddock du Pôle » par des points fixes (ouverture sud de la carrière, coin sud-ouest,
    allée, ouverture est du paddock), le plus simple qui ne traverse aucune lice.

15. **Téléphone au clavier** (27/11, J3) : le web n'a que le toucher et la souris (boutons HTML). Choix : flèches / ZQSD
    pour choisir, Entrée / E / F pour toucher, Retour arrière pour revenir, Échap / P / Tab ferment (comme au web).
16. **Carte plein écran** (27/11, J3) : `drawFullMap` du web permet zoom, déplacement et repère posé au doigt ; le
    portage affiche la carte centrée sur le joueur (700 m), nord en haut, sans geste. À reprendre en J4-B.
17. **Reprise au lancement** (27/11, J3) : le web reprend par « Continuer » à l'écran titre (non porté, J4-A) ; le
    portage recharge la sauvegarde dès le lancement. La mission en cours n'est pas relancée d'office (règle du web) :
    elle est reproposée en tête de l'app Strides, marquée « REPRISE ».
18. **Arrivée du GPS posé à la main** (27/11, J3) : effacé à 6 m (rayon par défaut de `gps.set`) ; une mission reste
    terminée à 18 m (choix antérieur du portage : missions à une étape).

19. **Paiement des missions** (27/11, correction J3) : `def.pay` et `def.xp` du web, une seule fois ; le pourboire de
    10 % à 5 étoiles (`missions.complete`) n'est pas porté, la note dépendant du déroulé complet (J4-C). **J4** : porté
    pour le cross et le derby, dont la note du web ne dépend que de l'épreuve. Dotation de M3
    (classement simulé) non portée : participation seule.
20. **Itinéraires des missions** (27/11, correction J3) : étapes du web à position fixe, dans l'ordre, au rayon du web ;
    choix figés (m1 : « Préparation (Val) », le tarif de base du web ; m2 : « s'organiser seul·e ») ; trajets du camion
    (m3, transport) faits à cheval ; reconnaissance des obstacles de m2 à cheval, rayon 7 m (4,5 m à pied au web), le
    portage n'ayant pas de marche à pied utilisable.
21. **Épreuve de M3** (27/11, correction J3) : l'étape « épreuve » ouvre le poteau « Chrono » du Pôle (épreuve Amateur
    1,10 m, la même classe que M3 au web) malgré la mission en cours, et se franchit quand le parcours commencé pendant
    l'étape est terminé, quel qu'en soit le résultat (la participation est due même éliminé, comme au web).
22. **Lumière du jour et de la nuit** (27/11 soir, J3-C) : la direction du soleil, l'heure, la couverture nuageuse, les
    averses et la marée sont ceux du web (oracle) ; les intensités (10 lux au plus, lune de 0,35 lux à l'opposé du
    soleil, lumière du ciel 0,3 à 1,5) et l'exposition (relevée quand la lumière baisse) sont un réglage du portage,
    `sky.js` n'étant pas porté. À confirmer à l'œil par Julien. Absent en mode capture (`-StridesShots`) pour garder la
    lumière des captures de référence (G5).
23. **Missions dont l'étape du web est à l'intérieur ou suit un cheval qui bouge** (27/11 soir) : « Selle sur-mesure » se
    retire devant la porte de la Sellerie (rayon 4 m ; comptoir intérieur au web, intérieurs non portés) ; « Le fugueur »
    se rattrape au point d'apparition de Tonnerre (−385 ; 70) dans les 130 s du web (Tonnerre ne fuit pas) ; « Galop sur la
    plage » garde les anneaux à mi-marée et le temps de base de 95 s (le web les recule à marée basse et ajoute du temps) ;
    « Fer perdu » et « La pension parfaite » sautent l'étape du Guide local (non porté). Chaque réduction est listée dans
    `skipped` de `story_missions.json`.
24. **Qualificative CSI 3★ et Grand Prix** (27/11 soir) : courus sur le Parcours du Pôle du portage (hauteurs et temps
    accordé du Parcours, pas 1,45 m / 1,55 m du web) avec les règles de résultat du web : 8 pénalités au plus ; battre
    Van Dijk (4 points en 52,4 s, `timeAllowedFor(cso, 400) − 3,6`). Un échec arrête la mission sans paiement, comme
    `missions.fail`.

25. **Missions « Cross de Saint-Gatien », « Derby de la Touques » et « Grand Prix de Paris Indoor »** (27/11 nuit, J3b,
    **arbitrage provisoire et réversible de Tom**, option A de la décision demandée en J3) : leur épreuve du web (cross
    `xc` de `courses.js`, course de `raceSteps`, `parisGP.js` / `paris.js`) n'est pas portée. Elles restent offertes
    dans l'app Strides **exactement comme au web** (ordre, verrou de palier : oracle `refreshOffers` inchangé) mais ne
    s'acceptent pas : « À venir : le cross de Saint-Gatien n'est pas encore porté. » (`story_missions.json` `upcoming`,
    `AcceptResult::Upcoming`). Raison : ne rien payer à la simple arrivée (P1 du contrôle) sans inventer de règle de
    résultat. Effet : la carrière s'arrête après « Fer perdu » et « La pension parfaite » (csi3 demande le derby, gp
    demande csi3). Les épreuves seront portées en J4 et les missions déverrouillées à ce moment-là (retirer `UPCOMING`
    dans `export-missions.mjs`). **Révisé le 28/11 (J4)** : cross et derby portés et déverrouillés ; seul le Grand Prix
    de Paris Indoor reste « À venir ».
26. **Camion de l'écurie et cheval** (27/11 nuit, J3b) : le web charge le cheval par la rampe (`vanLoading.js`,
    `transport.js` : longe, stalle, rampe, porte) ; le portage n'a pas cette séquence. Choix : en montant au volant du
    camion, le cheval laissé à moins de 15 m est embarqué d'office (`transport.loadInstant` du web, utilisé par le web
    pour les missions et la reprise), et il est déchargé à 2,5 m derrière le camion à la descente. Le camion a le gabarit
    du porteur d'origine (`truckModel.js` `TRUCK_DIM`, 8,5 m) et non le camion STX de 13 m chargé par défaut au web.
27. **Véhicules : simplifications** (27/11 nuit, J3b) : dynamique, commandes, portière, boîte de collision, phares et
    sauvegarde sont ceux du web. Non portés : séquence animée de montée et de descente (`boarding.js` ; le cavalier est
    caché au volant), eau trop profonde (`waterDepth`), bord de région (`clampToRegion`), collision boîte contre boîte
    avec les autres véhicules en plus des colliders (le portage garde les colliders du web, où chaque véhicule a déjà sa
    boîte), voitures de la circulation reprises au vol (`ambient.takeOver`), son du moteur, compteur et carburant à la
    pompe (`fuel.js`). Adhérence route / terre : le portage reste sur l'adhérence de route (`soft` = 0) ; le web la
    lit dans `nearestRoad`. Les bâtiments n'arrêtent pas les véhicules (pas plus que le cheval : leurs collisions ne
    sont pas dans les colliders du portage).
28. **Ciel de nuit et pluie** (27/11 nuit, J3b) : étoiles (densité, éclat, estompage de `sky.js`), lune et pluie
    (`rain.js`) portées ; le ciel physique de `sky.js` (diffusion, nuages procéduraux) ne l'est pas, le portage garde
    l'atmosphère d'Unreal. Étoiles et lune posées sur une sphère de 900 m qui suit la caméra (le brouillard d'Unreal
    masquerait une sphère plus lointaine). À confirmer à l'œil par Julien.

29. **Adversaires de la course de l'hippodrome** (28/11, J4) : vitesse et trajectoire par la vraie règle `PathAI.update`
    du web (points du couloir, regard à 7 m, vitesse selon l'écart au joueur et le dernier virage), puis le sous-ensemble
    cinématique de `Horse.update` (cap borné à `lerp(2,8 ; 1,45 ; v / 16)` rad/s, accélération 4,5 / 3,6 m/s², 9 au
    freinage, avance sur le cap) sur sol plat, sans pente, eau ni collision entre chevaux. Le fondu au noir avant les
    stalles est remplacé par un placement immédiat ; le cavalier d'entraînement de l'hippodrome n'est pas porté. Les
    adversaires sont affichés par un acteur léger (cheval du jeu, cavalière, casaque colorée), sans robe propre.
30. **Commandes à la course** (28/11, J4) : le portage garde les commandes de concours (direction par taux de virage,
    cadence) ; à la course, la cadence va jusqu'au galop allongé du web (9,72 m/s) et BOOST (Maj tenue) donne le grand
    galop à 14 m/s tant que le cheval n'est pas épuisé (endurance de `horse.js` : −7 / s au-dessus de 10,5 m/s, reprise
    9 / s, épuisé jusqu'à 35 %). Au web, la course se monte avec les commandes du monde ouvert (joystick relatif à la
    caméra), non portées.
31. **Écran titre** (28/11, J4-A) : non portés : bouton « Découvrir la vraie application Strides » (lien externe), bascule
    FR | EN (les textes des missions et des épreuves du portage sont en français seulement), écran de chargement et ses
    astuces, mode sûr après arrêt brutal. « Cavalier » est enregistré mais le portage n'a que le modèle de cavalière
    (à confirmer par Julien). Le prénom se tape au clavier (champ choisi aux flèches) ; sur iPhone, la saisie tactile est
    à faire en J6.
32. **Objectif d'accueil au clavier** (28/11, J4) : le web écrit « Prochaine étape · touche pour ouvrir » (bandeau qu'on
    touche) ; sur Mac, le bandeau n'est pas touchable : « Prochaine étape · P pour ouvrir le téléphone », sur iOS le
    texte du web.
33. **Défi du Pôle** (28/11, J4-D) : conditions de la version courante du web (v6 : 10 obstacles à 1,10 m, 64 s, 2 refus,
    Onyx, jour 2 à 11 h). Départ direct depuis « Règles et départ » de l'app Activités, sans la carte d'introduction ni
    la carte de résultat partageable (`challenge-screens.js`) : grand message (« NOUVEAU RECORD », résultat) et carte de
    l'app mise à jour. Le cheval fourni ne change que la puissance du saut (1,06) : robe, vitesse et endurance d'Onyx non
    portées. Ni panneau du défi au Pôle, ni classement en ligne. Défi de Paris refusé tant que l'arène n'est pas portée.
34. **Cross** (28/11, J4) : obstacles fixes en formes de base aux dimensions et couleurs de `builders.js` (tronc, haie,
    entrée dans l'eau), sans panneau numéro ; Paul Faure n'est pas affiché ; l'eau de la mare ne ralentit pas le cheval
    (profondeur d'eau non portée dans le pas du cheval). Le chrono part au compte à rebours, comme au web.
35. **Grand Prix de Paris Indoor** (28/11, correction de J4) : arène en blocs aux cotes de `sites.js` (salle sans toit,
    murs, piste, lice, tribunes en gradins, paddock, tentes, parking, voie d'accès) ; non portés : toit, écrans géants
    (`screenInfo` tenu par le cœur, non affiché), public, panneaux de lice, officiel des accréditations (tente seule),
    plan du parcours de Paris (« Voir le plan » retiré de la carte de présentation), fondu et carte de route du trajet
    (trajet immédiat puis carte « Bienvenue à Paris »), écran de fin de carrière (`screens.ending` : message de fin).
    Projecteurs : 8 lumières ponctuelles sans ombre (le Grand Prix se court à 20 h). Plein à l'aire de service : plein du
    réservoir payé sur le solde (le détail de `fillQuote` n'est pas porté). Textes en français seulement.
36. **Camion sans rampe** (28/11, correction de J4, suite du choix n° 26) : le portage n'a ni rampe ni cheval mené en
    main ; l'état « Ouvre la rampe arrière du camion » du chargement devient « Monte au volant du camion : … embarque
    avec toi », celui du déchargement « Gare-toi et descends du camion (ACTION à l'arrêt) ».
37. **Écran titre** (28/11, 2e correction de J4) : la caméra survole Deauville comme le web (`updateTitle`), mais le monde
    reste en pause derrière le titre. Ni l'heure fixée à 18 h 24 du web (`sky.update(18.4)`), ni les oiseaux, les bateaux
    ou les chevaux d'ambiance n'avancent : on voit l'heure et l'état de la partie au lancement. C'est le plus simple, et la
    sauvegarde du joueur reste intacte avant son choix.
38. **Aides des manches de Paris** (28/11, 2e correction de J4) : elles sont mises à jour dans l'image du cheval, alors que
    la manche avance dans l'image du parcours. L'obstacle suivant affiché peut donc changer une image (1/30 s) après le
    web. Effet invisible (P3).

39. **Profil mobile « Strides mobile »** (28/11, J5) : un seul réglage pour tous les iPhone et iPad récents (IOS_Epic et
    IOS_High ramenés au même niveau), rendu 1,5x comme le web en tactile, sans résolution dynamique (le web baisse son
    facteur de pixels sous 42 i/s ; non porté). Verrou à 30 i/s. Valeurs à confirmer sur appareil (J6).
40. **Manette** (28/11, J5) : le web n'en a pas. Disposition usuelle : Menu = pause (Échap), Vue = téléphone (avant : Menu),
    gâchettes hautes = allure + / −, A = saut, X = action.
41. **Boutons tactiles du portage** (28/11, J5) : aux places et tailles des boutons du HUD du web (`.btn-action`,
    `.btn-gallop`, `.btn-whistle`, `.phone-btn`) ; « allure − », sans équivalent au web, prend la place du sifflet (non
    porté). Mini-carte à la taille du web mais en haut à droite (le portage y garde ses lignes d'état en haut à gauche).
    **Révisé au lot T3b (30/11)** : le bouton de `.btn-gallop` reprend le rôle du web (BOOST à cheval, COURIR à pied,
    tenu = « gallop ») au lieu de l'« allure + » du portage ; place et taille du choix n° 41 gardées (68 px, non réduit à
    0,88 : le SAUT du portage, à sa taille d'épreuve hors épreuve, recouvrirait la place exacte du web) ; anneau
    d'endurance non porté (P3).
42. **Nuages et flaques de lumière des lampadaires** : hors V1, PROPOSÉ (coût mobile, matériau et export à créer).
43. **Défi de Paris dans l'app Activités et chevaux d'ambiance** : hors V1, PROPOSÉ.
44. **A1 — Pieds posés stricts à pied** (28/11, étape A, écart VOLONTAIRE au web, demande de Julien « glissement d'un pied
    posé ≤ 2 cm ») : le web glisse lui-même (mesuré sur anim.js inchangé, ctest « marche » : 2,4 à 4,8 cm au pas de
    1,4 m/s, 6 à 12 cm à 2,4 m/s, 6 à 11 cm en course), pour trois causes : lissage des jambes (rate 40), bassin abaissé
    de 85 % seulement quand la cheville est hors de portée, point d'appui talon / pointe décalé le long de l'axe du corps
    et non du pied (saut latéral de 1,7 cm au déroulé). Choix le plus simple : jambes et bassin sans lissage après la
    transition (comme le web en selle), bassin abaissé de 100 %, point d'appui le long du pied. Option
    `-StridesPieds=stricts|web` (hors Shipping), défaut `stricts`. Effet de bord connu : à 2,4 m/s et en course le
    bassin descend jusqu'à 25 cm au bout de la foulée (déjà 24 cm dans le web, 85 %), foulée du web gardée. À confirmer
    par Julien à l'œil.
45. **A2 — Bassin vivant en selle** (28/11, étape A, écart VOLONTAIRE demandé par Julien) : le web garde le bassin collé
    au siège (roulis et tangage faibles). Ajout derrière `-StridesBassin=vivant|web` (hors Shipping) : rotation du bassin
    autour de son articulation (et 40 % au bas du dos), buste, mains et pieds gardant les cibles des règles de monte
    (`RiderRules.cpp` et ses oracles inchangés) ; amplitudes prudentes : au pas lacet ±0,05 rad, roulis ±0,035, tangage
    ±0,02 ; trot assis tangage ±0,045 (−70 % au trot enlevé) ; galop tangage ±0,08, roulis ±0,02 ; effacé en équilibre et
    au saut. **Défaut `web`** tant que la vérification en paquet n'est pas faite et validée ; la phase de la bascule par
    rapport au dos du cheval est à confirmer à l'œil.
46. **M3 — Tout refus remet la cadence à 0** (29/11, lot M3, écart au web signalé, cause mesurée par `j4-p1-6b`) : au web,
    un refus que l'épreuve ne compte pas (obstacle abordé à rebours, ou autre que l'attendu, `courses.js:243-245`) garde la
    cadence, et le cheval refuse en boucle contre l'obstacle (un cabré toutes les 5 s, sans fin sans touche). Le portage
    applique à ces refus la règle du refus compté (`courses.js:265` : cadence à 0, « le cheval reste arrêté »), comme il le
    faisait déjà hors épreuve depuis J1 (choix le plus simple, aucun changement des points ni des éliminations). À valider
    par Julien ; réversible (une condition dans `AStridesHorse::TickCso`).
    **Retiré du jeu le 29/11 (correction finale 1)** : c'est un changement de règle contre le web, en plein gel ; il relève
    d'une décision de Julien et non d'un commit. Le jeu suit de nouveau le web (`bApplyAnyRefusal = false`) ; l'option reste
    rejouée par `Strides.Scenario.RefusAReboursCadence` pour la chiffrer (web : 23 cabrés, cadence 2,86 gardée ; option :
    1 cabré). **Question posée à Julien** (rapport de la correction finale 1).

## Risques

- Cuisson longue (17 à 18 min par paquet) et cache Zen sur disque externe : prévoir les paquets en fin de lot, pas à chaque essai.
- Blocages « Waiting for ZenServer » (1 sur 5 lancements à l'audit) : arrêter le seul processus éditeur, relancer, compter.
- Écart vitesse / carte (B5) pourrait toucher le chrono du CSO : à trancher en J1-C avant J1-E.
- SIGBUS d'animation (J1-H) : peut ruiner une partie longue ; à reproduire tôt.
- Navigation par entrées injectées coûteuse sans GPS (36 essais à l'audit) : J1-D réduit ce coût pour toutes les preuves suivantes.
- Fenêtres système (trousseau, rapports de plantage d'Epic) ouvertes sur l'écran de Julien : ne jamais les manipuler, viser la
  fenêtre du jeu par son identifiant.

## Stratégie commune validée par Julien le 28/11/2026 — Phase 0

Mandat : Unreal et StridesCore conservés ; pas de migration de moteur ; pas de World Partition avant la V1 ;
aucune purge de cache sans autorisation séparée ; ambition fonctionnelle et graphique inchangée ; Unity gelé.
Architecture hybride text-first : logique critique, simulation, sauvegarde, streaming, instrumentation et
validateurs en C++ ; contenu, réglages, missions, dialogues, placements et descriptions d'écrans en JSON/CSV ;
DataTables, Data Assets et Blueprints sans graphe seulement générés depuis ces sources ; aucune logique
sauvegardée dans un Blueprint ; pas d'UMG binaire écrit à la main.

**Gel de l'expansion fonctionnelle du 28/11 au 26/12/2026** : finir et stabiliser avant d'ajouter. Sortent du
lot en cours : chevaux d'ambiance, défi de Paris dans Activités, nuages et tout ajout. Restent permis : P0/P1 à
cause confirmée, mesures, instrumentation, validateurs.

Niveaux de preuve, jamais confondus : [C] code écrit et compilé ; [M] tests moteur ; [P] paquet joué par
l'agent ; [H] validé par un humain.

- 0.1 WIP locomotion (étape A, commits 1967f6ed et 729ea938) : intégré. Vérifié par Tom sur arbre propre
  à 729ea938 : UBT éditeur OK, oracles du web à jour, ctest 21/21, Automation Strides 77/77, Shipping
  0 chaîne d'outils sur 22 ([C] [M] ; [P] partiel, voir l'étape A ; [H] à faire).
  Limites ouvertes : marche au pas (Alt) et saut monté non joués en paquet, glissement des pieds et
  opposition bras/jambes partiels, vidéo AVANT de la course ratée.
- 0.2 WIP J5 (ciel, lune, lampadaires, nuages, Nanite coupé sur 248 maillages) : isolé sur la branche
  `claude/wip-j5-ciel` (a71640f7), non intégré, ni compilé ni testé sous cette forme ; le passage du décor
  d'environ 118 k à environ 1,07 M triangles sera mesuré au lot M1 avant toute décision.
- 0.3 Gel écrit ici.
- 0.4 Dernier commit vert : tag `vert-20261128`.

Semaine 1 (29/11 au 05/12), mesurer avant de corriger : M1 instrumentation mémoire (pic terrain/collision :
stable, pic, rétention, fragmentation ou artefact) ; M2 baseline iPhone réelle (paquet iOS sans signature
d'abord, puis appareil de Julien) ; M3 scénario J4 déterministe capable d'arriver (reproduire puis confirmer
la cause du cheval dans l'obstacle avant de la corriger) ; M4 mesure des autres P1 (plantage au lancement,
chute d'images au redimensionnement, voiture en marche arrière, mer Static).
Seuils iPhone 13 : zéro crash ou fermeture mémoire sur 30 min batterie ; 30 i/s, p95 ≤ 33,3 ms ; pic
phys_footprint ≤ 1,5 Gio et marge ≥ 400 Mo ; zone libérée ≤ 20 Mo retenus ; scénario J4 vert. Objectifs :
mémoire stable ≤ 1,3 Gio, p99 ≤ 50 ms.

### Lot M1 — instrumentation mémoire (28/11/2026, rapport `memoire-semaine1.md`)

Sonde `StridesMemoryProbe` (hors Shipping, inerte en Shipping), réglages `Content/Data/mesure/memoire.json`,
interrupteurs de diagnostic `-StridesTerrainCollision=off|deferred` (défaut inchangé), analyse
`scripts/unreal/memoire/analyse.py`, banc `mesure-paquet.sh` / `campagne.sh`. Aucun comportement du jeu changé.
- Mesuré [P] (paquet Development Mac, 12 passes de 10 min sans entrée) : plateau 6 306 Mo ; collision coupée 2 946 Mo ;
  cuisson unique 3 025 Mo. **Cause confirmée** : cuisson du relief tuile par tuile, ~3,3 Go retenus jusqu'à la fin du
  monde (rétention, ni pic transitoire ni fragmentation) et 29,5 s de chargement. Croissance lente ~11 Mo/min dans toutes
  les configurations (surtout malloc du système) : cause à confirmer. Tas graphiques propres au Mac : 1 029 Mo.
- Tests [M] : `Strides.Mesure.MemoryProbe`, `Strides.Mesure.TerrainCollisionDiag`.
- Non fait : correctif (lot suivant) ; budget triangles de `claude/wip-j5-ciel` (à confirmer en semaine 2) ; iPhone (M2).
- Banc : `-NSAppSleepDisabled YES` ajouté à l'éditeur de la matrice (App Nap bloquait l'éditeur `-nullrhi` sous charge).

### Lot M2 — baseline iPhone, partie sans appareil ni compte (29/11/2026, rapport `ios.md`)

- [C] Xcode 26.6 / SDK iOS 26.5 acceptés par UE 5.8.4 (plage 15.2 à 27.9 d'`Apple_SDK.json`, compilation et édition de
  liens arm64 Development et Shipping). `BuildCookRun -package` échoue sans équipe (« requires a development team ») :
  contournement non signé scripté `scripts/unreal/ios/paquet-sans-signature.sh` (UBT `UE_BUILD_FROM_XCODE=1`, cuisson
  et mise en scène, `xcodebuild CODE_SIGNING_ALLOWED=NO`).
- [C] `.app` non signés hors dépôt (`.ue-cache/travail/livraison/builds/ios-m2/`) : Development 522 268 Ko (sonde M1
  incluse), Shipping 375 128 Ko (remesurés à la correction finale 1 : 513 748 et 359 676 Ko, voir `ios.md` §3) ; Info.plist paysage seul, `Equestrian Tour`, 1.0.0, `ITSAppUsesNonExemptEncryption`
  false ; Shipping iOS : 0 chaîne d'outils sur 26 (`check-shipping-tools.py` accepte un `.app`), 0 Pixel Streaming.
- Matrice verte (ctest 21/21, Automation Strides 79/79, Shipping iOS 0/26).
- Simulateur iOS : impossible avec le moteur installé (objets moteur précompilés pour l'appareil seulement ; échec
  d'édition de liens prouvé).
- Non fait, exige Julien : signature (équipe personnelle gratuite), installation sur l'iPhone 13, mesure baseline 10 min
  (protocole et commandes exactes dans `ios.md`). Aucun [P] ni [H] iOS.

### Lot M3 — scénario J4 déterministe capable d'arriver (29/11/2026, base `c9d67736`, mode d'emploi `scenarios.md`)

Exécuteur `AStridesScenarioRunner` (hors Shipping), format `StridesCore/Scenario` (JSON : graine, pas fixe, départ, entrées
horodatées), scénarios `Content/Data/scenarios/j4-prix-strides.json` et `j4-p1-6b.json`, comparaison
`scripts/unreal/scenario/compare.py`. Entrées passées à `AStridesPlayerController::FeedKey` (point d'entrée du clavier), avant
les commandes de l'image ; une seule pose, au départ. Preuves légères : `preuves/m3-20261129/` ; complètes :
`.ue-cache/travail/livraison/m3/` et `.ue-cache/travail/livraison/preuves/m3-20261129/`.

- **Pas fixe** (mesuré) : réglé en cours de partie (`FApp::SetUseFixedTimeStep`), il reste sans effet (pas de 0,0218 à
  0,0269 s) ; seule l'option `-UseFixedTimeStep -FPS=30` le tient (2 189 images sur 2 189 à 0,033333 s). L'exécuteur compte
  les images hors pas et le dit.
- **P1 « cheval dans l'obstacle » reproduit à l'identique** (`j4-p1-6b`, éditeur `-game`, avant correctif) : 6B abordé à
  rebours à 2,46 m/s ; refus `6B (sens -1)` non compté par l'épreuve ; la cadence reste à 2,46 m/s ; le cheval repart contre
  l'obstacle après chaque cabré : **19 cabrés**, 1 002 images à moins de 1 m du 6B (images 233 à 1 234), nez dans
  l'obstacle sur 902 images, détecteur « contre l'obstacle » à l'image 233 ; sans touche, sans fin ; gauche tenue : sorti
  après 7,7 s.
- **Cause confirmée par la mesure et par le code** : `courses.js:243-245` ne compte pas un refus à rebours (sens −1) ou sur
  un autre obstacle que l'attendu ; seule la branche du refus compté remet la cadence à 0 (`courses.js:265`) ; pendant le
  refus et le cabré, la cadence ne se règle pas et le cheval ne tourne pas (`csoRide.js:75`, `horse.js:232`). Le cœur seul
  donne la même boucle (ctest `scenario` : 12 cabrés en 20 s sans touche). Le web a donc la même règle : la boucle y est
  attendue aussi (déduite du code et du cœur porté contre ses oracles, **non jouée dans le navigateur : à confirmer**).
  Pas de faute de collision : le garde-fou du nez (`OVERRUN`) et les ailes sont conformes.
- **Correctif (choix n° 46, signalé ; RETIRÉ du jeu par la correction finale 1, en attente de la décision de Julien)** : tout refus remet la cadence à 0, en épreuve comme hors épreuve
  (`AStridesHorse::TickCso`), comme le refus compté du web (« le cheval reste arrêté : demi-tour au joystick, puis le
  cavalier reprend sa cadence »). Le portage le faisait déjà hors épreuve depuis J1. Rien d'autre ne change (refus compté,
  points, élimination). Après : 1 cabré, cadence 0, aucun épisode contre l'obstacle ([M] `Strides.Scenario.RefusAReboursCadence` :
  avant 23 cabrés et cadence 2,86 gardée ; après 1 cabré, demi-tour 2,30 rad, cheval dégagé).
- **Arrivée [M]** : `j4-prix-strides` (entrées écrites par le guide `-StridesScenarioRecord`, rejouées sans lui) : départ,
  8 obstacles (10 sauts), **arrivée**, bilan « 15e place », 16 points (4 barres), 0 refus, chrono 55,133 s, **récompense
  « hors dotation »** (le Prix STRIDES n'a pas de dotation au web : `prizes` vide, `Ranking.cpp:143`), meilleur temps écrit,
  2 049 images. **10 exécutions (10 processus) : identiques à l'égalité stricte, image par image** (écart 0 m, 0 rad).
- **[P] paquet Development** (`builds/m3/staged-Development`, ce commit) : `j4-prix-strides` rejoué : même état final et
  même journal image par image que l'éditeur ; vidéo `paquet-scenario-j4-arrivee-21s.mp4` (rejeu, aucune entrée injectée).
  `j4-p1-6b` rejoué : 0 épisode contre l'obstacle.
- **[P] entrées injectées par l'agent** (CGEventPostToPid au pid du jeu, garde avant chaque rafale, Alt seul modificateur,
  position lue dans le relevé `-StridesAnimLog`, sauvegarde de l'étape P `avant-relance.sav` le temps des parties, celle de
  Julien remise : md5 `8d46a855…`) : **marche au pas avec Alt** jouée (20,3 s à 1,69 m/s, vidéo 22 s ; opposition bras /
  jambes 96,1 %, pose figée 0 s, glissement max 4,11 cm et p95 1,16 cm : **au-dessus du seuil de 2 cm**) ; **sauts montés**
  joués (vidéo 21 s : 1 et 2 ; sur 9 parties, 1, 3, 4A, 5 franchis sans faute au moins une fois). **Arrivée par entrées
  injectées : non obtenue** en 11 parties (meilleure : 5 obstacles, puis 2 refus comptés au 3 et au 6A = élimination). Le
  pilote de l'agent lit un relevé mis à jour par blocs (~0,2 s, 1,5 m au galop) : appel du SAUT trop tôt ou trop tard.
  Pendant ces parties, deux refus non comptés (`2 (sens -1)`, `8 (sens 1)`) n'ont plus bloqué le cheval ([P] du correctif).
  Jeu à la main par Julien : **à confirmer**.
- Matrice verte : oracles à jour, ctest 22/22 (nouveau : `scenario`), Automation Strides 82/82 (nouveaux :
  `Strides.Scenario.RunnerFiles`, `RunnerReplay`, `RefusAReboursCadence`), Shipping de ce code : 0 chaîne d'outils sur 30
  (dont `StridesScenario=`, `StridesScenarioRecord`, `Strides scénario`). Attentes « Waiting for ZenServer » : une par
  lancement d'éditeur, toutes franchies (0 blocage, aucun processus arrêté).

### Lot M4 — mesure des autres P1, sans correction (29/11/2026, base `e92a1a5b`, rapport `p1-semaine1.md`)

Instrumentation hors Shipping (marée, véhicule au volant, redimensionnement du viewport), tests qui caractérisent l'état
actuel (à inverser par la correction), bancs `scripts/unreal/mesure/`. Aucune entrée injectée ; sauvegarde de Julien
non touchée (md5 `8d46a855…` identique).
- (a) Plantage au lancement : **0 sur 60** lancements [P] (20 sans `-llm`, 20 avec, 20 relances rapides). Cause lue dans
  le rapport du 28/11 : course du moteur entre le vidage du traceur LLM au démarrage (sans `-llm`) et une allocation du
  fil principal Cocoa. Development seulement (Shipping : 0 symbole LLM). Proposé : P2, LLM retiré du Development de jeu.
- (b) ~1,9 i/s : **reproduit sans aucune action** [P] pendant la reconfiguration périodique de l'écran HDMI (09:46, `pmset`) :
  fenêtre plein écran ramenée à 1920 × 1050, surface Metal restée à 1 080, 37 → 2,0 i/s durable ; temps perdu hors jeu,
  rendu et GPU (attente de présentation, mécanisme exact à confirmer). Redimensionner la fenêtre ne le reproduit pas.
- (c) Voiture qui avance seule : mécanisme **confirmé** [M] (frein moteur signé par le rapport, pas par la vitesse ; même
  règle dans le web ; R sans touche jusqu'à 121 km/h) ; déclencheur de l'incident non confirmé (aucun choc au journal).
  Correction = écart au web, à valider.
- (d) Mer `Static` : **confirmé** [P] [M] : la marée ne bouge pas la mer (relue 0,0 cm pour +111 à −375 cm demandés).
- Matrice verte : ctest 23/23 (nouveau : `vehicules_sens`), Automation Strides 84/84 (nouveaux : `Strides.Mesure.SeaMobility`,
  `Strides.Mesure.VehicleSens`), Shipping 0 chaîne d'outils sur 33.

### Correction finale 1 de la semaine 1 (29/11/2026, base `6da5880a`, après contrôle adverse final)

Preuves légères : `preuves/cf1-20261129/` ; complètes : `.ue-cache/travail/livraison/cf1/` (paquets `builds/cf1`).
- **Règle de refus remise au web** (contrôle : l'option n° 46 changeait une règle contre le web sans accord, en plein
  gel). `AStridesHorse::TickCso` : `bApplyAnyRefusal = false` ; un refus non compté en épreuve garde la cadence comme au
  web (`courses.js:243-245`). [M] `Strides.Scenario.RefusAReboursCadence` caractérise désormais la règle du jeu (web :
  23 cabrés, cadence 2,86 gardée, 1 épisode contre l'obstacle) et rejoue l'option n° 46 sans l'appliquer (1 cabré). Le P1
  « cheval resté dans l'obstacle » abordé à rebours redevient donc conforme au web ; **décision demandée à Julien**.
- **P0 collision du relief corrigé** (cause confirmée au lot M1, permis par le gel) : cuisson unique après la dernière
  tuile, Shipping compris ; [M] collision identique ; [P] pic 3 040 Mo au lieu de 6 381, plateau 2 983 au lieu de 6 306,
  relief 0,46 s au lieu de 29,5 s (`memoire-semaine1.md` §6). iPhone : non mesuré.
- **Arrivée au Prix STRIDES jouée en paquet par entrées injectées par l'agent** [P] : paquet Development `builds/cf1`,
  CGEventPostToPid au seul pid du jeu, garde avant chaque rafale, aucun modificateur, aucune console, ni F8, ni
  autopilote, ni scénario ; sauvegarde de l'étape P le temps des parties, celle de Julien remise (md5 `8d46a855…`).
  Partie 5 : 10 sauts sur 10 obstacles, 0 refus, **arrivée**, bilan « 15e place », chrono 58,68 s (accordé 64 s),
  20 points (5 barres : 1, 2, 3, 6B, 8), récompense « hors dotation », meilleur temps écrit. Vidéo
  `paquet-dev-sauts-7-8-arrivee-25s.mp4`, bilan `paquet-dev-bilan-arrivee.jpg`, journal `partie5-*`.
  **Cause des échecs précédents (pilote, pas le jeu), mesurée** : (1) le relevé des os n'était vidé qu'une fois par
  seconde (âge jusqu'à ~0,2 s, 1,5 m au galop) ; (2) les appuis répétés : un appui à ~8 m part tout de suite (trop tôt,
  faute « short », pieds au sol à la barre) et un appui contre la barre est un refus (`horse.js` startJump) ; (3) sous la
  charge du poste (charge ~25-28, swap ~10 Go), le jeu tombe par moments à 2,5 i/s (images de 0,4 s, partie 2) : appel
  impossible à placer sans décider image par image ; (4) le tracé recoupe le plan du 6A loin de l'obstacle (appui perdu,
  partie 4). Pilote `scripts/unreal/partie-manuelle/cso/pilote-cf1.py` : relevé vidé à chaque image (hors Shipping), un
  appui par obstacle décidé image par image, seulement à moins de 12 m et 3 m de l'axe. Parties 1 à 4 : départ impossible
  (sauvegarde de Julien à pied loin du Pôle), puis éliminé au 4B (partie 2, 2,5 i/s), arrêt contre le 4B hors épreuve
  (partie 3), refus au 6A et 6B (partie 4). Jeu à la main par Julien : **à confirmer**.
- **Anciens pilotes neutralisés** : `entrees.py`, `cercle.py`, `suivre.py`, `viser.py`, `pilote.py` postaient sur le
  flux global (`CGEventPost(0, …)`) : ils refusent désormais de s'exécuter (vérifié : sortie 1 avant tout événement).
- **Mesure M2 corrigée** : `.app` iOS remesurés 513 748 / 359 676 Ko (`ios.md` §3) ; paquet iOS à reconstruire.
- **Restent ouverts, comptés** : (b) chute à ~2 i/s après reconfiguration HDMI (cause exacte non confirmée : pas de
  correctif) ; (c) voiture en R (correction = écart au web : décision de Julien) ; (d) mer `Static` (cause confirmée,
  correctif proposé pour la semaine 2 avec vérification de l'estran) ; croissance lente ~8-12 Mo/min (cause non
  identifiée) ; M3 : seul l'oxer 6B est reproduit de façon déterministe (mur 5 et oxer 1 de l'étape P non reproduits) ;
  M4 (a) plantage LLM non reproduit (0 sur 60).
- Matrice verte (paquets et éditeur de ce commit) : oracles à jour, ctest 23/23, Automation Strides 84/84, Shipping Mac
  0 chaîne d'outils sur 33 (`StridesAnimLog=` compris). Une attente « Waiting for ZenServer », franchie (0 blocage).

### Correction finale 2 de la semaine 1 (29/11/2026, base `398509da`, après 2e contrôle adverse final)

Preuves légères : `preuves/cf2-20261129/` ; complètes : `.ue-cache/travail/livraison/cf2/` (paquets Mac `builds/cf2`,
iOS `builds/ios-cf2`). Reprise d'une première tentative coupée par la limite d'usage avant tout commit : son diff
(mer `Movable`, banc mémoire, script iOS, pilote `cf2`) a été relu, terminé, compilé et testé, rien n'a été jeté.
- **Mer `Movable` (P1 (d), cause confirmée au lot M4, conforme au web `water.js:182`) : corrigé.** `BuildWater` crée la
  mer `Movable` ; [M] `Strides.Mesure.SeaMobility` construit la mer par `BuildWater` (suit la marée) ; [P] paquet
  Development : 32 relevés, mer relue = demandée de −362,8 à +328,6 cm, 1 avertissement de mobilité au démarrage (autre
  composant) au lieu de 9 004 (`p1-semaine1.md` (d)). Estran à marée haute et coût GPU : **à confirmer**.
- **Banc mémoire** (`mesure-paquet.sh`) : plantage = processus exactement nommé `CrashReportClient` (`pgrep -x`) **et**
  nouveau rapport `.ips` du jeu daté de la passe ; un code de sortie anormal sans rapport est signalé à part. La fausse
  alerte du contrôle (motif `-f` trouvé dans les arguments d'un autre processus) n'est plus possible par construction ;
  non reproduite à 14:18 (aucun processus ne portait le motif à cet instant). `vmmap` aussi à 120 et 590 s, `heap` en
  option (`STRIDES_HEAP=1`) pour attribuer plus tard la croissance lente.
- **Paquets iOS reconstruits** sur le code de ce commit (collision du relief cuite une fois, M3, M4, mer) :
  Development 531 144 Ko, Shipping 383 588 Ko (du -sk), non signés ; Shipping iOS **0 chaîne d'outils sur 33**, témoin
  Development reconstruit **32 sur 33** dont les 7 chaînes M3/M4 (« Démo parcours » absente des deux). `ios.md` mis à
  jour (§ 3 bis, commandes sur `ios-cf2`, passe B : `deferred` est le défaut, l'ancien mode s'appelle `pertile`). La
  décision M2 « paquet prêt » vaut de nouveau, pour `builds/ios-cf2`.
- **Fiabilité de l'arrivée par entrées injectées par l'agent, mesurée** (paquet Development `builds/cf2`,
  CGEventPostToPid au seul pid du jeu, garde avant chaque rafale, aucune console, ni F8, ni autopilote, ni scénario ;
  sauvegarde de l'étape P le temps des parties, celle de Julien remise après chaque série, md5 `8d46a855…` contrôlé).
  Le contrôle avait raison : 1 arrivée sur 7 avant cette correction. Causes mesurées, **toutes dans le pilote** :
  (1) arrêt détecté par la vitesse instantanée, que les impulsions de cadence faisaient osciller contre la barre :
  aucune relance après un refus compté (~100 s immobile) ; remplacé par l'avance (< 0,8 m en 2 s) et une reprise comme
  le demande le jeu (demi-tour, retour par le côté, représentation ; au A d'un double si le refus est au B) ;
  (2) la sauvegarde de départ place le cheval contre la barre avant de l'oxer 6B : le trajet direct vers le poteau y
  restait coincé 120 s et la présentation échouait, la course partait alors **hors épreuve** (cf1 partie 4, contrôle
  partie 1, cf2 partie 1 : 10 sauts sans chrono ni bilan) ; dégagement en trois points et **épreuve lancée exigée au
  journal** avant de courir (`plan-cf2.txt`, `require_log`) ; (3) sous la charge du poste (~25), la garde bloquante
  retardait l'appel : garde dans un fil à part (v3), même règle (aucun événement si la dernière garde a plus de 0,8 s).
  Résultats (`preuves/cf2-20261129/resume-parties.txt`, `serie.log`) : pilote v2 (correctifs 1 et 2) **2 arrivées sur 5**
  (parties 3 à 7) ; pilote v3 (correctifs 1 à 3) **4 arrivées sur 5** (parties 8 à 12), dont **deux arrivées après un refus compté
  et une reprise** (parties 9 et 10 : la relance fonctionne ; vidéo `paquet-dev-partie9-refus-au-3-reprise-36s.mp4`)
  et une 8e place à 4 points en 59,38 s (partie 12). Total avec le pilote v3 : 4 sur 5 ; avec v2 et v3 : 6 sur 10.
  Éliminations restantes : appel trop près juste après une image longue du jeu (0,10 à 0,34 s sous la charge du poste)
  puis 2e refus. Ces images longues pénalisent aussi un joueur humain sur ce poste chargé (non mesuré sur un poste
  libre : **à confirmer**). Échecs du pilote non comptés comme parties : cf2 partie 1 (hors épreuve, avant le
  correctif 2), deux lancements à chemin relatif (aucune entrée envoyée), partie 2 (motif de journal mal écrit, aucun
  saut). Une version v4 (relance franche de la cadence après reprise, appel avancé contre les images longues) est écrite
  mais **non mesurée** : gardée hors dépôt (`cf2/outils/pilote-cf2-v4-non-mesure.py`).
  **Limite qui demeure** : le pilote ne regarde pas l'écran pour décider ; il lit la position dans la télémétrie de
  développement `-StridesAnimLog` (absente du Shipping) et le journal du jeu (départ, refus) ; les captures et vidéos
  de la seule fenêtre du jeu servent de preuve. Jeu à la main par Julien : **à confirmer**.
- **Non tranché ici, décision de Julien** (comportement du web conservé, non compté comme corrigeable) : option n° 46
  (refus non compté : le cheval reste contre l'obstacle, P1 rejoué en cf1) ; voiture en R (frein moteur signé par le
  rapport, même règle au web `truckPhysics.js:386-388`).
- **Restent ouverts (semaine 2, sans correction à l'aveugle)** : chute à ~2 i/s après reconfiguration HDMI (cause exacte
  non confirmée) ; croissance lente ~8 à 12 Mo/min (cause non identifiée, banc prêt : `vmmap` 120/300/590 s, `heap`) ;
  M3 mur 5 et oxer 1 non reproduits ; M4 (a) plantage LLM non reproduit (0 sur 60) ; estran à marée haute.
- Matrice (éditeur et paquets de ce commit) : oracles du web à jour, autotest de l'analyse mémoire, ctest 23/23,
  Automation `Strides` **84/84**, EXIT CODE 0 (`cf2/matrice/journaux/matrice-automation-2.log`), Shipping Mac 0 chaîne
  d'outils sur 33 (`StridesAnimLog=` compris), Shipping iOS 0 sur 33. **Première passe Automation plantée dans le
  moteur** (éditeur `-nullrhi`, après `Strides.Challenge.Pole`, nettoyage du monde : `pthread_rwlock_init failed with
  error: 16` dans `MassEntity` / `TedsCore`, code de l'éditeur, aucun décor ni mer dans ce test) ; repassée telle quelle,
  verte ; non reproduite, à surveiller. Une attente « Waiting for ZenServer » par lancement d'éditeur, franchie
  (0 blocage, aucun processus arrêté pour Zen).

## Semaine 2 (mandat du 29/11/2026, reprise depuis `80ba6365`)

Cadre : pas de blocage sur l'iPhone (tests physiques reportés par Julien), ni sur une partie jouée par Julien. Mesurer
avant de corriger ; ne corriger que les causes prouvées ; matrice complète verte avant tout commit de code.

**Décisions de gameplay reportées (comportement du web conservé, non comptées comme défauts à corriger dans ce lot)** :
- choix n° 46 — refus non compté en épreuve : le cheval garde sa cadence et peut rester contre l'obstacle, comme au web
  (`courses.js:243-245`) ; l'option « tout refus remet la cadence à 0 » reste écrite mais **non appliquée**
  (`bApplyAnyRefusal = false`) ;
- voiture en R — frein moteur signé par le rapport, qui pousse à reculer, comme au web (`truckPhysics.js:386-388`).
Ces deux points attendent la décision de Julien ; ce report n'est pas une autorisation de les corriger.

### Lot S1 — montée mémoire lente (29/11/2026, base `80ba6365`, rapport `memoire-semaine2.md` § S1)

Preuves légères : `preuves/s1-20261129/` ; complètes : `.ue-cache/travail/livraison/s1/` (paquets `builds/s1`).
- **Mesuré [P]** (paquet Development `builds/cf2` puis `builds/s1`, aucune entrée) : écran titre 2 × 50 min, avec sonde
  10,1 Mo/min, **sans sonde 9,6 Mo/min** (la sonde n'y est pour rien) ; en jeu 30 min (scénario rejoué en boucle, 29
  arrivées identiques) 12,6 Mo/min ; **Shipping 2,2 Mo/min** (20 min). Linéaire, aucun plateau, pas d'App Nap.
- **Attribué** : ~78 % = objets Objective-C du **RHI Metal d'Unreal 5.8.4** jamais libérés (un `CAMetalDrawable` par
  image, 14 à 19 `CFData`/`CFString` par image d'étiquettes Metal du Development autolibérées sur `FMetalThread` et les
  fils de traduction RHI, bassins jamais vidés ; piles `MallocStackLogging`) ; ~19 % = allocateur du moteur (LLM :
  `SceneRender` ~0,85 Mo/min, `Audio/AudioMisc` ~0,57 Mo/min, débogueur audio du Development) ; aucune pile ni étiquette
  du jeu. `r.RHICmd.ParallelTranslate.Enable=0` ne l'arrête pas.
- **Décision** : fuite réelle du moteur, pas du jeu, pas un cache, pas un artefact du Mac ni de la sonde : **aucun
  correctif dans le jeu** (consigne). iPhone : à confirmer sur l'appareil.
- **Changé** : sonde derrière le drapeau `-StridesMemProbe` (inerte par défaut, absente du Shipping) ; avertissement
  `CrashReportClient` du banc limité aux processus liés au jeu ; rejeu en boucle des scénarios (`-StridesScenarioLoop`,
  hors Shipping) ; `analyse.py --attribution`.

### Lot S2 — chute à ~2 i/s après reconfiguration HDMI (29-30/11/2026, base `0f3b38f7`, rapport `p1-semaine2.md` § S2)

Preuves légères : `preuves/s2-20261129/` ; complètes : `.ue-cache/travail/livraison/s2/` (paquets `builds/s2`).
- **Reproduit une 2e fois sans action [P]** (22:17:36, événement HDMI à l'heure prévue) : 34-37 → 1,7-2,0 i/s durable.
- **Lieu du blocage prouvé [P]** (piles `sample`) : 96-97 % du temps dans `-[CAMetalLayer nextDrawable]` (attente bornée
  d'un drawable libre), 0 avant l'événement. Pourquoi les drawables ne reviennent plus : **à confirmer**.
- **Simulations [P] sans reproduction** : chemin CoreGraphics du moteur, cadre ramené à la zone utile, sortie du plein
  écran natif : le drawable suit, aucune chute.
- **Changé [C][M]** : diagnostic `-StridesDisplayDiag` (Mac hors Shipping, inerte par défaut, absent du Shipping) avec
  chronométrage de `nextDrawable`, géométrie fenêtre/vue/couche/viewport et simulations `-StridesSimEcran`. Aucun
  correctif du jeu tant que le mécanisme n'est pas prouvé.
- **Suite (nuit du 30/11) [P]** : 3 événements réels instrumentés (01:48, 05:48, 06:18) : la taille redevient cohérente
  en ~4 s, mais `nextDrawable` reste bloqué ~1 s un appel sur deux après le remplacement transitoire de l'écran HDMI
  (nouvel identifiant 162 à 165) ; persiste après le retour de l'écran d'origine. 7 hypothèses réfutées par remèdes
  d'essai (mode et taille de fenêtre, état de reconfiguration du moteur, synchro, drawables, ordre, rattachement de la
  couche). Cause racine sous le jeu (Core Animation / RHI Metal binaire), **non prouvée** : **aucun correctif** ; Mac relié
  à cet écran seulement, non applicable à iOS (à confirmer J6). Recréation du viewport RHI non tentée (risque de
  plantage) : à arbitrer par le directeur technique.

### Lot S3 — mur 5 et obstacle 1, J4 (30/11/2026, base `94be51a0`, rapport `p1-semaine2.md` § S3)

Preuves légères : `preuves/s3-20261130/` ; complètes : `.ue-cache/travail/livraison/s3/` (paquets `builds/s3`).
- **Balayage du cœur** : 39 690 abords (2 obstacles, sens ±1, 15 angles, 9 décalages, 7 vitesses, 7 appels, refus
  compté ou non) + 2 037 abords parallèles du mur 5 : seul le **refus non compté** (cadence gardée, règle du web) garde le
  cheval contre l'obstacle ; un refus compté l'arrête et il ressort toujours ; nez au plus à l'`OVERRUN` du web (0,6 m).
- **Reproduit 3 fois à l'identique [M]** (éditeur `-game`, pas fixe ; nouveaux scénarios `j4-s3-mur5`, `j4-s3-vertical1`) :
  mur 5 abordé à rebours par le sud, refus non compté, 17 cabrés en 23 s sans touche, cheval en (319,38 ; −223,37) comme
  à l'étape P ; obstacle 1 (un **vertical**, pas un oxer) : refus compté, arrêt nez 0,637 m au-delà de la barre, comme la
  capture 06 de l'étape P.
- **[P]** paquet Development `builds/s3` : les deux scénarios rejoués, identiques à l'éditeur image par image (aucune entrée
  injectée).
- **Cause** : mur 5 = choix n° 46 (même mécanisme que l'oxer 6B du lot M3) ; obstacle 1 = conforme au web (`OVERRUN`).
  **Aucune correction** (décision reportée ; aucun écart au web). Aspect « tête au-delà de la barre » : P3 visuel, à
  confirmer par Julien.
- **Changé [C]** : deux scénarios de données (`Content/Data/scenarios/`), ctest `scenario` (`testS3Replays` : rejeu des deux
  scénarios dans le cœur, chiffres du moteur, option n° 46 chiffrée sans être appliquée), Automation
  `Strides.Scenario.RunnerFiles` (les deux fichiers lus par le chargeur du jeu). Aucun code du jeu modifié.

### Lot S4 — plantage rare au lancement (30/11/2026, base `eb2a2c7d`, rapport `p1-semaine2.md` § S4)

Preuves légères : `preuves/s4-20261130/` ; complètes : `.ue-cache/travail/livraison/preuves/s4-20261130/` (paquets
`builds/s3`, `builds/s4`).
- **Mesuré [P]** (paquet Development, `open`, aucune entrée) : 100 lancements avec `-llm` et 100 sans, 0 plantage LLM ;
  fréquence naturelle connue : 1 sur 147 sans `-llm` (~0,7 %), 0 sur 150 avec.
- **Reproduit de façon certaine [P]** avec l'interrupteur hors Shipping `-StridesCourseLLM=2` (portée LLM tenue sur le
  fil principal pendant la désactivation du traceur) : 3 plantages sur 3 sans `-llm`, dont un sur une pile identique à
  celle du 28/11 ; témoin avec `-llm` : 0 sur 13.
- **Cause** : course dans le moteur (UE 5.8.4). Sans `-llm`, le fil de jeu vide le traceur LLM 2 à 11 ms après son
  démarrage, pendant que le fil principal termine `_sendFinishLaunchingNotification`. Aucun code Strides en cause.
- **Décision** : aucune correction du jeu (moteur installé, non modifiable) ; contournement : `-llm` sur les paquets
  Development qui doivent tenir ; **P2** ; Shipping non concerné (0 symbole LLM, interrupteur absent).
- **Changé [C][M]** : `StridesLancementDiag` (Mac hors Shipping, inerte par défaut), Automation
  `Strides.Mesure.LancementDiag`, `check-shipping-tools.py` (2 chaînes de plus), banc `lancements.sh` (attente de « Starting
  Game » : un SIGTERM pendant l'initialisation fait planter l'arrêt dans le moteur, P3 à confirmer en Shipping),
  `ips-lancements.py`.

### Lot S5 — Paris comme pilote de streaming, mesure d'abord (30/11/2026, base `b7da6f28`, rapport `streaming-paris.md`)

- **Inventaire** : Paris ne charge aucune ressource propre (aucun `uasset`, seul `paris_gp.json`) ; l'arène est faite de
  76 blocs du cube du moteur, 76 matériaux dynamiques et 8 lumières, plus 18 obstacles, construits à chaque partie.
- **Mesuré [M]** `Strides.Mesure.ParisInventaire` : 340 objets, 0 vivant après destruction et ramasse-miettes, 3 cycles.
- **Mesuré [P]** (paquet Development, scénario `s5-paris-zone` rejoué 3 fois à l'identique, aucune entrée injectée) :
  construction 7 à 9 ms et ~1,7 Mo ; entrée et sortie de zone sans effet mesurable (retenu après sortie −9,9 / +10,6 /
  −7,2 Mo : bruit ; seuil ≤ 20 Mo tenu) ; GPU 22 ms dedans comme dehors.
- **Décision** : aucun streaming écrit (rien à charger) ; plan chiffré (~3 jours) déclenché par le remplacement de la
  silhouette provisoire de Paris (choix n° 35) ou une zone au-delà de ~50 Mo sur iPhone.
- **Changé [C][M]** : repères de sonde `paris_*` et `scenario` (inertes, absents du Shipping, cherchés par
  `check-shipping-tools.py`), test, scénario, `paris-zone.py`. Décisions de gameplay reportées : inchangées (voir plus haut).


## Semaine 3 (mandat du 29/11/2026, reprise depuis `458b0926`)

### Lot T1 — endurance Mac mesurée (30/11/2026, base `458b0926`, rapport `endurance-semaine3.md`)

Preuves légères : `preuves/t1-20261130/` ; complètes : `.ue-cache/travail/livraison/t1/` (paquets `builds/t1`).
- **Mesuré [P]** : paquets Shipping et Development reconstruits sur `458b0926` (Shipping : 0 chaîne d'outils sur 45) ;
  4 sessions de 30 min, **0 plantage, 0 fermeture**, aucune reconnexion HDMI. Development en jeu (Prix STRIDES en boucle,
  2 × 28 arrivées identiques) : 32,4 et 33,4 i/s, pic 3 537 Mo, **12,1 Mo/min** sans Instruments. Shipping, **écran
  titre seulement** : pic 2 959 Mo, **2,28 Mo/min**. Retenu par boucle du parcours : médiane 13,2 Mo (= pente du moteur).
- **Temps d'image** (Instruments « Metal Application », mesure externe, échantillons) : p95 ≈ 48 ms, p99 85 à 193 ms,
  au-dessus des seuils iPhone, sur un poste chargé par d'autres programmes : **P2, cause non prouvée, aucun correctif**.
  Instruments gonfle la pente mémoire (+7 Mo/min Development, +2,7 Shipping).
- **Non joué** : session Shipping **en jeu** (deux fenêtres `UserNotificationCenter` ouvertes tout le lot ; garde du
  poste : aucune entrée envoyée) : à confirmer. Batterie : sans objet (Mac sur secteur).
- **Changé [C]** : bancs `scripts/unreal/mesure/endurance.sh`, `endurance.py`, `xctrace-images.py` ; `joueur-sur.py`
  (`STRIDES_PID`, `STRIDES_PATIENCE`). Aucun code du jeu modifié.

### Lots T2 et T3 (rappel, rapports à part)

- **T2** — essai text-first des textes de l'écran titre : écrit et cœur testé sur la branche `claude/wip-t2` (`a41fad95`)
  ; DataTable non générée, rien compilé dans Unreal (SSD interne à 5,3 Go). **Terminé et intégré le 30/11 au soir** : voir
  « Lot T2b » ci-dessous et `text-first-essai.md`.
- **T3** — J4 tactile préparée sans appareil (`81305465`, rapport `j4-tactile.md`) : audit et écarts classés, protocole
  de 15 à 20 min pour Julien ; rien lancé dans Unreal (même disque).

### Lot T4 — dettes mineures des semaines 1 et 2 (30/11/2026, base `81305465`, rapport `dettes-semaine3.md`)

Tout le lot : SSD interne à **5,3 Go libres** (seuil 8), swap 8,8 Go, deux fenêtres `UserNotificationCenter` ouvertes
depuis T1 : **aucun paquet, éditeur ni compilation UBT lancé**, aucune entrée injectée. Aucun code du jeu modifié.
- **(a) Pilote d'arrivée [C]** : `cso/pilote-t4.py` (v5 ; le v3 mesuré reste intact) attend une ligne neuve du relevé
  `-StridesAnimLog` au lieu d'agir sur une position figée (seuil max(0,30 s, 3 images)), mesure l'arrêt en temps de jeu,
  lit le refus et la fin d'épreuve au journal du jeu, reprend aussitôt puis relance franchement la cadence (correctif v4).
  Test hors moteur OK. **Taux d'arrivée sur 5 parties : non mesuré** (blocages ci-dessus) ; référence v3 : 4 sur 5.
  Série prête : `serie-t4.sh` (paquet Development `builds/t1`, `-llm`).
- **(b) P3 arrêt pendant l'initialisation** : reproduction S4 relue [P] : 2 plantages sur 3 SIGTERM tombés avant
  « Starting Game » (17 lancements) ; le plantage audio exige un arrêt dans les ~0,3 premières secondes de
  `UEngine::Init` (arrêt à 1,45 s : propre). 0 cadre du jeu dans les piles ; gestionnaire de signal et collection
  audio du moteur ; le jeu n'a aucun sous-système audio. **Cause moteur, aucun correctif, P3.** iOS (SIGKILL) non concerné,
  à confirmer. Nouvelle reproduction ciblée préparée (`STRIDES_ARRET_SUR` dans `lancements.sh`), non lancée (disque, et
  chaque plantage ouvre une boîte système chez Julien).
- Contrôles du lot (pas de code du jeu changé, donc pas de Shipping reconstruit) : oracles du web à jour, autotest de
  l'analyse mémoire OK, ctest **23/23**, Shipping `builds/t1` 0 chaîne d'outils sur 45, jeu web inchangé. Automation non
  relancée (éditeur interdit sous 8 Go ; aucun fichier de `unreal/StridesGrandTour` modifié depuis `458b0926`, dernière
  matrice verte).

### État consolidé P0-P3 en fin de semaine 3 (pour la porte go/no-go de la semaine 4)

> Remplacé par « État consolidé P0-P3 après T4b » en fin de fichier (le tableau ci-dessous est conservé tel quel).

Les deux décisions reportées (choix n° 46, voiture en R) ne sont pas comptées comme défauts : comportement du web conservé.

| Prio | Écart | Plateforme | Preuve | Cause | État |
|---|---|---|---|---|---|
| ~~P0~~ | Aucun BOOST tenu au toucher : Derby perdu (**5e sur 6 confirmé au moteur**, T3b) | iOS | [M] avant / après (T3b) | jeu (parité du web manquante) | **clos (T3b)** : BOOST / COURIR tactile porté ; [P] COURIR 7,2 m/s au toucher simulé ; [H] iPhone à confirmer. Manette : toujours sans BOOST (choix n° 40) |
| P1 | Chute à ~2 i/s après reconfiguration de l'écran HDMI, durable | Mac relié à ce téléviseur | [P] 4 reproductions (S2) | sous le jeu (`CAMetalLayer nextDrawable`), racine non prouvée | ouvert, aucun correctif ; non applicable iOS (à confirmer J6) |
| ~~P1 (conditionnel)~~ | Écran titre sans textes si `claude/wip-t2` était intégrée sans DataTable générée | — | code (T2) | branche WIP | **clos (T2b)** : DataTable générée et versionnée, 0 erreur au journal du paquet |
| P2 | Montée mémoire lente : 2,28 Mo/min Shipping, 12,1 Mo/min Development | Mac | [P] (S1, T1) | RHI Metal du moteur 5.8.4 | aucun correctif |
| P2 | p95 ≈ 48 ms, p99 85 à 193 ms (seuils iPhone 33,3 / 50 ms) ; minutes à 22-27 i/s ; pointes de ±287 Mo d'une boucle à l'autre | Mac chargé | [P] (T1) | non prouvée | à remesurer sur poste au repos ou iPhone |
| P2 | Plantage du traceur LLM au lancement, ~0,7 % des lancements | Mac Development sans `-llm` | [P] (S4) | moteur | contournement `-llm` ; Shipping non concerné |
| P2 | Tactile : ALLURE ± sans effet durable, courir à pied, mini-carte et bandeau non touchables, prénom non saisissable, `action2` absente, carte du téléphone | iOS | code [C] (T3) | jeu | à confirmer [M] |
| P3 | Plantage si SIGTERM dans les ~0,3 premières secondes de `UEngine::Init` | Mac | [P] (S4, relu T4) | moteur | aucun correctif |
| P3 | Tactile : TÉLÉPHONE textuel, espacement SAUT de 3,2 pt, ligne de vie | iOS | code [C] (T3) | jeu | ouvert |
| P3 | Tête du cheval au-delà de la barre d'un vertical après un refus | tous | [M] (S3) | rendu du choix n° 46 | à confirmer |
| outil | Pilote d'arrivée injectée : 4 arrivées sur 5 (v3) ; v5 écrit, non mesuré | Mac | [P] cf2, [C] T4 | pilote | série T4 à jouer |

Aucun P0 ni P1 sur le Shipping Mac joué jusqu'ici ; le seul P0 connu est **iOS tactile**, non vérifié au moteur.

**Ce qui attend Julien (rien de cela n'est une dépense)**
1. **Libérer au moins 8 Go sur le SSD interne** (5,3 Go libres depuis 17:58 le 30/11, hors du périmètre de l'agent) :
   bloque T2 (génération, cuisson), T3 (recette Mac tactile, confirmation du P0), T4 (5 parties) et tout correctif.
2. **Fermer les deux fenêtres « a quitté de manière imprévue »** (`UserNotificationCenter`, ouvertes depuis T1) : la
   garde refuse toute entrée tant qu'elles sont là.
3. **iPhone** : tests physiques reportés ; protocole J4 tactile prêt (`j4-tactile.md` § 6), baseline M2 et J6 en attente.
4. **Partie à la main [H]** : jamais revendiquée par l'agent ; à faire sur le paquet Mac ou l'iPhone.
5. **Choix n° 46** (refus non compté : le cheval reste contre l'obstacle) et **voiture en R** (frein moteur qui pousse à
   reculer) : décisions de gameplay, comportement du web conservé d'ici là.
6. Pour la porte de la semaine 4 (directeur technique) : appliquer ou non le correctif P0 BOOST (parité du web, pas une
   fonction nouvelle) dès que le disque le permet ; text-first : mesuré en T2b (recommandation : ne pas généraliser la
   génération de DataTable, généraliser source JSON + validateur C++ + tests).

### Lot T2b — essai text-first terminé (30/11/2026 au soir, base `claude/wip-t2` + fusion de `1ccd45fe`, rapport `text-first-essai.md`)

SSD interne 42-43 Go libres tout le lot, swap 8,8 à 10,6 Go (un seul processus lourd à la fois). Aucune entrée injectée.
- **Fait [C] [M] [P]** : module Editor compilé, commandlet `StridesTitleData` → `/Game/Generated/DT_TitleScreen` (versionnée) ;
  deux générations = **mêmes octets** ; Automation `Strides.Donnees.TitreEcran.*` verts ; paquet Development : textes lus
  au runtime, **0 erreur**, capture identique au paquet T1 (0 pixel au-delà du bruit dans la colonne des textes) ;
  sous-titre 12 → 24 px dans le JSON visible en paquet sans éditeur à la main (≈ 9 min de bout en bout), puis rétabli.
- **Mesures** : diff JSON 1 ligne contre 21 octets illisibles dans un `.uasset` de 4 687 ; génération 60 à 185 s
  (démarrage de l'éditeur ; travail utile 0,1 à 0,3 s) ; cuisson complète 342 s (1 379 paquets), itérative 151 s
  (1 paquet) ; DataTable cuite 2 155 octets ; RSS non exploitable (bruit 386 à 869 Mo).
- **Défauts trouvés et corrigés (cause prouvée)** : lecture hors tampon de `JParser::str()` sur JSON tronqué (SIGBUS
  intermittent du ctest, reproduit sous ASan) ; casse des FName cuits (6 erreurs au journal du paquet) ; ordre
  `RowStruct`/`EmptyTable` du commandlet ; `Equals(…, 0)` toujours faux dans un test.
- **Contrôle sur l'arbre du commit** : éditeur, Shipping et Development reconstruits ; `matrice.sh` verte : oracles à jour,
  autotest mémoire OK, ctest **24/24**, Automation Strides **90 succès, 0 échec**, Shipping **0 chaîne d'outils sur 45** ;
  commandlet absent des binaires Shipping et Development ; jeu web inchangé.
- **Conclusion** : ne pas généraliser la génération de DataTable pour du contenu lu seulement par le C++ ; généraliser
  source JSON + validateur StridesCore + ctest + test de cohérence ; le JSON lu au runtime est à mesurer en comparaison
  (à confirmer). Preuves : `preuves/t2-20261130/`.

### Lot T3b — toucher simulé et BOOST tactile (30/11/2026 au soir, base `7b7bf961`, rapport `j4-tactile.md` § 8)

SSD interne 43 Go libres, swap 8,8 à 9,0 Go ; fenêtre `UserNotificationCenter` refermée : garde acceptée.
- **Écart prouvé** : web `hud.js:119-121, 268-275, 344-349`, `input.js:134-152`, `styles.css:255-266, 986-989` ; portage
  [M] : `Strides.Events.DerbyTouchBoost` lancé avant correctif = aucun bouton BOOST, échec.
- **Effet confirmé [M]** (`Strides.Events.DerbyNoBoost`, graines fixées) : sans BOOST **5e sur 6** (88,33 s, 9,72 m/s) ;
  avec BOOST, clavier ou toucher, 1er (73,37 s, 14 m/s).
- **Correctif [C] [M] [P]** : BOOST / COURIR tenu à la place de l'« allure + » tactile (choix n° 41 révisé) ; tests
  `Strides.Events.DerbyNoBoost` et `.DerbyTouchBoost` (3 graines, BOOST tactile seul : top 3) ; paquet Development au
  toucher simulé (`-faketouches`, 844 × 390) : COURIR tenu = 7,2 m/s contre 5,2 / 5,4 m/s sans (journal du jeu).
- **Limite** : la souris adressée au pid est reçue mais lue à la position du curseur du système ; un point touchable par
  lancement (fenêtre placée par `-WinX/-WinY`), sans déplacer le curseur partagé. BOOST à cheval vu au moteur seulement.

- **Contrôle sur l'arbre du commit** : éditeur, Development (cuisson itérative, BuildCookRun 1 219 s) et Shipping
  (458 s) reconstruits ; `matrice.sh` verte : oracles à jour, autotest mémoire OK, ctest **24/24**, Automation Strides
  **92 succès, 0 échec** (90 + les deux tests du lot), Shipping **0 chaîne d'outils sur 45** ; jeu web inchangé ;
  sauvegarde de Julien inchangée (md5). Aucun blocage ZenServer. Preuves : `preuves/t3b-20261130/`.

### Lot T4b — taux d'arrivée et Shipping en jeu (30/11 au 01/12/2026, base `07b212af`, rapport `endurance-semaine3.md` § T4b)

Mesure seulement, aucun code du jeu modifié. Paquets `builds/t3b` (arbre de `07b212af`). SSD interne 43 Go libres avant et
après chaque étape, swap 8,6 à 8,8 Go (pas d'Instruments, un seul processus lourd), charge 11 à 16, aucune fenêtre
système (garde : 0 attente), aucun `.ips` nouveau, sauvegarde de Julien inchangée (md5). Entrées injectées par l'agent.
- **(1) Pilote v5 [P]** : **6 arrivées sur 6** au Prix STRIDES (Development), « 15e place », 4 à 6 fautes, chrono 58,2 à
  58,9 s, 0 refus et 0 élimination dans l'épreuve. Les mécanismes propres au v5 (relevé figé, reprise sur refus) n'ont
  pas servi : le gain sur le v3 (4/5) n'est pas attribuable au v5. Temps d'image du jeu pendant la série (`dt`, 50 404
  images) : 37,4 i/s, p95 32,0 ms, p99 55,8 ms. Outil : `relancer-t4.sh` accepte `STRIDES_PAQUET` (défaut inchangé).
- **(2) Shipping 30 min en jeu [P]** (`ship-jeu-r2`) : 0 plantage, 28 cycles de marche joués dans Deauville, footprint
  2 890 → pic 3 288 → 3 243 Mo, **pente 3,21 Mo/min** (≥ 120 s ; 2,88 ≥ 300 s, `MALLOC_SMALL`) : même ordre et même
  signature que S1/T1 (moteur), aucun correctif. **Temps d'image Shipping en jeu : non mesuré** (swap > 8 Go, Instruments
  exclu) : à confirmer. Une 1re session (`ship-jeu-r1`) lancée sans relevé toutes les 60 s par erreur de l'agent : écartée
  de la pente, mais 30 min de plus sans plantage.
- Contrôle sur l'arbre du commit (seul un script du banc et des documents changent ; Shipping `builds/t3b` = même code du
  jeu, reconstruit en T3b sur `07b212af`) : `matrice.sh` **verte** : oracles à jour, autotest mémoire OK, ctest **24/24**,
  Automation Strides **92 succès, 0 échec**, Shipping **0 chaîne d'outils sur 45** ; jeu web inchangé ; 0 blocage ZenServer
  (une attente passagère de 8 s au démarrage de l'éditeur).

### État consolidé P0-P3 après T4b (remplace celui de fin de semaine 3 ; remplacé par celui après U1)

Les deux décisions reportées (choix n° 46, voiture en R) ne sont pas des défauts : comportement du web conservé.

| Prio | Écart | Plateforme | Preuve | Cause | État |
|---|---|---|---|---|---|
| ~~P0~~ | Aucun BOOST tenu au toucher (Derby perdu) | iOS | [M] (T3b), [P] COURIR au toucher simulé | jeu | **clos (T3b)** ; [H] iPhone à confirmer ; manette sans BOOST (choix n° 40, à classer par Tom) |
| P1 | Chute à ~2 i/s après reconfiguration HDMI | Mac relié à ce téléviseur | [P] (S2) | sous le jeu (`CAMetalLayer nextDrawable`) | ouvert, aucun correctif ; non reproduit pendant T1/T4b (aucun événement d'affichage) |
| P2 | Montée mémoire lente : Shipping **en jeu 2,9 à 3,2 Mo/min** (T4b), titre 2,28 ; Development 12,1 | Mac | [P] (S1, T1, T4b) | RHI Metal du moteur 5.8.4 | aucun correctif |
| P2 | Centiles hauts du temps d'image : Development en jeu p95 32,0 / p99 55,8 ms (T4b, `dt`) ; 48,9 / 192,9 ms (T1, Instruments) ; Shipping titre 48,1 / 85,2 ms | Mac chargé (charge 11 à 16) | [P] | non prouvée | à remesurer au repos ou sur iPhone ; **Shipping en jeu non mesuré** (swap) |
| P2 | Plantage du traceur LLM au lancement (~0,7 %) | Mac Development sans `-llm` | [P] (S4) | moteur | contournement `-llm` ; Shipping non concerné |
| P3 | Plantage si SIGTERM dans les ~0,3 premières s de `UEngine::Init` | Mac | [P] (S4) | moteur | aucun correctif |
| P3 | Tactile : TÉLÉPHONE textuel, espacement SAUT, anneau d'endurance BOOST, taille du SAUT hors épreuve | iOS | [C] (T3, T3b) | jeu | ouvert |
| P3 | Tête du cheval au-delà de la barre après un refus | tous | [M] (S3) | rendu du choix n° 46 | à confirmer |
| ~~outil~~ | Pilote d'arrivée injectée | Mac | [P] T4b : 6/6 | pilote | **mesuré** ; v5 non sollicité par un refus |

Aucun P0 ni P1 sur le Shipping Mac joué (60 min en jeu sans plantage en T4b, en plus des 2 × 30 min Shipping à l'écran titre de T1). Ce qui attend
Julien : partie à la main [H] (Mac ou iPhone) ; tests iPhone (protocole `j4-tactile.md` § 6, baseline M2, J6) ; les deux
décisions de gameplay reportées. Le disque interne (43 Go) et les fenêtres système ne bloquent plus au 01/12 à 00:40.

## Semaine 4, préparation autonome (01/12/2026, reprise depuis `814af444`)

### Lot U1 — dettes mineures du contrôle de la semaine 3 (01/12/2026, base `814af444`)

SSD interne 43 Go libres avant et après chaque étape lourde ; disque externe 471 Go ; swap 8,6 à 9,5 Go (un seul
processus lourd à la fois, pas d'Instruments) ; aucune entrée injectée, aucune fenêtre touchée. ZenServer : trois attentes
passagères au démarrage de l'éditeur (86, 58 et 61 s, levées seules), **0 blocage**.

**(a) BOOST tactile à cheval hors de la course de l'hippodrome.**
- **Web (lignes citées)** : `player.js:654` `c.gallop = input.isHeld('gallop')` en monte du monde ouvert ;
  `horse.js:252` `if (c.gallop && !this.exhausted) gi = 4` → `SPEEDS[4]` = 14 m/s (`config.js:54`). L'entrée « gallop »
  est la même au clavier (`input.js:159`, Maj) et au toucher (`hud.js:119`, `input.js:134-152`) : **même règle**. En
  commandes de concours (`courses.js:187, 458`, `activities.js:162` : `controls: 'cso'`), `csoRideStep` passe par
  `turnRate`/`speedOverride` (`horse.js:232-243`) : BOOST sans effet, au web aussi. Le fond doré suit l'allure **réelle**
  du cheval : `hud.js:255` `gi = p.horse.gait`, `hud.js:274` `toggle('boosting', gi === 4)`, `gaitIndex` (`anim.js:42-49`) :
  grand galop à partir de 10,5 m/s.
- **Portage** : `AStridesHorse` monte partout en commandes de concours (`bCsoControls`, cadence plafonnée à 8 m/s,
  `cso_ride.json`) ; `SetBoost` n'est lu que par la course de l'hippodrome (`StridesHorse.cpp:821-828`, choix n° 30) ;
  allures du monde ouvert « à faire » (`MATRICE.md`). Hors course, **Maj au clavier comme BOOST au toucher** restent donc
  sans effet ; le bouton, lui, s'allumait dès l'appui (`bRide && bBoostDown && !bExhausted`).
- **Mesure avant correctif [M]** (`Strides.Events.BoostLit`, journal `.ue-cache/journaux/u1-boostlit-avant.log`) : hors
  course, cadence 8,00 m/s ; BOOST tactile tenu 4 s (« gallop » tenu) : max **8,00 m/s**, fond doré **120 / 120** images ;
  Maj tenue 4 s : max 8,00 m/s. Course (graine 7) : grand galop 1 048 images, fond doré 1 101, **163 images d'écart**
  (doré avant d'atteindre 10,5 m/s). Test en **échec**.
- **Classement** : l'écart du **retour visuel** est un écart au web (règle `hud.js:274`) : corrigé. L'absence de grand
  galop hors course n'est **pas** propre au toucher (le clavier du portage ne le fait pas non plus) : c'est la monte du
  monde ouvert non portée (choix n° 30). La porter changerait la vitesse de tout le monde ouvert (8 → 9,72 m/s au joystick
  à fond, 14 m/s au BOOST) : pas de changement de gameplay pendant le gel, **non corrigé, documenté** (P2 ci-dessous).
- **Correctif [C] [M]** : `strides::horseGaitIndex` (gaitIndex du web) et `strides::boostButtonLit` (StridesCore,
  `Epreuves.h`) ; le bouton BOOST est doré quand le cheval monté est au grand galop réel (≥ 10,5 m/s), comme le web, et
  plus sur le seul appui. ctest `epreuves` : seuils du web (0,3 / 3,2 / 5,6 / 10,5) et fond doré vérifiés. **Après
  correctif** (`u1-boostlit-apres.log`) : hors course doré **0 / 120** (toucher) et 0 / 120 (Maj) ; course : doré 1 048 =
  grand galop 1 048, **0 écart** ; `Derby`, `DerbyNoBoost`, `DerbyTouchBoost` toujours verts. [P] non rejoué : seul le
  fond du bouton change ; [H] à confirmer sur iPhone.
- **Conséquence à confirmer (P1 candidat, non mesuré)** : « Galop sur la plage » donne 95 s pour ~1 060 m (Écurie des
  Dunes → 7 anneaux → retour, `story_missions.json`), soit ~11,1 m/s de moyenne. Au web, le galop au joystick (9,72 m/s)
  n'y suffit pas non plus : le BOOST hors course y sert. Au plafond du portage (8 m/s), ~132 s : la mission serait
  **impossible à réussir** dans le portage. Calcul seulement : à mesurer par un scénario déterministe avant tout correctif.

**(b) Crochets de test de T3b hors du Shipping [C].** `EventSeedForTest` (`StridesCourse.h`, lu dans
`StridesCourseEvents.cpp`), `ButtonText`, `SetControllerForTest`, `PressForTest` et le nouveau `BoostLitForTest`
(`StridesTouchControls.h/.cpp`) sont sous `#if WITH_DEV_AUTOMATION_TESTS` (0 en Shipping). Preuve : le Shipping se
compile sans eux (AutomationTool 11 min 11 s au journal `builds/u1/uat-Shipping.log`, dont « BuildCookRun time » 641,81 s ; code 0 ; durée corrigée par V1), et aucun code hors tests ne les appelle (`rg`). **Chaînes non ajoutées à
`check-shipping-tools.py`** : ce sont des noms de fonctions sans chaîne littérale ; le binaire Shipping n'a pas de table
de symboles lisible (« PressForTest », « EventSeedForTest », « SetControllerForTest » : 0 occurrence déjà dans le Shipping
T3b, alors que le code y était) et « ButtonText » figure dans des styles Slate du moteur : rien de repérable.

**(c) État P0-P3** : ligne « ALLURE ± » retirée de l'état après T4b (ALLURE + n'existe plus depuis T3b) ; ALLURE − reste
sans effet durable et figure dans la ligne tactile ci-dessous.

**Contrôle sur l'arbre du commit** : éditeur (2 × ~500 s) et Shipping (`builds/u1`, `-build -skipcook -stage -pak`, aucun
`.uasset` changé) reconstruits sur cet arbre ; témoin Development : `builds/t3b` (mêmes chaînes d'outils, code des outils
inchangé). `matrice.sh` **verte** : oracles à jour, autotest mémoire OK, ctest **24/24**, Automation Strides **93 succès, 0 échec** (92 + `Strides.Events.BoostLit`), Shipping **0 chaîne d'outils sur 45** ; jeu web inchangé (`git diff --quiet HEAD -- src public tests`).

### État consolidé P0-P3 après U1 (remplace celui après T4b)

Les deux décisions reportées (choix n° 46, voiture en R) ne sont pas des défauts : comportement du web conservé.

| Prio | Écart | Plateforme | Preuve | Cause | État |
|---|---|---|---|---|---|
| ~~P0~~ | Aucun BOOST tenu au toucher (Derby perdu) | iOS | [M] (T3b), [P] COURIR au toucher simulé | jeu | **clos (T3b)** ; [H] iPhone à confirmer ; manette sans BOOST (choix n° 40, à classer par Tom) |
| P1 (candidat) | « Galop sur la plage » : 95 s pour ~1 060 m, plafond du portage 8 m/s hors course (~132 s) | tous | calcul (U1), non mesuré | monte du monde ouvert non portée (choix n° 30) | **à confirmer** par scénario déterministe ; aucun correctif (gel) |
| P1 | Chute à ~2 i/s après reconfiguration HDMI | Mac relié à ce téléviseur | [P] (S2) | sous le jeu (`CAMetalLayer nextDrawable`) | ouvert, aucun correctif ; non reproduit pendant T1/T4b |
| P2 | Hors de la course de l'hippodrome, BOOST (Maj ou toucher) sans grand galop ; galop au joystick plafonné à 8 m/s (web 9,72) | tous | [M] (U1, `Strides.Events.BoostLit`) | monte du monde ouvert non portée (choix n° 30, `MATRICE.md`) | documenté ; retour visuel aligné sur le web (U1) ; portage après le gel, décision de Tom |
| P2 | Montée mémoire lente : Shipping en jeu 2,9 à 3,2 Mo/min (T4b), titre 2,28 ; Development 12,1 | Mac | [P] (S1, T1, T4b) | RHI Metal du moteur 5.8.4 | aucun correctif |
| P2 | Centiles hauts du temps d'image : Development en jeu p95 32,0 / p99 55,8 ms (T4b) ; Shipping titre 48,1 / 85,2 ms | Mac chargé | [P] | non prouvée | à remesurer au repos ou sur iPhone ; Shipping en jeu non mesuré |
| P2 | Plantage du traceur LLM au lancement (~0,7 %) | Mac Development sans `-llm` | [P] (S4) | moteur | contournement `-llm` ; Shipping non concerné |
| P2 | Tactile : ALLURE − sans effet durable, mini-carte et bandeau non touchables, prénom non saisissable, `action2` absente, carte du téléphone | iOS | [C] (T3) | jeu | à confirmer [M] |
| P3 | Plantage si SIGTERM dans les ~0,3 premières s de `UEngine::Init` | Mac | [P] (S4) | moteur | aucun correctif |
| P3 | Tactile : TÉLÉPHONE textuel, espacement SAUT, anneau d'endurance BOOST, taille du SAUT hors épreuve | iOS | [C] (T3, T3b) | jeu | ouvert |
| P3 | Tête du cheval au-delà de la barre après un refus | tous | [M] (S3) | rendu du choix n° 46 | à confirmer |
| ~~P3~~ | Fond doré du BOOST allumé sans effet hors course | iOS | [M] avant / après (U1) | jeu | **clos (U1)** ; [H] iPhone à confirmer |
| ~~dette~~ | Crochets de test de T3b compilés en Shipping | tous | [C] Shipping compilé sans eux (U1) | jeu | **clos (U1)** |

### Lot U2 — dossier go/no-go pour Julien (01/12/2026, base `1173b201`, dossier `porte-semaine4.md`)

Documents seulement, aucun code du jeu modifié, aucune entrée injectée. La porte est une décision de Julien : le dossier
la prépare (seuils et objectifs avec niveau de preuve, valeur, source et reste « à confirmer sur iPhone » ; actions de
Julien avec durée estimée ; risques ; options A, B, C chiffrées en jours, sans trancher).
- **Paquet iOS non signé reconstruit sur `1173b201` [C]** (`builds/ios-u2`, `ios.md` § 3 ter) : `builds/ios-cf2` était
  périmé (S1 à U1). Cuisson iOS complète 1 386 paquets, 0 erreur ; Shipping **0 chaîne d'outils sur 45** (témoin
  Development : 36) ; 45 JSON du pak identiques au dépôt ; collision du relief cuite une fois (seul chemin en Shipping) ;
  Pixel Streaming 0. Aucun [P] ni [H] iOS. SSD interne 43 Gio avant et après, swap 9,2 à 9,3 Go, 0 blocage ZenServer.

## Semaine 4, suite autonome (01/12/2026, reprise depuis `f060346c`)

Signature, installation sur iPhone et envoi TestFlight **en pause** (Julien sans accès au Mac mini ni à TestFlight) ;
porte go/no-go (options A/B/C de `porte-semaine4.md`) à Julien.

### Lot V1 — remarques mineures du contrôle de la préparation (base `f060346c`)

Aucune entrée injectée, aucune fenêtre touchée ; un seul processus lourd à la fois (swap 10,9 à 12 Go). SSD interne
41-42 Gio, disque externe ~460 Gio.

**(a) Fond doré du BOOST et speedMul du cheval.**
- **Web** : `horse.js:71` `get gait() { return gaitIndex(this.speed / Math.max(0.5, this.speedMul)); }` ;
  `horse.js:65` speedMul = speed du profil × équipement × boiterie (0,45) × état × fatigue du cavalier ; `horse.js:253`
  vitesse visée = `SPEEDS[gi] * speedMul` ; `hud.js:274` doré si `gi === 4`. Vitesse et seuil sont donc mis à la même
  échelle.
- **Audit du portage [C]** : `FStridesHorseProfile::SpeedMul` est lu au chargement (`StridesDataSubsystem.cpp:61`) et
  par **aucun pas du cheval** (`rg SpeedMul` : seule la vue du web, `StridesHorseView.cpp:156`, dont l'entrée reste à 1) ;
  ni équipement, ni état, ni boiterie, ni fatigue portés. Un cheval de speed ≠ 1 ne peut être engagé que par une
  sauvegarde qui le contient (`activeHorseId`, `StridesHorse.cpp:387`) : le portage n'a ni location ni achat de cheval,
  `ImportWebExport` n'a **aucun appelant**, et « Galop sur la plage » se fait sur le cheval engagé (Tornade non portée,
  `story_missions.json` « skipped »). **Mesure [M]** (`Strides.Events.BoostLit`, 3e bloc, journal
  `.ue-cache/journaux/v1-boostlit.log`) : Comète, Onyx (1,13) et Ulysse (0,98) engagés vont **tous à 8,0000 m/s** au
  joystick à fond (cadence de concours plafonnée, choix n° 30) : la vitesse du portage est déjà celle d'un cheval de
  speedMul 1. La course de l'hippodrome n'a pas été mesurée avec Onyx (audit statique seulement : aucun pas ne lit
  SpeedMul).
- **Classement** : écart **inatteignable** dans le portage actuel ; diviser par le speed du profil sans multiplier la
  vitesse fausserait au contraire le seuil. **Règle du web portée dans le cœur** : `strides::horseGait(speed, speedMul)`
  et `boostButtonLit(riding, speed, speedMul = 1)` (`Epreuves.h`) ; `StridesTouchControls.cpp` passe un speedMul effectif
  de 1, déclaré. **ctest** (`epreuves`, cas 5) : 17 cas dont l'oracle est rendu par le jeu web (node : `gaitIndex` de
  `anim.js` et la formule de `horse.js:71`) — Tornade 1,05, Ulysse 0,98, Onyx 1,13, boiteux 0,45 (borné à 0,5), 0,6 ;
  la règle de U1 (vitesse brute) en donnait **7 sur 17** faux, la nouvelle **0**. Le jour où le speed du profil sera porté
  dans la locomotion (après le gel), il suffira de passer le speedMul du cheval au lieu de 1.

**(b) Crochets *ForTest hors Shipping [C].** Inventaire par `rg ForTest Source/` (hors `Tests/`) : étaient compilés en
Shipping `SetCommandsForTest`, `SetViewCssForTest`, `SetSafeInsetsForTest`, `SetLangForTest` (`StridesTouchControls.h`),
`SetViewCssForTest` (`StridesPlayerController.h`, `StridesCsoScreens.h`, `StridesPauseMenu.h`), `ClickForTest`,
`ScrollCardForTest`, `SetResultForTest`, `ClearResultForTest` (`StridesCsoScreens`), `ClickForTest` (`StridesPauseMenu`),
`SetPixelRatioForTest` (`StridesCsoHud`), `SetCanvasForTest` (`StridesHUD.h`), `AdvanceClockForTest`
(`StridesCsoAudio.h`, sans appelant), `SetJumpingForTests`, `SetTurnForTests`, `SetLeadForTests`,
`ResetWebLeadForTests`, `SetWebViewActiveForTests` (`StridesHorse`). Tous sont désormais sous
`#if WITH_DEV_AUTOMATION_TESTS` (0 en Shipping, 1 en Development et dans l'éditeur). Cas particuliers :
- `UStridesPauseMenu::ClickForTest` était aussi le chemin du **joueur** (clavier / manette, `PressSelected`) :
  l'implémentation s'appelle maintenant `ClickButton` (toujours compilée), `ClickForTest` n'en est qu'un relais de test.
- Les rejeux d'outils qui appelaient ces crochets (`StridesCsoRunReplay.h`, `StridesRiderReplay.h/.cpp`, utilisés par
  les tests et par `-StridesShots`, lui-même hors Shipping) et les 9 fichiers de tests qui n'avaient pas de garde
  (`IMPLEMENT_SIMPLE_AUTOMATION_TEST` compile le corps des tests même en Shipping) sont entourés de la même garde.
- Restent compilés, inertes : les **membres** `bTurnForTests` / `TurnForTests` (lus par l'animation, toujours faux en
  Shipping faute de setter) ; aucun accesseur *ForTest hors garde (`rg`). Configuration « Test » d'Unreal non utilisée
  par le projet (elle aurait `!UE_BUILD_SHIPPING` vrai et `WITH_DEV_AUTOMATION_TESTS` faux).

**(c)** Durée du Shipping de U1 corrigée ci-dessus : AutomationTool **11 min 11 s** (`builds/u1/uat-Shipping.log`),
dont « BuildCookRun time » 641,81 s.

**Preuve dans le binaire [C].** La table de symboles du Shipping Mac (`nm`) listait en U1 deux crochets du jeu :
`GPixelRatioForTest` et `UStridesPauseMenu::ClickForTest` (les autres setters, en ligne, n'y laissaient pas de nom) ;
le Shipping de V1 (`builds/v1`) n'en a **plus aucun** (seuls restent 3 symboles « ForTest/ForTesting » du ControlRig
du moteur). Development témoin (`builds/t3b`) : 12 946 symboles « ForTest ».

**Contrôle sur l'arbre du commit** : éditeur reconstruit (847 s puis 59 s), Shipping Mac reconstruit sur ce même code
(`builds/v1`, `-build -skipcook -stage -pak`, AutomationTool 11 min 59 s, code 0 ; empreinte du diff du code
`01ab18e0…` identique avant le paquet et au commit) ; témoin Development `builds/t3b`. `matrice.sh` **verte** : oracles
à jour, autotest mémoire OK, ctest **24/24**, Automation Strides **93 succès, 0 échec** (`Strides.Events.BoostLit`
étendu), Shipping **0 chaîne d'outils sur 45** ; jeu web inchangé (`git diff --quiet HEAD -- src public tests`).
ZenServer : 2 attentes passagères au démarrage de l'éditeur, levées seules, **0 blocage**. [P] non rejoué (aucun
comportement du joueur changé, hors renommage interne en `ClickButton`, chemin clavier / manette couvert par `Strides.Cso.PauseKeys`, vert) ;
[H] à confirmer.

État P0-P3 : inchangé par rapport à celui après U1, plus deux dettes closes — « fond doré du BOOST et speedMul » (écart
inatteignable dans le portage, règle du web portée dans le cœur, [C] [M]) et « crochets *ForTest compilés en Shipping »
(clos, [C] symboles).

### Lot V2 — mesure déterministe de « Galop sur la plage » (base `5e2dd8d8`)

**Mesure seulement, aucun correctif** (gel jusqu'au 26/12 ; monte du monde ouvert non portée, choix n° 30). Aucune
entrée injectée, aucune fenêtre touchée ; un seul processus lourd à la fois (swap 9,0 à 9,7 Go) ; SSD interne 42-43 Gio
libres avant et après, disque externe ~462 Gio. Preuves légères : `unreal/docs/livraison/preuves/v2-20261201/` ; brutes :
`.ue-cache/travail/livraison/v2/`.

**(1) Jeu web (lecture seule) [mesure web].** Script `scripts/unreal/mesure/plage-web.mjs` (Vite sur un port libre,
Playwright avec le Chrome du poste, sans fenêtre) : mise en place comme `runStory` jusqu'au départ du compte à rebours
(`story.js:358-361`), puis galop **monté aux commandes** (joystick virtuel, entrée « gallop » du BOOST), image par image à
1/30 s, sans téléportation ; points de passage pour contourner l'Écurie des Dunes (un joueur ne la traverse pas) et
évitement local des obstacles du web sur le trajet (poste de secours en (200, -381), mâts de parasols, cabines :
`colliders-plage.json`). Tornade : speedMul **1,05**, endurance max **110** ; vitesses mesurées : joystick à fond
**10,206 m/s** (9,72 × 1,05), BOOST **14,70 m/s** (14 × 1,05).

| Marée (même jour, heure fixe) | Limite | Tracé à vol d'oiseau | Joystick seul | BOOST tant que endurance > 30 % | BOOST tenu |
|---|---|---|---|---|---|
| −1,33 m (9 h) | 99 s | 1 093,4 m | échec × 2 (à ~100 m de l'écurie) | échec × 2 | **réussi × 2** : 95,93 s, **3,07 s** de marge, 2★ |
| +2,09 m (15 h, anneaux à ~-384 comme le portage) | 95 s | 1 054,9 m | échec × 2 | échec × 2 | **1 réussite** (94,57 s, **0,43 s** de marge), **1 échec** (à ~20 m de l'écurie) |

Essais exploratoires (jour non fixé, marées de −2,6 à +1,8 m) : BOOST tenu réussi 4 fois sur 4, marge 0,6 à 3,1 s ;
joystick seul jamais. Le web n'est **pas strictement reproductible** à marée haute (aléa du jeu web : deux exécutions
identiques en entrée ont donné 0,43 s de marge puis un échec). **Temps de référence d'un parcours idéal du web :
94,3 à 96,5 s au BOOST tenu**, pour une limite de 95 à 100 s : la mission du web est faisable, **de justesse**, et
seulement au grand galop (BOOST) sur Tornade.

**(2) Portage [M].** Test `Strides.Mesure.PlageGalop` (`StridesEventsTests.cpp`, sous `WITH_DEV_AUTOMATION_TESTS` :
absent du Shipping) : mission « plage » acceptée par la progression, menée par les touches du joueur (Z tenue, Q / D
pour le cap, Maj selon le cas) jusqu'au centre de chaque anneau puis à l'écurie ; compte à rebours de la mission avancé
exactement du temps simulé (directeur du monde appelé avec le temps écoulé) ; itinéraire suivi jusqu'au bout même après
l'échec pour connaître l'arrivée. Le monde du portage n'a **aucun obstacle** sur ce trajet (collisions du Pôle
seulement) : cas le plus favorable au joueur. Chaque cas joué deux fois dans le test, et le test lancé deux fois
(`.ue-cache/journaux/v2-plage-2.log` et `-3.log`) : **résultats identiques au bit près**.

| Cas | Itinéraire entier | Distance | Vitesse max | Écart à la limite (95 s) | Mission |
|---|---|---|---|---|---|
| départ lancé (8 m/s, 25 m avant l'écurie), Z | **136,50 s** | 1 092,0 m | 8,000 m/s | **+41,50 s** | échouée à 95,20 s, sur le retour (étape 9/9), « Trop lent : Tornade n’a pas eu le travail prévu. » |
| départ lancé, Z + Maj | 136,50 s | 1 092,0 m | 8,000 m/s | +41,50 s | idem (Maj sans effet hors course) |
| départ arrêté, Z | 137,23 s | 1 083,3 m | 8,000 m/s | +42,23 s | idem |
| départ arrêté, Z + Maj | 137,23 s | 1 083,3 m | 8,000 m/s | +42,23 s | idem |

(95,20 s : le directeur vérifie la mission toutes les ~0,27 s.) Il faudrait **11,4 m/s de moyenne** ; le plafond du
portage hors course est 8 m/s.

**Conclusion : P1 CONFIRMÉ [M]**, et plus grave que prévu : `fer` exige `plage` (`story_missions.json`, comme le web),
donc **toute la suite de l'histoire (fer, cross, pension, derby, csi3, Grand Prix…) est inaccessible dans le portage**
sans sauvegarde qui l'aurait déjà (les tests de ces missions posent `plage` comme faite). Selon la définition des
priorités (P0 = bloque la partie), c'est un **P0 candidat** ; le reclassement est laissé à Tom / Julien. Causes :
monte du monde ouvert non portée (choix n° 30 : 8 m/s au lieu de 9,72 / 14 m/s) **et** Tornade non portée (galop fait sur
le cheval engagé, speedMul effectif 1 au lieu de 1,05, endurance 100 au lieu de 110). **Calcul, à confirmer** : même la
monte du web portée, sur un cheval de speedMul 1 le parcours idéal du web (94,3 à 96,5 s à 1,05) passerait à ~99-101 s,
au-dessus de 95 s : porter Tornade serait aussi nécessaire. **Aucun correctif** (gel) ; décision demandée (rapport du
lot). Jeu web inchangé (`git diff --quiet HEAD -- src public tests`).

**Contrôle sur l'arbre du commit** : éditeur reconstruit (118 s puis 68 s) ; Shipping Mac reconstruit sur ce même code
(`builds/v2`, `-build -skipcook -stage -pak`, « BuildCookRun time » 222,19 s, code 0 ; empreinte du diff du code
`9df9ba08…` identique avant le paquet et au commit) ; témoin Development `builds/t3b`. `matrice.sh` **verte** : oracles à
jour, autotest mémoire OK, ctest **24/24**, Automation Strides **94 succès, 0 échec** (93 + `Strides.Mesure.PlageGalop`),
Shipping **0 chaîne d'outils sur 45**. ZenServer : 1 attente passagère par lancement de l'éditeur, levée seule,
**0 blocage**. [P] non joué (mesure seulement) ; [H] à confirmer.

### État consolidé P0-P3 après V2 (remplace celui après U1 ; seule la ligne « plage » change)

| Prio | Écart | Plateforme | Preuve | Cause | État |
|---|---|---|---|---|---|
| **P1 confirmé (P0 candidat)** | « Galop sur la plage » impossible : itinéraire en 136,5 s au mieux pour 95 s ; `fer` et toute la suite de l'histoire bloqués derrière | tous | [M] `Strides.Mesure.PlageGalop` (déterministe) ; web mesuré : 94,3-96,5 s au BOOST tenu, joystick seul jamais | monte du monde ouvert non portée (choix n° 30) et Tornade non portée | ouvert, **aucun correctif (gel)** ; décision de Julien / Tom demandée |

Les autres lignes de l'état après U1 (P1 HDMI, P2 et P3, dettes closes en V1) sont inchangées.
