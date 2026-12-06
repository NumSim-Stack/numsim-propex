cmake_minimum_required(VERSION 3.22)

project(numsim_propex_test)

set(CMAKE_CXX_STANDARD 20)

enable_testing()
include(CTest)

include(GoogleTest)
macro(add_numsim_propex_test TARGET_NAME)
    add_executable(${TARGET_NAME} ${ARGN})    
    target_link_libraries(${TARGET_NAME} PRIVATE GTest::gtest_main numsim-propex)
    numsim_target_warnings(${TARGET_NAME})
    add_test(NAME ${TARGET_NAME} COMMAND ${TARGET_NAME})
    gtest_discover_tests(${TARGET_NAME})
endmacro()

add_numsim_propex_test(
  ${PROJECT_NAME}
    main.cpp
    #key_traits_test.h
)

target_sources(numsim_propex_test
  PRIVATE
    key_traits_test.h
    registry_test.h
    property_view_test.h
)
