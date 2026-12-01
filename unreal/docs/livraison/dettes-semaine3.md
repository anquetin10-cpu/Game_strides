# Lot T4 — dettes mineures des semaines 1 et 2 (semaine 3, 30/11/2026, base `81305465`)

Niveaux de preuve : [C] code écrit (et compilé, pour le C++), [M] tests moteur, [P] paquet joué ou lancé par l'agent,
[H] validation humaine (jamais revendiquée par l'agent). Aucun code du jeu n'est modifié par ce lot
(`git diff 458b0926 HEAD -- unreal/StridesGrandTour` vide) ; le jeu web est inchangé (`git diff --quiet HEAD -- src public tests`).

## Conditions du poste pendant tout le lot (18:40 à 19:18)

- SSD interne (`/System/Volumes/Data`) : **5,3 Go libres** à chaque relevé (18:40, 18:45, 18:55, puis chaque minute de 18:57 à 19:17, `preuves/t4-20261130/sondes.txt`),
  sous le seuil de 8 Go du mandat ; même valeur qu'aux lots T2 et T3. Le paquet écrit son journal, son relevé
  `-StridesAnimLog` et sa sauvegarde dans `~/Library/Containers` (SSD interne) et le swap est sur ce disque : **aucun
  paquet, éditeur ni compilation UBT lancé**. Rien n'a été supprimé : ce qui occupe le SSD n'est pas à l'agent.
- Swap : 8,8 Go sur 10 (au-dessus du seuil de 8 Go) ; charge moyenne 11 à 12.
- Deux fenêtres `UserNotificationCenter` (304 × 334, couche 8, ouvertes depuis le lot T1) toujours affichées : la garde
  du poste partagé refuserait toute entrée injectée. Aucune fenêtre touchée.

## (a) Fiabilité du pilote d'arrivée injectée

### Changé [C] (pilote seulement, pas le jeu)

`scripts/unreal/partie-manuelle/cso/pilote-t4.py` (pilote v5 = copie du v3 mesuré `pilote-cf2.py`, laissé intact) :

1. **Âge du relevé contrôlé à chaque décision.** `fresh` = temps mural depuis la dernière ligne NEUVE du relevé
   `-StridesAnimLog`. Au-delà de `max(FIGE, 3 images moyennes)` (FIGE = 0,30 s, réglable par `STRIDES_FIGE`), la position
   est tenue pour figée : direction et cadence relâchées, **aucune décision** (ni cap, ni cadence, ni appel du SAUT, ni
   arrêt compté), attente d'une ligne neuve. Appliqué à `walk`, `ride`, `turn_to`, `goto`, à la reprise et à la course ;
   les boucles d'arrêt (« v < 0,2 ») ne croient plus qu'un relevé frais. Avant (v3), la fraîcheur était seulement mesurée
   et journalisée.
2. **Arrêt mesuré en temps de JEU** (colonne `t` du relevé, une entrée par ligne neuve) et non plus en temps mural :
   une image longue ou un relevé figé ne passe plus pour un arrêt (donc plus de reprise déclenchée à tort).
3. **Relance après refus.** Le refus est lu au journal du jeu dès qu'il est écrit (`obstacle:refusal <obstacle> (sens 1`,
   lecture toutes les 0,2 s depuis le départ de la course) : reprise immédiate sur l'obstacle refusé (au A si le refus
   est au B d'un double, comme avant), au lieu d'attendre 2 s d'immobilité (gardée en secours). Après la reprise,
   **relance franche de la cadence** (avant tenu, cap vers l'obstacle, jusqu'à 4,5 m/s ou 6 m de la barre) : c'est le
   correctif v4 écrit le 29/11 et jamais mesuré (cf2 partie 6 : représenté à 12,9 m, 3,1 m/s à 2,6 m de la barre, 2e
   refus sans appel, éliminé).
4. **Fin d'épreuve lue au journal** (`bilan « … »`) : la course s'arrête, plus aucune entrée de course (cf2 partie 6 :
   trois reprises envoyées à un cheval déjà éliminé).
5. Bilan par partie dans `drive.log` : nombre et durée des épisodes de relevé figé, reprises sur refus au journal et sur
   arrêt, fin lue. `serie-t4.sh` (paquet Development `builds/t1`, code du jeu identique à HEAD, lancé avec `-llm`)
   relève aussi la charge en début et en fin de partie. `plan-t4.txt` = `plan-cf2.txt`, bilan cherché depuis le début du
   plan (`until_log_plan`).

Règles du poste inchangées : entrées au seul pid du jeu (CGEventPostToPid), garde avant chaque rafale et toutes les 0,25 s
pendant la course, modificateurs à 0 sauf Alt, aucune console, ni F8, ni autopilote, ni `-StridesShots`, ni scénario.

### Vérifié hors moteur

- Test du pilote sans jeu ni entrée (`.ue-cache/travail/livraison/t4/outils/test_frais.py`, touches neutralisées) :
  relevé frais accepté ; relevé sans ligne neuve depuis 0,35 s refusé ; ligne neuve de nouveau acceptée ; épisode figé
  compté avec sa durée depuis la dernière ligne neuve ; seuil élargi à 3 images quand les images sont longues ; journal
  lu par morceaux (refus lu une fois, sens −1 ignoré, ligne incomplète gardée pour la lecture suivante). **OK.**
  Syntaxe des trois scripts zsh vérifiée (`zsh -n`).
- Ordre de grandeur, relevés des parties cf2 3 à 12 (29/11, charge ~25) : médiane des images 0,033 à 0,038 s ;
  **2,1 à 4,5 %** des images au-dessus de 0,10 s et **1,0 à 1,5 %** au-dessus de 0,25 s ; plus longue 0,40 s (borne du
  moteur). Le seuil de 0,30 s ne coupe donc qu'une poignée d'images par partie, et seulement pendant qu'elles durent.

