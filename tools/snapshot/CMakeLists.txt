# Off-screen UI renderer: writes PNG snapshots of panels (visual review, docs).
add_executable(NamiSnapshot NamiSnapshot.cpp)
target_link_libraries(NamiSnapshot PRIVATE NamiCore)
target_compile_definitions(NamiSnapshot PRIVATE JUCE_STANDALONE_APPLICATION=0)

# Brand assets (README banner, social preview, app icon), drawn with the UI code.
add_executable(NamiBrand NamiBrand.cpp)
target_link_libraries(NamiBrand PRIVATE NamiCore)
target_compile_definitions(NamiBrand PRIVATE JUCE_STANDALONE_APPLICATION=0)
