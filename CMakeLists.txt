cmake_minimum_required(VERSION 3.22)
project(pizza-n-cheese VERSION 0.0.1 LANGUAGES C)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

if(MINGW)
    # Do not depend on the toolchain's runtime DLLs.
    add_link_options(-static-libgcc -static-libstdc++)
endif()

include(FetchContent)

# --- SDL3, downloaded and linked statically (same on every platform) ---
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
# SDL stops configuring without this X11 extension's headers: do without it.
if(UNIX AND NOT APPLE AND NOT ANDROID AND NOT EMSCRIPTEN
   AND NOT DEFINED SDL_X11_XSCRNSAVER)
    include(CheckIncludeFiles)
    check_include_files("X11/Xlib.h;X11/extensions/scrnsaver.h"
        PC_HAVE_SCRNSAVER_H)
    if(NOT PC_HAVE_SCRNSAVER_H)
        message(STATUS "No X11/extensions/scrnsaver.h: building without "
            "XScreenSaver support. Install libXScrnSaver-devel (Fedora, Void), "
            "libxss-dev (Debian, Ubuntu) or libxss (Arch) and delete the build "
            "directory to have it.")
        set(SDL_X11_XSCRNSAVER OFF CACHE BOOL "")
    endif()
endif()
FetchContent_Declare(SDL3
    GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
    GIT_TAG        release-3.4.22
    GIT_SHALLOW    TRUE
    SYSTEM          # no warnings from SDL headers under -pedantic
)
FetchContent_MakeAvailable(SDL3)

# --- SDL_mixer: only its built-in decoders, no external libraries ---
set(BUILD_SHARED_LIBS OFF)
set(SDLMIXER_VENDORED OFF CACHE BOOL "" FORCE)
foreach(option INSTALL TESTS EXAMPLES AIFF VOC AU GME MOD MIDI OPUS WAVPACK
               VORBIS_VORBISFILE FLAC_LIBFLAC MP3_MPG123)
    set(SDLMIXER_${option} OFF CACHE BOOL "" FORCE)
endforeach()
FetchContent_Declare(SDL3_mixer
    GIT_REPOSITORY https://github.com/libsdl-org/SDL_mixer.git
    GIT_TAG        release-3.2.6
    GIT_SUBMODULES "" # not last: CMake < 3.25 would take SYSTEM for a submodule
    GIT_SHALLOW    TRUE
    SYSTEM
)
FetchContent_MakeAvailable(SDL3_mixer)

# --- cglm (vector math), header-only use ---
FetchContent_Declare(cglm
    GIT_REPOSITORY https://github.com/recp/cglm.git
    GIT_TAG        v0.9.7
    GIT_SHALLOW    TRUE
    SOURCE_SUBDIR  headers-only # does not exist: skip building cglm's library
)
FetchContent_MakeAvailable(cglm)

# --- Gamepad mappings (zlib license), so pads have analog triggers ---
FetchContent_Declare(gamepad_db
    GIT_REPOSITORY https://github.com/mdqinc/SDL_GameControllerDB.git
    GIT_TAG        3fcd764d7663159540146fc2840e044938581c1e
    SOURCE_SUBDIR  data-only # does not exist: nothing to build
)
FetchContent_MakeAvailable(gamepad_db)

# --- Project code: C99, no GNU extensions ---
# Set after the dependencies so these do not apply to their sources.
set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

function(set_project_warnings target)
    if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(${target} PRIVATE -Wall -Wextra -pedantic)
    endif()
endfunction()

if(WIN32)
    # Windows 7 is the oldest supported version. Not applied to the
    # dependencies, which pick their own target.
    add_compile_definitions(_WIN32_WINNT=0x0601 WINVER=0x0601)
endif()

# Physics library, independent of SDL
option(PC_SIMD "Use SSE2 in the collision code when available" ON)

add_library(pc_physics STATIC
    src/physics/body.c
    src/physics/collision.c
    src/physics/contact.c
    src/physics/drive.c
    src/physics/ground.c
    src/physics/handling.c
    src/physics/integrate.c
    src/physics/manifold.c
    src/physics/pedals.c
    src/physics/polygon.c
    src/physics/response.c
    src/physics/solver.c
    src/physics/solver_point.c
    src/physics/terrain.c
    src/physics/timestep.c
    src/physics/tire.c
    src/physics/vehicle.c
    src/physics/vehicle_body.c
)
target_include_directories(pc_physics PUBLIC include)
target_include_directories(pc_physics SYSTEM PRIVATE ${cglm_SOURCE_DIR}/include)
if(NOT PC_SIMD)
    target_compile_definitions(pc_physics PRIVATE PC_NO_SIMD)
