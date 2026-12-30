project(xrNetServer)
set(NETSERV_SRC_FILES)

# Files import
file(GLOB_RECURSE NETSERV_SOURCE_ALL_FILES CONFIGURE_DEPENDS "*.cpp" "*.h")

# Source groups
source_group("kernel" FILES ${NETSERV_SOURCE_ALL_FILES})

# Apply list
list(APPEND NETSERV_SRC_FILES ${NETSERV_SOURCE_ALL_FILES})

# Remove unused files
if (NOT IXRAY_NETWORK_SUPPORTED)
	list(FILTER NETSERV_SRC_FILES EXCLUDE REGEX "NET_(ClientSteam|ServerSteam|Steam)[.]cpp$")
endif()
if (WIN32)
    list(FILTER NETSERV_SRC_FILES EXCLUDE REGEX "PosixSocksHelper.cpp")
else()
    list(FILTER NETSERV_SRC_FILES EXCLUDE REGEX "WinsocksHelper.cpp")
endif()

# xrNetServer project
add_library(xrNetServer SHARED ${NETSERV_SRC_FILES})
target_include_directories(xrNetServer PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_include_directories(xrNetServer PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../xrCore/")

# Project defines
target_compile_definitions(xrNetServer PRIVATE XR_NETSERVER_EXPORTS)
target_compile_definitions(xrNetServer PRIVATE _USRDLL)

if (IXRAY_NETWORK_SUPPORTED)
	target_compile_definitions(xrNetServer PUBLIC XR_MP_BUILD)
endif()

# Linker list
target_link_libraries(xrNetServer PUBLIC xrCore)

if (WIN32)
    target_link_libraries(xrNetServer PRIVATE WindowsSDK::WS2_32)
    target_link_libraries(xrNetServer PRIVATE WindowsSDK::DXGUID)
endif()

# Move precompiled header
target_validate_pch(xrNetServer ${CMAKE_CURRENT_SOURCE_DIR})

# Steam Sockets
if(IXRAY_NETWORK_SUPPORTED)
    target_link_libraries(xrNetServer PUBLIC Steam::Sockets)
    target_link_libraries(xrNetServer PRIVATE Steamworks::Steamworks)
endif()

ixray_split_compile(xrNetServer)
