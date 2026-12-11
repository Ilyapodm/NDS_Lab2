# list template sources for ide integration while consumers compile the instantiations
add_library(nds_lab2_containers INTERFACE
    array_sequence.hpp
    dynamic_array.hpp
    dynamic_array.tpp
    pair.hpp
)

# consumers can include headers as containers/array_sequence.hpp
target_include_directories(nds_lab2_containers INTERFACE "${PROJECT_SOURCE_DIR}/include")
target_compile_features(nds_lab2_containers INTERFACE cxx_std_23)
