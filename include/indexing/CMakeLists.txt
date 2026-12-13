add_library(nds_lab2_indexing INTERFACE
    index.hpp
    index_group.hpp
    indexed_collection.hpp
)

target_link_libraries(nds_lab2_indexing INTERFACE nds_lab2_dictionaries nds_lab1_set)
