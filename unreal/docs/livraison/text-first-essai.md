# Lot T2 — essai hybride text-first mesuré (semaine 3, 30/11/2026, base `b7b901f3`)

Statut : **INCOMPLET, bloqué par le disque interne**. Le SSD interne (`/Users/julien`, `/System/Volumes/Data`)
affichait **5,3 Go libres** de 17:58 à 18:34 (relevé `df -h` toutes les 30 s pendant 35 min, valeur constante),
sous le seuil de 8 Go du mandat : toutes les étapes lourdes (UBT, éditeur, commandlet, cuisson, paquet) sont restées
en PAUSE. Swap à 9,0 à 9,2 Go sur 10 Go au même moment (au-dessus du seuil de 8 Go : un seul processus lourd permis).
Aucun fichier n'a été supprimé pour libérer de la place (rien de ce qui occupe le SSD n'est à l'agent).

Conséquence : le code est écrit ; la partie StridesCore est compilée et testée hors moteur ; **rien n'est compilé par
UBT, rien n'est généré, rien n'est cuit, aucun paquet n'est construit ni joué**. Le lot n'est donc pas commité sur
`claude/unreal-port` (matrice impossible) mais sur la branche `claude/wip-t2`.

## Contenu choisi

Les **9 textes fixes de l'écran titre et de la carte de création du personnage** (`StridesTitleScreen.cpp`, J4-A) :
titre, sous-titre, mention de l'application (2), pied de page clavier, puis 4 textes de la carte « Qui monte en selle ? ».
Pour chacun : texte, graisse, taille (px CSS), jeton de couleur du web, marge haute, largeur de retour à la ligne.
Ils étaient écrits en dur dans le C++. Restent dans le code : la structure de l'écran, l'avertissement de sauvegarde
(texte dynamique), les boutons (liés à la logique et à `Describe()`), les couleurs des jetons.

Pourquoi lui : contenu réel, petit, sans règle de jeu (aucun oracle du web touché), et surtout **visible au lancement
sans aucune entrée** — la preuve [P] ne dépend pas des fenêtres système qui ont bloqué les entrées au lot T1 — et déjà
journalisé (`Strides écran titre : ouvert (...)`).

## Chaîne écrite

1. Source : `unreal/StridesGrandTour/Content/Data/title_screen.json` (schéma `strides.title_screen/1`, une ligne JSON par
   texte, 1 938 octets).
2. Validateur C++ sans type Unreal : `StridesCore/TitleScreen.{h,cpp}` (`loadTitleScreen`, `validateTitleTexts`).
   Refuse : JSON illisible, schéma, liste absente, champ inconnu (faute de frappe), type faux, identifiant inconnu,
   doublon, texte manquant, texte vide ou > 200 caractères, graisse hors `Bold`/`Regular`, taille hors [6, 120] px,
   jeton de couleur inconnu, marge hors [0, 64], retour ni 0 ni [80, 1200]. Chaque erreur nomme le fichier, le texte et
   le champ, par ex. `title_screen.json : texte « title » : « size » vaut 0 px, hors de [6, 120]`.
