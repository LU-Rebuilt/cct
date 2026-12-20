cmake_minimum_required(VERSION 3.25)
project(cct VERSION 0.1.0 LANGUAGES C CXX)
include(CTest)
if(NOT TARGET lu_assets)
    include(FetchContent)
    set(CMAKE_POLICY_VERSION_MINIMUM 3.5)
    set(ZLIB_BUILD_EXAMPLES OFF CACHE BOOL "")
    FetchContent_Declare(zlib GIT_REPOSITORY https://github.com/madler/zlib.git
        GIT_TAG 51b7f2abdade71cd9bb0e7a373ef2610ec6f9daf)
    FetchContent_Declare(pugixml GIT_REPOSITORY https://github.com/zeux/pugixml.git
        GIT_TAG db78afc2b7d8f043b4bc6b185635d949ea2ed2a8)
    FetchContent_Declare(lu_assets GIT_REPOSITORY https://github.com/LU-Rebuilt/lu-assets.git
        GIT_TAG 910d99f99ec45a4b11526b8694085af3538fae57 GIT_SUBMODULES "" SOURCE_SUBDIR unused)
    FetchContent_MakeAvailable(zlib pugixml lu_assets)
    set(src "${lu_assets_SOURCE_DIR}/src")
    add_library(lu_assets STATIC
        ${src}/lego/brick_assembly/brick_definition.cpp
        ${src}/common/xml/xml_doc.cpp
        ${src}/lego/lxfml/lxfml_reader.cpp
        ${src}/lego/lxfml/lxf_archive.cpp)
    target_compile_features(lu_assets PUBLIC cxx_std_20)
    target_include_directories(lu_assets PUBLIC "${src}")
    target_link_libraries(lu_assets PRIVATE pugixml::pugixml zlibstatic)
    foreach(module classes reader writer)
        add_subdirectory("${src}/havok/${module}" "havok/${module}")
    endforeach()
endif()
add_library(cct_core STATIC src/cct.cpp)
add_library(cct::core ALIAS cct_core)
target_include_directories(cct_core PUBLIC include)
target_link_libraries(cct_core PUBLIC lu_assets)
add_executable(cct src/main.cpp)
target_link_libraries(cct PRIVATE cct::core)
install(TARGETS cct)
if(BUILD_TESTING AND PROJECT_IS_TOP_LEVEL)
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    add_executable(check_placement tests/placement.cpp)
    target_link_libraries(check_placement PRIVATE lu_assets)
    add_test(NAME cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/cli.py"
        $<TARGET_FILE:cct> $<TARGET_FILE:check_placement>)
    add_executable(test_brick_definition "${lu_assets_SOURCE_DIR}/tests/lego/test_brick_definition.cpp")
    target_link_libraries(test_brick_definition PRIVATE lu_assets)
    add_test(NAME brick_definition COMMAND test_brick_definition)
endif()
