# Cœur Strides en C++ standard (20, comme Unreal) (règles de jeu portées du jeu web), compilé seul pour les tests hors moteur ; les mêmes
# sources SONT celles du module Unreal StridesGrandTour/Source/StridesCore (une seule copie). Usage :
#   cmake -S unreal/core -B build/core && cmake --build build/core && ctest --test-dir build/core --output-on-failure
cmake_minimum_required(VERSION 3.20)
project(StridesCore CXX)
set(CMAKE_CXX_STANDARD 20)  # comme Unreal 5.3+ (le code reste compatible C++17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CORE ${CMAKE_CURRENT_SOURCE_DIR}/../StridesGrandTour/Source/StridesCore)
add_library(strides_core ${CORE}/Private/JumpModel.cpp ${CORE}/Private/CsoRide.cpp ${CORE}/Private/CsoCourse.cpp ${CORE}/Private/CsoHorse.cpp ${CORE}/Private/CsoFences.cpp ${CORE}/Private/LimbContact.cpp ${CORE}/Private/CsoRun.cpp ${CORE}/Private/CsoHud.cpp ${CORE}/Private/CsoCamera.cpp ${CORE}/Private/CsoInput.cpp ${CORE}/Private/CourseAids.cpp ${CORE}/Private/Text.cpp ${CORE}/Private/SaveGame.cpp ${CORE}/Private/CoursePlan.cpp ${CORE}/Private/CsoEntry.cpp ${CORE}/Private/Ranking.cpp ${CORE}/Private/CsoAudio.cpp ${CORE}/Private/HorseCoat.cpp)
target_include_directories(strides_core PUBLIC ${CORE}/Public)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(strides_core PRIVATE -Wall -Wextra -Wpedantic)
endif()
enable_testing()
add_executable(strides_core_tests tests/test_core.cpp)
target_link_libraries(strides_core_tests strides_core)
# Arguments : oracles exportés du JS, puis données lues par le jeu (Content/Data) pour tester le chemin du jeu.
# Jalon J2 : contacts des membres avec les barres (StridesCore/LimbContact, limbContact.js et pjlHorse.js _limbContacts),
# bancs « limb » (limb_contact.json) et « fences » (scénarios j2-* : pose des membres relevée dans le jeu web, canal lb).
add_test(NAME oracles COMMAND strides_core_tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/oracles ${CMAKE_CURRENT_SOURCE_DIR}/../StridesGrandTour/Content/Data)
# Essai de monte, voie A, étape 4 : règles de monte du web (src/entities/human/anim.js, human.js) portées en C++
# (StridesCore/RiderRules), prouvées contre l'oracle O2 (tests/oracles/monte) ; banc de coût strides_monte_bench (hors
# ctest, à compiler en Release : cmake -DCMAKE_BUILD_TYPE=Release).
target_sources(strides_core PRIVATE ${CORE}/Private/RiderRules.cpp)
add_executable(strides_monte_tests tests/test_monte.cpp)
target_link_libraries(strides_monte_tests strides_core)
add_test(NAME monte COMMAND strides_monte_tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/oracles/monte ${CMAKE_CURRENT_SOURCE_DIR}/../StridesGrandTour/Content/Data)
add_executable(strides_monte_bench tests/bench_monte.cpp)
target_link_libraries(strides_monte_bench strides_core)
# Essai de monte, voie A, étape 5 : sellerie du cheval WildMesh (src/entities/pjlHorse.js, pjl/view.js) portée en C++
# (StridesCore/HorseTack), contre l'oracle O1 (ctest « monte-cheval ») ; cheval posé dans Unreal : Strides.Parite.HorseSeat.
target_sources(strides_core PRIVATE ${CORE}/Private/HorseTack.cpp)
# Étape M3 : phase de foulée lue par le cavalier (calage des clips, pjlHorse.js), StridesCore/HorsePhase, même ctest.
target_sources(strides_core PRIVATE ${CORE}/Private/HorsePhase.cpp)
add_executable(strides_horse_tack_tests tests/test_horse_tack.cpp)
target_link_libraries(strides_horse_tack_tests strides_core)
add_test(NAME monte-cheval COMMAND strides_horse_tack_tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/oracles/monte ${CMAKE_CURRENT_SOURCE_DIR}/../StridesGrandTour/Content/Data)
# Essai de monte, voie A, étape 6 : cavalière Unreal montée par les règles (StridesCore/RiderPose : lecture des données,
# chaîne cheval → entrées → règle avec le retard d'une image du web, pose dans S pour le reciblage), contre O2 rider_f
# (ctest « monte-cavaliere ») ; dans le moteur : Strides.Parite.RiderRules.
target_sources(strides_core PRIVATE ${CORE}/Private/RiderPose.cpp)
add_executable(strides_rider_pose_tests tests/test_rider_pose.cpp)
target_link_libraries(strides_rider_pose_tests strides_core)
add_test(NAME monte-cavaliere COMMAND strides_rider_pose_tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/oracles/monte ${CMAKE_CURRENT_SOURCE_DIR}/../StridesGrandTour/Content/Data)
# Essai de monte, voie A, étape 7 : statistiques du mode de mesure du coût (-StridesShots=perf : médiane, 95e centile,
# dispersion des médianes entre passes), StridesCore/PerfStats ; ctest « perf ».
target_sources(strides_core PRIVATE ${CORE}/Private/PerfStats.cpp)
add_executable(strides_perf_tests tests/test_perf_stats.cpp)
target_link_libraries(strides_perf_tests strides_core)
add_test(NAME perf COMMAND strides_perf_tests)
# Essai de monte, voie A, étape M2 : clips miroir du cheval WildMesh (pjl/asset.js bakeMirror) et main au galop
# (horse/anim.js, pjl/view.js) portés en C++ (StridesCore/HorseMirror), contre l'oracle miroir exporté du jeu web
# (tests/oracles/monte/miroir, scripts/unreal/export-horse-mirror.mjs) et O1 (ctest « monte-miroir ») ; dans le moteur :
# Strides.Parite.HorseMirror.
target_sources(strides_core PRIVATE ${CORE}/Private/HorseMirror.cpp)
add_executable(strides_horse_mirror_tests tests/test_horse_mirror.cpp)
target_link_libraries(strides_horse_mirror_tests strides_core)
add_test(NAME monte-miroir COMMAND strides_horse_mirror_tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/oracles/monte ${CMAKE_CURRENT_SOURCE_DIR}/../StridesGrandTour/Content/Data)
# Étape S1 (sellerie complète) : étriers, étrivières et rênes du cheval WildMesh (pjlHorse.js Strap, _straps ; horse.js
# _stirrupsFollow) portés en C++ (StridesCore/HorseStraps), contre l'oracle sellerie/ exporté du jeu web
# (scripts/unreal/export-rider-rules.mjs --sellerie) et O1 (ctest « monte-sellerie ») ; dans le moteur :
# Strides.Parite.HorseTackMesh.
target_sources(strides_core PRIVATE ${CORE}/Private/HorseStraps.cpp)
add_executable(strides_horse_straps_tests tests/test_horse_straps.cpp)
target_link_libraries(strides_horse_straps_tests strides_core)
add_test(NAME monte-sellerie COMMAND strides_horse_straps_tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/oracles/monte ${CMAKE_CURRENT_SOURCE_DIR}/../StridesGrandTour/Content/Data)
# Étape S4 (inclinaison en virage, corps et horloge du saut) : vue du cheval WildMesh (pjl/view.js update, pjlHorse.js
# _snapshot, _jumpTime, _pushContact, _barNeed, _limbTuck, _barClear ; horse/anim.js : allure, main, phase) portée en C++
# (StridesCore/HorseView), contre l'oracle vue/ exporté du jeu web (scripts/unreal/export-rider-rules.mjs --vue)
# (ctest « monte-vue ») ; dans le moteur : Strides.Parite.HorseView.
target_sources(strides_core PRIVATE ${CORE}/Private/HorseView.cpp)
add_executable(strides_horse_view_tests tests/test_horse_view.cpp)
target_link_libraries(strides_horse_view_tests strides_core)
add_test(NAME monte-vue COMMAND strides_horse_view_tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/oracles/monte ${CMAKE_CURRENT_SOURCE_DIR}/../StridesGrandTour/Content/Data)
# Jalon J1 (correction après contrôle) : collisions du monde (src/world/colliders.js, clôture de la carrière du Pôle,
# ailes des obstacles, résolution du cheval de horse.js) portées en C++ (StridesCore/Colliders), contre l'oracle
# tests/oracles/colliders.json (scripts/unreal/export-colliders.mjs) ; ctest « colliders ».
target_sources(strides_core PRIVATE ${CORE}/Private/Colliders.cpp)
add_executable(strides_colliders_tests tests/test_colliders.cpp)
target_link_libraries(strides_colliders_tests strides_core)
add_test(NAME colliders COMMAND strides_colliders_tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/oracles)
# Jalon J1 (2e correction) : guidage qui contourne obstacles, ailes et lice (StridesCore/CsoGuide, choix du portage) ;
# ctest « guidage » sur la carrière et les obstacles de l'oracle colliders.json.
target_sources(strides_core PRIVATE ${CORE}/Private/CsoGuide.cpp)
add_executable(strides_guide_tests tests/test_guide.cpp)
target_link_libraries(strides_guide_tests strides_core)
add_test(NAME guidage COMMAND strides_guide_tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/oracles)
# J1b (contrôle adverse) : recalage de la position d'une fenêtre plein écran connue de l'interface (StridesCore/WindowFit,
# choix du portage : premier clic sur les cartes en paquet Mac) ; ctest « fenetre ».
target_sources(strides_core PRIVATE ${CORE}/Private/WindowFit.cpp)
add_executable(strides_window_fit_tests tests/test_window_fit.cpp)
target_link_libraries(strides_window_fit_tests strides_core)
add_test(NAME fenetre COMMAND strides_window_fit_tests)
# Jalon J2c (lot J2-D) : entraînement à l'abord au paddock du Pôle (StridesCore/CsoTraining, activité cso_warmup du web)
# contre l'oracle tests/oracles/cso_training.json (scripts/unreal/export-cso-training.mjs) ; ctest « entrainement ».
target_sources(strides_core PRIVATE ${CORE}/Private/CsoTraining.cpp)
add_executable(strides_training_tests tests/test_training.cpp)
target_link_libraries(strides_training_tests strides_core)
add_test(NAME entrainement COMMAND strides_training_tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/oracles ${CMAKE_CURRENT_SOURCE_DIR}/../StridesGrandTour/Content/Data)
# Jalon J3 (monde vivant de Deauville) : circulation (Car), passants (WalkAI, séparation d'Ambient) et mini-carte
# (Minimap.draw) du web portés en C++ (StridesCore/WorldLife, StridesCore/Minimap), contre l'oracle relevé dans le jeu web
# en cours d'exécution (tests/oracles/monde_vivant.json, scripts/unreal/export-monde-vivant.mjs), données lues dans
# Content/Data/world_ambient.json comme le jeu ; ctest « monde-vivant ».
target_sources(strides_core PRIVATE ${CORE}/Private/WorldLife.cpp ${CORE}/Private/Minimap.cpp)
add_executable(strides_monde_vivant_tests tests/test_monde_vivant.cpp)
target_link_libraries(strides_monde_vivant_tests strides_core)
add_test(NAME monde-vivant COMMAND strides_monde_vivant_tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/oracles ${CMAKE_CURRENT_SOURCE_DIR}/../StridesGrandTour/Content/Data)
# Jalon J3, correction après contrôle adverse : missions de l'histoire du web (StridesCore/Career : storyAvailable,
# refreshOffers avec verrou de palier, accept, complete, reputationTier) et itinéraires relevés dans les étapes du web,
# contre l'oracle calculé par la vraie MissionManager du web (tests/oracles/story_missions.json,
# scripts/unreal/export-missions.mjs) ; données lues dans Content/Data/story_missions.json comme le jeu ; ctest « carriere ».
target_sources(strides_core PRIVATE ${CORE}/Private/Career.cpp ${CORE}/Private/Collectibles.cpp)
add_executable(strides_carriere_tests tests/test_carriere.cpp)
target_link_libraries(strides_carriere_tests strides_core)
add_test(NAME carriere COMMAND strides_carriere_tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/oracles ${CMAKE_CURRENT_SOURCE_DIR}/../StridesGrandTour/Content/Data)
# Jalon J3-C (monde vivant de Deauville) : heure du jeu, météo, marées et soleil du web (weather.js, sun.js, game.js:1448)
# portés en C++ (StridesCore/WorldClock), contre l'oracle calculé par les modules du web (tests/oracles/meteo.json,
# scripts/unreal/export-meteo.mjs) ; ctest « meteo ».
target_sources(strides_core PRIVATE ${CORE}/Private/WorldClock.cpp)
add_executable(strides_meteo_tests tests/test_meteo.cpp)
target_link_libraries(strides_meteo_tests strides_core)
add_test(NAME meteo COMMAND strides_meteo_tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/oracles)
# Jalon J3b : véhicules conduisibles du web (src/entities/truckPhysics.js TruckSim, vehicle.js / truck.js : portière,
# collision) portés en C++ (StridesCore/Vehicle), contre l'oracle calculé par la vraie TruckSim du web
# (tests/oracles/vehicles.json, scripts/unreal/export-vehicules.mjs) ; données lues dans Content/Data/vehicles.json ;
# ctest « vehicules ».
target_sources(strides_core PRIVATE ${CORE}/Private/Vehicle.cpp)
add_executable(strides_vehicules_tests tests/test_vehicules.cpp)
target_link_libraries(strides_vehicules_tests strides_core)
add_test(NAME vehicules COMMAND strides_vehicules_tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/oracles ${CMAKE_CURRENT_SOURCE_DIR}/../StridesGrandTour/Content/Data)
# Lot M4 (mesure, sans correction) : P1 « voiture qui avance seule après un passage en R » : frein moteur signé par le
# rapport et non par le sens de la vitesse ; portage = web (tests/oracles/vehicule_sens.json, scripts/unreal/mesure/
# vehicule-sens.mjs) ; ctest « vehicules_sens » (caractérise l'état actuel ; à inverser avec la correction).
add_executable(strides_vehicule_sens_tests tests/test_vehicule_sens.cpp)
target_link_libraries(strides_vehicule_sens_tests strides_core)
add_test(NAME vehicules_sens COMMAND strides_vehicule_sens_tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/oracles ${CMAKE_CURRENT_SOURCE_DIR}/../StridesGrandTour/Content/Data)
# Jalon J3b : ciel de nuit et pluie du web (sky.js étoiles et nightFactor, rain.js) portés en C++ (StridesCore/NightSky) ;
# ctest « ciel ».
target_sources(strides_core PRIVATE ${CORE}/Private/NightSky.cpp)
add_executable(strides_ciel_tests tests/test_ciel.cpp)
target_link_libraries(strides_ciel_tests strides_core)
add_test(NAME ciel COMMAND strides_ciel_tests)
# Jalon J4 : épreuves des missions cross (courseSteps « xc ») et derby (raceSteps) et concurrents simulés du Grand Prix de
# Paris (parisGP.js) portés en C++ (StridesCore/Epreuves), contre l'oracle produit par la vraie MissionManager du web dans
# une partie factice (tests/oracles/epreuves.json, scripts/unreal/export-epreuves.mjs) ; données lues dans
# Content/Data/mission_events.json comme le jeu ; ctest « epreuves ».
target_sources(strides_core PRIVATE ${CORE}/Private/Epreuves.cpp)
add_executable(strides_epreuves_tests tests/test_epreuves.cpp)
target_link_libraries(strides_epreuves_tests strides_core)
add_test(NAME epreuves COMMAND strides_epreuves_tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/oracles ${CMAKE_CURRENT_SOURCE_DIR}/../StridesGrandTour/Content/Data)
# Jalon J4 (correction après contrôle adverse) : Grand Prix de Paris Indoor (PARIS_MISSION de parisGP.js : trajet par
# l'A13, accréditation, échauffement, Sprint, présentation, Grand Prix, barrage, podium) porté en C++ (StridesCore/Paris),
# contre l'oracle de la vraie MissionManager du web dans une partie factice (tests/oracles/paris_gp.json,
# scripts/unreal/export-paris.mjs) ; données lues dans Content/Data/paris_gp.json comme le jeu ; ctest « paris ».
target_sources(strides_core PRIVATE ${CORE}/Private/Paris.cpp)
add_executable(strides_paris_tests tests/test_paris.cpp)
target_link_libraries(strides_paris_tests strides_core)
add_test(NAME paris COMMAND strides_paris_tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/oracles ${CMAKE_CURRENT_SOURCE_DIR}/../StridesGrandTour/Content/Data)
# Jalon J4-D : défis à conditions fixes du web (challenge.js : makeResult, compareResults, recordResult, resultLine)
# portés en C++ (StridesCore/Challenge), contre l'oracle du vrai module (tests/oracles/defis.json,
# scripts/unreal/export-defis.mjs) ; données lues dans Content/Data/challenges.json ; ctest « defis ».
target_sources(strides_core PRIVATE ${CORE}/Private/Challenge.cpp)
add_executable(strides_defis_tests tests/test_defis.cpp)
target_link_libraries(strides_defis_tests strides_core)
add_test(NAME defis COMMAND strides_defis_tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/oracles ${CMAKE_CURRENT_SOURCE_DIR}/../StridesGrandTour/Content/Data)
# Étape A (animations du personnage) : marche et course à pied du web (src/entities/human/anim.js, pose « walk » :
# locomotion, lockFoot, plantFoot, lissage) portées en C++ (StridesCore/HumanLocomotion), contre l'oracle tests/oracles/marche
# (scripts/unreal/export-human-locomotion.mjs) ; ctest « marche » ; dans le moteur : Strides.Rider.Marche.
target_sources(strides_core PRIVATE ${CORE}/Private/HumanLocomotion.cpp)
add_executable(strides_marche_tests tests/test_marche.cpp)
target_link_libraries(strides_marche_tests strides_core)
add_test(NAME marche COMMAND strides_marche_tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/oracles ${CMAKE_CURRENT_SOURCE_DIR}/../StridesGrandTour/Content/Data)
# Lot M3 (scénario J4 déterministe) : format des scénarios (StridesCore/Scenario : lecture, écriture stable, entrées par
# image, état final à égalité stricte pour le cœur et à tolérance pour la physique, détecteur « cheval contre un obstacle ») ;
# scénarios du jeu lus dans Content/Data/scenarios ; ctest « scenario » ; dans le moteur : Strides.Scenario.Runner*.
target_sources(strides_core PRIVATE ${CORE}/Private/Scenario.cpp)
add_executable(strides_scenario_tests tests/test_scenario.cpp)
target_link_libraries(strides_scenario_tests strides_core)
add_test(NAME scenario COMMAND strides_scenario_tests ${CMAKE_CURRENT_SOURCE_DIR}/../StridesGrandTour/Content/Data)
# Semaine 3, lot T2 (essai hybride text-first) : textes fixes de l'écran titre en source texte (Content/Data/title_screen.json),
# validés par StridesCore/TitleScreen (le même code sert au commandlet StridesTitleData qui génère la DataTable
# Content/Generated/DT_TitleScreen, et au contrôle au chargement dans le jeu) ; identité avec les valeurs d'avant le lot et
# refus lisible de 14 données invalides : ctest « titre » ; dans le moteur : Strides.Donnees.TitreEcran*.
target_sources(strides_core PRIVATE ${CORE}/Private/TitleScreen.cpp)
add_executable(strides_titre_tests tests/test_titre.cpp)
target_link_libraries(strides_titre_tests strides_core)
add_test(NAME titre COMMAND strides_titre_tests ${CMAKE_CURRENT_SOURCE_DIR}/../StridesGrandTour/Content/Data)
