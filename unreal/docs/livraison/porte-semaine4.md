# Porte go/no-go de la phase 0 — dossier de décision pour Julien (semaine 4, lot U2, 01/12/2026)

Base : `1173b201` (lot U1). Ce dossier **prépare** la décision ; il ne la prend pas. La porte est une décision de Julien.
Référence : stratégie commune validée par Julien le 28/11/2026 (`plan.md`, section « Phase 0 ») et seuils iPhone 13 du
plan, aussi dans `Content/Data/mesure/memoire.json`.

Niveaux de preuve, jamais confondus : **[C]** code écrit et compilé ; **[M]** tests moteur ; **[P]** paquet lancé et
mesuré par l'agent (entrées injectées par l'agent, ou rejeu de scénario, ou sans entrée) ; **[H]** validé par un humain.
**Aucun [H] n'existe à ce jour** et l'agent n'en revendique aucun. **Aucune mesure n'a été faite sur un iPhone** : tous
les chiffres [P] ci-dessous viennent du Mac mini (paquets Mac, rendu de bureau SM6), sauf mention contraire.

## 1. En une phrase

Sur Mac, la boucle de jeu tient (0 plantage sur 6 sessions de 30 min, soit 3 h, scénario J4 vert, arrivée injectée 6 sur 6,
zone libérée sous 20 Mo) ; **aucun des seuils iPhone 13 n'est encore mesuré sur iPhone**, et deux d'entre eux sont à
risque d'après le Mac : la mémoire (empreinte Mac ~3,0 Go contre un seuil de 1,5 Gio) et les centiles hauts du temps
d'image (p95 et p99 au-dessus des seuils sur un Mac chargé). Le paquet iOS non signé est prêt (§ 4) ; il attend
l'iPhone et l'identifiant Apple de Julien (§ 5).

## 2. Seuils et objectifs de la phase 0 : état mesuré

Source de chaque ligne : fichier sous `unreal/docs/livraison/` et commit qui l'a versionné.

