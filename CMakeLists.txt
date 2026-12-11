cmake_minimum_required(VERSION 3.21)

project(nds_lab2 LANGUAGES CXX)

# expose the libraries when another project uses add_subdirectory
add_subdirectory(include)

if(PROJECT_IS_TOP_LEVEL)
    # configure the executable targets and tests only in a standalone build
    add_subdirectory(src)
    add_subdirectory(benchmarks)

    include(CTest)
    if(BUILD_TESTING)
        add_subdirectory(tests)
    endif()
endif()
