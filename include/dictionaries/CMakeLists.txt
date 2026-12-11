include(FetchContent)

# pin a revision from the lab2 branch of nds_lab1 for reproducible builds
FetchContent_Declare(nds_lab1
    GIT_REPOSITORY https://github.com/Ilyapodm/NDS_Lab1.git
    GIT_TAG 609fc76e7947ac3d84954cb3629e57be039c5052
)

FetchContent_MakeAvailable(nds_lab1)

add_library(nds_lab2_dictionaries INTERFACE
    avl_dict.hpp
    idict.hpp
    sorted_array_dict.hpp
)

target_link_libraries(nds_lab2_dictionaries INTERFACE nds_lab2_containers nds_lab1_avl_tree)
