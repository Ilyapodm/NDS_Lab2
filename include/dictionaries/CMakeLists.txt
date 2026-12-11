include(FetchContent)

# pin a revision from the lab2 branch of nds_lab1 for reproducible builds
FetchContent_Declare(nds_lab1
    GIT_REPOSITORY https://github.com/Ilyapodm/NDS_Lab1.git
    GIT_TAG 609fc76e7947ac3d84954cb3629e57be039c5052
)

# populate nds_lab1 and link nds_lab1_avl_tree when the avl dictionary is added
# link nds_lab2_containers from the sorted array dictionary
