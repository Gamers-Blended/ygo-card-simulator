# Unit tests for the odds engine, Sync Service and persistence, using GoogleTest from vcpkg (vcpkg.json)
# Paths in this file are relative to tests/

# CONFIG = use the GTestConfig.cmake file vcpkg installed, which defines the GTest:: targets
find_package(GTest CONFIG REQUIRED)

add_executable(odds_tests
    odds/ConfigLoaderTests.cpp
    odds/NormalizeTests.cpp
    odds/PackLayoutTests.cpp
    odds/PackOpenerTests.cpp
)
# gtest_main supplies main(), which runs every TEST() in the program
target_link_libraries(odds_tests PRIVATE ygo_odds ygo_warnings GTest::gtest_main)

# Absolute path to the repo's data/ folder, compiled into the tests as the macro YGO_DATA_DIR
# Tests then find data/*.json from any working directory (ctest, Qt Creator, running the exe by hand)
# Only the tests get this: a shipped app can't rely on the source folder existing
target_compile_definitions(odds_tests PRIVATE YGO_DATA_DIR="${CMAKE_SOURCE_DIR}/data")

# Sync Service tests: a separate program, so it links only ygo_sync and doesn't need the odds engine
add_executable(sync_tests
    sync/CardCacheTests.cpp
    sync/CardInfoParserTests.cpp
    sync/DownloaderTests.cpp
    sync/FakeHttpClient.h
)
target_link_libraries(sync_tests PRIVATE ygo_sync ygo_warnings GTest::gtest_main)

# Persistence tests
add_executable(persistence_tests
    persistence/DataFolderTests.cpp
)
target_link_libraries(persistence_tests PRIVATE ygo_persistence ygo_warnings GTest::gtest_main)

# Registers each TEST() with CTest, so `ctest` can list, run and report them one by one
include(GoogleTest)
gtest_discover_tests(odds_tests
    DISCOVERY_MODE PRE_TEST   # list tests when ctest runs, not at link time
    DISCOVERY_TIMEOUT 30      # default 5s can time out on slow CI or under sanitizers
)
gtest_discover_tests(sync_tests
    DISCOVERY_MODE PRE_TEST
    DISCOVERY_TIMEOUT 30
)
gtest_discover_tests(persistence_tests
    DISCOVERY_MODE PRE_TEST
    DISCOVERY_TIMEOUT 30
)
