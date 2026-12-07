cmake_minimum_required(VERSION 3.20)
project(nflstreet2 C CXX)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()
# Linux boxes without GL dev packages: gcn-recomp loads GL with glad, so linking libGL is all it needs.
if(UNIX AND NOT APPLE)
  find_package(OpenGL QUIET)
  if(NOT TARGET OpenGL::GL)
    find_library(_GCN_LIBGL NAMES GL libGL.so.1 REQUIRED)
    add_library(OpenGL::GL INTERFACE IMPORTED GLOBAL)
    set_target_properties(OpenGL::GL PROPERTIES INTERFACE_LINK_LIBRARIES "${_GCN_LIBGL}")
  endif()
endif()
# Shared recompiler + GameCube runtime: gcn-recomp (MIT, Ethan Nicholas).
set(GCN_RECOMP_PATH "${CMAKE_SOURCE_DIR}/gcn-recomp" CACHE PATH "gcn-recomp checkout")
add_subdirectory(${GCN_RECOMP_PATH} gcn-recomp)
if(COMMAND gcn_enable_languages)
  gcn_enable_languages()
endif()
gcn_add_game(
  NAME nflstreet2
  TITLE "NFL Street 2"
  LABEL "NFL Street 2 Recomp"
  DISC_ID GN7E69
  DOL_SHA1 3561e946e9ff785b68692f87d2ba85d81fd2dcf4
  SYMBOLS ${CMAKE_SOURCE_DIR}/analysis/symbols.txt
  TABLES ${CMAKE_SOURCE_DIR}/recomp
  FPS 60)

# Desktop extras (house rules): the GC kit's fast side-panel menu, the box-art window icon,
# output capped at 1080 lines (internal scale 1-4x supersampled down), FXAA/presets, Xbox prompts,
# local HD video/UI replacement, native screen-space RTGI, 60 fps presents.
if(TARGET nflstreet2)
  target_sources(nflstreet2 PRIVATE
    menu/nfls2_overlay.cpp menu/gc_menu.c menu/nfls2_prompts.cpp
    menu/nfls2_paths.cpp menu/nfls2_textures.cpp menu/nfls2_video.cpp menu/nfls2_stb.cpp)
  target_include_directories(nflstreet2 PRIVATE
    ${CMAKE_SOURCE_DIR}/menu ${GCN_RECOMP_PATH}/runtime ${GCN_RECOMP_PATH}/runtime/gx/glad/include)
  if(WIN32)
    target_sources(nflstreet2 PRIVATE assets/nflstreet2.rc)
  endif()
endif()
