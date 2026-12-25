cmake_minimum_required(VERSION 3.24)
project(FluidSmokeDynamics LANGUAGES C CXX)

set(VISE_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/vise" CACHE PATH "Folder with the VISE source (not included here)")
set(CMAKE_MSVC_RUNTIME_LIBRARY MultiThreaded)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
string(REPLACE "/EHsc" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
add_compile_definitions(NOMINMAX WIN32_LEAN_AND_MEAN)
add_compile_options(/utf-8)
add_link_options(/MAP) # to look up crash addresses

# Some copies of the SDK have names masked as "[REDACTED]", which does not compile.
# Build from a copy where the mask is an ordinary identifier. The mod uses none of the masked names.
function(unmask FROM TO)
    file(GLOB HEADERS "${FROM}/*.h" "${FROM}/*.hpp")
    foreach(H IN LISTS HEADERS)
        get_filename_component(N "${H}" NAME)
        string(REPLACE "[REDACTED]" "MASKED" N "${N}")
        file(READ "${H}" T)
        string(REPLACE "[REDACTED]" "MASKED" T "${T}")
        # Two lead-character helpers in vise_game.hpp end up with the same name. The mod uses neither;
        # rename the second so the header compiles.
        if(N STREQUAL "vise_game.hpp")
            string(REPLACE "kPersCharMASKED = 0xD058819Fu" "kPersCharMASKED2 = 0xD058819Fu" T "${T}")
            string(FIND "${T}" "bool is_MASKED(" AT REVERSE)
            if(AT GREATER -1)
                string(SUBSTRING "${T}" 0 ${AT} HEAD)
                string(SUBSTRING "${T}" ${AT} -1 TAIL)
                string(REPLACE "bool is_MASKED(" "bool is_MASKED2(" TAIL "${TAIL}")
                set(T "${HEAD}${TAIL}")
            endif()
        endif()
        file(CONFIGURE OUTPUT "${TO}/${N}" CONTENT "${T}" @ONLY)
    endforeach()
endfunction()
set(SDK "${CMAKE_BINARY_DIR}/sdk")
unmask("${VISE_ROOT}/sdk/include" "${SDK}")
unmask("${VISE_ROOT}/core/include/vise" "${SDK}/vise") # test only
unmask("${VISE_ROOT}/plugins/vise-menu/src" "${CMAKE_BINARY_DIR}/menu") # test only

# Shaders: one header per pass.
file(GLOB KITS "C:/Program Files (x86)/Windows Kits/10/bin/10.*/x64")
list(SORT KITS COMPARE NATURAL ORDER DESCENDING)
find_program(DXC dxc PATHS ${KITS} NO_DEFAULT_PATH REQUIRED)
set(PASSES Advect Curl Confine Diverge Clear1 Jacobi Project Predict Transport TrailStep OccTrail OccFine Noise Light Ambient MarchCS Compose ComposeOut Irr MarchFx Lit SunFit Shadow Deband HazeStep LightT SunMap BeamFit BeamVol Cast HotMap WallMap LightN CarSee CarTop CarHull CarDist)
# The fluid passes once more, for the small box around the car.
set(NEAR_PASSES Advect Curl Confine Diverge Clear1 Jacobi Project Predict Transport Guide GaugeV GaugeM)
set(GEN "${CMAKE_BINARY_DIR}/shaders")
file(MAKE_DIRECTORY "${GEN}")
set(ALL_INCLUDES "")
foreach(P ${PASSES})
    add_custom_command(OUTPUT "${GEN}/${P}.h" DEPENDS src/smoke.hlsl VERBATIM
        COMMAND "${DXC}" -nologo -T cs_6_0 -O3 -E ${P} -Fh "${GEN}/${P}.h" -Vn g_${P} "${CMAKE_CURRENT_SOURCE_DIR}/src/smoke.hlsl")
    list(APPEND HEADERS "${GEN}/${P}.h")
    string(APPEND ALL_INCLUDES "#include \"${P}.h\"\n")
endforeach()
foreach(P ${NEAR_PASSES})
    add_custom_command(OUTPUT "${GEN}/Near${P}.h" DEPENDS src/smoke.hlsl VERBATIM
        COMMAND "${DXC}" -nologo -T cs_6_0 -O3 -D NEAR=1 -E ${P} -Fh "${GEN}/Near${P}.h" -Vn g_Near${P} "${CMAKE_CURRENT_SOURCE_DIR}/src/smoke.hlsl")
    list(APPEND HEADERS "${GEN}/Near${P}.h")
    string(APPEND ALL_INCLUDES "#include \"Near${P}.h\"\n")
endforeach()
file(CONFIGURE OUTPUT "${GEN}/shaders.h" CONTENT "${ALL_INCLUDES}")
add_custom_target(shaders DEPENDS ${HEADERS})

add_library(minhook STATIC src/minhook/src/buffer.c src/minhook/src/hook.c src/minhook/src/trampoline.c src/minhook/src/hde/hde64.c)

function(smoke_plugin NAME)
    add_library(${NAME} MODULE src/module.cpp)
    add_dependencies(${NAME} shaders)
    target_compile_options(${NAME} PRIVATE /EHa)
    target_include_directories(${NAME} PRIVATE "${GEN}" "${SDK}")
    target_link_libraries(${NAME} PRIVATE minhook dxguid user32)
    set_target_properties(${NAME} PROPERTIES PREFIX "" SUFFIX ".asi")
endfunction()
smoke_plugin(fluid_smoke)
set_target_properties(fluid_smoke PROPERTIES OUTPUT_NAME "Fluid Smoke Dynamics")

# The menu pages.
add_library(fluid_smoke_menu MODULE menu/module.cpp)
target_compile_options(fluid_smoke_menu PRIVATE /EHsc /W4)
target_include_directories(fluid_smoke_menu PRIVATE "${SDK}")
set_target_properties(fluid_smoke_menu PROPERTIES PREFIX "" SUFFIX ".asi" OUTPUT_NAME "Fluid Smoke Dynamics Menu")

# Everything below is for testing outside the game.
smoke_plugin(smoke_detour)
target_compile_definitions(smoke_detour PRIVATE SMOKE_WAIT=2)

add_library(fake_dlss MODULE tests/fake_dlss.cpp)
set_target_properties(fake_dlss PROPERTIES PREFIX "" OUTPUT_NAME "_nvngx")

add_library(fake_menu MODULE tests/fake_menu.cpp)
target_compile_options(fake_menu PRIVATE /EHsc)
target_include_directories(fake_menu PRIVATE "${CMAKE_BINARY_DIR}/menu" "${SDK}")
set_target_properties(fake_menu PROPERTIES PREFIX "" SUFFIX ".asi" OUTPUT_NAME "vise-menu")

foreach(T fake_game smoke_bench game_formats light_bench)
    add_executable(${T} tests/${T}.cpp)
    add_dependencies(${T} shaders)
    target_compile_options(${T} PRIVATE /EHsc)
    target_include_directories(${T} PRIVATE src "${GEN}" "${SDK}")
    target_link_libraries(${T} PRIVATE d3d12 dxgi dxguid)
endforeach()
add_dependencies(fake_game fluid_smoke smoke_detour fluid_smoke_menu fake_dlss fake_menu)

# Each mode gets its own folder: both write their settings beside the plugin.
enable_testing()
set(ORIGINAL_ASI "" CACHE FILEPATH "The original 2.3 fumee_drift.asi, to test that going back to it still works")
add_executable(wheels_test tests/wheels_test.cpp)
target_include_directories(wheels_test PRIVATE "${SDK}")
target_compile_options(wheels_test PRIVATE /EHsc)
add_test(NAME wheels COMMAND wheels_test)
set(MODES table detour)
if(ORIGINAL_ASI)
    list(APPEND MODES original)
endif()
foreach(MODE ${MODES})
    set(DIR "${CMAKE_BINARY_DIR}/test_${MODE}")
    add_custom_target(test_${MODE} ALL DEPENDS fake_game
        COMMAND ${CMAKE_COMMAND} -E make_directory "${DIR}"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:fake_game> $<TARGET_FILE:fluid_smoke> $<TARGET_FILE:smoke_detour>
                $<TARGET_FILE:fake_dlss> $<TARGET_FILE:fake_menu> $<TARGET_FILE:fluid_smoke_menu> "${CMAKE_CURRENT_SOURCE_DIR}/tests/old_french_settings.ini" "${DIR}")
    if(MODE STREQUAL original)
        set(ARG original)
        add_custom_command(TARGET test_original POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy "${ORIGINAL_ASI}" "${DIR}/fumee_drift.asi")
    elseif(MODE STREQUAL detour)
        set(ARG detour)
    else()
        set(ARG "")
    endif()
    add_test(NAME ${MODE} COMMAND "${DIR}/fake_game" ${ARG} WORKING_DIRECTORY "${DIR}")
    set_tests_properties(${MODE} PROPERTIES TIMEOUT 420 ENVIRONMENT "VISE_NATIVES=${VISE_ROOT}/profiles/natives.1.0.2.1.json")
endforeach()
