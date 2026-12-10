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

# strict warnings, but only flags the compiler actually supports
include(CheckCCompilerFlag)
function(ljx_cflag flag)
  check_c_compiler_flag("${flag}" ljx_have_${flag})
  if(ljx_have_${flag})
    target_compile_options(ljx PRIVATE ${flag})
  endif()
endfunction()

ljx_cflag(-Wall)
ljx_cflag(-Wextra)
ljx_cflag(-Werror)
ljx_cflag(-Wpedantic)
ljx_cflag(-Wshadow)
ljx_cflag(-Wundef)
