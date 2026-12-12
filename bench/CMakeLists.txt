add_executable(NamiBench NamiBench.cpp)
kotoba_ui_add_to(NamiBench) # NamiCore compiles the UI sources
target_link_libraries(NamiBench PRIVATE NamiCore)
