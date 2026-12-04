set(NICOOS_UPDATER_TESTS semver manifest checker downloader installer)

foreach(name IN LISTS NICOOS_UPDATER_TESTS)
    add_executable(nicoos-${name}-test test_${name}.cpp)
    target_link_libraries(nicoos-${name}-test PRIVATE
        nicoos-updater
        Qt6::Test
    )
    target_include_directories(nicoos-${name}-test PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
    )
    add_test(NAME updater-${name} COMMAND nicoos-${name}-test)
endforeach()

target_sources(nicoos-checker-test PRIVATE FakeHttpServer.cpp)
target_sources(nicoos-downloader-test PRIVATE FakeHttpServer.cpp)

target_compile_definitions(nicoos-installer-test PRIVATE
    NICOOS_SHELL_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
)
