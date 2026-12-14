add_library(nds_lab2_students STATIC
    students/student.hpp
    students/student_catalog.hpp
    students/student_catalog.cpp
)

target_include_directories(nds_lab2_students PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(nds_lab2_students PUBLIC nds_lab2_indexing)
