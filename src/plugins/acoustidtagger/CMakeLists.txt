set(PLUGINNAME acoustidtagger)

set(SRC
    ${PLUGINNAME}plugin.cpp
    acoustidworker.cpp)

set(HEADERS
    ${PLUGINNAME}plugin.h
    acoustidworker.h)

set(CMAKE_AUTOMOC ON)
add_definitions(-DQT_PLUGIN)

add_library(${PLUGINNAME} MODULE ${SRC} ${HEADERS})
include_directories("../../lib")

find_package(PkgConfig REQUIRED)
pkg_check_modules(TAGLIB taglib REQUIRED IMPORTED_TARGET)

target_link_libraries(${PLUGINNAME} PUBLIC
    Qt6::Core
    Qt6::Network
    Qt6::Sql
    PkgConfig::TAGLIB
    Glacier::Music)

install(TARGETS ${PLUGINNAME}
    LIBRARY DESTINATION /usr/lib/glacier-music/plugin/tools)
