cmake_minimum_required(VERSION 3.22)
project(pizza-n-cheese VERSION 0.1.0 LANGUAGES C)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

if(MINGW)
    # Do not depend on the toolchain's runtime DLLs.
    add_link_options(-static-libgcc -static-libstdc++)
endif()

# --- Allegro 5, downloaded and built from source ---
include(FetchContent)

set(WANT_DOCS OFF CACHE BOOL "" FORCE)
set(WANT_DOCS_HTML OFF CACHE BOOL "" FORCE)
set(WANT_DOCS_MAN OFF CACHE BOOL "" FORCE)
set(WANT_EXAMPLES OFF CACHE BOOL "" FORCE)
set(WANT_DEMO OFF CACHE BOOL "" FORCE)
set(WANT_TESTS OFF CACHE BOOL "" FORCE)
# Allow Allegro's older cmake_minimum_required on CMake 4.x
set(CMAKE_POLICY_VERSION_MINIMUM 3.5)

FetchContent_Declare(allegro5
    GIT_REPOSITORY https://github.com/liballeg/allegro5.git
    GIT_TAG        5.2.11.3
    GIT_SHALLOW    TRUE
    SYSTEM          # no warnings from Allegro headers under -pedantic
)
FetchContent_MakeAvailable(allegro5)

# Allegro 5.2.11 leaves its bare source dir in this property, which newer
# CMake rejects at generate time. Replace it with the two real include dirs.
set_property(TARGET allegro PROPERTY INTERFACE_INCLUDE_DIRECTORIES
    "$<BUILD_INTERFACE:${allegro5_SOURCE_DIR}/include>"
    "$<BUILD_INTERFACE:${allegro5_BINARY_DIR}/include>"
)

if(WIN32)
    # Allegro only sets this in its own directory scope.
    get_directory_property(allegro_has_xinput
        DIRECTORY ${allegro5_SOURCE_DIR} DEFINITION ALLEGRO_CFG_XINPUT)
    if(NOT allegro_has_xinput)
        message(WARNING "Allegro was configured without XInput (xinput.h or "
            "its library not found): joysticks work through DirectInput only")
    endif()
endif()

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
    # Windows 7 is the oldest supported version. Not applied to Allegro, which
    # sets its own (older) target in each source file.
    add_compile_definitions(_WIN32_WINNT=0x0601 WINVER=0x0601)
endif()

# Physics library, independent of Allegro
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

# Game logic without Allegro, shared with the tests
add_library(pc_game STATIC
    src/game/camera.c
    src/game/controls.c
    src/game/world_init.c
    src/game/world_map.c
    src/game/world_step.c
)
target_link_libraries(pc_game PUBLIC pc_physics)
set_project_warnings(pc_game)

# Game
add_executable(${PROJECT_NAME}
    src/game/input.c
    src/game/render.c
    src/main.c
)
set_project_warnings(${PROJECT_NAME})

target_link_libraries(${PROJECT_NAME} PRIVATE pc_game allegro)

# The game needs these; none depends on an external library on Windows.
foreach(addon main image primitives)
    if(NOT TARGET allegro_${addon})
        message(FATAL_ERROR "Allegro addon '${addon}' is disabled: "
            "install its system development package (see README.md)")
    endif()
    target_link_libraries(${PROJECT_NAME} PRIVATE allegro_${addon})
endforeach()

# Not used by the code yet: linked when their libraries are available.
foreach(addon font ttf audio acodec)
    if(TARGET allegro_${addon})
        target_link_libraries(${PROJECT_NAME} PRIVATE allegro_${addon})
    else()
        message(STATUS "Allegro addon '${addon}' not available, skipping")
    endif()
endforeach()

if(WIN32)
    # Windows looks for DLLs next to the executable.
    add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_RUNTIME_DLLS:${PROJECT_NAME}>
            $<TARGET_FILE_DIR:${PROJECT_NAME}>
        COMMAND_EXPAND_LISTS
    )
endif()

add_custom_target(assets ALL
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${PROJECT_SOURCE_DIR}/assets $<TARGET_FILE_DIR:${PROJECT_NAME}>/assets
)

# Triggers that share one axis (+a2/-a2) stick in Allegro 5.2.11: leave those
# mappings out. Comments and blank lines go too: a blank CRLF line stops
# Allegro's parser.
file(STRINGS ${gamepad_db_SOURCE_DIR}/gamecontrollerdb.txt pad_mappings
     REGEX "^[0-9a-fA-F]")
list(FILTER pad_mappings EXCLUDE REGEX "trigger:[+-]a")
list(JOIN pad_mappings "\n" pad_mappings)
file(WRITE ${CMAKE_BINARY_DIR}/gamecontrollerdb.txt "${pad_mappings}\n")
configure_file(${gamepad_db_SOURCE_DIR}/LICENSE
    ${CMAKE_BINARY_DIR}/gamecontrollerdb.LICENSE COPYONLY)
add_custom_command(TARGET assets POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        ${CMAKE_BINARY_DIR}/gamecontrollerdb.txt
        ${CMAKE_BINARY_DIR}/gamecontrollerdb.LICENSE
        $<TARGET_FILE_DIR:${PROJECT_NAME}>/assets
)

# --- Tests ---
include(CTest)
if(BUILD_TESTING)
    foreach(name physics trace controls terrain bodies contacts ground
                 vehicle_body)
        add_executable(test_${name} tests/test_${name}.c)
        target_link_libraries(test_${name} PRIVATE pc_game)
        set_project_warnings(test_${name})
        add_test(NAME ${name} COMMAND test_${name})
    endforeach()
endif()
