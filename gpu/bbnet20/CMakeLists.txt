# bbport online module, second generation: libbbnet20.so. shadPS4 v0.20.0's network, NP and
# shadNet sources (vendor/shadps4, 529ceb3, with vendor-changes.diff) and The Hunter's Dream
# backend (thd/, from droogie/bbhost), as Supermedo/Awaken put them together
# (SHADNET-PORT.md). The port's only online module (src/runtime_net.c loads it, BB_NET_MODULE
# overrides the path; the former shadp2p module gpu/bbnet was removed 2026-10-26). Hidden
# symbols and -Bsymbolic: its C++ never meets libbbgpu's.

set(BBPORT_VERSION "0.6-pre1")
set(BBNET_VENDOR "${CMAKE_CURRENT_SOURCE_DIR}/vendor/shadps4")
set(SHADNET_PROTO_OUT20 "${CMAKE_CURRENT_BINARY_DIR}/shadnet_proto_gen")
file(MAKE_DIRECTORY "${SHADNET_PROTO_OUT20}")
# Cross builds (Windows from Linux) run the build machine's protoc, of the sysroot's version.
set(BBNET_PROTOC protobuf::protoc)
if (CMAKE_CROSSCOMPILING)
    find_program(BBNET_HOST_PROTOC protoc NO_CMAKE_FIND_ROOT_PATH REQUIRED)
    set(BBNET_PROTOC "${BBNET_HOST_PROTOC}")
endif()
add_custom_command(
    OUTPUT "${SHADNET_PROTO_OUT20}/shadnet.pb.cc" "${SHADNET_PROTO_OUT20}/shadnet.pb.h"
    COMMAND ${BBNET_PROTOC} "--proto_path=${BBNET_VENDOR}/shadnet"
            "--cpp_out=${SHADNET_PROTO_OUT20}" "${BBNET_VENDOR}/shadnet/shadnet.proto"
    DEPENDS "${BBNET_VENDOR}/shadnet/shadnet.proto")
