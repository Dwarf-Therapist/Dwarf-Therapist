find_package(Qt5 REQUIRED COMPONENTS Test)
get_target_property(header_test_sources DwarfTherapist SOURCES)
list(REMOVE_ITEM header_test_sources src/main.cpp)
add_executable(column_header_test tests/column_header_test.cpp ${header_test_sources})
get_target_property(dt_libraries DwarfTherapist LINK_LIBRARIES)
target_link_libraries(column_header_test ${dt_libraries} Qt5::Test)

# In developer mode the application stores its INI next to the executable.
# Give this target its own directory to keep the fixture separate from DT.
set_target_properties(column_header_test PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/header-test")
if(WIN32)
    foreach(module Core Gui Widgets Network Qml Concurrent Test)
        list(APPEND qt_test_runtime "$<TARGET_FILE:Qt5::${module}>")
    endforeach()
endif()
add_test(NAME column_headers COMMAND "${CMAKE_COMMAND}"
    "-Dtest_exe=$<TARGET_FILE:column_header_test>"
    "-Dqt_bin=$<TARGET_FILE_DIR:Qt5::Core>"
    "-Dqt_runtime=${qt_test_runtime}"
    "-Dsource_data=${CMAKE_CURRENT_SOURCE_DIR}/share"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/run_header_test.cmake")
