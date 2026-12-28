cmake_minimum_required(VERSION 3.20)
project(nfshp2 C CXX)
set(CMAKE_C_STANDARD 11)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR}/build/bin)   # run it from the project folder
if(NOT ANDROID)                                    # android/build-apk.sh names its own SDL2, glslang and Vulkan
    list(PREPEND CMAKE_MODULE_PATH ${CMAKE_SOURCE_DIR}/cmake)
    list(PREPEND CMAKE_PREFIX_PATH ${CMAKE_SOURCE_DIR}/deps)
    set(Vulkan_INCLUDE_DIR ${CMAKE_SOURCE_DIR}/deps/include CACHE PATH "")
    find_library(VK_SO NAMES vulkan libvulkan.so.1 REQUIRED)
    set(Vulkan_LIBRARY ${VK_SO} CACHE FILEPATH "")   # found, not linked: the toolkit opens it at run time
endif()
set(XBOXRECOMP_NO_GL ON CACHE BOOL "" FORCE)
set(XBOXRECOMP_ENHANCE ON CACHE BOOL "" FORCE)      # render scale, filter
set(XBOXRECOMP_OVERLAY ON CACHE BOOL "" FORCE)      # the F1 menu
add_compile_options(-ffp-contract=off)           # x86 results: no fused multiply-add
foreach(t SPIRV-Tools-opt SPIRV-Tools)             # deps/ has glslang without its optimizer
    add_library(${t} INTERFACE)
endforeach()
# The toolkit (decoder, renderer, sound) for this machine's CPU and, with NFS_PGO=use, after a profile of a
# played mission in pgo/ (made by a NFS_PGO=gen build): the renderer's thread is what limits the frame rate.
set(NFS_PGO "use" CACHE STRING "gen, use or empty")
set(NFS_MARCH "native" CACHE STRING "-march of the toolkit; empty: any x86-64")
if(ANDROID)                                        # another compiler and CPU: a profile of its own
    set(NFS_MARCH "")
    if(NFS_PGO STREQUAL "use" AND NOT EXISTS ${CMAKE_SOURCE_DIR}/pgo/android.profdata)
        set(NFS_PGO "")
    endif()
endif()
set(C_FLAGS_KEEP "${CMAKE_C_FLAGS}")
if(NFS_MARCH)
    string(APPEND CMAKE_C_FLAGS " -march=${NFS_MARCH}")
endif()
if(ANDROID AND NFS_PGO STREQUAL "gen")
    string(APPEND CMAKE_C_FLAGS " -fprofile-instr-generate")
elseif(ANDROID AND NFS_PGO STREQUAL "use")
    string(APPEND CMAKE_C_FLAGS " -fprofile-instr-use=${CMAKE_SOURCE_DIR}/pgo/android.profdata -Wno-profile-instr-unprofiled -Wno-profile-instr-out-of-date")
elseif(NFS_PGO STREQUAL "gen")
    string(APPEND CMAKE_C_FLAGS " -fprofile-generate -fprofile-update=prefer-atomic -fprofile-dir=${CMAKE_SOURCE_DIR}/pgo")
elseif(NFS_PGO STREQUAL "use")
    string(APPEND CMAKE_C_FLAGS " -fprofile-use=${CMAKE_SOURCE_DIR}/pgo -fprofile-correction -fprofile-partial-training -Wno-missing-profile -Wno-coverage-mismatch")
endif()
add_subdirectory(xboxrecomp)
set(CMAKE_C_FLAGS "${C_FLAGS_KEEP}")

file(GLOB GEN CONFIGURE_DEPENDS src/recomp/gen/*.c)
if(ANDROID)                                        # SDL's activity loads libmain.so and calls SDL_main
    add_library(nfshp2 SHARED src/main.c src/recomp_manual.c ${GEN})
    set_target_properties(nfshp2 PROPERTIES OUTPUT_NAME main)
    if(NFS_PGO STREQUAL "gen")
        target_link_options(nfshp2 PRIVATE -fprofile-instr-generate)
    endif()
    target_link_options(nfshp2 PRIVATE -Wl,-Bsymbolic -Wl,--no-undefined -Wl,--as-needed)
    set(SDL_INC ${NFS_SDL2}/include ${NFS_SDL2}/include/SDL2)
else()
    add_executable(nfshp2 src/main.c src/recomp_manual.c ${GEN})
    target_link_options(nfshp2 PRIVATE -rdynamic)
    set(SDL_INC deps/include deps/include/SDL2)
endif()
# The game's code sees none of the toolkit's options (LINK_ONLY), so changing one does not rebuild it (20 min).
set(X xboxrecomp/src)
target_include_directories(nfshp2 PRIVATE src src/recomp/gen xboxrecomp/include ${X} ${X}/kernel ${X}/platform ${X}/video
    ${X}/video/.. ${X}/input ${X}/d3d ${X}/apu ${X}/audio ${X}/usb ${X}/nv2a ${X}/install ${X}/soundtrack)
target_include_directories(nfshp2 SYSTEM PRIVATE ${SDL_INC})
target_compile_definitions(nfshp2 PRIVATE XBOXRECOMP_HAVE_VULKAN=1 _GNU_SOURCE)
target_compile_options(nfshp2 PRIVATE -include ${CMAKE_SOURCE_DIR}/${X}/platform/xr_log.h)
set_source_files_properties(src/main.c src/recomp_manual.c PROPERTIES INCLUDE_DIRECTORIES "${CMAKE_SOURCE_DIR}/${X}/overlay;${CMAKE_SOURCE_DIR}/${X}/enhance"
    COMPILE_DEFINITIONS "RECOMP_ENV_HAVE_ENHANCE_KEYS;XBOXRECOMP_HAVE_OVERLAY=1;$<$<STREQUAL:${NFS_PGO},gen>:NFS_PGO_GEN=1>")
set(GEN_FLAGS -O2 -w -fwrapv -DRECOMP_MEM_OFFSET_CONST)
if(NOT ANDROID)                                    # a shared library there
    list(APPEND GEN_FLAGS -ftls-model=local-exec)
endif()
set_source_files_properties(${GEN} PROPERTIES COMPILE_OPTIONS "${GEN_FLAGS}")
# The generated files that hold most of the game thread's time in play get the profile too (config/hot_files.txt).
if(NFS_PGO AND NOT ANDROID)
    file(STRINGS config/hot_files.txt HOT)
    if(NFS_PGO STREQUAL "gen")
        set(HOT_FLAGS "-fprofile-generate;-fprofile-dir=${CMAKE_SOURCE_DIR}/pgo")
    else()
        set(HOT_FLAGS "-fprofile-use=${CMAKE_SOURCE_DIR}/pgo;-fprofile-correction;-fprofile-partial-training;-Wno-missing-profile;-Wno-coverage-mismatch")
    endif()
    set_property(SOURCE ${HOT} APPEND PROPERTY COMPILE_OPTIONS ${HOT_FLAGS})
endif()
add_library(toolkit INTERFACE)
target_link_libraries(toolkit INTERFACE $<LINK_ONLY:xboxrecomp>)
target_link_libraries(nfshp2 PRIVATE toolkit)
target_link_options(nfshp2 PRIVATE -Wl,--wrap=pthread_create)      # src/recomp_manual.c
if(NFS_PGO STREQUAL "gen")
    target_link_options(nfshp2 PRIVATE -fprofile-generate)
endif()