3. Générateur : commandlet `StridesTitleData` (`-run=StridesTitleData`) dans un **nouveau module Editor**
   `StridesGrandTourEditor` (déclaré `Type: Editor` dans le `.uproject`, nommé par la seule cible éditeur : absent des
   cibles Development, Shipping et iOS). Lit la source, valide, remplit `/Game/Generated/DT_TitleScreen` (DataTable de
   `FStridesTitleTextRow`), revalide la table, sauve ; reprend le paquet existant pour garder son identité d'une
   génération à l'autre ; `-dump=` relit la table en JSON. Aucun graphe Blueprint, aucun UMG binaire.
   Script : `scripts/unreal/donnees/generer-titre.sh <travail> [--deux]` (garde disque 8 Go, une seule instance
   d'éditeur, `--deux` = deux générations comparées octet par octet et valeur par valeur).
4. Runtime : `StridesTitleData::Load` (chargement synchrone par chemin, même validateur, erreurs au journal) lu par
   `UStridesTitleScreen::Build`. Cuisson : `+DirectoriesToAlwaysCook=(Path="/Game/Generated")` dans `DefaultGame.ini`.
5. Tests : ctest « titre » (identité avec les valeurs d'avant le lot + 14 mutations invalides) ; Automation
   `Strides.Donnees.TitreEcran.AJour` (source valide, DataTable = source ligne à ligne), `.Identite` (widget construit
   dans le moteur : texte, police, taille, couleur, marge, retour identiques aux valeurs d'avant), `.Invalide`.

## Niveaux de preuve

| Critère | Niveau | État |
|---|---|---|
| Validateur C++ et erreurs lisibles | [C] cmake | compilé (clang, `-Wall -Wextra -Wpedantic`, 0 avertissement), ctest « titre » 74 vérifications, 0 échec |
| Test qui casse sur donnée invalide | [C] cmake | 14 mutations refusées avec le message attendu |
| ctest toutes cibles | [C] | **24/24** (23 d'avant + « titre »), 227,5 s |
| Oracles du web / jeu web | — | `npm run unreal:oracles` à jour ; `git diff --quiet HEAD -- src public tests` vrai |
| Code Unreal (module jeu, module Editor, tests Automation) | aucun | **écrit, NON compilé** (UBT en pause disque) |
| DataTable générée, déterminisme | aucun | **non mesuré** : `Content/Generated/DT_TitleScreen.uasset` n'existe pas encore |
| Automation Strides complet | aucun | non lancé |
| Identité [M] et [P] | aucun | non faite |
| Shipping sans outil | aucun | non reconstruit (le commandlet est hors cibles de jeu par construction : à vérifier) |
| [H] | — | à confirmer par Julien |

**Important** : tant que l'arbre n'est pas généré, l'écran titre de cette branche afficherait des textes VIDES
(DataTable absente, erreur au journal) : la branche ne doit pas être intégrée avant la génération.

## Mesures

Faites :
- Diff texte du contenu : la source pèse 1 938 octets, 16 lignes ; changer une valeur = **1 ligne de diff lisible**.
  Le diff de code du lot : 17 fichiers, +693 / −17 lignes (dont 233 de tests et 108 du module Editor).
- Validation hors moteur : instantanée (le binaire ctest « titre » tourne en moins d'une seconde ; la suite complète,
  227,5 s, est dominée par les autres cibles).

Non faites (disque), protocole prêt :
- Temps de génération et déterminisme : `zsh scripts/unreal/donnees/generer-titre.sh .ue-cache/travail/livraison/t2 --deux`.
- Taille du binaire généré et de son diff après changement d'une valeur (`git diff --stat` sur le .uasset).
- Temps de cuisson : cuisson Development complète (référence J4 : 1 378 paquets) puis cuisson itérative après
  changement d'une valeur ; comparer les lignes `LogCook: Display: Packages Cooked`.
- Mémoire : taille du paquet cuit `DT_TitleScreen` dans l'IoStore ; RSS à l'écran titre avant/après (paquet T1
  `builds/t1/staged-Development` = référence « avant », le code du jeu n'ayant pas changé depuis `458b0926`).
- Identité : `Strides.Donnees.TitreEcran.*` + capture de l'écran titre du paquet avant/après, différence de pixels sur
  la colonne de gauche ; journal `Strides écran titre : ouvert (...)` identique.
- Effort d'un changement de valeur : modifier `size` du sous-titre dans le JSON → générer → cuire → paquet → capture,
  chronométré, sans ouvrir l'éditeur à la main ; puis revenir à la valeur d'origine.

## Conclusion provisoire (sans chiffres de moteur : à confirmer)

Ce qui est établi : la partie texte de la chaîne (source JSON + validateur C++ commun + ctest) est peu coûteuse et
attrape les erreurs de saisie avant le moteur, avec des messages lisibles. Ce qui ne l'est pas : coût de la génération
par l'éditeur, déterminisme du binaire, coût de cuisson, effet mémoire. **Recommandation : ne pas généraliser avant
d'avoir ces mesures.**

Risques déjà visibles :
- Un .uasset généré versionné reste un binaire : diff illisible, et une source modifiée sans régénération diverge
  (le test `.AJour` le détecte, mais seulement dans l'éditeur).
- Le jeu lit déjà 40 JSON de `Content/Data` directement au runtime (`StridesDataSubsystem`), stagés en UFS. Pour ce
  type de contenu, l'étape DataTable ajoute un éditeur obligatoire dans la boucle sans gain prouvé ; l'alternative
  « JSON lu au runtime + même validateur » est à mesurer en parallèle avant de trancher.
- La référence d'identité du ctest fige les valeurs d'avant le lot : lors d'un vrai changement de texte, elle devra
  être mise à jour (ou retirée une fois l'identité prouvée).
- Ajout d'un module Editor : à vérifier qu'il ne change rien aux cibles de jeu ni au temps de démarrage de l'éditeur.

## Reprise

Dès que le SSD interne a ≥ 8 Go libres : compiler l'éditeur (UBT), lancer `generer-titre.sh --deux`, Automation
Strides complet, paquets Development puis Shipping (avec cuisson), `check-shipping-tools`, captures avant/après, puis
le changement de valeur chronométré ; si la matrice est verte, rebaser `claude/wip-t2` sur `claude/unreal-port`.
