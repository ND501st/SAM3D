cmake_minimum_required(VERSION 3.20)
project(simcore VERSION 0.1.0 LANGUAGES CXX)

# simcore is header-only. This CMake file builds the tests and examples so the
# core can be developed and verified on any machine (PC, Mac, CI) without Unreal.

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(simcore INTERFACE)
target_include_directories(simcore INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/include)

option(SIMCORE_STRICT "Build with Unreal-like settings: no exceptions/RTTI, warnings as errors" ON)

function(simcore_configure_target tgt)
  target_link_libraries(${tgt} PRIVATE simcore)
  if(MSVC)
    # /MP: the test files compile side by side (one after another, a header change costs a long rebuild).
    target_compile_options(${tgt} PRIVATE /W4 /permissive- /utf-8 /MP /bigobj)
    if(SIMCORE_STRICT)
      target_compile_options(${tgt} PRIVATE /WX /GR-)
    endif()
  else()
    # Optional trailing struct fields (ControlDef::guard_id, ProcedureStep::wait_for...) have defaults and are
    # meant to be left out of brace-initializers, which -Wmissing-field-initializers (in -Wextra) would reject.
    target_compile_options(${tgt} PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wno-sign-conversion
                                          -Wno-missing-field-initializers)
    # GCC 13's -Wdangling-reference takes the loaders' loops over braced lists of std::make_pair("key", &member) for
    # references to temporaries (the pointers passed to make_pair); nothing dangles there, so it is off for GCC.
    if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_CXX_COMPILER_VERSION VERSION_GREATER_EQUAL 13)
      target_compile_options(${tgt} PRIVATE -Wno-dangling-reference)
    endif()
    if(SIMCORE_STRICT)
      target_compile_options(${tgt} PRIVATE -Werror -fno-rtti)
    endif()
  endif()
endfunction()

