file(GLOB NAMI_TEST_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp)

add_executable(NamiTests ${NAMI_TEST_SOURCES})
kotoba_ui_add_to(NamiTests) # NamiCore compiles the UI sources
target_link_libraries(NamiTests PRIVATE NamiCore Catch2::Catch2)
target_compile_definitions(NamiTests PRIVATE
    JUCE_STANDALONE_APPLICATION=0
    JUCE_MODAL_LOOPS_PERMITTED=0)

include(Catch)
catch_discover_tests(NamiTests DISCOVERY_MODE PRE_TEST)
