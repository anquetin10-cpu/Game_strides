# Lot T2 — essai hybride text-first mesuré (semaine 3, 30/11/2026)

Base : `claude/wip-t2` (`a41fad95`, code écrit et cœur testé, rien compilé faute de disque), mise à niveau par la fusion
de `claude/unreal-port` (`1ccd45fe`, lots T3 et T4), puis terminée le 30/11 au soir. SSD interne à 42-43 Go libres
pendant tout le lot (`df -h /System/Volumes/Data` relevé avant chaque étape lourde) ; swap 8,8 à 10,6 Go : un seul
processus lourd à la fois, jamais deux.

Statut : **terminé**. Chaîne générée, lue au runtime, identité prouvée [M] et [P], changement de valeur visible en paquet
sans éditeur ouvert à la main, matrice complète verte avec Shipping reconstruit sur l'arbre du commit.
**Conclusion chiffrée : ne pas généraliser la génération de DataTable ; généraliser la moitié texte de la chaîne
(source JSON + validateur C++ commun + ctest + test Automation de cohérence).** Détail en fin de document.

## Contenu et chaîne

Les **9 textes fixes de l'écran titre et de la carte « Qui monte en selle ? »** (`StridesTitleScreen.cpp`, J4-A) : texte,
graisse, taille (px CSS), jeton de couleur du web, marge haute, largeur de retour. Restent dans le code : structure de
l'écran, avertissement de sauvegarde (dynamique), boutons, valeurs des jetons de couleur. Aucune règle de jeu, aucun oracle
du web touché, et visible au lancement **sans aucune entrée** (preuve [P] indépendante des fenêtres système).

1. Source : `Content/Data/title_screen.json` (schéma `strides.title_screen/1`, une ligne par texte, 1 938 octets).
2. Validateur sans type Unreal : `StridesCore/TitleScreen.{h,cpp}` (refus lisibles : schéma, champ inconnu, type, doublon,
   manquant, bornes de taille, graisse, jeton, marge, retour ; le message nomme fichier, texte et champ).
3. Générateur : commandlet `StridesTitleData` du module **Editor** `StridesGrandTourEditor` →
   `/Game/Generated/DT_TitleScreen` (DataTable de `FStridesTitleTextRow`, revalidée avant écriture), versionnée.
   Script : `scripts/unreal/donnees/generer-titre.sh <travail> [--deux]`. Aucun graphe Blueprint, aucun UMG binaire.
4. Runtime : `StridesTitleData::Load` (même validateur, erreurs au journal) lu par `UStridesTitleScreen::Build` ;
   cuisson par `+DirectoriesToAlwaysCook=(Path="/Game/Generated")`.
