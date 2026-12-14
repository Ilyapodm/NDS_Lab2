# prefer an installed googletest package
find_package(GTest CONFIG QUIET)

if(NOT TARGET GTest::gtest_main)
    include(FetchContent)

    # use extraction timestamps on cmake versions that support the policy
    if(POLICY CMP0135)
        cmake_policy(SET CMP0135 NEW)
    endif()

    if(MSVC)
        set(gtest_force_shared_crt ON CACHE BOOL "Use the same runtime as the test executable")
    endif()

    # use the same googletest release as lab1
    FetchContent_Declare(googletest
        URL https://codeload.github.com/google/googletest/tar.gz/refs/tags/v1.17.0
        URL_HASH SHA256=65fab701d9829d38cb77c14acdc431d2108bfdbf8979e40eb8ae567edf10b27c
    )
    FetchContent_MakeAvailable(googletest)
endif()

# compile the tests against the public container target
add_executable(nds_lab2_container_tests test_containers.cpp)
target_link_libraries(nds_lab2_container_tests PRIVATE nds_lab2_containers GTest::gtest_main)

# register each googletest case separately in ctest
include(GoogleTest)
gtest_discover_tests(nds_lab2_container_tests)

add_executable(nds_lab2_index_tests test_indexing.cpp test_indexed_collection.cpp)
target_link_libraries(nds_lab2_index_tests PRIVATE nds_lab2_indexing GTest::gtest_main)
gtest_discover_tests(nds_lab2_index_tests)

add_executable(nds_lab2_student_tests test_student_catalog.cpp test_student_benchmark.cpp)
target_link_libraries(nds_lab2_student_tests PRIVATE nds_lab2_benchmark GTest::gtest_main)
gtest_discover_tests(nds_lab2_student_tests)
