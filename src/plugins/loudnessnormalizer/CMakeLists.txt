set(PLUGINNAME loudnessnormalizer)

set(SRC
    ${PLUGINNAME}plugin.cpp
    normalizationworker.cpp)

set(HEADERS
    ${PLUGINNAME}plugin.h
    normalizationworker.h)

set(CMAKE_AUTOMOC ON)
add_definitions(-DQT_PLUGIN)

add_library(${PLUGINNAME} MODULE ${SRC} ${HEADERS})
include_directories("../../lib")

target_link_libraries(${PLUGINNAME} PUBLIC
    Qt6::Core
    Qt6::Multimedia
    Qt6::Sql
    Glacier::Music)

install(TARGETS ${PLUGINNAME}
    LIBRARY DESTINATION /usr/lib/glacier-music/plugin/tools)