endif()
if(UNIX)
    target_link_libraries(pc_physics PUBLIC m)
endif()
set_project_warnings(pc_physics)

# Device-independent controls, used by the game and by SDL input
add_library(pc_controls STATIC src/input/controls.c)
target_include_directories(pc_controls PUBLIC include)
if(UNIX)
    target_link_libraries(pc_controls PUBLIC m)
endif()
set_project_warnings(pc_controls)

# Nodes, events and scenes, independent of SDL
add_library(pc_entity STATIC
    src/entity/event.c
    src/entity/node.c
    src/entity/node_pose.c
    src/entity/node_sort.c
    src/entity/stage.c
)
target_include_directories(pc_entity PUBLIC include)
if(UNIX)
    target_link_libraries(pc_entity PUBLIC m)
endif()
target_link_libraries(pc_entity PUBLIC pc_controls) # stage.h uses controls.h
set_project_warnings(pc_entity)

# Hardware and drawable layers: everything that talks to SDL. One library, as
# the two share each other's opaque types (src/hardware/sdl_internal.h).
add_library(pc_hardware STATIC
    src/drawable/font.c
    src/drawable/font_image.c
    src/drawable/image.c
    src/drawable/image_reduce.c
    src/drawable/shape.c
    src/drawable/sprite.c
    src/drawable/texture.c
    src/hardware/audio.c
    src/hardware/bindings.c
    src/hardware/bindings_file.c
    src/hardware/bindings_name.c
    src/hardware/bindings_press.c
    src/hardware/gamepad.c
    src/hardware/graphics.c
    src/hardware/graphics_draw.c
    src/hardware/graphics_text.c
    src/hardware/graphics_upright.c
    src/hardware/input.c
    src/hardware/keyboard.c
    src/hardware/listener.c
    src/hardware/system.c
    src/hardware/transform.c
    src/hardware/voice.c
    src/hardware/window.c
)
target_include_directories(pc_hardware PUBLIC include PRIVATE src/hardware)
target_link_libraries(pc_hardware
    PUBLIC pc_controls
    PRIVATE SDL3_mixer::SDL3_mixer SDL3::SDL3
)
set_project_warnings(pc_hardware)