### Mesure du taux d'arrivée : **non faite**

Les 5 parties en paquet Development n'ont pas pu être jouées (SSD interne sous 8 Go, deux fenêtres système ouvertes,
swap au-dessus de 8 Go). Référence en vigueur : pilote v3, **4 arrivées sur 5** (cf2, 29/11, charge ~25). L'effet du
pilote v5 est **à confirmer**. Commande prête (série de 5, sauvegarde de Julien sauvegardée puis remise, md5 contrôlé,
pause automatique sous 8 Go) :

```
zsh scripts/unreal/partie-manuelle/cso/serie-t4.sh \
  /Volumes/Stockage-Qualification/Mac-Mini-Migration/Active-Projects/grand-tour-unreal/.ue-cache/travail/livraison/t4/parties 1 5
```

## (b) P3 — arrêt demandé (SIGTERM) avant la fin de l'initialisation du moteur

### Reproduction existante relue [P] (S4, 30/11 08:46 à 08:54, paquet Development `builds/s3`, `-llm`, SIGTERM fixe à 12 s)

Journaux `.ue-cache/travail/livraison/preuves/s4-20261130/a-llm/run-<i>.log`, rapports `.ips` (rattachés par pid,
`preuves/s4-20261130/a-llm-plantages.csv`) :

| Lancements | Moment du SIGTERM (journal « Engine exit requested (reason: Mac GracefulTerminationHandler) ») | Issue |
|---|---|---|
| 14 (1-3, 5-15) | après « Starting Game. » | arrêt propre |
| 17 | 1,45 s après « Initializing Engine... », après « Audio Device (ID: 1) registered » et la lecture de la sauvegarde, avant « Starting Game. » | arrêt propre |
| 4 | **0,335 s après « Initializing Engine... »**, rien d'autre au journal | **plantage** à 27,4 s : `FSubsystemCollectionBase::Deinitialize` (adresse 0) ← `~FAudioDevice` ← `~FMixerDevice` ← `FAudioDeviceManager::Shutdown` ← `FEngineLoop::Exit` |
| 16 | pendant la pré-initialisation (bibliothèque de shaders), avant « Initializing Engine... » | **plantage** à 14,4 s : vérification échouée dans `UGameplayTagsManager::InitializeManager` |

Le plantage audio n'apparaît donc que si l'arrêt tombe dans les premières centaines de millisecondes de
`UEngine::Init`, avant que le périphérique audio ne soit enregistré (fenêtre étroite : 1 lancement sur 17 avec un délai
fixe).

### Cause : le moteur, pas le jeu

- **0 cadre du jeu** dans tous les fils des deux rapports (`StridesGrandTour-2026-11-30-084849.ips`, `-085333.ips`).
- Le gestionnaire du SIGTERM est celui du moteur (`Mac GracefulTerminationHandler`) ; le jeu n'en installe aucun.
- La collection qui plante est celle des sous-systèmes du périphérique audio (`UAudioEngineSubsystem`) : le jeu n'en
  définit aucun (ses trois sous-systèmes sont des `UGameInstanceSubsystem`, autre collection) et n'appelle aucune API
  du périphérique audio. Le démarrage du module du jeu (sonde mémoire, diagnostics d'écran et de lancement) est inerte
  sans ses drapeaux et ne figure pas dans la pile ; son arrêt de module vient après `FAudioDeviceManager::Shutdown`.
- Sources privées du moteur absentes de l'installation (binaire du lanceur) : l'objet nul exact n'est pas identifiable
  (**à confirmer**, sans incidence sur la décision).

**Aucune correction** (consigne : corriger seulement si la cause est dans le code du jeu). Classement maintenu : **P3**.

### Exposition du joueur

- iOS : le système termine une application par SIGKILL, sans chemin de sortie du moteur : non concerné (**à confirmer** sur
  appareil, J6).
- Mac Shipping : quitter par le menu pendant le chargement passe par `NSApplication terminate`, pas par SIGTERM ; non
  essayé (Cmd interdit dans les entrées injectées) : **à confirmer**.
- Bancs de l'agent : contournement déjà en place, attendre « Starting Game » avant d'arrêter (`STRIDES_PRET`, 0 plantage
  de ce type sur 232 lancements en S4).

### Nouvelle reproduction : préparée, **non lancée**

Pas de lancement de paquet pendant le lot (disque, swap), et chaque plantage ouvrirait une boîte « a quitté de manière
imprévue » de plus sur l'écran de Julien. Le banc sait maintenant viser la fenêtre à coup sûr : `STRIDES_ARRET_SUR`
envoie le SIGTERM dès que le journal contient le motif (sondé toutes les 0,1 s) :

```
STRIDES_ARRET_SUR="Initializing Engine" zsh scripts/unreal/mesure/lancements.sh \
  .ue-cache/travail/livraison/builds/t1/staged-Development/Mac/StridesGrandTour.app \
  .ue-cache/travail/livraison/t4/lancements arret-init 10 0 -llm
python3 scripts/unreal/mesure/ips-lancements.py .ue-cache/travail/livraison/t4/lancements/arret-init   # .ips rattachés par pid
```

À lancer seulement quand Julien accepte de nouvelles boîtes système sur son écran (elles bloquent ensuite les parties
injectées tant qu'elles ne sont pas fermées).

## (c) État consolidé

Voir `plan.md`, « Lot T4 » : P0 à P3 en fin de semaine 3 et ce qui attend Julien pour la porte go/no-go de la semaine 4.
