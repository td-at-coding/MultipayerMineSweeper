cmake_minimum_required(VERSION 3.21)


project(multiplayer_mine_sweeper_project)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED True)


if(POLICY CMP0167)
  cmake_policy(SET CMP0167 NEW)
endif()

add_subdirectory(client)
add_subdirectory(server)
add_subdirectory(test)
add_subdirectory(thirdparty/SFML SYSTEM EXCLUDE_FROM_ALL)