# Demo simulation without SDL, shared with the tests
add_library(pc_game STATIC
    src/game/bake_blocks.c
    src/game/bake_bridge.c
    src/game/bake_decks.c
    src/game/bake_cull.c
    src/game/bake_ground.c
    src/game/bake_paint.c
    src/game/bake_lanes.c
    src/game/bake_marks.c
    src/game/bake_overview.c
    src/game/bake_roof.c
    src/game/bake_shade.c
    src/game/bake_shore.c
    src/game/bake_surface.c src/game/bake_runway.c
    src/game/bake_tiling.c
    src/game/bake_wear.c
    src/game/bake_weather.c
    src/game/building_looks.c
    src/game/building_view.c
    src/game/camera.c
    src/game/damage.c
    src/game/ground_at.c
    src/game/ground_cache.c
    src/game/level_bridges.c
    src/game/level_parse.c
    src/game/level_statement.c
    src/game/level_parked.c
    src/game/level_kind.c
    src/game/level_props.c
    src/game/level_shape.c
    src/game/noise.c
    src/game/walk_map.c src/game/walk_corner.c src/game/walk_cross.c
    src/game/walk_point.c src/game/walk_road.c src/game/walk_trace.c
    src/game/walk_turns.c src/game/walk_leg.c src/game/walk_room.c src/game/people_table.c src/game/people_frame.c
    src/game/people_step.c src/game/people_walk.c src/game/people_spawn.c
    src/game/people_threat.c src/game/people_flee.c src/game/people_fall.c
    src/game/people_push.c src/game/people_room.c src/game/people_apart.c
    src/game/people_beach.c src/game/people_bathe.c src/game/people_swim.c
    src/game/people_places.c src/game/people_way.c
    src/game/traffic_people.c src/game/traffic_crossing.c
    src/game/events.c src/game/event_route.c src/game/event_way.c
    src/game/offences.c src/game/wanted.c src/game/pursuit_route.c
    src/game/pursuit_drive.c src/game/pursuit_ram.c src/game/pursuit_sight.c
    src/game/pursuit_call.c
    src/game/event_chase.c src/game/event_drive.c src/game/siren_sound.c
    src/game/place_props.c
    src/game/place_rules.c
    src/game/road_bounds.c
    src/game/road_curve.c
    src/game/road_find.c
    src/game/road_tee.c
    src/game/road_lane.c
    src/game/shape_curve.c
    src/game/shore_find.c src/game/cover_find.c
    src/game/smoke.c
    src/game/smoke_emit.c
    src/game/cone_fall.c src/game/footprint_order.c
    src/game/sound_mix.c src/game/sound_table.c
    src/game/sound_shots.c src/game/sound_pairs.c src/game/tyre_voice.c
    src/game/seat_sound.c src/game/pizza_sound.c
    src/game/engine_sound.c src/game/traffic_sound.c
    src/game/tyre_sound.c src/game/crash_sound.c src/game/scrape_sound.c
    src/game/horn_sound.c src/game/water_sound.c src/game/sea_sound.c
    src/game/tracks.c
    src/game/spray_emit.c
    src/game/sink.c
    src/game/tracks_tyre.c
    src/game/tracks_lay.c
    src/game/tyre_slip.c
    src/game/tracks_vehicles.c
    src/game/wake.c
    src/game/wake_wave.c
    src/game/wake_hull.c src/game/boat_wakes.c
    src/game/water_bank.c
    src/game/water_places.c
    src/game/water_life.c
    src/game/traffic_conflict.c
    src/game/traffic_cross.c
    src/game/traffic_drive.c
    src/game/traffic_lights.c
    src/game/traffic_split.c
    src/game/traffic_map.c
    src/game/pass_side.c
    src/game/traffic_pass.c
    src/game/traffic_recover.c
    src/game/traffic_route.c
    src/game/traffic_sense.c
    src/game/traffic_track.c
    src/game/traffic_turn.c
    src/game/traffic_way.c
    src/game/traffic_yield.c
    src/game/boat_table.c src/game/boat_place.c src/game/boat_route.c
    src/game/boat_drive.c
    src/game/boat_sail.c src/game/boat_sense.c src/game/boat_hits.c
    src/game/boat_board.c
    src/game/level_routes.c
    src/game/world_level.c
    src/game/world_bodies.c
    src/game/world_buildings.c src/game/service.c
    src/game/world_services.c src/game/world_tow.c
    src/game/world_items.c src/game/level_items.c
    src/game/stop_door.c src/game/stop_find.c src/game/world_delivery.c src/game/delivery_orders.c
    src/game/delivery_hand.c src/game/delivery_toss.c src/game/beach_find.c
    src/game/mark_fade.c src/game/customers.c src/game/customer_act.c
    src/game/park_find.c
    src/game/delivery_round.c src/game/delivery_drive.c src/game/delivery_pay.c
    src/game/delivery_loss.c src/game/delivery_cook.c src/game/walker_block.c src/game/walker_step.c
    src/game/walker_seat.c src/game/walker_view.c src/game/walker_swap.c
    src/game/walker_door.c src/game/walker_sequence.c
    src/game/walker_round.c
    src/game/world_cells.c
    src/game/world_obstacles.c
    src/game/world_parked.c
    src/game/world_rails.c
    src/game/spans.c
    src/game/world_hits.c
    src/game/world_init.c
    src/game/world_input.c
    src/game/world_map.c
    src/game/world_step.c
    src/game/world_traffic.c src/game/world_water.c
    src/game/world_fall.c src/game/heights.c
    src/game/heights_load.c src/game/heights_fine.c
    src/game/land_cut.c
    src/game/van_table.c
    src/game/world_vehicle.c
)
target_link_libraries(pc_game PUBLIC pc_physics pc_controls)
set_project_warnings(pc_game)
# Per texel, or per pair of points, at load: too slow without optimization.
if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    set_source_files_properties(
        src/game/bake_ground.c src/game/bake_paint.c src/game/bake_tiling.c
        src/game/bake_weather.c src/game/road_find.c src/game/road_tee.c
        src/game/ground_at.c
        src/game/noise.c src/game/bake_lanes.c src/game/bake_roof.c
        src/game/bake_blocks.c src/game/bake_decks.c src/game/road_lane.c
        src/game/bake_bridge.c src/game/level_bridges.c
        src/game/bake_cull.c src/game/bake_overview.c
        src/game/bake_marks.c src/game/bake_wear.c
        src/game/bake_shore.c src/game/bake_surface.c src/game/bake_runway.c
        src/game/bake_shade.c
        src/game/shore_find.c src/game/cover_find.c
        src/game/traffic_conflict.c src/game/traffic_cross.c
        src/game/walk_map.c src/game/walk_corner.c src/game/walk_cross.c
        src/game/walk_point.c src/game/walk_road.c
        src/game/walk_trace.c src/game/walk_turns.c src/game/walk_leg.c
        src/game/walk_room.c src/game/people_beach.c
        PROPERTIES COMPILE_OPTIONS "$<$<CONFIG:Debug>:-O2>")