| Critère (plan, iPhone 13) | Valeur mesurée | Niveau | Source (fichier, commit) | Reste à confirmer sur iPhone |
|---|---|---|---|---|
| **0 plantage ou fermeture mémoire sur 30 min (sur batterie)** | Mac : 0 plantage sur 4 sessions de 30 min (2 Development en jeu, 2 Shipping à l'écran titre) + 2 sessions Shipping de 30 min **en jeu** (`ship-jeu-r1`, `ship-jeu-r2`) ; aucun `.ips` nouveau | [P] Mac | `endurance-semaine3.md` § Résumé (`b7b901f3`) et § T4b (`814af444`) | tout : 30 min sur batterie, fermeture mémoire (jetsam) possible vu l'empreinte |
| **30 i/s moyen** | Development en jeu 32,4 et 33,4 i/s (T1) ; 37,4 i/s pendant la série du pilote (T4b, 50 404 images) ; Shipping titre 36,7 i/s (Instruments) | [P] Mac | `endurance-semaine3.md` (`b7b901f3`, `814af444`) | tout : GPU mobile, résolution de l'iPhone, chaleur |
| **p95 ≤ 33,3 ms** | Development en jeu : 32,0 ms (T4b, temps d'image du jeu `dt`) mais 48,9 ms (T1, Instruments) ; Shipping titre 48,1 ms ; **Shipping en jeu non mesuré** (swap > 8 Go, Instruments exclu) | [P] Mac | `endurance-semaine3.md` ; `plan.md` état P0-P3 après U1 (`1173b201`) | tout ; sur Mac : **non atteint** selon Instruments, cause non prouvée (poste chargé, charge 11 à 16) |
| **Objectif p99 ≤ 50 ms** | Development en jeu 55,8 ms (T4b, `dt`) ; 192,9 ms (T1, Instruments) ; Shipping titre 85,2 ms | [P] Mac | idem | tout ; sur Mac : **non atteint** (P2, cause non prouvée) |
| **Pic `phys_footprint` ≤ 1,5 Gio** | Mac Shipping : 2 959 Mo (titre, T1), 3 288 Mo (en jeu, T4b) ; Development en jeu 3 537 Mo. P0 de la collision du relief corrigé (pic 6 381 → ~3 040 Mo, correction finale 1) | [P] Mac | `memoire-semaine1.md` § 3 et § 6 (`6776770f`, `398509da`) ; `endurance-semaine3.md` (`814af444`) | **tout, et c'est le premier risque** : non comparable (le Mac compte ~1 Go de tas graphiques propres au Mac) ; seuil non démontré atteignable |
| **Marge ≥ 400 Mo** (`os_proc_available_memory`) | non mesurable sur Mac (fonction iOS) | — | sonde M1, `memoire-semaine1.md` | tout |
| **Objectif mémoire stable ≤ 1,3 Gio** | Mac : pas stable au sens strict, pente 2,2 à 3,2 Mo/min en Shipping (titre 2,28 ; en jeu 3,21 ≥ 120 s, 2,88 ≥ 300 s), 12,1 Mo/min en Development ; cause : RHI Metal du moteur 5.8.4, pas le jeu | [P] Mac | `memoire-semaine2.md` § S1 (`0f3b38f7`) ; `endurance-semaine3.md` § T4b (`814af444`) | niveau et pente sur iPhone (le RHI Metal iOS n'est pas le même chemin que le Mac : à confirmer) |
| **Zone libérée ≤ 20 Mo retenus** | Paris : retenu après sortie −9,9 / +10,6 / −7,2 Mo (bruit ; Paris entier ~1,7 Mo) ; boucle du Prix STRIDES : médiane 13,2 Mo (= pente du moteur × 1 min) | [P] Mac | `streaming-paris.md` (`458b0926`) ; `endurance-semaine3.md` (`b7b901f3`) | une passe sur iPhone ; aucun streaming n'est écrit (rien à charger : décision S5) |
| **Scénario J4 vert** | `j4-prix-strides` : arrivée, 10 exécutions identiques image par image [M] ; rejoué en paquet Development [P] ; matrice : `Strides.Scenario.*` verts (Automation 93/93 en U1) ; arrivée par entrées injectées : 6/6 (T4b) | [M] [P] Mac | `scenarios.md`, `plan.md` § M3 (`e92a1a5b`) ; § T4b (`814af444`) ; § U1 (`1173b201`) | partie J4 **tactile** jouée sur iPhone (protocole `j4-tactile.md` § 6) : [H] |
| **Outils absents du Shipping** (règle du mandat) | Mac : 0 chaîne d'outils sur 45 (U1) ; iOS : voir § 4 | [C] | `plan.md` § U1 (`1173b201`) ; `ios.md` § 3 ter (ce lot) | — |

Lecture honnête : au sens strict de la stratégie du 28/11, **aucun seuil iPhone n'est « atteint »**, faute de mesure sur
l'appareil. Sur Mac, sont tenus : l'absence de plantage sur 30 min, 30 i/s de moyenne, la zone libérée et le scénario J4 ;
ne sont pas tenus : p95 et p99 (Instruments, poste chargé) ; non comparables : pic mémoire et marge.

## 3. État P0-P3 au moment de la porte

Repris de `plan.md`, « État consolidé P0-P3 après U1 » (`1173b201`), sans changement dans ce lot :

- **P0** : aucun ouvert (le BOOST tactile manquant, seul P0 de la semaine 3, est clos en T3b ; [H] iPhone à confirmer).
- **P1** : chute à ~2 i/s après reconfiguration HDMI (Mac relié à ce téléviseur seulement, sous le jeu) ;
  **P1 confirmé par V2 (P0 candidat)** « Galop sur la plage » : itinéraire en 136,5 s au mieux pour 95 s
  (`Strides.Mesure.PlageGalop`, déterministe, [M]) ; `fer` l'exige, donc la suite de l'histoire est bloquée ; web :
  94,3 à 96,5 s au BOOST tenu sur Tornade, joystick seul jamais ; causes : monte du monde ouvert non portée (choix n° 30)
  et Tornade non portée.
- **P2** : montée mémoire lente (moteur) ; centiles hauts du temps d'image (cause non prouvée) ; plantage du traceur LLM
  au lancement (Development seulement) ; grand galop hors course absent ; écarts tactiles (ALLURE −, mini-carte, bandeau,
  prénom, `action2`, carte du téléphone).
- **P3** : plantage si SIGTERM très tôt (moteur) ; écarts tactiles mineurs ; tête du cheval au-delà de la barre après un
  refus (rendu du choix n° 46).
- Décisions reportées, **non comptées comme défauts** (comportement du web conservé) : choix n° 46, voiture en R.

## 4. Paquet iOS non signé sur HEAD

Le paquet à installer jusqu'ici (`builds/ios-cf2`, code de `80ba6365`) était **périmé** : le code du jeu a changé depuis
(sonde mémoire derrière un drapeau S1, diagnostic d'affichage Mac S2, DataTable de l'écran titre T2b, BOOST tactile T3b,
fond doré du BOOST et crochets de test hors Shipping U1). Il est reconstruit dans ce lot ; détail dans `ios.md` § 3 ter.

| | Development (sonde incluse, inerte sans drapeau) | Shipping |
|---|---|---|
| `.app` non signé, arm64, iOS 16.0 minimum | `builds/ios-u2/Development/…/StridesGrandTour.app`, 531 120 Ko | `builds/ios-u2/Shipping/…/StridesGrandTour-IOS-Shipping.app`, 382 248 Ko |
| chaînes d'outils de développement | 36 présentes (témoin) | **0 sur 45** |
| Pixel Streaming | 0 | 0 |

Vérifié dans le paquet [C] : les 45 JSON de `Content/Data` sont dans le pak, identiques octet par octet au dépôt (dont
`title_screen.json`) ; la DataTable `DT_TitleScreen` est cuite ; la collision du relief n'a plus qu'un chemin en
Shipping, la cuisson unique ; BOOST tactile et fond doré compilés (code de `1173b201`). Cuisson 1 386 paquets, 0 erreur,
0 avertissement. Rien n'a tourné sur iOS : **aucun [P] iOS**. Relevé : `preuves/u2-20261201/releve-ios.txt`,
`check-shipping-ios.txt`.

## 5. Ce qui attend Julien (durées estimées, non mesurées)

| # | Action de Julien | Durée estimée | Débloque | Gratuit |
|---|---|---|---|---|
| 1 | Brancher l'iPhone 13 au Mac mini en USB, le déverrouiller, répondre « Faire confiance » | 2 min | tout le reste iOS | oui |
| 2 | Xcode > Réglages > Comptes > « + » > identifiant Apple (équipe personnelle gratuite, certificat créé par Xcode) ; seule étape avec identifiant, l'agent ne la fait pas | 5 min | signature | oui |
| 3 | iPhone : Réglages > Confidentialité et sécurité > Mode développeur > activer, redémarrer, confirmer | 5 min (redémarrage compris) | installation | oui |
| 4 | Après la 1re installation par l'agent : Réglages > Général > VPN et gestion de l'appareil > faire confiance au développeur | 2 min | lancement | oui |
| 5 | Laisser l'iPhone branché, déverrouillé, chargé ≥ 80 %, pendant les mesures de l'agent (baseline 2 × 10 min par passe, puis 30 min sur batterie) | environ 1 h 30 de présence de l'appareil, quelques minutes de Julien | seuils mémoire, i/s, p95, p99, marge, crash 30 min | oui |
| 6 | Partie J4 tactile selon `j4-tactile.md` § 6 (11 étapes) | 15 à 20 min | scénario J4 [H], écarts tactiles | oui |
| 7 | **Choix n° 46** : un refus non compté (obstacle à rebours ou autre que l'attendu) garde-t-il la cadence comme au web (le cheval peut rester contre l'obstacle) ou la remet-il à 0 (option écrite, chiffrée, non appliquée : 1 cabré au lieu de 23) ? | 5 min | P1 « cheval dans l'obstacle » | — |
| 8 | **Voiture en R** : garder la règle du web (frein moteur signé par le rapport : une voiture qui roule à contresens du rapport est accélérée sans touche, jusqu'à 70 à 121 km/h en R) ou appliquer la correction proposée (frein moteur opposé au sens de la vitesse) ? | 5 min | incident du 28/11 | — |
| 9 | **Text-first** : confirmer l'option « ne pas généraliser la génération de DataTable ; généraliser source JSON + validateur C++ + tests » (`text-first-essai.md`, recommandation de l'agent ; le rapport la jugeait du ressort du directeur technique, elle est listée ici parce que le mandat la range parmi ce qui attend Julien) | 2 min | méthode du contenu après le gel | — |

Total de Julien, hors présence de l'appareil : environ 40 à 45 min (estimation). Limites de l'équipe gratuite : profil
valable 7 jours, 3 apps au plus, pas de TestFlight ni d'App Store (`ios.md` § 5). Aucune dépense n'est nécessaire.

## 6. Risques principaux

1. **Mémoire sur iPhone 13 (4 Go de mémoire vive)** : l'empreinte Mac est ~3,0 Go en Shipping (2 959 Mo titre, 3 288 Mo
   en jeu), dont ~1 Go de tas graphiques propres au Mac (`memoire-semaine1.md`) ; le seuil est 1,5 Gio. Même en retirant
   ce gigaoctet, on reste autour de 2 Go : **dépassement probable, non mesuré**. La limite réelle de fermeture mémoire
   d'iOS sur cet appareil n'est pas publiée par Apple : à confirmer. Conséquence possible : fermeture au chargement ou
   en cours de partie. Ce serait une mesure utile en soi (heure, empreinte au moment de la fermeture).
2. **Fuite du RHI Metal du moteur (2,2 à 3,2 Mo/min en Shipping Mac, 12,1 Mo/min en Development)** : sur une session
   de 30 min, +66 à +96 Mo en Shipping (calcul), soit 16 à 24 % de la marge de 400 Mo exigée ; +363 Mo en Development
   (le paquet de mesure contient la sonde : la passe de 30 min sur batterie doit se faire aussi en Shipping). Le chemin
   iOS du RHI Metal diffère de celui du Mac : présence et pente sur iPhone **à confirmer**. Aucun correctif possible dans
   le jeu (moteur binaire 5.8.4, pas de migration de moteur).
3. **Temps d'image** : p95 et p99 au-dessus des seuils sur Mac selon Instruments (48,9 / 192,9 ms en Development),
   cause non prouvée (poste partagé et chargé) ; le GPU de l'iPhone et l'échauffement sur 30 min peuvent aggraver ou non :
   à confirmer.
4. **Chute HDMI propre au Mac** (P1, ~2 i/s après reconfiguration de l'écran HDMI, `CAMetalLayer nextDrawable`) : ne
   concerne pas l'iPhone (pas d'écran externe dans le protocole) ; à confirmer en J6 seulement si un écran externe est un
   jour utilisé. Elle compte pour une démonstration sur Mac relié à ce téléviseur.
5. **P1 confirmé « Galop sur la plage » (V2, P0 candidat)** : mission impossible dans le portage, mesurée [M] :
   136,5 s au mieux pour 95 s (+41,5 s), deux exécutions identiques ; `fer` exige `plage`, donc fer, cross, derby,
   csi3 et Grand Prix sont inaccessibles dans une partie neuve. Au web, faisable de justesse (marge 0,4 à 3,1 s,
   BOOST tenu sur Tornade). La correction fidèle (monte du monde ouvert et Tornade) change la vitesse de tout le monde
   ouvert : décision de Julien / Tom (exception au gel, écart temporaire déclaré, ou report).
6. **Signature avec l'équipe gratuite** : jamais essayée pour ce projet ; profil de 7 jours ; capacité « Increased
   Memory Limit » probablement indisponible (à confirmer) : elle aurait pu relever la limite mémoire.

## 7. Options pour la suite (sans trancher)

Coûts en jours d'agent, estimés, non mesurés ; ils supposent le poste partagé tel qu'il est (un seul processus lourd à la
fois, cuissons iOS de 1 à 60 min selon les caches).

- **Option A — Mesurer d'abord sur l'iPhone (go conditionnel).** Julien fait les étapes 1 à 4 (environ 15 min) ;
  l'agent signe, installe, mesure la baseline (passe A × 2), puis 30 min sur batterie en Shipping, et rend les chiffres
  des neuf critères. **1 à 2 jours d'agent.** La porte se décide ensuite sur des mesures réelles. Risque : si la
  fermeture mémoire arrive dès le chargement, il faudra l'option B de toute façon.
- **Option B — Réduire la mémoire avant l'iPhone.** Profil de rendu mobile (textures, ombres, résolution, pools du RHI)
  ajusté sur Mac en mesurant l'empreinte, puis confirmé sur iPhone. **3 à 5 jours d'agent**, travail en partie à
  l'aveugle (le Mac ne mesure pas l'iPhone), et contraire à la règle « ne corriger que la cause prouvée » tant que
  l'iPhone n'a pas mesuré le dépassement. Utile si Julien ne peut pas brancher l'iPhone avant plusieurs jours.
- **Option C — Report de la porte iOS après le gel (26/12).** Le paquet Mac reste la version montrable ; l'agent
  continue mesures et P1 (scénario « Galop sur la plage », 0,5 à 1 jour) et prépare la monte du monde ouvert pour
  après le gel. **0 jour immédiat sur iOS**, mais J6 et toute démonstration sur iPhone glissent d'au moins 3 semaines.

Recommandation de méthode, pas une décision : l'option A est la moins coûteuse et la seule qui transforme les « à
confirmer » de la § 2 en mesures. La décision go/no-go appartient à Julien.

## 8. Conditions de ce lot

Aucune entrée injectée, aucune fenêtre touchée, aucun processus d'autrui touché. SSD interne (`df -h /System/Volumes/Data`) :
43 Gio libres avant et après chaque construction ; disque externe 470 puis 469 Gio ; swap 9,2 à 9,3 Go, un seul
processus lourd à la fois, pas d'Instruments. ZenServer : une attente passagère à la cuisson, 0 blocage. Code du jeu non
modifié : seuls des documents et deux relevés légers sont versionnés ; jeu web inchangé.