# Tests (the tiny test framework uses std::function, so exceptions stay on for tests,
# but simcore headers themselves never throw).
enable_testing()
add_executable(simcore_tests
  tests/test_main.cpp
  tests/test_geo_atmosphere.cpp
  tests/test_surface_weather.cpp
  tests/test_radar.cpp
  tests/test_engagement.cpp
  tests/test_procedures.cpp
  tests/test_equipment.cpp
  tests/test_console.cpp
  tests/test_scenario.cpp
  tests/test_rebuild.cpp
  tests/test_battery_recovery.cpp
  tests/test_engagement_model.cpp
  tests/test_kill_assessment.cpp
  tests/test_cabin.cpp
  tests/test_scopes.cpp
  tests/test_em_models.cpp
  tests/test_em_environment.cpp
  tests/test_em_data.cpp
  tests/test_em_scenarios.cpp
  tests/test_em_link.cpp
  tests/test_launcher.cpp
  tests/test_readiness.cpp
  tests/test_pu12.cpp
  tests/test_c2_sources.cpp
  tests/test_em_deception.cpp
  tests/test_em_replication.cpp
  tests/test_crew_seats.cpp
  tests/test_scope_feed.cpp
  tests/test_battery.cpp
  tests/test_battery_life.cpp
  tests/test_battery_mission.cpp
  tests/test_after_action.cpp
  tests/test_comms.cpp
  tests/test_voice_comms.cpp
  tests/test_fuel.cpp
  tests/test_vehicle_systems.cpp
  tests/test_checks.cpp
  tests/test_faults.cpp
  tests/test_orientation.cpp
  tests/test_radio_setup.cpp
  tests/test_threats.cpp
  tests/test_flight.cpp
  tests/test_crew.cpp
  tests/test_crew_body.cpp
  tests/test_crew_mobility.cpp
  tests/test_crew_voice.cpp
  tests/test_crew_talk.cpp
  tests/test_crew_training.cpp
  tests/test_crew_systems.cpp
  tests/test_pu12m_console.cpp
  tests/test_radio_sets.cpp
  tests/test_command_post.cpp
  tests/test_pu12m_battery.cpp
  tests/test_pu12m_cabin.cpp
  tests/test_battery_link.cpp
  tests/test_missions.cpp
  tests/test_tutorial.cpp
  tests/test_helper.cpp
  tests/test_em_guidance.cpp
  tests/test_em_threats.cpp
  tests/test_em_arm.cpp
  tests/test_arm_drill.cpp
  tests/test_emission_regime.cpp
  tests/test_ranges_history.cpp
  tests/test_instructor.cpp
  tests/test_air_war.cpp
  tests/test_aircraft_jamming.cpp
  tests/test_photography.cpp
  tests/test_packages_live.cpp
  tests/test_c2.cpp
  tests/test_c2_live.cpp
  tests/test_opportunity.cpp
  tests/test_hot_phase.cpp
  tests/test_routes.cpp
  tests/test_front_line.cpp
  tests/test_air_front.cpp
  tests/test_flights.cpp
  tests/test_levels.cpp
  tests/test_air_radio.cpp
  tests/test_perception.cpp
  tests/test_perception_em.cpp
  tests/test_reactions.cpp
  tests/test_dynamic_campaign.cpp
  tests/test_ground.cpp
  tests/test_landform.cpp
  tests/test_map_obstacles.cpp
  tests/test_map_leftovers.cpp
  tests/test_damage.cpp
  tests/test_mission_session.cpp
  tests/test_sorties.cpp
  tests/test_campaign_save.cpp
  tests/test_opening_march.cpp
  tests/test_orders_in_person.cpp
  tests/test_outcomes.cpp
  tests/test_comms_jamming.cpp
  tests/test_director.cpp
  tests/test_regiment.cpp
  tests/test_redeploy.cpp
  tests/test_picture_lost.cpp
  tests/test_logistics.cpp
  tests/test_review.cpp
  tests/test_signal_service.cpp
  tests/test_joined_replay.cpp
  tests/test_sustainment.cpp
  tests/test_weapons.cpp
  tests/test_air_combat.cpp
  tests/test_air_fight.cpp
  tests/test_own_air.cpp
  tests/test_command.cpp
  tests/test_scenery.cpp
  tests/test_world_map.cpp
  tests/test_light.cpp
  tests/test_night.cpp
  tests/test_country_map.cpp
  tests/test_ground_data.cpp
  tests/test_ground_combat.cpp
  tests/test_ground_war.cpp
  tests/test_ground_commanders.cpp
  tests/test_ground_picture.cpp
  tests/test_ground_air.cpp
  tests/test_ground_levels.cpp
  tests/test_ground_feed.cpp
  tests/test_ad_strategy.cpp
  tests/test_situation_map.cpp
  tests/test_campaign_situation.cpp
  tests/test_held_map.cpp
  tests/test_regiment_posts.cpp
  tests/test_order_limits.cpp
  tests/test_summing_up.cpp
  tests/test_anchors.cpp
  tests/test_nav.cpp
  tests/test_driving.cpp
  tests/test_fx_acoustics.cpp
  tests/test_fx_bridge.cpp
  tests/test_fx_contrails.cpp
  tests/test_fx_events.cpp
  tests/test_fx_explosions.cpp
  tests/test_fx_trajectories.cpp
  tests/test_munitions.cpp
  tests/test_map_meshes.cpp
  tests/test_map_dressing.cpp
  tests/test_bridge_span.cpp
  tests/test_ground_layers.cpp
  tests/test_clutter.cpp
  tests/test_plots.cpp
  tests/test_recipes.cpp
  tests/test_standing_crops.cpp
  tests/test_tree_tint.cpp
  tests/test_views.cpp)