endif()

# The demo as a scene: ties the simulation to the drawable and entity layers
add_library(pc_demo STATIC
    src/game/vehicle_art.c
    src/game/vehicle_art_load.c
    src/game/building_art_load.c
    src/game/draw_block.c
    src/game/draw_buildings.c
    src/game/draw_damage.c
    src/game/draw_door.c
    src/game/door_art_load.c
    src/game/draw_lights.c src/game/draw_flat_posts.c
    src/game/draw_tall_posts.c src/game/draw_signal_head.c
    src/game/draw_post_faces.c src/game/draw_globe.c
    src/game/post_hidden.c src/game/prop_view.c
    src/game/draw_roof.c
    src/game/draw_rooftop.c
    src/game/draw_shadows.c
    src/game/draw_solids.c src/game/draw_crates.c src/game/draw_cones.c
    src/game/solid_art_load.c
    src/game/draw_smoke.c
    src/game/draw_tracks.c
    src/game/draw_hull.c
    src/game/draw_boats.c src/game/boat_art_load.c
    src/game/draw_strips.c
    src/game/draw_water.c
    src/game/draw_instrument.c src/game/draw_gauges.c src/game/draw_delivery.c src/game/delivery_art_load.c
    src/game/draw_counter.c src/game/draw_guide.c src/game/draw_wanted.c src/game/draw_toss.c
    src/game/draw_customers.c
    src/game/guide_clear.c
    src/game/draw_oven.c src/game/draw_signs.c
    src/game/minimap.c src/game/draw_dial_map.c
    src/game/instrument_art.c
    src/game/draw_solid.c
    src/game/draw_terrain.c
    src/game/draw_decks.c
    src/game/draw_piers.c
    src/game/place_posts.c
    src/game/draw_relief.c
    src/game/draw_seawalls.c
    src/game/relief_light.c
    src/game/draw_ramps.c
    src/game/draw_mound.c
    src/game/draw_trees.c src/game/draw_canopies.c
    src/game/draw_walls.c
    src/game/draw_world.c
    src/game/start_window.c
    src/game/start_bulbs.c
    src/game/start_compose.c
    src/game/start_draw.c
    src/game/ui_piece.c
    src/game/menu_items.c src/game/menu_input.c src/game/menu_layouts.c
    src/game/menu_lines.c src/game/menu_controls.c src/game/menu_rows.c
    src/game/menu_pads.c
    src/game/menu_click.c src/game/menu_options.c src/game/menu_pieces.c
    src/game/menu_compose.c src/game/menu_words.c src/game/menu_draw.c
    src/game/drive_scene.c
    src/game/drive_scene_bake.c
    src/game/drive_scene_load.c
    src/game/drive_scene_ground.c
    src/game/drive_scene_sound.c
    src/game/prop_art_load.c src/game/tall_art_load.c
    src/game/tree_art_load.c
    src/game/station_art_load.c src/game/draw_station.c
    src/game/draw_items.c
    src/game/person_art_load.c src/game/draw_people.c
    src/game/draw_people_shadows.c src/game/draw_walker.c src/game/draw_beacons.c
)
# The menu shows the version.
target_compile_definitions(pc_demo PRIVATE PC_VERSION="${PROJECT_VERSION}")
target_link_libraries(pc_demo PUBLIC pc_game pc_entity pc_hardware)
set_project_warnings(pc_demo)

