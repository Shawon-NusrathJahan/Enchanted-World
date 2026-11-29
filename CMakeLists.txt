
cmake_minimum_required(VERSION 3.20)

project(EnchantedWorld)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(OpenGL REQUIRED)
find_package(glfw3 CONFIG REQUIRED)
find_package(GLEW REQUIRED)

add_executable(EnchantedWorld
    src/main.cpp
    src/mountain.cpp
    src/village.cpp
    src/garden.cpp
    src/animation.cpp
    src/theme.cpp
    src/ui.cpp
    src/font.cpp
    src/game.cpp
    src/game_hud.cpp
    src/scenes.cpp
    src/gardensim.cpp
    src/hospitalsim.cpp
    src/hospital.cpp
    src/playgroundsim.cpp
    src/playground.cpp
    src/stationsim.cpp
    src/station.cpp
    src/gfx3d.cpp
    src/lab3d.cpp
    src/fairlogic.cpp
    src/fair_models.cpp
    src/fair3d.cpp
    src/mosque.cpp

)

target_include_directories(EnchantedWorld PRIVATE
    ${PROJECT_SOURCE_DIR}/src
)

target_link_libraries(EnchantedWorld PRIVATE
    glfw
    GLEW::GLEW
    OpenGL::GL
)

# Optional: headless test of the garden simulation (no window).  cmake -DBUILD_TESTS=ON
option(BUILD_TESTS "Build the garden simulation test" OFF)
if(BUILD_TESTS)
    add_executable(garden_sim_test
        tests/garden_sim_test.cpp src/gardensim.cpp src/theme.cpp src/ui.cpp src/font.cpp src/game.cpp)
    target_include_directories(garden_sim_test PRIVATE ${PROJECT_SOURCE_DIR}/src)
    target_link_libraries(garden_sim_test PRIVATE GLEW::GLEW OpenGL::GL)

    add_executable(hospital_sim_test tests/hospital_sim_test.cpp src/hospitalsim.cpp src/game.cpp)
    target_include_directories(hospital_sim_test PRIVATE ${PROJECT_SOURCE_DIR}/src)


    add_executable(playground_sim_test tests/playground_sim_test.cpp src/playgroundsim.cpp src/game.cpp)
    target_include_directories(playground_sim_test PRIVATE ${PROJECT_SOURCE_DIR}/src)

    add_executable(fair_test tests/fair_test.cpp src/fairlogic.cpp src/game.cpp)
    target_include_directories(fair_test PRIVATE ${PROJECT_SOURCE_DIR}/src)

    add_executable(math3d_test tests/math3d_test.cpp)
    target_include_directories(math3d_test PRIVATE ${PROJECT_SOURCE_DIR}/src)

    add_executable(station_sim_test tests/station_sim_test.cpp src/stationsim.cpp src/game.cpp)
    target_include_directories(station_sim_test PRIVATE ${PROJECT_SOURCE_DIR}/src)

endif()
