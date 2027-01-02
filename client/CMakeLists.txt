project(multiplayer_minesweeper_client)

find_package(Boost REQUIRED COMPONENTS asio)
find_package(Boost REQUIRED COMPONENTS system)


add_executable(${PROJECT_NAME} main.cpp)

target_compile_definitions(${PROJECT_NAME} PRIVATE 
    SOURCE_DIR="${CMAKE_SOURCE_DIR}"
)

target_link_libraries(${PROJECT_NAME}
    Boost::asio
    Boost::system
    SFML::Graphics
)