# Game. app*.c hold main (SDL's main callbacks), so they are not in a library.
set(PC_DEFAULT_RENDERER gpu CACHE STRING "Renderer when not asked: cpu or gpu")
set_property(CACHE PC_DEFAULT_RENDERER PROPERTY STRINGS cpu gpu)
string(TOUPPER "${PC_DEFAULT_RENDERER}" default_renderer)

add_executable(${PROJECT_NAME}
    src/hardware/app.c
    src/hardware/app_counter.c
    src/hardware/app_arguments.c
    src/hardware/app_events.c
    src/hardware/app_buttons.c
    src/main.c
)
set_project_warnings(${PROJECT_NAME})
target_compile_definitions(${PROJECT_NAME} PRIVATE
    PC_DEFAULT_RENDERER=PC_RENDERER_${default_renderer})
target_link_libraries(${PROJECT_NAME} PRIVATE
    pc_demo SDL3::SDL3)

if(EMSCRIPTEN)
    # A .html page; the assets are packed into it at link time, at /assets.
    include(cmake/web-assets.cmake)
    list_web_assets(web_assets ${PROJECT_SOURCE_DIR}/assets
        ${PROJECT_SOURCE_DIR}/src/game/building_looks.c)
    set_target_properties(${PROJECT_NAME} PROPERTIES SUFFIX .html)
    target_link_options(${PROJECT_NAME} PRIVATE
        -sALLOW_MEMORY_GROWTH
        # The ground takes some 100 MB, and a step of the world more stack
        # than the 64 KB Emscripten gives.
        -sINITIAL_MEMORY=256MB
        -sSTACK_SIZE=1MB
        ${web_assets}
        # The tab's title, with the signature.
        "SHELL:--pre-js ${PROJECT_SOURCE_DIR}/cmake/web-title.js"
        "SHELL:--preload-file ${gamepad_db_SOURCE_DIR}/gamecontrollerdb.txt@/assets/gamecontrollerdb.txt"
        "SHELL:--preload-file ${gamepad_db_SOURCE_DIR}/LICENSE@/assets/gamecontrollerdb.LICENSE"
    )
else()
    add_custom_target(assets ALL
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${PROJECT_SOURCE_DIR}/assets
            $<TARGET_FILE_DIR:${PROJECT_NAME}>/assets
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${gamepad_db_SOURCE_DIR}/gamecontrollerdb.txt
            $<TARGET_FILE_DIR:${PROJECT_NAME}>/assets
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${gamepad_db_SOURCE_DIR}/LICENSE
            $<TARGET_FILE_DIR:${PROJECT_NAME}>/assets/gamecontrollerdb.LICENSE
    )
endif()

