# Mémoire, semaine 2

Niveaux de preuve : [C] code écrit et compilé ; [M] tests moteur ; [P] paquet lancé par l'agent ; [H] validation
humaine (jamais revendiquée ici). Aucune entrée injectée dans ce lot : les passes « écran titre » restent sur l'écran
titre sans aucune entrée ; la passe « en jeu » rejoue un scénario (outil hors Shipping, emplacement `strides_scenario`,
jamais la sauvegarde de Julien). Ce n'est pas une partie jouée.

## S1 — Montée mémoire lente (29/11/2026, base `80ba6365`)

Question du lot : la croissance lente de 3 à 12 Mo/min constatée en semaine 1 (`memoire-semaine1.md` §3.5 et §6) est-elle
une fuite réelle, un cache qui se remplit et plafonne, un artefact du Mac (pilote Metal, WindowServer, App Nap, journal)
ou un effet de la sonde ? Mesurer et attribuer avant toute correction ; ne corriger que si la cause est dans le code du jeu.

### 1. Passes mesurées

Paquet Development Mac `builds/cf2` (arbre de `80ba6365`, aucune source modifiée depuis sa construction : vérifié par
`find -newer`), Shipping `builds/cf2/staged-Shipping`, fenêtre 1280 × 720, poste partagé chargé (charge 20 à 25 sur 8
cœurs, swap 8,4 à 11,2 Go utilisé) ; un seul jeu à la fois, aucun éditeur ni compilation pendant les passes. Relevés du
système : `footprint` toutes les 60 s, `vmmap --summary` et `heap --sortBySize` toutes les 300 s (banc
`scripts/unreal/memoire/mesure-paquet.sh`, variables `FP_S`, `RELEVE_S`, `STRIDES_HEAP`, `SONDE`, `STRIDES_MSL`,
`MEMGRAPH_AT`). Pentes : régression linéaire après 300 s (`analyse.py --attribution`).

| Passe | Durée | Sonde | Empreinte 30 s → fin (Mo) | Pente après 300 s | Preuve |
|---|---|---|---|---|---|
| `titre-sonde-r1` | 50 min | oui | 2 913 → 3 453 | **10,1 Mo/min** | [P] |
| `titre-sanssonde-r1` | 50 min | **non** (`-StridesMemProbe=0`) | 2 915 → 3 412 | **9,6 Mo/min** | [P] |
| `titre-msl-r1` | 15 min | oui, + `MallocStackLogging=lite`, graphes mémoire à 240 et 840 s | 2 929 → 3 051 | 10,9 Mo/min | [P] |
| `essai-sans-trad-parallele-r1` | 15 min | oui, + `-dpcvars=r.RHICmd.ParallelTranslate.Enable=0` | 2 874 → 2 975 | 6,3 Mo/min | [P] |
| `titre-llm-r1` | 25 min | oui, + `-llm -llmcsv` | 2 980 → 3 163 | (LLM : voir §3) | [P] |
| `shipping-titre-r1` | 20 min | absente du Shipping | 2 838 → 2 937 | **2,2 Mo/min** | [P] |
| `titre-ansi-msl-r1` | 16 min | oui, + `-ansimalloc` + `MallocStackLogging=lite`, graphes à 300 et 900 s (allocations du moteur passées au malloc système pour en avoir les piles) | 3 003 → 3 149 | (outil : allocateur changé, non comparable) | [P] |
| `enjeu-scenario-r1` | 30 min | oui (`-StridesMemProbe=1`), paquet **`builds/s1`** (ce lot), scénario `j4-prix-strides` rejoué **en boucle** (`-StridesScenarioLoop`) : 29 exécutions, toutes à l'arrivée, 16 points, chrono 55 133 ms, 15e place | 3 184 → 3 588 | **12,6 Mo/min** | [P] |

