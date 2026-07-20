cmake_minimum_required(VERSION 3.16)
project(generateGtables LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 99)

option(GTABLE_BUILD_CLI "Build Mode A offline file generator CLI" ON)
option(GTABLE_BUILD_EXAMPLES "Build Mode B load-time example" ON)

# libsecp256k1 via vcpkg (unofficial-secp256k1) or manual find
find_package(unofficial-secp256k1 CONFIG QUIET)
if(unofficial-secp256k1_FOUND)
  set(GTABLE_SECP_LIBS unofficial::secp256k1 unofficial::secp256k1_precomputed)
else()
  find_path(SECP256K1_INCLUDE_DIR secp256k1.h)
  find_library(SECP256K1_LIBRARY NAMES secp256k1 libsecp256k1)
  find_library(SECP256K1_PRECOMPUTED_LIBRARY NAMES secp256k1_precomputed libsecp256k1_precomputed)
  if(NOT SECP256K1_INCLUDE_DIR OR NOT SECP256K1_LIBRARY)
    message(FATAL_ERROR
      "libsecp256k1 not found. Install via vcpkg:\n"
      "  vcpkg install secp256k1:x64-windows\n"
      "and configure with:\n"
      "  cmake -B build -DCMAKE_TOOLCHAIN_FILE=[vcpkg]/scripts/buildsystems/vcpkg.cmake")
  endif()
  add_library(gtable_secp_imported UNKNOWN IMPORTED)
  set_target_properties(gtable_secp_imported PROPERTIES
    IMPORTED_LOCATION "${SECP256K1_LIBRARY}"
    INTERFACE_INCLUDE_DIRECTORIES "${SECP256K1_INCLUDE_DIR}")
  set(GTABLE_SECP_LIBS gtable_secp_imported)
  if(SECP256K1_PRECOMPUTED_LIBRARY)
    add_library(gtable_secp_precomputed_imported UNKNOWN IMPORTED)
    set_target_properties(gtable_secp_precomputed_imported PROPERTIES
      IMPORTED_LOCATION "${SECP256K1_PRECOMPUTED_LIBRARY}"
      INTERFACE_INCLUDE_DIRECTORIES "${SECP256K1_INCLUDE_DIR}")
    list(APPEND GTABLE_SECP_LIBS gtable_secp_precomputed_imported)
  endif()
endif()

add_library(gtable
  src/gtable_generate.cpp
  src/gtable_io.cpp
  src/gtable_verify.cpp
)
add_library(gtable::gtable ALIAS gtable)

target_include_directories(gtable
  PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)
target_link_libraries(gtable PUBLIC ${GTABLE_SECP_LIBS})

if(MSVC)
  target_compile_definitions(gtable PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()

if(GTABLE_BUILD_CLI)
  add_executable(generate_gtables apps/generate_gtables_main.cpp)
  target_link_libraries(generate_gtables PRIVATE gtable)
  if(MSVC)
    target_compile_definitions(generate_gtables PRIVATE _CRT_SECURE_NO_WARNINGS)
  endif()
endif()

if(GTABLE_BUILD_EXAMPLES)
  add_executable(load_time_init examples/load_time_init.cpp)
  target_link_libraries(load_time_init PRIVATE gtable)
endif()

install(TARGETS gtable
  ARCHIVE DESTINATION lib
  LIBRARY DESTINATION lib
  RUNTIME DESTINATION bin
)
install(FILES include/gtable.h DESTINATION include)
if(GTABLE_BUILD_CLI)
  install(TARGETS generate_gtables RUNTIME DESTINATION bin)
endif()