# --- Tests ---
include(CTest)
if(BUILD_TESTING AND NOT EMSCRIPTEN)
    function(add_project_test name)
        add_executable(test_${name} tests/test_${name}.c)
        target_link_libraries(test_${name} PRIVATE ${ARGN})
        set_project_warnings(test_${name})
        add_test(NAME ${name} COMMAND test_${name})
    endfunction()

    foreach(name physics trace controls terrain bodies contacts ground
                 vehicle_body buildings damage smoke ground_cache shore water
                 bridges heights sink tracks wake water_sprites services van solids)
        add_project_test(${name} pc_game)
    endforeach()
    target_include_directories(test_services PRIVATE src/game)
    target_include_directories(test_van PRIVATE src/game)
    foreach(name node event stage)
        add_project_test(${name} pc_entity)
    endforeach()
    foreach(name transform listener draw)
        add_project_test(${name} pc_hardware)
    endforeach()
    target_link_libraries(test_listener PRIVATE SDL3::Headers)
    add_executable(test_arguments
        tests/test_arguments.c src/hardware/app_arguments.c)
    target_include_directories(test_arguments PRIVATE include src/hardware)
    set_project_warnings(test_arguments)
    add_test(NAME arguments COMMAND test_arguments)
    add_executable(test_buttons tests/test_buttons.c src/hardware/app_buttons.c)
    target_include_directories(test_buttons PRIVATE include src/hardware)
    target_link_libraries(test_buttons PRIVATE pc_entity pc_hardware
        SDL3::Headers)
    set_project_warnings(test_buttons)
    add_test(NAME buttons COMMAND test_buttons)
    add_project_test(bindings pc_hardware)
    target_include_directories(test_bindings PRIVATE src/hardware)
    target_link_libraries(test_bindings PRIVATE SDL3::Headers)
    add_project_test(scene pc_demo)
    target_include_directories(test_scene PRIVATE src/game)
    # It loads the pictures, and draws places of the tests' city: a folder of
    # its own, as assets are sought next to the program.
    add_custom_target(city_assets
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${PROJECT_SOURCE_DIR}/assets ${PROJECT_BINARY_DIR}/city/assets
        COMMAND ${CMAKE_COMMAND} -E copy
            ${PROJECT_SOURCE_DIR}/tests/city.txt
            ${PROJECT_BINARY_DIR}/city/assets/level.txt)
    set_target_properties(test_scene PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/city)
    add_dependencies(test_scene city_assets)
    add_project_test(level pc_game)
    target_compile_definitions(test_level PRIVATE
        PC_LEVEL_FILE="${PROJECT_SOURCE_DIR}/tests/city.txt")
    target_include_directories(test_level PRIVATE src/game)
    foreach(name traffic traffic_map junctions recover props)
        add_project_test(${name} pc_game)
        target_compile_definitions(test_${name} PRIVATE
            PC_LEVEL_FILE="${PROJECT_SOURCE_DIR}/tests/city.txt")
    endforeach()
    # The others above keep a small city to test on; this one, what ships.
    add_project_test(delivery pc_game)
    target_include_directories(test_delivery PRIVATE src/game)
    target_compile_definitions(test_delivery PRIVATE
        PC_MAP_FILE="${PROJECT_SOURCE_DIR}/assets/level.txt")
    add_project_test(walker pc_game)
    target_include_directories(test_walker PRIVATE src/game)
    target_compile_definitions(test_walker PRIVATE
        PC_MAP_FILE="${PROJECT_SOURCE_DIR}/assets/level.txt")
    add_project_test(map pc_game)
    target_compile_definitions(test_map PRIVATE
        PC_MAP_FILE="${PROJECT_SOURCE_DIR}/assets/level.txt")
    add_project_test(boats pc_game)
    target_include_directories(test_boats PRIVATE src/game)
    target_compile_definitions(test_boats PRIVATE
        PC_MAP_FILE="${PROJECT_SOURCE_DIR}/assets/level.txt")
    add_project_test(relief pc_game)
    target_include_directories(test_relief PRIVATE src/game)
    target_compile_definitions(test_relief PRIVATE
        PC_MAP_FILE="${PROJECT_SOURCE_DIR}/assets/level.txt")
    add_project_test(decks pc_demo)
    target_include_directories(test_decks PRIVATE src/game)
    add_dependencies(test_decks assets)
    add_project_test(input pc_demo)
    target_include_directories(test_input PRIVATE src/game)
    add_dependencies(test_input assets)
    add_project_test(start pc_demo)
    add_dependencies(test_start city_assets)
    target_include_directories(test_start PRIVATE src/game)
    set_target_properties(test_start PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/city)
    add_project_test(menu pc_demo)
    add_dependencies(test_menu city_assets)
    target_include_directories(test_menu PRIVATE src/game)
    set_target_properties(test_menu PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/city)
    add_project_test(vehicle_sound pc_game)
    target_include_directories(test_vehicle_sound PRIVATE src/game)
    target_compile_definitions(test_vehicle_sound PRIVATE
        PC_LEVEL_FILE="${PROJECT_SOURCE_DIR}/tests/city.txt"
        PC_SOUND_DIR="${PROJECT_SOURCE_DIR}/assets/sounds")
    add_project_test(limits pc_game)
    target_include_directories(test_limits PRIVATE src/game)
    target_include_directories(test_bridges PRIVATE src/game)
    add_project_test(road pc_game)
    foreach(name walk_map people flee crossings events wanted items)
        add_project_test(${name} pc_game)
        target_include_directories(test_${name} PRIVATE src/game)
        target_compile_definitions(test_${name} PRIVATE
            PC_LEVEL_FILE="${PROJECT_SOURCE_DIR}/tests/city.txt"
            PC_MAP_FILE="${PROJECT_SOURCE_DIR}/assets/level.txt")
    endforeach()
    add_project_test(bake pc_game)
endif()