add_custom_command(
    OUTPUT "${SHADNET_PROTO_OUT20}/coop.pb.cc" "${SHADNET_PROTO_OUT20}/coop.pb.h"
    COMMAND ${BBNET_PROTOC} "--proto_path=${CMAKE_CURRENT_SOURCE_DIR}/yt/server/coop"
            "--cpp_out=${SHADNET_PROTO_OUT20}" "${CMAKE_CURRENT_SOURCE_DIR}/yt/server/coop/coop.proto"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/yt/server/coop/coop.proto")
add_custom_target(bbcoop_revision
    COMMAND ${CMAKE_COMMAND} -DOUT=${CMAKE_CURRENT_BINARY_DIR}/include/bbcoop_revision.h
            -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/.. -P ${CMAKE_CURRENT_SOURCE_DIR}/yt/bbcoop/revision.cmake
    BYPRODUCTS ${CMAKE_CURRENT_BINARY_DIR}/include/bbcoop_revision.h)
file(GLOB_RECURSE BBNET20_SOURCES CONFIGURE_DEPENDS
    vendor/shadps4/core/libraries/net/*.cpp vendor/shadps4/core/libraries/network/*.cpp
    vendor/shadps4/core/libraries/np/*.cpp vendor/shadps4/core/net/*.cpp
    vendor/shadps4/shadnet/*.cpp)
# Trophies, commerce and the profile and Facebook dialogs stay in the C runtime.
list(FILTER BBNET20_SOURCES EXCLUDE REGEX
    "np_trophy|trophy_ui|np_sns_facebook_dialog|np_profile_dialog/|np_commerce/")
file(GLOB BBNET20_COOP_SOURCES CONFIGURE_DEPENDS coop/*.cpp)
file(GLOB BBNET20_YT_SOURCES CONFIGURE_DEPENDS
    yt/bbcoop/*.cpp yt/core/core/bloodborne_*.cpp yt/core/core/guest_hook.cpp
    yt/server/coop/world_log.cpp yt/server/coop/coop_messages.cpp
    yt/server/coop/trade.cpp yt/server/coop/duel.cpp)
file(GLOB BBNET20_THD_SOURCES CONFIGURE_DEPENDS thd/*.cpp compat/common/*.cpp)
# Gen 19 (shadp2p 0.6.x) P2P framing, opt-in with BB_NET_GEN=19 (extra/net/; see SHADOW_CHANGES.md). # [extra]
list(APPEND BBNET20_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/../../extra/net/bbport_p2p_legacy.cpp") # [extra]

add_library(bbnet20 SHARED ${BBNET20_SOURCES} ${BBNET20_THD_SOURCES}
    ${BBNET20_COOP_SOURCES} ${BBNET20_YT_SOURCES}
    "${SHADNET_PROTO_OUT20}/shadnet.pb.cc" "${SHADNET_PROTO_OUT20}/coop.pb.cc" bbnet_glue.cpp)
add_dependencies(bbnet20 bbcoop_revision)
target_include_directories(bbnet20 PRIVATE include coop coop/monocypher compat . .. ../shim
    yt yt/bbcoop yt/core yt/server yt/server/coop "${CMAKE_CURRENT_BINARY_DIR}/include" "${BBNET_VENDOR}"
    "${BBNET_VENDOR}/shadnet" "${SHADNET_PROTO_OUT20}" ../third_party/imgui ../third_party/httplib
    ${CMAKE_CURRENT_SOURCE_DIR}/../../extra)
if (CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU") # [extra]
    target_compile_options(bbnet20 PRIVATE -iquote ${CMAKE_CURRENT_SOURCE_DIR}/../..)
else()
    target_include_directories(bbnet20 PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../..)
endif() # [extra]
# The version the shadNet client reports to the server (BB_CLIENT_VERSION overrides it).
target_compile_definitions(bbnet20 PRIVATE BOOST_ASIO_STANDALONE NDEBUG
    CPPHTTPLIB_OPENSSL_SUPPORT CPPHTTPLIB_ZLIB_SUPPORT BBNET_PORT_VERSION="${BBPORT_VERSION}"
    BLOODBORNE_PARTY_DEATH_ALWAYS=1 BLOODBORNE_PARTY_HUD=1 BLOODBORNE_NATIVE_PORT=1
    LOG_NOTICE=LOG_INFO)
target_compile_options(bbnet20 PRIVATE -fvisibility=hidden -fvisibility-inlines-hidden
    -Wno-deprecated-declarations -Wno-missing-field-initializers)
target_link_libraries(bbnet20 PRIVATE nlohmann_json::nlohmann_json protobuf::libprotobuf
    OpenSSL::SSL OpenSSL::Crypto ZLIB::ZLIB "${MINIUPNPC_LIBRARY}" Vulkan::Headers fmt::fmt
    Boost::headers magic_enum::magic_enum Zydis::Zydis xbyak)
if (WIN32)
    # Windows: bbgpu is inside bb-probe.exe (static), so bbnet20.dll takes the few functions it
    # needs (log, paths, guest code hooks) from the executable's import library, not a second copy
    # of the GPU library. Next to bb-probe.exe as bin/bbnet20.dll (no "lib" prefix).
    target_include_directories(bbnet20 PRIVATE $<TARGET_PROPERTY:bbgpu,INTERFACE_INCLUDE_DIRECTORIES>)
    target_compile_definitions(bbnet20 PRIVATE $<TARGET_PROPERTY:bbgpu,INTERFACE_COMPILE_DEFINITIONS>)
    # wepoll (piscisaureus/wepoll v1.5.8, BSD-2-Clause): epoll over AFD for shadPS4's host_net.
    target_sources(bbnet20 PRIVATE ../third_party/wepoll/wepoll.c)
    target_include_directories(bbnet20 PRIVATE ../third_party/wepoll)
    set_target_properties(bb-probe PROPERTIES ENABLE_EXPORTS ON)
    target_link_options(bb-probe PRIVATE -Wl,--export-all-symbols)
    target_link_libraries(bbnet20 PRIVATE bb-probe ws2_32 iphlpapi crypt32 PkgConfig::SDL3)
    set_target_properties(bbnet20 PROPERTIES PREFIX "" RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
else()
    target_link_options(bbnet20 PRIVATE -Wl,-Bsymbolic -Wl,--exclude-libs,ALL)
    set_target_properties(bbnet20 PROPERTIES BUILD_RPATH "\$ORIGIN" INSTALL_RPATH "\$ORIGIN"
        LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
    target_link_libraries(bbnet20 PRIVATE bbgpu)
endif()
target_include_directories(bbnet20 PRIVATE "${MINIUPNPC_INCLUDE}")

# Golden vectors for the opt-in Gen 19 P2P codec (BB_NET_GEN=19). It compiles the codec alone: # [extra]
# no crypto, no vendored codec implementation, no shared module. # [extra]
add_executable(bbnet20-p2p-legacy-test EXCLUDE_FROM_ALL # [extra]
    ../../tests/test_bbport_p2p_legacy.cpp ../../extra/net/bbport_p2p_legacy.cpp) # [extra]
target_compile_options(bbnet20-p2p-legacy-test PRIVATE -UNDEBUG -Wall -Wextra -Werror) # [extra]
target_include_directories(bbnet20-p2p-legacy-test PRIVATE # [extra]
    .. "${BBNET_VENDOR}" "${CMAKE_CURRENT_SOURCE_DIR}/../..") # [extra]

# Unit & in-process integration tests for The Hunter's Dream long polling, connect timeout floor,
# and 64 KB UDP P2P datagram framing: ninja -C out/gpu thd-net-test && out/gpu/thd-net-test
add_executable(thd-net-test EXCLUDE_FROM_ALL ../../tests/test_thd_net.cpp
    thd/thd_session.cpp thd/thd_net.cpp)
target_include_directories(thd-net-test PRIVATE include . .. ../shim "${BBNET_VENDOR}"
    ../third_party/httplib)
if (CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(thd-net-test PRIVATE -iquote ${CMAKE_CURRENT_SOURCE_DIR}/../..)
else()
    target_include_directories(thd-net-test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../..)
endif()
target_compile_definitions(thd-net-test PRIVATE BOOST_ASIO_STANDALONE CPPHTTPLIB_OPENSSL_SUPPORT
    CPPHTTPLIB_ZLIB_SUPPORT BBNET_PORT_VERSION="${BBPORT_VERSION}")
target_compile_options(thd-net-test PRIVATE -UNDEBUG -Wall -Wextra -Wno-deprecated-declarations
    -Wno-missing-field-initializers)
target_link_libraries(thd-net-test PRIVATE nlohmann_json::nlohmann_json OpenSSL::SSL
    OpenSSL::Crypto ZLIB::ZLIB Vulkan::Headers fmt::fmt)
if (WIN32)
    target_link_libraries(thd-net-test PRIVATE ws2_32 iphlpapi crypt32)
else()
    target_link_libraries(thd-net-test PRIVATE pthread)
endif()
