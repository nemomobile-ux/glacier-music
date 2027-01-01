find_package(Qt6 COMPONENTS QuickTest REQUIRED)

# Runs the tst_*.qml files of this directory; stubs/ stands in for the modules of the app
add_executable(tst_qml tst_qml.cpp)
target_compile_definitions(tst_qml PRIVATE QUICK_TEST_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(tst_qml Qt6::QuickTest)
add_test(NAME tst_qml COMMAND tst_qml -import ${CMAKE_CURRENT_SOURCE_DIR}/stubs)
set_tests_properties(tst_qml PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)