5. Tests : ctest « titre » (identité avec les valeurs d'avant le lot + 14 mutations refusées) ; Automation
   `Strides.Donnees.TitreEcran.AJour` (table = source, ligne à ligne), `.Identite` (widget construit : texte, police,
   taille, couleur, marge, retour = valeurs écrites en dur avant le lot), `.Invalide` (refus lisibles ; table aux noms de
   ligne en capitales acceptée).
6. Outils du lot (hors jeu, hors paquet) : `scripts/unreal/donnees/capture-titre.sh` (lance le paquet, capture la seule
   fenêtre du jeu, aucune entrée) et `difference-images.swift` (pixels différents dans un rectangle au-delà d'un seuil).

## Défauts trouvés et corrigés pendant le lot (cause prouvée pour chacun)

| Prio | Défaut | Preuve de la cause | Correctif |
|---|---|---|---|
| P0 (matrice) | ctest « titre » rouge par intermittence (SIGBUS ; 1 fois dans la première matrice, 2 rapports `.ips`) : `JParser::str()` lit au-delà de la fin du tampon sur un JSON tronqué au milieu d'une chaîne | pile des deux `.ips` (`JParser::str` ← `loadTitleScreen`) ; **reproduction déterministe sous AddressSanitizer** : `heap-buffer-overflow … MiniJson.h:61` avec l'ancien `MiniJson.h` ; 74 vérifications, 0 échec avec le nouveau | `MiniJson.h` : bornes vérifiées dans `str()`, erreur levée (chemin des JSON valides inchangé). Concerne aussi les autres lecteurs JSON du cœur sur une donnée corrompue (P2 côté jeu : les fichiers du paquet sont valides) |
| P1 | Paquet Development : 6 erreurs au journal (`identifiant inconnu` / `manquant`) pour `title`, `subtitle`, `foot`, relus « Title », « Subtitle », « Foot » ; textes affichés quand même (clé FString insensible à la casse) | journal du paquet `apres-t2.log` : un FName ne garde pas sa casse dans un paquet cuit | `StridesTitleData::CanonicalId` rétablit l'identifiant attendu ; `.Invalide` étendu ; paquet suivant : **0 erreur** |
| P2 (outil) | Commandlet en code 1 à la première génération (`Missing RowStruct while emptying DataTable`) | journal `generer-titre-1.log` | `RowStruct` posé avant `EmptyTable` |
| P2 (test) | `.Identite` rouge sur les 9 couleurs | `FLinearColor::Equals(…, 0.f)` compare en `< 0` : toujours faux (moteur, `Color.h:342`) | égalité exacte `==` |

## Niveaux de preuve

| Critère | Niveau | Résultat |
|---|---|---|
| Génération par script, sans graphe Blueprint | [C] [M] | commandlet en éditeur sans fenêtre (`-nullrhi`), code 0, 9 lignes, 4 687 octets |
| Deux générations = mêmes valeurs | [M] | **mêmes octets** (sha256 `96a7bb8c…`) entre une génération depuis rien et une génération sur le paquet existant ; mêmes valeurs relues (`-dump`) ; aller-retour 12 → 24 → 12 px : mêmes octets qu'à l'origine |
| Lecture au runtime | [M] [P] | `.AJour`, `.Identite`, `.Invalide` verts ; paquet Development : écran titre ouvert, **0** ligne d'erreur `Strides textes` |
| Identité avant/après | [M] | `.Identite` : texte, graisse, taille, couleur, marge, retour des 9 textes = valeurs de `b7b901f3` |
| Identité avant/après | [P] | paquet T1 (avant ; code d'écran identique depuis `458b0926`) contre paquet T2 : **0 pixel différent** au-delà de 8/255 dans la colonne des textes (x < 660 px sur 3 840) ; 0 au-delà de 16/255 sur x < 1 440. Bruit entre deux lancements du **même** paquet : écart maximal 8 dans cette colonne. Shipping T2 : 121 pixels à 9/255 (fond animé, x ≥ 542), 0 au-delà de 16 |
| Source modifiée sans régénération détectée | [M] | JSON à 12 px, table à 24 px : `.AJour` rouge (« ligne 2 « subtitle » … régénérer ») et `.Identite` rouge (18 pt au lieu de 9) |
| Changement d'une valeur JSON visible en paquet, sans éditeur à la main | [P] | `size` du sous-titre 12 → 24 par `sed`, génération, cuisson itérative, paquet : sous-titre deux fois plus grand à la capture (10,1 % des pixels de la colonne changent, mise en page recentrée) ; valeur remise à 12 ensuite |
| Shipping sans outil | [M] | Shipping reconstruit : `check-shipping-tools` vert ; `StridesTitleDataCommandlet` et `LogStridesTitleData` : **0** occurrence dans les binaires Shipping et Development (module Editor absent des cibles de jeu) |
| Matrice complète | [M] | voir « Contrôle » |
| Jeu web inchangé | — | `git diff --quiet HEAD -- src public tests` vrai |
| [H] | — | à confirmer par Julien |

Aucune entrée n'a été injectée dans ce lot : le jeu est seulement lancé, capturé (fenêtre du jeu seule) puis arrêté.

## Mesures

| Mesure | Valeur |
|---|---|
| Diff texte d'un changement de valeur | `title_screen.json` : **1 ligne** (+1 / −1), lisible |
| Diff binaire du même changement | `DT_TitleScreen.uasset` : 4 687 octets, **21 octets** différents, illisible en revue |
| Temps de génération (démarrage de l'éditeur compris) | 97,1 s (depuis rien), 59,5 s, 185,4 s (poste chargé) ; travail du commandlet **0,11 à 0,32 s** ; pic mémoire du processus 1,52 Go |
| Cuisson complète Development | 342,3 s d'éditeur de cuisson, **1 379 paquets** (1 378 avant + la DataTable) ; BuildCookRun complet 1 020,6 s |
| Cuisson itérative après changement d'une valeur | **1 paquet cuit, 1 378 sautés** ; 151,2 s d'éditeur de cuisson ; BuildCookRun sans compilation 331,6 s (Shipping avec compilation : 315,6 s de cuisson, 666 s au total) |
| Boucle « valeur JSON → paquet visible » | ≈ 3 min (édition + génération) + ≈ 5,5 min (cuisson + paquet) ≈ **9 min**, sans action manuelle dans l'éditeur |
| Mémoire au runtime | DataTable cuite : **2 155 octets** (1 026 + 1 129) ; RSS à l'écran titre **non exploitable** : 386 à 869 Mo sur 6 lancements d'écrans identiques (bruit du démarrage très supérieur à l'effet attendu) |
| Blocages « Waiting for ZenServer » | 0 (attentes normales, 54 s au premier lancement de Zen) |

## Conclusion : généraliser ou non

À généraliser (preuves ci-dessus) :
- **source texte versionnée + validateur C++ commun + ctest + test Automation de cohérence** : un changement = une ligne
  de diff lisible ; validation hors moteur instantanée ; deux vrais défauts (lecture hors tampon du parseur JSON, casse des
  FName cuits) n'ont été trouvés que grâce à cette chaîne et à la preuve en paquet.

À ne pas généraliser :
- **la génération d'une DataTable par l'éditeur** pour du contenu que seul le C++ lit : chaque changement coûte 1 à 3 min
  d'éditeur pour 0,1 à 0,3 s de travail utile, ajoute un binaire versionné au diff illisible qui peut diverger de sa
  source (seul `.AJour`, dans l'éditeur, le voit) et un piège propre aux FName (casse). Gain au runtime : nul
  (2 155 octets, effet mémoire non mesurable).
- Le jeu lit déjà 36 JSON de `Content/Data` directement au runtime (`StridesDataSubsystem`) : pour ce type de contenu,
  **JSON lu au runtime + même validateur** sort l'éditeur de la boucle. Non mesuré dans ce lot : **à confirmer** (coût
  attendu : mise en scène du JSON au lieu d'une cuisson, à chiffrer).
- La DataTable générée reste pertinente pour du contenu qui **référence des assets Unreal** (maillages, sons, textures) :
  au cas par cas, pas par défaut.

Recommandation au directeur technique : garder la chaîne T2 telle quelle pour l'écran titre (vérifiée, déterministe), ne
pas l'étendre ; pour le prochain contenu sorti du code, préférer le JSON lu au runtime avec validateur StridesCore, après
une mesure comparative courte. Aucun choix irréversible : rien à trancher par Julien.

## Contrôle (arbre exact du commit, Shipping reconstruit)

Voir la section « Lot T2 » de `plan.md` (résultat de `matrice.sh` : oracles, autotest mémoire, ctest, Automation Strides
complet, outils absents du Shipping).

## Risques et dettes

- La référence d'identité du ctest et de `.Identite` fige les valeurs d'avant le lot : un vrai changement de texte devra la
  mettre à jour (ou la retirer, l'identité étant acquise).
- Une divergence source/table n'est détectée que par `.AJour` (éditeur) : la matrice la couvre, pas un paquet construit
  sans matrice.
- Le correctif de `MiniJson.h` ne couvre que la lecture des chaînes ; les objets et listes tronqués étaient déjà rattrapés
  par `std::string::at` (exception). Une campagne de mutations plus large du parseur reste à faire s'il sert davantage.

## Preuves

- Légères (versionnées) : `preuves/t2-20261130/` (colonne de textes avant T1, après T2 Development, Shipping T2, sous-titre
  à 24 px ; écran entier après ; `mesures.txt`).
- Complètes : `.ue-cache/travail/livraison/t2/` (journaux de génération et d'Automation, captures 3 840 × 2 160, masques
  de différence, relevés `-dump`, binaires ASan) et `builds/t2/` (paquets Development, Development modifié, Shipping ;
  journaux UAT).