simcore_configure_target(simcore_tests)
target_include_directories(simcore_tests PRIVATE examples)  # placeholder_vehicle.hpp
target_compile_definitions(simcore_tests PRIVATE SIMCORE_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../data")
add_test(NAME simcore_tests COMMAND simcore_tests)

# Header self-containment + "no exceptions" check: compile the umbrella header alone.
add_library(simcore_header_check OBJECT tests/header_check.cpp)
simcore_configure_target(simcore_header_check)
if(NOT MSVC AND SIMCORE_STRICT)
  target_compile_options(simcore_header_check PRIVATE -fno-exceptions)
endif()

add_executable(engagement_demo examples/engagement_demo.cpp)
simcore_configure_target(engagement_demo)

# Osa console session from the march to the debrief; also run as a test so CI checks the data file end to end.
add_executable(procedure_demo examples/procedure_demo.cpp)
simcore_configure_target(procedure_demo)
add_test(NAME procedure_demo COMMAND procedure_demo "${CMAKE_CURRENT_SOURCE_DIR}/../data/procedures/osa_ak.json")

# Play a scenario file headless and print the debrief; also run as a test on the practice scenario.
add_executable(battery_link_demo examples/battery_link_demo.cpp)
simcore_configure_target(battery_link_demo)
add_test(NAME battery_link_demo
         COMMAND battery_link_demo "${CMAKE_CURRENT_SOURCE_DIR}/../data/scenarios/battery_link_practice.json"
                 "${CMAKE_CURRENT_SOURCE_DIR}/../data" battery_link.acmi)

# A battery mission headless (roadmap 14): the regiment's task to «к бою готова» by its ready-by.
add_executable(mission_demo examples/mission_demo.cpp)
simcore_configure_target(mission_demo)
add_test(NAME mission_demo
         COMMAND mission_demo "${CMAKE_CURRENT_SOURCE_DIR}/../data/scenarios/pu12m_mission_cover.json"
                 "${CMAKE_CURRENT_SOURCE_DIR}/../data")
# The same with the Pact's air war on its clock (roadmap 15.2, 15.3): its package comes in live on the march.
add_test(NAME mission_demo_war
         COMMAND mission_demo "${CMAKE_CURRENT_SOURCE_DIR}/../data/scenarios/pu12m_mission_cover.json"
                 "${CMAKE_CURRENT_SOURCE_DIR}/../data" --war warsaw_pact 1 1)
# The task held through the whole day (15.2): the dusk and dawn packages, the regiment's tasking on its estimate.
add_test(NAME mission_demo_day
         COMMAND mission_demo "${CMAKE_CURRENT_SOURCE_DIR}/../data/scenarios/pu12m_mission_cover.json"
                 "${CMAKE_CURRENT_SOURCE_DIR}/../data" --war warsaw_pact 1 1 --hours 24)

add_executable(scenario_demo examples/scenario_demo.cpp)
simcore_configure_target(scenario_demo)
add_test(NAME scenario_demo
         COMMAND scenario_demo "${CMAKE_CURRENT_SOURCE_DIR}/../data/scenarios/osa_practice.json"
                 "${CMAKE_CURRENT_SOURCE_DIR}/../data" "${CMAKE_CURRENT_BINARY_DIR}/osa_practice.acmi")

# The same practice scenario with the Osa's radars driven by the EM layer (own_unit.em).
add_test(NAME scenario_demo_em
         COMMAND scenario_demo "${CMAKE_CURRENT_SOURCE_DIR}/../data/scenarios/osa_practice_em.json"
                 "${CMAKE_CURRENT_SOURCE_DIR}/../data" "${CMAKE_CURRENT_BINARY_DIR}/osa_practice_em.acmi")

# The crew's bodies posed at rest and at work, as JSON for tools/blender/render_crew_poses.py (roadmap 8.10); also run
# as a test so the body data, the cabin and the poses stay loadable together.
add_executable(crew_pose_dump examples/crew_pose_dump.cpp)
simcore_configure_target(crew_pose_dump)
add_test(NAME crew_pose_dump
         COMMAND crew_pose_dump "${CMAKE_CURRENT_SOURCE_DIR}/../data" "${CMAKE_CURRENT_BINARY_DIR}/crew_poses.json")

# Every mission played from every seat by a player who follows the helper, against the NPC crew (docs/crew/14_HELPER.md);
# writes docs/crew/generated/helper_coverage.md. Not a test: it takes minutes (test_helper.cpp checks a few).
add_executable(helper_coverage examples/helper_coverage.cpp)
simcore_configure_target(helper_coverage)

# A campaign's seat played headless as the game plays it (N, then Esc W), with the battery's and each launcher's moves
# checked (docs/PLAYTEST_PLAN.md). Not a test: a campaign day takes minutes.
add_executable(playtest examples/playtest.cpp)
simcore_configure_target(playtest)

# The crew scenarios at every skill tier over many seeds, tabulated (roadmap 8.12; not a test: it takes minutes).
add_executable(crew_balance examples/crew_balance.cpp)
simcore_configure_target(crew_balance)

# Each war's campaign headless over seeds: what came of the battery's mission (roadmap 16.5).
add_executable(mission_balance examples/mission_balance.cpp)
simcore_configure_target(mission_balance)

# Campaign diagnostics only. The player has no access to the combined stock and aircraft returns.
add_executable(supply_balance examples/supply_balance.cpp)
simcore_configure_target(supply_balance)
add_executable(ground_rotation examples/ground_rotation.cpp)
simcore_configure_target(ground_rotation)
add_executable(front_study examples/front_study.cpp)
simcore_configure_target(front_study)
add_executable(review_export examples/review_export.cpp)
simcore_configure_target(review_export)

# Electromagnetic layer MVP: radar, ESM, triangulation, jamming, C2 on a synthetic battlefield.
# Prints the timeline and the eleven MVP checks; also run as a test.
add_executable(em_demo examples/em_demo.cpp)
simcore_configure_target(em_demo)
add_test(NAME em_demo
         COMMAND em_demo "${CMAKE_CURRENT_SOURCE_DIR}/../data" "${CMAKE_CURRENT_BINARY_DIR}/em_demo.json"
                 "${CMAKE_CURRENT_BINARY_DIR}/em_demo.acmi")

# Scaling benchmark for the electromagnetic layer (not a test: timing depends on the machine).
add_executable(em_bench examples/em_bench.cpp)
simcore_configure_target(em_bench)

# The enemy air command over many seeds, every faction and two battery postures (roadmap A12,
# docs/air_war/09_BALANCE.md). Not a test: a table to read.
add_executable(air_war_balance examples/air_war_balance.cpp)
simcore_configure_target(air_war_balance)

add_executable(air_war_bench examples/air_war_bench.cpp)
simcore_configure_target(air_war_bench)
# What track F's fronts cost (docs/fronts/README.md, Efficiency): the air front's measure so far (F2.2).
add_executable(fronts_bench examples/fronts_bench.cpp)
simcore_configure_target(fronts_bench)
# Our fighters and our own fire: the exercise sweep against the 25% anchor (roadmap S1, docs/air_battle/08_OUR_FIGHTERS.md).
add_executable(own_air_balance examples/own_air_balance.cpp)
simcore_configure_target(own_air_balance)
# What the air battle costs a step, and what the levels of detail save (roadmap B12, docs/air_battle/02 5.4).
add_executable(air_battle_bench examples/air_battle_bench.cpp)
simcore_configure_target(air_battle_bench)
# What the pilots' perception costs per step (roadmap B3, docs/air_battle/03_PERCEPTION.md 5.7).
add_executable(perception_bench examples/perception_bench.cpp)
simcore_configure_target(perception_bench)
add_executable(aaa_bench examples/aaa_bench.cpp)
simcore_configure_target(aaa_bench)
# The live air fight, B8's beside roadmap S3's, and the far fight on and off (docs/air_battle/07_AIR_TO_AIR.md section 9).
add_executable(air_combat_bench examples/air_combat_bench.cpp)
simcore_configure_target(air_combat_bench)

# The enemy air command (docs/air_war/): a campaign against one adversary, its raids through the battery's sector played
# as generated scenarios by the NPC crew; prints the enemy staff's journal. Also run as a test on two days of the Pact,
# and of NATO on the whole nation's theatre with its raids on the Kesmark map's ground (the nation on the map, N6).
add_executable(air_war_demo examples/air_war_demo.cpp)
simcore_configure_target(air_war_demo)
add_test(NAME air_war_demo
         COMMAND air_war_demo warsaw_pact 2 "${CMAKE_CURRENT_SOURCE_DIR}/../data" "${CMAKE_CURRENT_BINARY_DIR}/air_war" 1)
add_test(NAME air_war_demo_nation
         COMMAND air_war_demo --theatre theatre_pannonia_nation.json nato 2 "${CMAKE_CURRENT_SOURCE_DIR}/../data"
                 "${CMAKE_CURRENT_BINARY_DIR}/air_war_nation" 1 maps/kesmark_range.json)

# The generated maps: a district's layout (data/maps/kesmark_range.json, docs/TEST_RANGE.md) and the whole country's
# (data/maps/pannonia.json, docs/COUNTRY_MAP.md), as JSON for tools/map_view.py; the country's also as routes over its
# roads, railways and pipelines with bridges cut.
add_executable(map_dump examples/map_dump.cpp)
simcore_configure_target(map_dump)
add_executable(country_dump examples/country_dump.cpp)
simcore_configure_target(country_dump)
add_test(NAME country_dump_route
         COMMAND country_dump "${CMAKE_CURRENT_SOURCE_DIR}/../data" maps/pannonia.json --route road 9 -1 68 12 b_ralje@rava)

# The route service against the map's data (roadmap G1.6): the anchors off the road net or cut off from it, listed; the
# graph's build and a sample of routes timed.
add_executable(nav_check examples/nav_check.cpp)
simcore_configure_target(nav_check)
add_test(NAME nav_check COMMAND nav_check "${CMAKE_CURRENT_SOURCE_DIR}/../data" 200)

# Roadmap R5, nothing under the map: the testbed's hour and every map mission's ten minutes, everything judged against
# the ground once a second (simcore/ground_check.hpp). The test plays the Kesmark range's test scenario two minutes.
add_executable(ground_check examples/ground_check.cpp)
simcore_configure_target(ground_check)
add_test(NAME ground_check COMMAND ground_check "${CMAKE_CURRENT_SOURCE_DIR}/../data" 120 scenarios/kesmark_range_test.json)