En jeu, même composition qu'à l'écran titre : `MALLOC_SMALL` 8,7 Mo/min (~19 `CFData` et 19 `CFString` par image au lieu de
14 : plus de copies et d'encodeurs pendant l'épreuve ; un `CAMetalDrawable` par image), allocateur du moteur 1,8 Mo/min,
`non-object` du malloc système 0,49 Mo/min (~19 blocs de ~26 Ko par minute, **origine à confirmer** : pas de piles dans
cette passe). La catégorie `IOSurface` fait **un saut unique de +42 Mo** (11 → 53 Mo) à un instant variable (vers 300 s dans
`titre-sonde-r1`, vers 1 400 s en jeu, jamais dans les autres passes) puis reste plate : palier ponctuel de la chaîne de
présentation (surfaces de `CAMetalLayer`), pas une croissance ; sa « pente » de régression (1,9 Mo/min en jeu) est un
artefact de ce saut. Sauvegarde de Julien inchangée (md5 `8d46a855…` avant et après).

Aucune passe n'a montré de plateau : la croissance est linéaire du début à la fin (50 min), sans palier (courbes
`preuves/s1-20261129/releves-empreinte-temps.png`). Pas d'App Nap : 0 fil à la priorité ≤ 4 à chaque relevé (`prio-*.txt`).

### 2. Attribution (passes de 50 min, Development)

Par catégorie `footprint` (titre sans sonde ; avec sonde entre parenthèses) :

| Catégorie | Pente | Part |
|---|---|---|
| `MALLOC_SMALL` (malloc du système) | 7,50 (7,70) Mo/min | ~78 % |
| `app-specific tag 2` (allocateur du moteur, Binned3) | 1,86 (1,88) Mo/min | ~19 % |
| `IOAccelerator (graphics)` | 0,36 (0,43) Mo/min | ~4 % |
| le reste | < 0,05 Mo/min | |

**`MALLOC_SMALL` = objets Objective-C du rendu Metal jamais libérés.** `heap` (classes du malloc système) entre 300 et
3 000 s, passe avec sonde : tas +341 Mo, dont `CFData` +1 459 577 objets (+144,8 Mo), `CFString` +1 459 541 (+130,4 Mo),
`CAMetalDrawable` +104 266 (+22,3 Mo), `NSMutableArray` +208 528 (+9,5 Mo), pages `@autoreleasepool content` (+~23 Mo),
`IOSurfaceSharedEvent` +53 904 (+2,5 Mo) : **97 % de la hausse du tas**. La sonde a compté **104 284 images** sur la même
période : **un `CAMetalDrawable` par image** (écart 0,02 %), 14 `CFData` et 14 `CFString` par image, soit ~3,3 Ko par image.

Piles d'allocation (`titre-msl-r1`, `malloc_history <graphe>.memgraph -callTree`, fichiers `piles-*.txt`) :
- `CAMetalDrawable`, `IOSurfaceSharedEvent`, `NSMutableArray` : `-[CAMetalLayer nextDrawable]` ←
  `FMetalViewport::GetDrawableInternal` ← `FMetalSurface::GetDrawableTexture` ← `FMetalStateCache::SetRenderPassInfo` ←
  `FMetalRHICommandContext::RHIBeginRenderPass` ← traduction des listes de commandes RHI
  (`FRHICommandListExecutor::FTaskPipe::Execute`) sur les fils de travail `LowLevelTasks::FScheduler::WorkerLoop` /
  `StandbyLoop` (28 306 sur 28 307 drawables vivants) ;
- `CFData` : `-[__NSCFString UTF8String]` ← `AGX::ContextCommon::endCommand` (pilote AGX) ← `-[AGXG14GFamilyCommandBuffer
  commit]` ← `FMetalCommandQueue::CommitCommandBuffer`, sur le fil **`FMetalThread::Run`** (339 748 sur 396 368) et les
  fils de travail ;
