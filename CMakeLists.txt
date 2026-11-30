cmake_minimum_required(VERSION 3.20)
project(NEXUS_ENGINE VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(NEXUS_ENGINE_SOURCES
    Engine/Core/Engine.cpp
    Engine/Core/Logger.cpp
    Engine/Scene/Node2D.cpp
    Engine/Physics/Body2D.cpp
    Engine/Physics/PhysicsWorld2D.cpp
    Scripting/NXS/Lexer.cpp
    Scripting/NXS/Runtime.cpp
)

add_library(nexus_engine STATIC ${NEXUS_ENGINE_SOURCES})
target_include_directories(nexus_engine PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/Engine
    ${CMAKE_CURRENT_SOURCE_DIR}
)
target_compile_features(nexus_engine PUBLIC cxx_std_20)

if(MSVC)
    target_compile_options(nexus_engine PRIVATE /W4 /permissive-)
else()
    target_compile_options(nexus_engine PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(ANDROID)
    add_library(nexus_android SHARED Platform/Android/AndroidEntry.cpp)
    target_link_libraries(nexus_android PRIVATE nexus_engine)
    target_compile_features(nexus_android PRIVATE cxx_std_20)
else()
    enable_testing()

    add_executable(nexus_demo Projects/Bootstrap/main.cpp)
    target_link_libraries(nexus_demo PRIVATE nexus_engine)
    add_test(NAME nexus_nxs_bootstrap COMMAND nexus_demo)
    set_tests_properties(nexus_nxs_bootstrap PROPERTIES
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    )

    add_executable(nexus_nxs_conditions tests/nxs_conditions.cpp)
    target_link_libraries(nexus_nxs_conditions PRIVATE nexus_engine)
    add_test(NAME nexus_nxs_conditions COMMAND nexus_nxs_conditions)

    add_executable(nexus_nxs_functions tests/nxs_functions.cpp)
    target_link_libraries(nexus_nxs_functions PRIVATE nexus_engine)
    add_test(NAME nexus_nxs_functions COMMAND nexus_nxs_functions)

    add_executable(nexus_nxs_types tests/nxs_types.cpp)
    target_link_libraries(nexus_nxs_types PRIVATE nexus_engine)
    add_test(NAME nexus_nxs_types COMMAND nexus_nxs_types)

    add_executable(nexus_nxs_arrays tests/nxs_arrays.cpp)
    target_link_libraries(nexus_nxs_arrays PRIVATE nexus_engine)
    add_test(NAME nexus_nxs_arrays COMMAND nexus_nxs_arrays)

    add_executable(nexus_nxs_loops tests/nxs_loops.cpp)
    target_link_libraries(nexus_nxs_loops PRIVATE nexus_engine)
    add_test(NAME nexus_nxs_loops COMMAND nexus_nxs_loops)

    add_executable(nexus_render_profiles tests/render_profiles.cpp)
    target_link_libraries(nexus_render_profiles PRIVATE nexus_engine)
    add_test(NAME nexus_render_profiles COMMAND nexus_render_profiles)

    add_executable(nexus_physics2d tests/physics2d.cpp)
    target_link_libraries(nexus_physics2d PRIVATE nexus_engine)
    add_test(NAME nexus_physics2d COMMAND nexus_physics2d)
endif()
