# Headless unit tests. Links the plugin's shared-code static library so tests
# exercise exactly the code that ships in the plugin formats.
add_executable(AdvancedGateTests
    TestMain.cpp
    GateTests.cpp
    PresetSoundTests.cpp
    ProcessorTests.cpp
    ConformanceTests.cpp
    LatencyTransitionTests.cpp
    AutomationTests.cpp
)

# The shared-code library links JUCE modules privately; borrow its include
# paths and definitions instead of re-adding the module sources here.
target_include_directories(AdvancedGateTests PRIVATE
    "${CMAKE_SOURCE_DIR}/source"
    $<TARGET_PROPERTY:AdvancedGate,INCLUDE_DIRECTORIES>)
target_compile_definitions(AdvancedGateTests PRIVATE
    $<TARGET_PROPERTY:AdvancedGate,COMPILE_DEFINITIONS>)

target_link_libraries(AdvancedGateTests
    PRIVATE
        AdvancedGate
        pfs_test
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

target_compile_definitions(AdvancedGateTests PRIVATE JUCE_UNIT_TESTS=1)

add_test(NAME AdvancedGateTests COMMAND AdvancedGateTests)

# Documentation screenshot host: opens the real editor in a window and runs the
# processor on a synthetic loop. Not a test; used by tools/capture_screenshots.sh.
add_executable(AdvancedGateDocShotHost DocShotHost.cpp)
target_include_directories(AdvancedGateDocShotHost PRIVATE
    $<TARGET_PROPERTY:AdvancedGate,INCLUDE_DIRECTORIES>)
target_compile_definitions(AdvancedGateDocShotHost PRIVATE
    $<TARGET_PROPERTY:AdvancedGate,COMPILE_DEFINITIONS>)
target_link_libraries(AdvancedGateDocShotHost PRIVATE AdvancedGate)