- `CFString` : `__CFStringCreateImmutableFunnel3` ← `FMetalCommandEncoder::BeginBlitCommandEncoding` (étiquette de
  l'encodeur) ← `FMetalRHICommandContext::CopyFromBufferToBuffer` / `FMetalRHIUploadContext::Finalize` ;
- pages `@autoreleasepool content` : `FMetalThread::Run` (1 348 sur 1 642 pages vivantes) et fils de travail.
Toutes ces piles sont dans le **RHI Metal d'Unreal 5.8.4** et le pilote AGX d'Apple ; **aucune fonction du jeu
(`Strides*`) n'y figure**. Les pages de bassin d'autolibération croissent de ~128 pages de 4 Ko par minute (~31 objets
en attente par image) : les objets autolibérés sur ces fils ne sont jamais vidés (bassin extérieur du fil jamais
dépilé, fils qui ne s'arrêtent pas). Le mécanisme exact de rétention des drawables est **à confirmer** (en Shipping ils
fuient aussi sans hausse des pages de bassin, voir §4 : rétention autre que le bassin).

**`app-specific tag 2` (allocateur du moteur) : rendu et audio du moteur.** LLM (`-llm -llmcsv`, `titre-llm-r1`,
300 → 1 428 s) : `FMalloc` suivi +26,1 Mo, dont **`SceneRender` +16,4 Mo** (40,9 → 56,9, linéaire, ~0,85 Mo/min) et
**`Audio/AudioMisc` +10,8 Mo** (2,3 → 12,9, linéaire, ~0,57 Mo/min), `GPUScene` +1,0 Mo ; aucune autre étiquette ne bouge
de plus de 0,03 Mo (UObject, GC, PSO, étiquettes `Strides_*`). `SceneRender` et `AudioMisc` sont des étiquettes posées par
le moteur. Piles (`titre-ansi-msl-r1` : `-ansimalloc` envoie les allocations du moteur au malloc système, donc
dans les piles de `MallocStackLogging` ; différence des arbres d'appels inversés à 300 et 900 s, premier appelant au-dessus
des fonctions d'allocation, `croissance-appelants*.txt`, outil `s1/outils/diff-appelants.py`) : en 10 min, débogueur audio
du moteur `Audio::FAudioDebugger::SendUpdateResultsToGameThread` + file des commandes audio vers le fil du jeu
(`FGameThreadAudioCommandQueue::RunCommandOnGameThread`) ≈ 6,0 Mo (≈ 0,6 Mo/min, l'ordre de `AudioMisc`) ; tas de
descripteurs du RHI Metal (`FMetalDescriptorHeap::Init`, `FRHIDescriptorAllocator`) 9,3 Mo ; tampons uniformes et
pages de commandes RHI < 1 Mo chacun. **Aucune fonction du jeu (`Strides*`) parmi les 89 chemins qui croissent de plus
de 4 Ko.** Le débogueur audio n'existe pas en Shipping (allocateur du moteur 0,63 Mo/min en Shipping contre 1,86 en
Development) ; son mécanisme exact (file non vidée ou résultat gardé) est **à confirmer**.

**Ce n'est pas la sonde** : sans sonde, 9,6 Mo/min et la même répartition (`MALLOC_SMALL` 7,50, allocateur 1,86) ; avec,
10,1 et 7,70 / 1,88 : l'écart (0,5 Mo/min) est dans la variation entre passes (la MSL à 15 min donne 10,9). La sonde ne
fait aucun appel Objective-C ni Metal par image (somme des temps d'image et compteur).

**Ce n'est pas un réglage simple du RHI** : sans traduction parallèle (`r.RHICmd.ParallelTranslate.Enable=0`, pris en
compte d'après le journal), la fuite continue (+12 345 drawables et +87 000 `CFData` par 5 min ; 6,3 Mo/min sur 15 min).
Non retenu.

### 3. Shipping (chemin du joueur)

`shipping-titre-r1`, 20 min, sans sonde : **2,2 Mo/min** (`MALLOC_SMALL` 1,00, allocateur 0,63, `IOAccelerator` 0,42).
`CFData` et `CFString` ne croissent plus (201 et 14 797 objets, constants de 300 à 1 200 s) : les ~6 Mo/min de chaînes
et données sont **propres au Development** (étiquettes de débogage Metal). Les `CAMetalDrawable` fuient toujours
(+35 019 en 900 s, une par image) sans hausse notable des pages de bassin (27 → 40).

### 4. Décision, avec chiffres

1. **Fuite réelle, pas un cache** : linéaire sur 50 min, aucun plateau, objets jamais libérés (un drawable par image depuis
   le lancement). Croissance proportionnelle au nombre d'images (~3,3 Ko par image en Development, ~0,5 Ko par image de
   `MALLOC_SMALL` en Shipping).
2. **Cause : dans le moteur (RHI Metal d'Unreal 5.8.4, fils `FMetalThread` et fils de travail de la traduction RHI) et,
   pour une petite part, `SceneRender` et `AudioMisc` du moteur.** Aucune pile ni étiquette du jeu. **Pas de correctif dans
   le jeu** : la cause n'est pas dans son code (consigne du lot). Le moteur est une version binaire installée : le modifier
   serait une migration ou une compilation du moteur, exclues par la stratégie du 28/11.
3. **Pas un artefact de WindowServer ni d'App Nap** (catégories du processus du jeu, priorités normales) ; pas le journal
   (aucune étiquette ni classe liée) ; pas la sonde (§2).
4. **Conséquence** : sur Mac Shipping ~2,2 Mo/min (~130 Mo/h) ; Development ~10 Mo/min (~600 Mo/h, sessions de mesure
   longues à interpréter en conséquence). **iPhone : à confirmer sur l'appareil** (même RHI Metal, mais fil de rendu, pilote
   et cadence de 30 i/s différents) ; si la même fuite d'un drawable par image existe sur iOS, une session de 1 h ajouterait
   de l'ordre de 0,5 à 1 Ko × 108 000 images ≈ 50 à 110 Mo (estimation, non mesurée).

### 5. Ce qui change dans le dépôt

- **Sonde derrière un drapeau, inerte par défaut** [C] [M] (consigne du directeur technique) : `StridesMemoryProbe` ne
  démarre plus d'elle-même en Development ; il faut `-StridesMemProbe` (ou `=1`). `ShouldStart` testé par
  `Strides.Mesure.MemoryProbe` (sans drapeau, dossier seul, `=0`, ligne vide : pas de sonde ; drapeau, `=1` : sonde).
  Absente du Shipping (chaînes cherchées par `check-shipping-tools.py`). Scripts mis à jour : banc mémoire,
  `mesure/redim.sh`, `mesure/ecran-naturel.sh`, commande iOS de `ios.md`.
- **Banc mémoire** : avertissement `CrashReportClient` corrigé : il n'est plus signalé que s'il est lancé par le pid du jeu
  pendant la passe ou si ses arguments désignent le jeu ; un `CrashReportClient` d'un autre programme est noté « sans lien
  avec le jeu, ignoré ». Le rapport `.ips` du jeu daté de la passe reste signalé. Passes longues : relevés périodiques,
  `MallocStackLogging`, graphes mémoire, passe sans sonde, passe en jeu par scénario, exécutable du Shipping lu dans
  `Info.plist`.
- **Rejeu en boucle des scénarios** (`-StridesScenarioLoop[=n]`, outil hors Shipping) pour la passe en jeu.
- **`analyse.py --attribution`** : pentes par catégorie `footprint`, région `vmmap` et classe `heap`, courbes des relevés
  du système (donc aussi des passes sans sonde).
- **Vérifications** : paquet Development `builds/s1` lancé 75 s **sans aucune option** [P] : aucun CSV écrit (ni dans le
  dossier demandé ni dans `Saved/Mesure`), aucune ligne de la sonde au journal ; avec `-StridesMemProbe=1` : CSV écrit
  (passe en jeu). Rejeu en boucle [P] : 29 exécutions de `j4-prix-strides` dans un même processus, toutes identiques
  (arrivée, 16 points, 55 133 ms). **Matrice verte sur l'arbre de ce commit** (éditeur et paquets `builds/s1` reconstruits) :
  oracles du web à jour, autotest de l'analyse mémoire OK, ctest **23/23**, Automation `Strides` **84/84** (EXIT CODE 0,
  dont `Strides.Mesure.MemoryProbe` avec les 6 cas du drapeau), Shipping Mac **0 chaîne d'outils sur 35** (dont
  `StridesMemProbe`, `Strides sonde m`, `StridesScenarioLoop`, `rejeu en boucle`, présentes dans le témoin Development).
  Une attente « Waiting for ZenServer », franchie (0 blocage) ; pas de plantage `MassEntity` cette fois. Parité web :
  `git diff --quiet HEAD -- src public tests` vide.

### 6. Reste ouvert

- Fuite du RHI Metal : signalement au moteur ou contournement à décider (directeur technique, puis Julien si un changement
  de moteur est envisagé) ; mesure sur iPhone (M2, report de Julien).
- Mécanisme de rétention des drawables en Shipping (hors bassin d'autolibération) : à confirmer.
- Origine des blocs `non-object` (~0,5 Mo/min) en jeu : à confirmer par une passe en jeu sous `MallocStackLogging`.
- Débogueur audio du moteur (Development) : mécanisme à confirmer ; sans effet sur le Shipping.
