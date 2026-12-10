cmake_minimum_required(VERSION 3.16)
project(ljx C)

set(CMAKE_C_STANDARD 23)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

add_library(ljx STATIC
  src/frontend/lex.c
  src/frontend/parse.c
  src/frontend/codegen.c
  src/runtime/strtab.c
  src/memory/mem.c
)
target_include_directories(ljx PRIVATE src)

# mandatory diagnostics (HPCS 40.3); flags are documented by that section
include(CheckCCompilerFlag)
function(ljx_cflag flag)
  check_c_compiler_flag("${flag}" ljx_have_${flag})
  if(ljx_have_${flag})
    target_compile_options(ljx PRIVATE ${flag})
  endif()
endfunction()

ljx_cflag(-Wall)
ljx_cflag(-Wextra)
ljx_cflag(-Wpedantic)
ljx_cflag(-Wconversion)
ljx_cflag(-Wsign-conversion)
ljx_cflag(-Wshadow)
ljx_cflag(-Wstrict-prototypes)
ljx_cflag(-Wmissing-prototypes)
ljx_cflag(-Wold-style-definition)
ljx_cflag(-Wcast-align)
ljx_cflag(-Wcast-qual)
ljx_cflag(-Wformat=2)
ljx_cflag(-Wundef)
ljx_cflag(-Wvla)
ljx_cflag(-Walloca)
ljx_cflag(-Warray-bounds)
ljx_cflag(-Wuninitialized)
ljx_cflag(-Wrestrict)
ljx_cflag(-Wreturn-type)
ljx_cflag(-Werror)
