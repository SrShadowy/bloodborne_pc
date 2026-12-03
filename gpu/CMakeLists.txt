# bbport GPU library: shadPS4 video core + shader recompiler + Gnm/VideoOut
# drivers, adapted to the native_probe runtime through shims in shim/.
cmake_minimum_required(VERSION 3.24)
project(bbgpu LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
if (NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()
# Frame pointers keep the loader's thread dumps (watchdog, SIGUSR2 sampling) walkable.
add_compile_options(-fno-omit-frame-pointer)

# bbport: link-time optimization (BB_LTO, default on) and profile-guided optimization
# (BB_PGO: off, generate = instrumented build writing into BB_PGO_DIR, use = build with that
# profile). Covers bbgpu and the static libraries linked into it. No -march: the same build
# runs on the Steam Deck.
option(BB_LTO "Link-time optimization of bbgpu" ON)
set(BB_MARCH "off" CACHE STRING "Target CPU architecture for compiler optimizations (-march)")
if (NOT BB_MARCH STREQUAL "off")
    add_compile_options(-march=${BB_MARCH})
endif()
set(BB_PGO "off" CACHE STRING "Profile-guided optimization: off, generate, use")
set(BB_PGO_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../pgo" CACHE PATH "Profile directory")
if (BB_LTO)
    include(CheckIPOSupported)
    check_ipo_supported(RESULT bb_ipo_ok OUTPUT bb_ipo_error)
    if (bb_ipo_ok)
        set(CMAKE_INTERPROCEDURAL_OPTIMIZATION ON)
    else()
        message(WARNING "LTO unavailable: ${bb_ipo_error}")
    endif()
endif()
if (CMAKE_CXX_COMPILER_ID MATCHES "Clang" AND BB_PGO STREQUAL "generate")
    # Clang (the Windows build, llvm-mingw): instrumented, the profile written to BB_PGO_FILE's
    # directory as bbport-%p.profraw (merged with llvm-profdata into BB_PGO_FILE for "use").
    add_compile_options(-fprofile-instr-generate -fprofile-update=atomic)
    add_link_options(-fprofile-instr-generate)
    add_compile_definitions(BB_PGO_GENERATE BB_PGO_CLANG)
elseif (CMAKE_CXX_COMPILER_ID MATCHES "Clang" AND BB_PGO STREQUAL "use")
    set(BB_PGO_FILE "${BB_PGO_DIR}/bbport.profdata" CACHE FILEPATH "Merged Clang profile")
    add_compile_options(-fprofile-instr-use=${BB_PGO_FILE} -Wno-profile-instr-out-of-date
                        -Wno-profile-instr-unprofiled -Wno-backend-plugin)
elseif (BB_PGO STREQUAL "generate")
    # Atomic counters: the GPU, recording, preparation and copy threads run the same code.
    # Profile files named relative to the build directory (not its absolute path): moving the
    # checkout (game_files/native_probe -> bbport) left a profile nothing matched, silently.
    add_compile_options(-fprofile-generate=${BB_PGO_DIR} -fprofile-update=atomic
                        -fprofile-prefix-path=${CMAKE_BINARY_DIR})
    add_link_options(-fprofile-generate=${BB_PGO_DIR})
    add_compile_definitions(BB_PGO_GENERATE)
elseif (BB_PGO STREQUAL "use")
    # Partial training keeps unprofiled code optimized normally; counters from concurrent
    # threads can be slightly inconsistent (correction). Functions changed since the profile
    # (or built differently for it, bbgpu_init) are compiled without it.
    add_compile_options(-fprofile-use=${BB_PGO_DIR} -fprofile-partial-training
                        -fprofile-prefix-path=${CMAKE_BINARY_DIR}
                        -fprofile-correction -Wno-missing-profile -Wno-coverage-mismatch)
endif()

if(IS_DIRECTORY "$ENV{HOME}/.local/lib")
    link_directories("$ENV{HOME}/.local/lib")
endif()

find_package(Vulkan REQUIRED)
find_package(fmt REQUIRED)
find_package(Boost REQUIRED)
find_package(magic_enum QUIET)
if(NOT magic_enum_FOUND)
    # Header-only; packaged on few systems (the Windows cross build's MSYS2 has none).
    include(FetchContent)
    FetchContent_Declare(magic_enum GIT_REPOSITORY https://github.com/Neargye/magic_enum.git GIT_TAG v0.9.7 GIT_SUBMODULES "") # [extra]
    FetchContent_MakeAvailable(magic_enum)
endif()
find_package(tsl-robin-map QUIET) # [extra] REQUIRED -> QUIET + FetchContent
if(NOT tsl-robin-map_FOUND)
    # [extra] Header-only; MSYS2 clang64 has no package for it (same pattern as magic_enum above).
    include(FetchContent)
    FetchContent_Declare(tsl-robin-map GIT_REPOSITORY https://github.com/Tessil/robin-map.git GIT_TAG v1.4.1 GIT_SUBMODULES "") # [extra]
    FetchContent_MakeAvailable(tsl-robin-map)
endif()
find_package(xbyak QUIET) # [extra]
if(NOT xbyak_FOUND)
    # [extra] Header-only x86-64 JIT assembler; Linux gets it from the system (libxbyak-dev),
    # MSYS2 clang64 has no package (same pattern as magic_enum above).
    include(FetchContent)
    FetchContent_Declare(xbyak GIT_REPOSITORY https://github.com/herumi/xbyak.git GIT_TAG v7.44 GIT_SUBMODULES "") # [extra]
    FetchContent_MakeAvailable(xbyak)
endif()
if(TARGET xbyak::xbyak AND NOT TARGET xbyak)
    add_library(xbyak INTERFACE IMPORTED)
    target_link_libraries(xbyak INTERFACE xbyak::xbyak)
endif()
find_package(VulkanMemoryAllocator CONFIG QUIET)
if (NOT TARGET GPUOpen::VulkanMemoryAllocator)
    # The header alone, without its CMake package (MSYS2: include/vma/vk_mem_alloc.h).
    find_path(VMA_INCLUDE_DIR vk_mem_alloc.h PATH_SUFFIXES vma REQUIRED)
    add_library(GPUOpen::VulkanMemoryAllocator INTERFACE IMPORTED)
    target_include_directories(GPUOpen::VulkanMemoryAllocator INTERFACE ${VMA_INCLUDE_DIR})
endif()
find_package(PkgConfig REQUIRED)
pkg_check_modules(XXHASH REQUIRED IMPORTED_TARGET libxxhash)
pkg_check_modules(SDL3 REQUIRED IMPORTED_TARGET sdl3)
if (NOT WIN32)
    pkg_check_modules(X11 REQUIRED IMPORTED_TARGET x11)
endif()
find_package(miniz QUIET)
if(NOT miniz_FOUND)
    # Distributions without a miniz package (Debian, Ubuntu: #136): built from its release.
    include(FetchContent)
    FetchContent_Declare(miniz GIT_REPOSITORY https://github.com/richgel999/miniz.git GIT_TAG 3.1.2 GIT_SUBMODULES "") # [extra]
    FetchContent_MakeAvailable(miniz)
    if(NOT TARGET miniz::miniz)
        add_library(miniz::miniz ALIAS miniz)
    endif()
endif()
find_package(Zydis REQUIRED)
find_program(GLSLANG_COMPILER NAMES glslang glslangValidator REQUIRED)

set(SIRIT_USE_SYSTEM_SPIRV_HEADERS OFF CACHE BOOL "" FORCE)
if (WIN32)
    # Every target, the third-party ones too: what glibc and MSVC have and MinGW does not.
    include_directories(BEFORE platform/win32/include)
    enable_language(RC)
    # Bit-fields laid out as on Linux (GCC's way), not MSVC's: the GPU registers and the PS4's
    # structures are declared with them.
    add_compile_options($<$<COMPILE_LANGUAGE:C,CXX>:-mno-ms-bitfields>)
    add_compile_options("$<$<COMPILE_LANGUAGE:C,CXX>:SHELL:-include ${CMAKE_CURRENT_SOURCE_DIR}/platform/win32/include/bbport_win32.h>")
endif()
add_subdirectory(third_party/sirit EXCLUDE_FROM_ALL)

# bbport: FSR 3.1 temporal upscaling / frame generation, native Vulkan (MIT, FireBurn/FSR-Vulkan).
set(FFX_VK_PORTABLE_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(FFX_VK_PORTABLE_BUILD_PROBE OFF CACHE BOOL "" FORCE)
add_subdirectory(third_party/fsr-vulkan EXCLUDE_FROM_ALL)

# Host shaders -> headers: SPIR-V arrays from glslang, in bbgpu/shaders/.
set(SHADER_INCLUDE ${CMAKE_CURRENT_BINARY_DIR}/include)
set(SHADER_HEADERS "")
function(add_shader_header SOURCE OUT_DIR SHADER_NAME)
    set(OUT ${OUT_DIR}/${SHADER_NAME}.h)
    string(TOUPPER ${SHADER_NAME} SYMBOL)
    set(DEFINES ${ARGN})
    list(TRANSFORM DEFINES PREPEND "-D")
    add_custom_command(OUTPUT ${OUT}
        COMMAND ${CMAKE_COMMAND} -E make_directory ${OUT_DIR}
        COMMAND ${GLSLANG_COMPILER} --target-env vulkan1.3 -o ${OUT} --vn ${SYMBOL} ${DEFINES}
                -I${CMAKE_CURRENT_SOURCE_DIR}/third_party/amd-fsr1 ${SOURCE}
        COMMAND ${CMAKE_COMMAND} "-DHEADER_FILE=${OUT}" -P ${CMAKE_CURRENT_SOURCE_DIR}/render/shaders/header.cmake
        DEPENDS ${SOURCE} VERBATIM)
    set(SHADER_HEADERS ${SHADER_HEADERS} ${OUT} PARENT_SCOPE)
endfunction()
set(OWN_SHADER_DIR ${SHADER_INCLUDE}/bbgpu/shaders)
function(add_own_shader FILENAME SHADER_NAME)
    add_shader_header(${CMAKE_CURRENT_SOURCE_DIR}/${FILENAME} ${OWN_SHADER_DIR} ${SHADER_NAME} ${ARGN})
    set(SHADER_HEADERS ${SHADER_HEADERS} PARENT_SCOPE)
endfunction()
add_own_shader(render/shaders/depth_from_color.frag depth_from_color_frag)
add_own_shader(render/shaders/texel_copy.frag texel_copy_frag)
add_own_shader(render/shaders/texel_copy.frag texel_copy_msaa_frag MSAA_SOURCE=1)
add_own_shader(buffers/shaders/fault_scan.comp fault_scan_comp)
add_own_shader(render/shaders/fullscreen.vert fullscreen_vert)
add_own_shader(render/shaders/present_encode.frag present_encode_frag)
add_own_shader(upscale/shaders/camera_motion.comp camera_motion_comp)
# GT-VBAO in place of the game's SSAO (upscale/vk_vbao.cpp, docs/vbao.md; contributed by redditor69).
add_own_shader(upscale/shaders/vbao.comp vbao_comp)
add_own_shader(upscale/shaders/vbao_blur.comp vbao_blur_comp)
add_own_shader(upscale/shaders/vbao_blur.comp vbao_blur_rgba_comp OUTPUT_RGBA=1)
add_own_shader(upscale/shaders/vbao_view.comp vbao_view_comp)
add_own_shader(upscale/shaders/upscale_merge.comp upscale_merge_comp)
add_own_shader(upscale/shaders/upscale_reactive.comp upscale_reactive_comp)
add_own_shader(upscale/shaders/taa.comp taa_comp)
add_own_shader(upscale/shaders/taa_sharpen.comp taa_sharpen_comp)
add_own_shader(upscale/shaders/fsr1_easu.comp fsr1_easu_comp)
add_own_shader(upscale/shaders/taa_sharpen.comp taa_sharpen_ldr_comp LDR_OUTPUT=1)
add_own_shader(upscale/shaders/fsr4_color.comp fsr4_decode_comp)
add_own_shader(upscale/shaders/fsr4_color.comp fsr4_encode_comp ENCODE=1)
add_own_shader(upscale/shaders/fsr4_reactive.comp fsr4_reactive_comp)
add_own_shader(upscale/shaders/fg_display_lut.comp fg_display_lut_comp)
# SMAA 1x for anti_aliasing=smaa (upscale/vk_smaa.cpp; third_party/smaa, MIT).
add_own_shader(upscale/shaders/smaa.comp smaa_edges_comp PASS=0)
add_own_shader(upscale/shaders/smaa.comp smaa_weights_comp PASS=1)
add_own_shader(upscale/shaders/smaa.comp smaa_blend_comp PASS=2)
# bbport: FSR 3.1 frame generation passes compiled here (ffx_vk.cpp ffxVkShaderOverride): the SDK's
# GLSL with its own headers, as FidelityFX_SC builds them (-Os, Vulkan 1.2), changed where faster.
set(FFX_GPU_DIR ${CMAKE_CURRENT_SOURCE_DIR}/third_party/fsr-vulkan/upstream/ffx-1.1.4/sdk/include/FidelityFX/gpu)
# The port's changed copies of SDK headers: a change to one rebuilds every pass.
file(GLOB_RECURSE FFX_OWN_HEADERS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/upscale/shaders/ffx/*.h)
function(add_ffx_shader FILENAME SHADER_NAME)
    set(OUT ${OWN_SHADER_DIR}/${SHADER_NAME}.h)
    string(TOUPPER ${SHADER_NAME} SYMBOL)
    set(DEFINES ${ARGN})
    list(TRANSFORM DEFINES PREPEND "-D")
    add_custom_command(OUTPUT ${OUT}
        COMMAND ${CMAKE_COMMAND} -E make_directory ${OWN_SHADER_DIR}
        COMMAND ${GLSLANG_COMPILER} --target-env vulkan1.2 -S comp -Os -o ${OUT} --vn ${SYMBOL}
                -DFFX_GPU=1 -DFFX_GLSL=1 ${DEFINES} -I${CMAKE_CURRENT_SOURCE_DIR}/upscale/shaders/ffx -I${FFX_GPU_DIR}
                ${CMAKE_CURRENT_SOURCE_DIR}/${FILENAME}
        COMMAND ${CMAKE_COMMAND} "-DHEADER_FILE=${OUT}" -P ${CMAKE_CURRENT_SOURCE_DIR}/render/shaders/header.cmake
        DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/${FILENAME} ${FFX_OWN_HEADERS} VERBATIM)
    set(SHADER_HEADERS ${SHADER_HEADERS} ${OUT} PARENT_SCOPE)
endfunction()
add_ffx_shader(upscale/shaders/ffx/of_v5.comp ffx_of_v5 FFX_HALF=0 FFX_OPTICALFLOW_OPTION_HDR_COLOR_INPUT=0)
add_ffx_shader(upscale/shaders/ffx/of_v5.comp ffx_of_v5_hdr FFX_HALF=0 FFX_OPTICALFLOW_OPTION_HDR_COLOR_INPUT=1)
add_ffx_shader(upscale/shaders/ffx/of_v5.comp ffx_of_v5_16 FFX_HALF=1 FFX_OPTICALFLOW_OPTION_HDR_COLOR_INPUT=0)
add_ffx_shader(upscale/shaders/ffx/of_v5.comp ffx_of_v5_16_hdr FFX_HALF=1 FFX_OPTICALFLOW_OPTION_HDR_COLOR_INPUT=1)
# BB_OF_FAST: the finest optical flow level takes the coarser one's vectors (no search).
add_ffx_shader(upscale/shaders/ffx/of_v5.comp ffx_of_v5_fast FFX_HALF=0 FFX_OPTICALFLOW_OPTION_HDR_COLOR_INPUT=0 BB_OF_LEVEL0_PREDICT=1)
add_ffx_shader(upscale/shaders/ffx/of_v5.comp ffx_of_v5_hdr_fast FFX_HALF=0 FFX_OPTICALFLOW_OPTION_HDR_COLOR_INPUT=1 BB_OF_LEVEL0_PREDICT=1)
add_ffx_shader(upscale/shaders/ffx/of_v5.comp ffx_of_v5_16_fast FFX_HALF=1 FFX_OPTICALFLOW_OPTION_HDR_COLOR_INPUT=0 BB_OF_LEVEL0_PREDICT=1)
add_ffx_shader(upscale/shaders/ffx/of_v5.comp ffx_of_v5_16_hdr_fast FFX_HALF=1 FFX_OPTICALFLOW_OPTION_HDR_COLOR_INPUT=1 BB_OF_LEVEL0_PREDICT=1)
add_ffx_shader(upscale/shaders/ffx/fi_interpolation.comp ffx_fi_interpolation FFX_HALF=0)
add_ffx_shader(upscale/shaders/ffx/fi_interpolation.comp ffx_fi_interpolation_check FFX_HALF=0 BB_FI_HARDWARE_BILINEAR=2)
add_own_shader(render/shaders/buffer_multi_copy.comp buffer_multi_copy_comp)
add_own_shader(render/shaders/atlas_decode.comp atlas_decode_comp)
add_own_shader(render/shaders/occlusion_resolve.comp occlusion_resolve_comp)
add_own_shader(render/shaders/gpu_timestamp.comp gpu_timestamp_comp)
add_own_shader(render/shaders/indirect_guard.comp indirect_guard_comp)
add_own_shader(render/shaders/indirect_draw_guard.comp indirect_draw_guard_comp)
add_own_shader(upscale/shaders/depth_resample.frag depth_resample_frag)
add_own_shader(upscale/shaders/depth_resample.frag depth_stencil_resample_frag HAS_STENCIL=1)
add_own_shader(upscale/shaders/depth_resample.frag depth_stencil_bits_frag STENCIL_BITS=1)
add_own_shader(upscale/shaders/camera_motion.comp camera_motion_debug_comp DEBUG_OVERLAY=1)
foreach(BPP IN ITEMS 8 16 32 64 96 128)
    add_own_shader(textures/shaders/detile.comp detile_micro_${BPP}_comp BITS_PER_PIXEL=${BPP} IS_MACRO_TILED=0)
    add_own_shader(textures/shaders/detile.comp detile_macro_${BPP}_comp BITS_PER_PIXEL=${BPP} IS_MACRO_TILED=1)
endforeach()
add_custom_target(host_shaders DEPENDS ${SHADER_HEADERS})

file(GLOB_RECURSE RECOMPILER CONFIGURE_DEPENDS shader/*.cpp)
# Own utilities (types, logging, paths, locks, containers): common/.
file(GLOB COMMON CONFIGURE_DEPENDS common/*.cpp common/logging/*.cpp)
# Own system libraries (Gnm, VideoOut, AvPlayer, event queues, interrupts): platform/.
file(GLOB_RECURSE PLATFORM_SOURCES CONFIGURE_DEPENDS platform/*.cpp)
# platform/win32: the POSIX subset over Win32 (with its headers in platform/win32/include).
if (NOT WIN32)
    list(FILTER PLATFORM_SOURCES EXCLUDE REGEX "/platform/win32/")
endif()
pkg_check_modules(FFMPEG REQUIRED IMPORTED_TARGET libavformat libavcodec libavutil libswscale libswresample)
file(GLOB SHIM_SOURCES CONFIGURE_DEPENDS shim/*.cpp shim/*/*.cpp)
# The layer's own modules (independent of the shadPS4 code): layer/.
file(GLOB LAYER_SOURCES CONFIGURE_DEPENDS layer/*.cpp)
# Game profiles (what the translator knows about one game, out of its core): games/.
file(GLOB GAME_SOURCES CONFIGURE_DEPENDS games/*.cpp games/*/*.cpp)
# The translator's own command processor (docs/TRANSLATOR_ARCHITECTURE.ru.md, step 2): cp/.
file(GLOB CP_SOURCES CONFIGURE_DEPENDS cp/*.cpp memory/*.cpp gcn/*.cpp textures/*.cpp buffers/*.cpp vulkan/*.cpp)
# The translator's rendering pieces (labels, timestamps, occlusion, draw preparation, profiling,
# frame capture, prompts): render/. Temporal upscaling, motion vectors, scene resolution: upscale/.
file(GLOB RENDER_SOURCES CONFIGURE_DEPENDS render/*.cpp)
file(GLOB UPSCALE_SOURCES CONFIGURE_DEPENDS upscale/*.cpp upscale/fsr411/*.cpp)
# Windows: linked into bb-probe.exe (a DLL cannot leave the runtime's symbols to the executable
# that loads it, as -Wl,--allow-shlib-undefined does on Linux).
if (WIN32)
    set(BBGPU_LIBRARY_TYPE STATIC)
else()
    set(BBGPU_LIBRARY_TYPE SHARED)
endif()
add_library(bbgpu ${BBGPU_LIBRARY_TYPE} ${RECOMPILER} ${COMMON} ${PLATFORM_SOURCES} ${SHIM_SOURCES} ${LAYER_SOURCES} ${GAME_SOURCES} ${CP_SOURCES}
    ${RENDER_SOURCES} ${UPSCALE_SOURCES})
add_dependencies(bbgpu host_shaders)
# In-game settings menu: Dear ImGui (third_party/imgui, MIT) with its Vulkan backend, and an
# embedded Cyrillic font (third_party/fonts).
target_sources(bbgpu PRIVATE ../extra/ui/modals/bbport_coop_map.cpp
    ../extra/ui/modals/bbport_coop_trade.cpp
    ../extra/ui/modals/bbport_coop_duel.cpp) # [extra]
target_sources(bbgpu PRIVATE third_party/imgui/imgui.cpp third_party/imgui/imgui_draw.cpp
    third_party/imgui/imgui_tables.cpp third_party/imgui/imgui_widgets.cpp
    third_party/imgui/backends/imgui_impl_vulkan.cpp)
target_include_directories(bbgpu PRIVATE third_party/imgui third_party/imgui/backends
    ${CMAKE_CURRENT_SOURCE_DIR}/../extra
    ${CMAKE_CURRENT_SOURCE_DIR}/../extra/core
    ${CMAKE_CURRENT_SOURCE_DIR}/../extra/core/debugger
    ${CMAKE_CURRENT_SOURCE_DIR}/../extra/core/screenshot
    ${CMAKE_CURRENT_SOURCE_DIR}/../extra/core/shader_tracker
    ${CMAKE_CURRENT_SOURCE_DIR}/../extra/core/camera
    ${CMAKE_CURRENT_SOURCE_DIR}/../extra/core/engine_fixes
    ${CMAKE_CURRENT_SOURCE_DIR}/../extra/core/frame_pacing
    ${CMAKE_CURRENT_SOURCE_DIR}/../extra/ui
    ${CMAKE_CURRENT_SOURCE_DIR}/../extra/ui/scaleform
    ${CMAKE_CURRENT_SOURCE_DIR}/../extra/ui/keyboard
    ${CMAKE_CURRENT_SOURCE_DIR}/../extra/ui/tabs
    ${CMAKE_CURRENT_SOURCE_DIR}/../extra/ui/views
    ${CMAKE_CURRENT_SOURCE_DIR}/../extra/ui/modals
    ${CMAKE_CURRENT_SOURCE_DIR}/../extra/management
    ${CMAKE_CURRENT_SOURCE_DIR}/../extra/management/prompts
    ${CMAKE_CURRENT_SOURCE_DIR}/../extra/management/hud
    ${CMAKE_CURRENT_SOURCE_DIR}/../extra/management/sections
    ${CMAKE_CURRENT_SOURCE_DIR}/../extra/management/i18n
    ${CMAKE_CURRENT_SOURCE_DIR}/../extra/contact
    ${CMAKE_CURRENT_SOURCE_DIR}/../extra/contact/rpc
    ${CMAKE_CURRENT_SOURCE_DIR}/../extra/contact/game_data
    ${CMAKE_CURRENT_SOURCE_DIR}/../extra/memoryDev
    ${CMAKE_CURRENT_SOURCE_DIR}/../debugger
    ${CMAKE_CURRENT_SOURCE_DIR}/../ui)
file(GLOB_RECURSE EXTRA_SOURCES CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/../extra/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../extra/*.c)
list(FILTER EXTRA_SOURCES EXCLUDE REGEX "extra/hosts/")
# Gen 19 P2P codec: libbbnet20 only, it uses that module's private headers. # [extra]
list(FILTER EXTRA_SOURCES EXCLUDE REGEX "extra/net/bbport_p2p_legacy\\.cpp$") # [extra]
target_sources(bbgpu PRIVATE ${EXTRA_SOURCES})
if (CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU") # [extra]
    target_compile_options(bbgpu PRIVATE -iquote ${CMAKE_CURRENT_SOURCE_DIR}/..)
else()
    target_include_directories(bbgpu PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/..)
endif() # [extra]
# Dear ImGui stays private to libbbgpu.so. The library is linked into bb-probe, so its exports are
# in the global symbol scope; a Vulkan layer carrying its own Dear ImGui without -Bsymbolic
# (vkShade 0.1) had its ImGui_ImplVulkan_Init bound to this copy, which called the Vulkan loader
# with the layer's down-chain physical device handle ("Invalid physicalDevice", abort).
set_source_files_properties(third_party/imgui/imgui.cpp third_party/imgui/imgui_draw.cpp
    third_party/imgui/imgui_tables.cpp third_party/imgui/imgui_widgets.cpp
    third_party/imgui/backends/imgui_impl_vulkan.cpp PROPERTIES
    COMPILE_OPTIONS "-fvisibility=hidden;-fvisibility-inlines-hidden")
target_compile_definitions(bbgpu PRIVATE IMGUI_IMPL_VULKAN_NO_PROTOTYPES
    BB_FONT_PATH="${CMAKE_CURRENT_SOURCE_DIR}/third_party/fonts/DejaVuSans.ttf")
set_source_files_properties(shim/bbport_overlay.cpp PROPERTIES
    OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/fonts/DejaVuSans.ttf")
target_include_directories(bbgpu PRIVATE . shim shim/rpc layer games cp ${SHADER_INCLUDE} third_party/gcn/include third_party/half/include)
if (WIN32)
    target_include_directories(bbgpu PUBLIC platform/win32/include)
endif()
target_compile_definitions(bbgpu PRIVATE BOOST_ASIO_STANDALONE NDEBUG)
target_compile_options(bbgpu PRIVATE -Wno-deprecated-declarations -Wno-missing-field-initializers)
# Loaded with bb-probe at startup (DT_NEEDED, never dlopen): thread_local access without a
# TLS descriptor call (_dl_tlsdesc_return was ~2% of the draw recording thread).
if (NOT WIN32)
    target_compile_options(bbgpu PRIVATE -ftls-model=initial-exec)
    # Runtime symbols (runtime_memory_*, runtime_process_*) resolve against bb-probe.
    set_target_properties(bbgpu PROPERTIES
        BUILD_RPATH "\$ORIGIN:\$ORIGIN/../../lib:\$ORIGIN/../lib"
        INSTALL_RPATH "\$ORIGIN:\$ORIGIN/../../lib:\$ORIGIN/../lib")
    if(IS_DIRECTORY "$ENV{HOME}/.local/lib")
        target_link_options(bbgpu PRIVATE "-Wl,-rpath,$ENV{HOME}/.local/lib")
    endif()
endif()
target_link_libraries(bbgpu PRIVATE ffx-vulkan::portable ffx-vulkan::fsr4-v07-vulkan)
# Trophy names: trophy00.trp decrypted with the user's trophy key (shim/bbport_trophies.cpp).
# Without OpenSSL the unlocks are kept and shown by number.
find_package(OpenSSL QUIET COMPONENTS Crypto)
if (OpenSSL_FOUND)
    target_link_libraries(bbgpu PRIVATE OpenSSL::Crypto)
    target_compile_definitions(bbgpu PRIVATE BB_TROPHY_DECRYPT=1)
else()
    message(STATUS "Trophy names: off (OpenSSL's libcrypto missing; unlocks shown by number)")
endif()
target_link_libraries(bbgpu PUBLIC Vulkan::Headers fmt::fmt Boost::headers magic_enum::magic_enum
    tsl::robin_map xbyak GPUOpen::VulkanMemoryAllocator PkgConfig::XXHASH PkgConfig::SDL3 PkgConfig::FFMPEG miniz::miniz Zydis::Zydis sirit) # [extra] +xbyak
if (NOT WIN32)
    target_link_libraries(bbgpu PUBLIC PkgConfig::X11)
endif()

# Windows: the runtime (src/, C) and this library in one bb-probe.exe (on Linux build.sh links the
# runtime against libbbgpu.so). Below 1 TiB stay the host heap and thread stacks the game packs
# into 40-bit fields: no high-entropy address randomization.
if (WIN32)
    file(GLOB BB_RUNTIME_SOURCES CONFIGURE_DEPENDS ../src/runtime*.c)
    file(GLOB BB_ATRAC9_SOURCES CONFIGURE_DEPENDS ../third_party/LibAtrac9/C/src/*.c)
    add_library(bbatrac9 STATIC ${BB_ATRAC9_SOURCES})
    target_compile_options(bbatrac9 PRIVATE -w)
    add_executable(bb-probe ../src/probe.c ../src/vulkan_smoke.c ${BB_RUNTIME_SOURCES}
        platform/win32/bb-probe.rc)
    set_target_properties(bb-probe PROPERTIES C_STANDARD 11 C_EXTENSIONS ON)
    target_include_directories(bb-probe PRIVATE .. ../src)
    target_compile_options(bb-probe PRIVATE $<$<COMPILE_LANGUAGE:C>:-Wall -Wextra>)
    target_link_libraries(bb-probe PRIVATE -Wl,--whole-archive bbgpu -Wl,--no-whole-archive bbatrac9 pthread ws2_32 bcrypt dbghelp winmm onecore
        ${Vulkan_LIBRARIES})
    # Plain -l names in the packages' CMake files (Zydis: Zycore) are found in the sysroot.
    foreach(root ${CMAKE_FIND_ROOT_PATH})
        target_link_directories(bb-probe PRIVATE ${root}/lib)
    endforeach()
    target_link_options(bb-probe PRIVATE -Wl,--disable-high-entropy-va
        -Wl,--stack,16777216 -Wl,--error-limit=0)
endif()

# Explicit test targets; neither launches the game nor needs a Vulkan device.
set_source_files_properties(../src/runtime_coop.c PROPERTIES INCLUDE_DIRECTORIES ${CMAKE_CURRENT_SOURCE_DIR}/..) # [extra] tests link bbgpu, which calls bbcoop_*
add_executable(trophy-test EXCLUDE_FROM_ALL ../tests/test_trophies.cpp shim/bbport_trophy_data.cpp)
target_compile_options(trophy-test PRIVATE -UNDEBUG -Wall -Wextra -Werror)
target_include_directories(trophy-test PRIVATE shim)
add_executable(motion-history-test EXCLUDE_FROM_ALL ../tests/test_motion_history.cpp)
target_compile_options(motion-history-test PRIVATE -UNDEBUG -Wall -Wextra -Werror)
target_include_directories(motion-history-test PRIVATE ..)
add_executable(motion-shader-test EXCLUDE_FROM_ALL ../tests/test_motion_shaders.cpp ../tests/test_gpu_runtime_stubs.cpp ../src/runtime_coop.c) # [extra]
target_include_directories(motion-shader-test PRIVATE . shim ${SHADER_INCLUDE} third_party/gcn/include)
target_link_libraries(motion-shader-test PRIVATE bbgpu)
add_executable(ui-composition-test EXCLUDE_FROM_ALL ../tests/test_ui_composition.cpp)
target_compile_options(ui-composition-test PRIVATE -UNDEBUG -Wall -Wextra -Werror)
target_include_directories(ui-composition-test PRIVATE ..)
add_executable(cp-decoder-test EXCLUDE_FROM_ALL ../tests/test_cp_decoder.cpp cp/cp_decoder.cpp)
target_compile_options(cp-decoder-test PRIVATE -UNDEBUG -Wall -Wextra -Werror)
target_include_directories(cp-decoder-test PRIVATE cp)
add_executable(fx-init-clear-test EXCLUDE_FROM_ALL ../tests/test_fx_init_clear.cpp cp/cp_decoder.cpp)
target_compile_options(fx-init-clear-test PRIVATE -UNDEBUG -Wall -Wextra -Werror)
target_include_directories(fx-init-clear-test PRIVATE . shim)
# [extra] F0a: the assert artifact writer (site sanitize, name/dedup); no GPU.
add_executable(assert-dump-test EXCLUDE_FROM_ALL ../tests/test_assert_dump.cpp render/assert_dump.cpp)
target_compile_options(assert-dump-test PRIVATE -UNDEBUG -Wall -Wextra -Werror)
target_include_directories(assert-dump-test PRIVATE . shim)
add_executable(effect-flags-test EXCLUDE_FROM_ALL ../tests/test_effect_flags.cpp)
target_compile_options(effect-flags-test PRIVATE -UNDEBUG -Wall -Wextra -Werror)
target_include_directories(effect-flags-test PRIVATE shim)
file(GLOB BBPORT_STRINGS_SOURCES CONFIGURE_DEPENDS ../extra/management/i18n/*.cpp)
add_executable(settings-test EXCLUDE_FROM_ALL ../tests/test_settings.cpp
    shim/bbport_settings.cpp
    ${BBPORT_STRINGS_SOURCES})
target_compile_options(settings-test PRIVATE -UNDEBUG -Wall -Wextra -Werror)
target_include_directories(settings-test PRIVATE . .. shim ../extra/management/i18n)

add_executable(bbt-table-test EXCLUDE_FROM_ALL ../tests/test_bbt_table.cpp ../tests/test_gpu_runtime_stubs.cpp ../src/runtime_coop.c) # [extra]
target_compile_options(bbt-table-test PRIVATE -UNDEBUG -fPIC)
target_include_directories(bbt-table-test PRIVATE .. ../debugger ../extra/core/debugger)
target_link_libraries(bbt-table-test PRIVATE bbgpu)

add_executable(assembler-pattern-test EXCLUDE_FROM_ALL ../tests/test_assembler_pattern.cpp ../tests/test_gpu_runtime_stubs.cpp ../src/runtime_coop.c) # [extra]
target_compile_options(assembler-pattern-test PRIVATE -UNDEBUG -fPIC)
target_include_directories(assembler-pattern-test PRIVATE .. ../debugger ../ui ../extra/core/debugger ../extra/ui)
target_link_libraries(assembler-pattern-test PRIVATE bbgpu)

# The clip-space matrices DLSS Frame Generation gets (upscale/camera_matrices.h): no GPU.
add_executable(camera-matrices-test EXCLUDE_FROM_ALL ../tests/test_camera_matrices.cpp)
target_compile_options(camera-matrices-test PRIVATE -UNDEBUG -Wall -Wextra -Werror)
target_include_directories(camera-matrices-test PRIVATE ..)

# The mouse camera's angle fold (extra/core/camera/bbport_mouse_camera_internal.h). The guest is
# not needed: the fold is a pure function, and this is the regression test for the freeze it caused
# (a loop that never ended for an infinity -- see SHADOW_CHANGES.md entry 125).
add_executable(mouse-camera-angle-test EXCLUDE_FROM_ALL ../tests/test_mouse_camera_angle.cpp)
target_compile_options(mouse-camera-angle-test PRIVATE -UNDEBUG -Wall -Wextra -Werror)
target_include_directories(mouse-camera-angle-test PRIVATE ../extra/core/camera)

# When a mirror is made again over its valid blocks only (gpu/layer/layer_mirror_policy.h). Pure,
# no Vulkan device: the regression test for the default run of 0.7 that compacted nothing at all
# (SHADOW_CHANGES.md entry 126).
add_executable(layer-mirror-policy-test EXCLUDE_FROM_ALL ../tests/test_layer_mirror_policy.cpp)
target_compile_options(layer-mirror-policy-test PRIVATE -UNDEBUG -Wall -Wextra -Werror)
target_include_directories(layer-mirror-policy-test PRIVATE .)

# Where the texture collector's marks sit for a budget (gpu/textures/texture_cache_marks.h). Pure,
# no Vulkan device: the regression test for the "apu" preset on a 2 GB card, where the marks were
# 80 % of the nominal 2048 MiB while the driver reported 1378-1499 MiB (a log from a GTX 1050).
add_executable(texture-cache-marks-test EXCLUDE_FROM_ALL ../tests/test_texture_cache_marks.cpp)
target_compile_options(texture-cache-marks-test PRIVATE -UNDEBUG -Wall -Wextra -Werror)
target_include_directories(texture-cache-marks-test PRIVATE .)

# Guest memory Vulkan type selection (gpu/shim/bbport_guest_memory_types.h). Pure, no Vulkan
# device: regression test for Intel UMA iGPUs (eDeviceLocal fallback) and discrete ReBAR GPUs.
add_executable(guest-memory-types-test EXCLUDE_FROM_ALL ../tests/test_guest_memory_types.cpp)
target_compile_options(guest-memory-types-test PRIVATE -UNDEBUG -Wall -Wextra -Werror)
target_include_directories(guest-memory-types-test PRIVATE .)
target_link_libraries(guest-memory-types-test PRIVATE Vulkan::Headers)

# The stall report's thread dump (gpu/platform/win32/posix_win32.cpp, bb_win32_dump_threads). Only
# runs on a stall in the real program, so this is the only place it is exercised: it must list the
# threads and walk through the system DLLs to the frames of this exe (SHADOW_CHANGES.md entry 124).
if(WIN32)
    add_executable(stall-dump-test EXCLUDE_FROM_ALL ../tests/test_stall_dump_threads.cpp
        platform/win32/posix_win32.cpp)
    target_compile_options(stall-dump-test PRIVATE -UNDEBUG -Wall -Wextra -Werror)
    target_include_directories(stall-dump-test PRIVATE . shim platform/win32/include)
    target_link_libraries(stall-dump-test PRIVATE psapi winmm pthread)
endif()

add_executable(scene-resolution-test EXCLUDE_FROM_ALL ../tests/test_scene_resolution.cpp ../tests/test_gpu_runtime_stubs.cpp ../src/runtime_coop.c) # [extra]
target_include_directories(scene-resolution-test PRIVATE . shim ${SHADER_INCLUDE} third_party/gcn/include)
# The test's Vulkan-Hpp inline methods have a different set of platform extensions
# from vk_platform.cpp. Keep them local and use an explicit dispatcher in the test.
target_compile_options(scene-resolution-test PRIVATE -UNDEBUG -fPIC)
set_source_files_properties(../tests/test_scene_resolution.cpp PROPERTIES
    COMPILE_OPTIONS "-fvisibility=hidden;-fvisibility-inlines-hidden")
target_link_libraries(scene-resolution-test PRIVATE bbgpu)
add_executable(taa-shader-test EXCLUDE_FROM_ALL ../tests/test_taa_shader.cpp ../tests/test_gpu_runtime_stubs.cpp ../src/runtime_coop.c) # [extra]
target_include_directories(taa-shader-test PRIVATE . shim ${SHADER_INCLUDE} third_party/gcn/include)
target_compile_options(taa-shader-test PRIVATE -UNDEBUG -fPIC)
set_source_files_properties(../tests/test_taa_shader.cpp PROPERTIES
    COMPILE_OPTIONS "-fvisibility=hidden;-fvisibility-inlines-hidden")
target_link_libraries(taa-shader-test PRIVATE bbgpu)
add_dependencies(taa-shader-test host_shaders)

add_executable(camera-motion-test EXCLUDE_FROM_ALL ../tests/test_camera_motion.cpp ../tests/test_gpu_runtime_stubs.cpp ../src/runtime_coop.c) # [extra]
target_include_directories(camera-motion-test PRIVATE . shim ${SHADER_INCLUDE} third_party/gcn/include)
target_compile_options(camera-motion-test PRIVATE -UNDEBUG -fPIC)
target_link_libraries(camera-motion-test PRIVATE bbgpu)
add_executable(frame-generation-test EXCLUDE_FROM_ALL ../tests/test_frame_generation.cpp ../tests/test_gpu_runtime_stubs.cpp ../src/runtime_coop.c) # [extra]
target_include_directories(frame-generation-test PRIVATE . shim ${SHADER_INCLUDE} third_party/gcn/include third_party/fsr-vulkan/include)
target_compile_options(frame-generation-test PRIVATE -UNDEBUG -fPIC)
set_source_files_properties(../tests/test_frame_generation.cpp PROPERTIES
    COMPILE_OPTIONS "-fvisibility=hidden;-fvisibility-inlines-hidden")
target_link_libraries(frame-generation-test PRIVATE bbgpu ffx-vulkan::portable)
add_dependencies(frame-generation-test host_shaders)

add_executable(translation-memory-test EXCLUDE_FROM_ALL ../tests/test_translation_memory.cpp
    ../tests/test_gpu_runtime_stubs.cpp ../src/runtime_coop.c) # [extra]
target_include_directories(translation-memory-test PRIVATE . shim ${SHADER_INCLUDE} third_party/gcn/include)
target_compile_options(translation-memory-test PRIVATE -UNDEBUG -fPIC)
set_source_files_properties(../tests/test_translation_memory.cpp PROPERTIES
    COMPILE_OPTIONS "-fvisibility=hidden;-fvisibility-inlines-hidden")
target_link_libraries(translation-memory-test PRIVATE bbgpu)

# Spare images on a real GPU (textures/image_spares.h): the time a texture costs the recording
# thread with and without them, the GPU busy.
add_executable(image-spares-test EXCLUDE_FROM_ALL ../tests/test_image_spares.cpp
    textures/image_spares.cpp vulkan/vk_common.cpp)
target_include_directories(image-spares-test PRIVATE . shim)
target_compile_options(image-spares-test PRIVATE -UNDEBUG)
target_link_libraries(image-spares-test PRIVATE Vulkan::Headers GPUOpen::VulkanMemoryAllocator)

# bbport: FSR 4 benchmark outside the game (tools/fsr4_bench.cpp): ninja -C out/gpu fsr4-bench.
add_executable(upscaler-support-test EXCLUDE_FROM_ALL ../tests/test_upscaler_support.cpp
    shim/bbport_settings.cpp
    ${BBPORT_STRINGS_SOURCES})
target_include_directories(upscaler-support-test PRIVATE . .. shim ../extra/management/i18n)
target_compile_options(upscaler-support-test PRIVATE -UNDEBUG)

add_executable(fsr4-bench EXCLUDE_FROM_ALL tools/fsr4_bench.cpp
    upscale/fsr411/fsr411.cpp)
target_include_directories(fsr4-bench PRIVATE . upscale/fsr411)
target_link_libraries(fsr4-bench PRIVATE ffx-vulkan::fsr4-v07-vulkan ffx-vulkan::fsr4-v07-assets Vulkan::Vulkan)

# bbport online module (gpu/bbnet20, libbbnet20.so): built when its libraries are there (shell.nix);
# BB_NET=OFF leaves it out. Without it the port plays offline.
option(BB_NET "Build the online module (shadNet)" ON)
if (BB_NET)
    # [extra] Try CONFIG mode first, then module search for distro compatibility (Ubuntu/Debian)
    find_package(Protobuf CONFIG QUIET)
    if (NOT Protobuf_FOUND)
        find_package(Protobuf QUIET)
    endif()
    find_package(nlohmann_json CONFIG QUIET)
    if (NOT nlohmann_json_FOUND)
        find_package(nlohmann_json QUIET)
    endif()
    find_package(OpenSSL QUIET)
    find_package(ZLIB QUIET)
    find_path(MINIUPNPC_INCLUDE miniupnpc.h PATH_SUFFIXES miniupnpc)
    find_library(MINIUPNPC_LIBRARY NAMES miniupnpc)
    if (Protobuf_FOUND AND nlohmann_json_FOUND AND OpenSSL_FOUND AND ZLIB_FOUND AND
        MINIUPNPC_INCLUDE AND MINIUPNPC_LIBRARY)
        add_subdirectory(bbnet20)
        # hosts transport test (tests/test_hosts_http.cpp): an in-process httplib server
        # plays the Hunter's Dream on 127.0.0.1 — no network, no Vulkan, no game.
        # Build it explicitly: ninja -C out/gpu hosts-http-test && out/gpu/hosts-http-test
        add_executable(hosts-http-test EXCLUDE_FROM_ALL ../tests/test_hosts_http.cpp
            ../extra/hosts/http_client.cpp)
        target_compile_options(hosts-http-test PRIVATE -UNDEBUG -Wall -Wextra -Werror)
        target_include_directories(hosts-http-test PRIVATE .. ../extra)
        target_include_directories(hosts-http-test SYSTEM PRIVATE third_party/httplib)
        target_compile_definitions(hosts-http-test PRIVATE CPPHTTPLIB_OPENSSL_SUPPORT
            CPPHTTPLIB_ZLIB_SUPPORT)
        target_link_libraries(hosts-http-test PRIVATE nlohmann_json::nlohmann_json
            OpenSSL::SSL OpenSSL::Crypto ZLIB::ZLIB)

        add_executable(hosts-session-test EXCLUDE_FROM_ALL ../tests/test_hosts_session.cpp
            ../extra/hosts/account.cpp
            ../extra/hosts/http_client.cpp
            ../extra/hosts/session_state.cpp
            ../extra/hosts/session_room.cpp
            ../extra/hosts/session_poll.cpp)
        target_compile_options(hosts-session-test PRIVATE -UNDEBUG -Wall -Wextra -Werror)
        target_include_directories(hosts-session-test PRIVATE .. ../extra)
        target_include_directories(hosts-session-test SYSTEM PRIVATE third_party/httplib)
        target_compile_definitions(hosts-session-test PRIVATE CPPHTTPLIB_OPENSSL_SUPPORT
            CPPHTTPLIB_ZLIB_SUPPORT)
        target_link_libraries(hosts-session-test PRIVATE nlohmann_json::nlohmann_json
            OpenSSL::SSL OpenSSL::Crypto ZLIB::ZLIB)
        message(STATUS "Online module: on (libbbnet20.so)")
    else()
        # Named one by one (#145: "the build has no online module" with no hint why).
        set(missing "")
        foreach(dep Protobuf nlohmann_json OpenSSL ZLIB)
            if (NOT ${dep}_FOUND)
                list(APPEND missing ${dep})
            endif()
        endforeach()
        if (NOT MINIUPNPC_INCLUDE OR NOT MINIUPNPC_LIBRARY)
            list(APPEND missing miniupnpc)
        endif()
        list(JOIN missing ", " missing)
        message(STATUS "Online module: off (missing: ${missing}; shell.nix lists the packages)")
    endif()
endif()

# bbport: the shader corpus replay (render/shader_capture.h): ninja -C out/gpu shader-corpus-test.
add_executable(shader-corpus-test EXCLUDE_FROM_ALL ../tests/test_shader_corpus.cpp
    ../tests/test_gpu_runtime_stubs.cpp ../src/runtime_coop.c) # [extra]
target_include_directories(shader-corpus-test PRIVATE . shim ${SHADER_INCLUDE} third_party/gcn/include third_party/half/include)
target_compile_options(shader-corpus-test PRIVATE -UNDEBUG -fPIC)
target_link_libraries(shader-corpus-test PRIVATE bbgpu)
if(WIN32) # [extra] posix_win32.cpp in bbgpu needs these on Windows (winmm+winpthreads)
    target_link_libraries(shader-corpus-test PRIVATE winmm pthread)
endif()

add_executable(srt-walker-fault-test EXCLUDE_FROM_ALL ../tests/test_srt_walker_fault.cpp
    ../tests/test_gpu_runtime_stubs.cpp ../src/runtime_coop.c) # [extra]
target_include_directories(srt-walker-fault-test PRIVATE . shim ${SHADER_INCLUDE} third_party/gcn/include third_party/half/include)
target_compile_options(srt-walker-fault-test PRIVATE -UNDEBUG -Wall -Wextra)
target_link_libraries(srt-walker-fault-test PRIVATE bbgpu)

add_executable(shader-discovery-test EXCLUDE_FROM_ALL ../tests/test_shader_discovery.cpp # [extra]
    ../tests/test_gpu_runtime_stubs.cpp ../src/runtime_coop.c) # [extra]
target_include_directories(shader-discovery-test PRIVATE . shim ${SHADER_INCLUDE} third_party/gcn/include third_party/half/include) # [extra]
target_compile_options(shader-discovery-test PRIVATE -iquote ${CMAKE_CURRENT_SOURCE_DIR}/.. -UNDEBUG -fPIC) # [extra]
target_link_libraries(shader-discovery-test PRIVATE bbgpu) # [extra]

add_executable(pipeline-reconstruct-test EXCLUDE_FROM_ALL ../tests/test_pipeline_reconstruct.cpp # [extra]
    ../tests/test_gpu_runtime_stubs.cpp ../src/runtime_coop.c) # [extra]
target_include_directories(pipeline-reconstruct-test PRIVATE . shim ${SHADER_INCLUDE} third_party/gcn/include third_party/half/include) # [extra]
target_compile_options(pipeline-reconstruct-test PRIVATE -iquote ${CMAKE_CURRENT_SOURCE_DIR}/.. -UNDEBUG -fPIC) # [extra]
target_link_libraries(pipeline-reconstruct-test PRIVATE bbgpu) # [extra]
set_target_properties(pipeline-reconstruct-test PROPERTIES # [extra]
    BUILD_RPATH "\$ORIGIN;\$ORIGIN/../lib;\$ORIGIN/../../lib" # [extra]
    INSTALL_RPATH "\$ORIGIN;\$ORIGIN/../lib;\$ORIGIN/../../lib") # [extra]

add_executable(shader-pack-test EXCLUDE_FROM_ALL ../tests/test_shader_pack.cpp # [extra]
    ../tests/test_gpu_runtime_stubs.cpp ../src/runtime_coop.c) # [extra]
target_include_directories(shader-pack-test PRIVATE . shim ${SHADER_INCLUDE} third_party/gcn/include third_party/half/include) # [extra]
target_compile_options(shader-pack-test PRIVATE -iquote ${CMAKE_CURRENT_SOURCE_DIR}/.. -UNDEBUG -fPIC) # [extra]
target_link_libraries(shader-pack-test PRIVATE bbgpu) # [extra]

if (WIN32)
    target_link_libraries(pipeline-reconstruct-test PRIVATE -mconsole pthread winmm onecore bcrypt)
    target_link_libraries(shader-discovery-test PRIVATE -mconsole pthread winmm onecore bcrypt)
    target_link_libraries(shader-pack-test PRIVATE -mconsole pthread winmm onecore bcrypt)
endif()

add_executable(scheduler-suspend-test EXCLUDE_FROM_ALL ../tests/test_scheduler_suspend.cpp
    ../tests/test_gpu_runtime_stubs.cpp ../src/runtime_coop.c) # [extra]
target_include_directories(scheduler-suspend-test PRIVATE . shim ${SHADER_INCLUDE} third_party/gcn/include)
target_compile_options(scheduler-suspend-test PRIVATE -UNDEBUG -fPIC)
set_source_files_properties(../tests/test_scheduler_suspend.cpp PROPERTIES
    COMPILE_OPTIONS "-fvisibility=hidden;-fvisibility-inlines-hidden")
target_link_libraries(scheduler-suspend-test PRIVATE bbgpu Vulkan::Headers GPUOpen::VulkanMemoryAllocator)
set_target_properties(scheduler-suspend-test PROPERTIES
    BUILD_RPATH "\$ORIGIN;\$ORIGIN/../lib;\$ORIGIN/../../lib"
    INSTALL_RPATH "\$ORIGIN;\$ORIGIN/../lib;\$ORIGIN/../../lib")

add_executable(perf-empirical-test EXCLUDE_FROM_ALL ../tests/test_perf_empirical.cpp)
target_include_directories(perf-empirical-test PRIVATE . shim ${SHADER_INCLUDE} third_party/gcn/include third_party/half/include)
target_compile_options(perf-empirical-test PRIVATE -iquote ${CMAKE_CURRENT_SOURCE_DIR}/.. -UNDEBUG -fPIC)
target_link_libraries(perf-empirical-test PRIVATE bbgpu Vulkan::Headers GPUOpen::VulkanMemoryAllocator)
target_link_options(perf-empirical-test PRIVATE -rdynamic)
set_target_properties(perf-empirical-test PROPERTIES
    BUILD_RPATH "\$ORIGIN;\$ORIGIN/../lib;\$ORIGIN/../../lib"
    INSTALL_RPATH "\$ORIGIN;\$ORIGIN/../lib;\$ORIGIN/../../lib")

add_executable(recorder-rest-test EXCLUDE_FROM_ALL ../tests/test_recorder_rest.cpp
    ../tests/test_gpu_runtime_stubs.cpp ../src/runtime_coop.c) # [extra]
target_include_directories(recorder-rest-test PRIVATE . shim ${SHADER_INCLUDE} third_party/gcn/include)
target_compile_options(recorder-rest-test PRIVATE -UNDEBUG -fPIC -Wall -Wextra)
set_source_files_properties(../tests/test_recorder_rest.cpp PROPERTIES
    COMPILE_OPTIONS "-fvisibility=hidden;-fvisibility-inlines-hidden")
target_link_libraries(recorder-rest-test PRIVATE bbgpu Vulkan::Headers GPUOpen::VulkanMemoryAllocator)
set_target_properties(recorder-rest-test PROPERTIES
    BUILD_RPATH "\$ORIGIN;\$ORIGIN/../lib;\$ORIGIN/../../lib"
    INSTALL_RPATH "\$ORIGIN;\$ORIGIN/../lib;\$ORIGIN/../../lib")
