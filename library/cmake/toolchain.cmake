message(STATUS "Build Type: ${CMAKE_BUILD_TYPE}")

function(check_libromfs_generator)
    if (NOT DEFINED LIBROMFS_PREBUILT_GENERATOR OR NOT EXISTS "${LIBROMFS_PREBUILT_GENERATOR}")
        if (EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/libromfs-generator")
            set(LIBROMFS_PREBUILT_GENERATOR "${CMAKE_CURRENT_SOURCE_DIR}/libromfs-generator" PARENT_SCOPE)
        else ()
            message(FATAL_ERROR "libromfs-generator has not been built, please refer to borealis/build_libromfs_generator.sh for more information")
        endif ()
    endif()
endfunction()

if (PLATFORM_DESKTOP)
    message(STATUS "building for Desktop")
    set(CMAKE_CXX_FLAGS_DEBUG "$ENV{CXXFLAGS} -O0 -g2 -ggdb -Wall")
    set(CMAKE_CXX_FLAGS_RELEASE "$ENV{CXXFLAGS} -O3 -Wall")
    if (NOT USE_GLFW AND NOT USE_SDL2)
        set(USE_GLFW ON)
    endif ()
elseif (PLATFORM_IOS OR PLATFORM_TVOS)
    if(PLATFORM_IOS)
        message(STATUS "building for iOS")
    elseif (PLATFORM_TVOS)
        message(STATUS "building for tvOS")
    endif ()
    set(ENABLE_STRICT_TRY_COMPILE ON)
    if (NOT DEFINED BOREALIS_LIBRARY)
        message(FATAL_ERROR BOREALIS_LIBRARY is not defined)
    endif ()
    set(CMAKE_TOOLCHAIN_FILE ${BOREALIS_LIBRARY}/cmake/ios.toolchain.cmake CACHE STRING "")
    set(USE_SDL2 ON)
    set(USE_GLFW OFF)
    if (NOT USE_GLES2)
        set(USE_GLES3 ON)
    endif()
    set(USE_LIBROMFS ON)
    if(PLATFORM_IOS)
        set(CMAKE_XCODE_ATTRIBUTE_TARGETED_DEVICE_FAMILY "1,2") # iphone, ipad
    elseif(PLATFORM_TVOS)
        set(CMAKE_XCODE_ATTRIBUTE_TARGETED_DEVICE_FAMILY "3") # tvos
    endif()
    check_libromfs_generator()
elseif(PLATFORM_ANDROID)
    message(STATUS "building for Android")
    set(USE_SDL2 ON)
    set(USE_GLFW OFF)
    if (NOT USE_GLES3)
        set(USE_GLES2 ON)
    endif()
    set(USE_LIBROMFS ON)
    check_libromfs_generator()
elseif(PLATFORM_PSV)
    message(STATUS "building for PSVita")
    set(USE_SDL2 OFF)
    set(USE_GLFW OFF)
    if (NOT USE_GXM)
        set(USE_GLES2 ON)
        set(USE_SDL2 ON)
    endif ()
    if (NOT DEFINED ENV{VITASDK})
        message(FATAL_ERROR "Please define VITASDK to point to your SDK path!")
    endif ()
    set(CMAKE_TOOLCHAIN_FILE "$ENV{VITASDK}/share/vita.toolchain.cmake" CACHE PATH "toolchain file")
    set(VITASDK $ENV{VITASDK} CACHE BOOL "VITASDK")
    include("${VITASDK}/share/vita.cmake" REQUIRED)
    add_definitions(-D__psp2__ -D__PSV__)
    add_compile_options(-Wno-error=pedantic -Wno-psabi)
elseif(PLATFORM_PS4)
    message(STATUS "building for PS4")
    set(USE_SDL2 ON)
    set(USE_GLFW OFF)
    set(USE_GLES2 ON)
    if (NOT DEFINED ENV{OPENORBIS})
        message(FATAL_ERROR "Please set OPENORBIS in your environment. export OPENORBIS=<path to>/openorbis")
    endif ()
    set(OPENORBIS $ENV{OPENORBIS} CACHE BOOL "OPENORBIS")
    set(CMAKE_TOOLCHAIN_FILE "${OPENORBIS}/cmake/ps4.cmake" CACHE PATH "toolchain file")
    add_definitions(-DPS4 -D__PS4__)
elseif (PLATFORM_SWITCH2)
    message(STATUS "building for SWITCH 2")
    if (NOT DEFINED ENV{DEVKITPRO})
        message(FATAL_ERROR "Set DEVKITPRO to the SDK containing libounce")
    endif ()
    set(DEVKITPRO $ENV{DEVKITPRO} CACHE BOOL "DEVKITPRO")
    set(USE_SDL2 OFF)
    set(USE_GLFW OFF)
    if (NOT USE_DEKO3D)
        set(USE_EGL ON)
        set(USE_GLES3 ON)
    endif ()
    set(CMAKE_TOOLCHAIN_FILE "${DEVKITPRO}/libounce/cmake/Switch2.cmake" CACHE FILEPATH "Switch 2 SDK toolchain")
    set(CMAKE_CXX_STANDARD_INCLUDE_DIRECTORIES
            "${DEVKITPRO}/libounce/include;${DEVKITPRO}/portlibs/switch2/include;${DEVKITPRO}/portlibs/switch/include"
            CACHE STRING "" FORCE)
elseif (PLATFORM_SWITCH)
    message(STATUS "building for SWITCH")
    if (NOT DEFINED ENV{DEVKITPRO})
        message(FATAL_ERROR "Please set DEVKITPRO in your environment. export DEVKITPRO=<path to>/devkitpro")
    endif ()
    set(DEVKITPRO $ENV{DEVKITPRO} CACHE BOOL "DEVKITPRO")
    set(CMAKE_TOOLCHAIN_FILE "${DEVKITPRO}/cmake/Switch.cmake" CACHE PATH "toolchain file")
    if (NOT USE_GLFW AND NOT USE_SDL2 AND NOT USE_DEKO3D)
        set(USE_EGL ON)
        set(USE_GLES3 ON)
    endif ()
    add_definitions(-isystem "${DEVKITPRO}/portlibs/switch/include")
else()
    message(FATAL_ERROR "Please set build target. Example: -DPLATFORM_DESKTOP=ON or -DPLATFORM_SWITCH=ON")
endif ()

# graphics drivers
if (USE_DEKO3D)
    message(STATUS "USE_DEKO3D")
    set(BOREALIS_USE_DEKO3D ON)
elseif (USE_D3D11)
    message(STATUS "USE_D3D11")
    set(BOREALIS_USE_D3D11 ON)
elseif (USE_GXM)
    message(STATUS "USE_GXM")
    set(BOREALIS_USE_GXM ON)
elseif (USE_METAL)
    message(STATUS "USE_METAL")
    set(BOREALIS_USE_METAL ON)
elseif (USE_GL2)
    message(STATUS "USE_GL2")
    add_definitions(-DUSE_GL2)
elseif (USE_GLES2)
    message(STATUS "USE_GLES2")
    add_definitions(-DUSE_GLES2)
elseif (USE_GLES3)
    message(STATUS "USE_GLES3")
    add_definitions(-DUSE_GLES3)
else ()
    message(STATUS "USE_GL3/4")
endif ()

# SDL or GLFW
if (USE_SDL2)
    message(STATUS "SDL2")
    set(USE_SDL2 ON)
    set(USE_GLFW OFF)
    add_definitions(-D__SDL2__)
elseif (USE_GLFW)
    message(STATUS "GLFW")
    set(USE_SDL2 OFF)
    set(USE_GLFW ON)
    add_definitions(-D__GLFW__)
elseif (PLATFORM_SWITCH)
    message(STATUS "Switch: native libnx window")
else ()
    message(STATUS "SDL2 AND GLFW is both disabled, make sure this is what you want")
endif ()

if (USE_EGL)
    message(STATUS "Using EGL")
    add_definitions(-DUSE_EGL)
elseif (NOT USE_D3D11 AND NOT USE_DEKO3D AND NOT USE_GXM)
    message(STATUS "Using native GL")
endif ()

if (SIMPLE_HIGHLIGHT)
    message(STATUS "Enable SIMPLE_HIGHLIGHT")
    add_definitions(-DSIMPLE_HIGHLIGHT)
endif ()

if (USE_STD_THREAD)
    message(STATUS "Enable std thread")
    add_definitions(-DBOREALIS_USE_STD_THREAD)
endif ()

function(program_target target source)
    if (WIN32 AND NOT WIN32_TERMINAL)
        add_executable(${target} WIN32 ${source})
    elseif (PLATFORM_ANDROID)
        add_library(${target} SHARED)
        target_sources(${target} PRIVATE ${source})
    else ()
        add_executable(${target} ${source})
    endif ()
endfunction()

function(ios_bundle iosStoryBoard assets plist name version)
    set(IOS_CODE_SIGN_IDENTITY "" CACHE STRING "The code sign identity to use when building the IPA.")
    set(IOS_GUI_IDENTIFIER "" CACHE STRING "The package name")
    if(IOS_CODE_SIGN_IDENTITY STREQUAL "")
        set(IOS_CODE_SIGNING_ENABLED NO)
    else()
        set(IOS_CODE_SIGNING_ENABLED YES)
    endif()
    if (IOS_GUI_IDENTIFIER STREQUAL "")
        set(IOS_GUI_IDENTIFIER "${PACKAGE_NAME}")
        message(WARNING "Using default package name: ${PACKAGE_NAME}")
    endif ()
    set(IOS_SPLASH_STORYBOARD "${iosStoryBoard}")
    set(IOS_ASSETS ${assets})
    set_target_properties(${PROJECT_NAME} PROPERTIES
            XCODE_ATTRIBUTE_CODE_SIGN_IDENTITY "${IOS_CODE_SIGN_IDENTITY}"
            XCODE_ATTRIBUTE_CODE_SIGNING_ALLOWED "${IOS_CODE_SIGNING_ENABLED}"
            XCODE_ATTRIBUTE_CODE_SIGNING_REQUIRED "${IOS_CODE_SIGNING_ENABLED}"
            BUNDLE TRUE
            MACOSX_BUNDLE_INFO_PLIST ${plist}
            MACOSX_BUNDLE TRUE
            MACOSX_BUNDLE_GUI_IDENTIFIER ${IOS_GUI_IDENTIFIER}
            MACOSX_BUNDLE_BUNDLE_NAME ${name}
            MACOSX_BUNDLE_BUNDLE_VERSION "${version}"
            MACOSX_BUNDLE_SHORT_VERSION_STRING "${version}"
            XCODE_ATTRIBUTE_ENABLE_BITCODE NO
            XCODE_ATTRIBUTE_SKIP_INSTALL NO
            XCODE_ATTRIBUTE_ASSETCATALOG_COMPILER_APPICON_NAME "AppIcon"
            )
    set_property(
            SOURCE ${IOS_ASSETS}
            PROPERTY MACOSX_PACKAGE_LOCATION "Resources"
    )
    set_property(
            SOURCE ${IOS_SPLASH_STORYBOARD}
            PROPERTY MACOSX_PACKAGE_LOCATION "Resources"
    )
    target_sources(${PROJECT_NAME} PRIVATE
            ${IOS_ASSETS}
            ${IOS_SPLASH_STORYBOARD}
            )
endfunction()

function(linux_install res res_install svg_icon icon_res_dir icon_res_list appdata desktop)
    message("install prefix: ${CMAKE_INSTALL_PREFIX}")
    # bin
    install(TARGETS ${PROJECT_NAME}
            DESTINATION ${CMAKE_INSTALL_PREFIX}/bin)
    if (NOT DEFINED CMAKE_INSTALL_SHARE_DIR)
        set(CMAKE_INSTALL_SHARE_DIR ${CMAKE_INSTALL_PREFIX}/share)
    endif ()
    # resources
    install(DIRECTORY ${res}
            DESTINATION ${res_install}
            FILE_PERMISSIONS OWNER_READ OWNER_WRITE GROUP_READ WORLD_READ)
    # svg icon
    install(FILES ${svg_icon}
            DESTINATION ${CMAKE_INSTALL_SHARE_DIR}/icons/hicolor/scalable/apps
            PERMISSIONS OWNER_READ OWNER_WRITE GROUP_READ WORLD_READ)
    # png icon
    foreach (icon_dir ${icon_res_list})
        install(FILES ${icon_res_dir}/${icon_dir}/${PACKAGE_NAME}.png
                DESTINATION ${CMAKE_INSTALL_SHARE_DIR}/icons/hicolor/${icon_dir}/apps
                PERMISSIONS OWNER_READ OWNER_WRITE GROUP_READ WORLD_READ)
    endforeach ()
    # appdata
    install(FILES ${appdata}
            DESTINATION ${CMAKE_INSTALL_SHARE_DIR}/metainfo
            PERMISSIONS OWNER_READ OWNER_WRITE GROUP_READ WORLD_READ)
    # desktop
    configure_file("${desktop}" "${CMAKE_BINARY_DIR}/${PACKAGE_NAME}.desktop")
    install(FILES "${CMAKE_BINARY_DIR}/${PACKAGE_NAME}.desktop" DESTINATION ${CMAKE_INSTALL_SHARE_DIR}/applications)
endfunction()

function(add_libromfs app res)
    message(STATUS "USE LIBROMFS")
    add_definitions(-DUSE_LIBROMFS)
    set(LIBROMFS_PROJECT_NAME ${app} PARENT_SCOPE)
    set(LIBROMFS_RESOURCE_LOCATION "${res}" PARENT_SCOPE)
endfunction()

function(git_info tag short)
    # Add git info
    find_package(Git)
    if(GIT_FOUND)
        execute_process(COMMAND ${GIT_EXECUTABLE} describe --always --tags
                TIMEOUT 5
                WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
                OUTPUT_VARIABLE GIT_TAG_VERSION
                OUTPUT_STRIP_TRAILING_WHITESPACE
                )
        execute_process(COMMAND ${GIT_EXECUTABLE} rev-parse --short HEAD
                TIMEOUT 5
                WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
                OUTPUT_VARIABLE GIT_TAG_SHORT
                OUTPUT_STRIP_TRAILING_WHITESPACE
                )
        message(STATUS "building from git tag: ${GIT_TAG_VERSION}")
        message(STATUS "building from git commit: ${GIT_TAG_SHORT}")
    else ()
        set(GIT_TAG_VERSION "")
        set(GIT_TAG_SHORT "")
    endif ()
    set(${tag} ${GIT_TAG_VERSION} PARENT_SCOPE)
    set(${short} ${GIT_TAG_SHORT} PARENT_SCOPE)
endfunction()

# switch platform
# glsl -> deko3d dksh
function(gen_dksh romfs_dir)
    if (NOT DEFINED BOREALIS_LIBRARY)
        message(FATAL_ERROR BOREALIS_LIBRARY is not defined)
    endif ()
    set(SHADER_BASE "${BOREALIS_LIBRARY}/lib/extern/nanovg/deko3d/shaders")

    file(MAKE_DIRECTORY "${romfs_dir}")

    if (PLATFORM_SWITCH2)
        find_program(NX_UAM2_EXE NAMES uam2 HINTS "${DEVKITPRO}/tools/bin")
        if (NX_UAM2_EXE)
            execute_process(COMMAND ${NX_UAM2_EXE} -s vert -o "${romfs_dir}/fill_vsh.dksh" "${SHADER_BASE}/fill_vsh.glsl" TIMEOUT 5)
            execute_process(COMMAND ${NX_UAM2_EXE} -s frag -o "${romfs_dir}/fill_aa_fsh.dksh" "${SHADER_BASE}/fill_aa_fsh.glsl" TIMEOUT 5)
            execute_process(COMMAND ${NX_UAM2_EXE} -s frag -o "${romfs_dir}/fill_fsh.dksh" "${SHADER_BASE}/fill_fsh.glsl" TIMEOUT 5)
        else ()
            # No uam2: copy the prebuilt Ampere dksh files from shaders/switch2.
            set(PREBUILT_SWITCH2 "${SHADER_BASE}/switch2")
            foreach (shader IN ITEMS fill_vsh fill_aa_fsh fill_fsh)
                get_filename_component(source_name "${SHADER_BASE}/${shader}.glsl" NAME)
                file(READ "${SHADER_BASE}/${shader}.glsl" source_text)
                string(REPLACE "\r" "" source_text "${source_text}")
                string(SHA256 source_hash "${source_text}")
                file(STRINGS "${PREBUILT_SWITCH2}/glsl.sha256" prebuilt_hash REGEX " ${source_name}")
                string(REGEX REPLACE "^([0-9a-f]+) .*$" "\\1" prebuilt_hash "${prebuilt_hash}")
                if (NOT EXISTS "${PREBUILT_SWITCH2}/${shader}.dksh" OR NOT prebuilt_hash STREQUAL source_hash)
                    message(FATAL_ERROR "${PREBUILT_SWITCH2} has no shader built from ${SHADER_BASE}/${shader}.glsl, install uam2 to compile it")
                endif ()
                configure_file("${PREBUILT_SWITCH2}/${shader}.dksh" "${romfs_dir}/${shader}.dksh" COPYONLY)
            endforeach ()
        endif ()
    else ()
        find_program(NX_UAM_EXE NAMES uam HINTS "${DEVKITPRO}/tools/bin")
        if (NOT NX_UAM_EXE)
            message(FATAL_ERROR "Could not find uam: try installing uam")
        endif ()
        execute_process(COMMAND ${NX_UAM_EXE} -s vert -o "${romfs_dir}/fill_vsh.dksh" "${SHADER_BASE}/fill_vsh.glsl" TIMEOUT 5)
        execute_process(COMMAND ${NX_UAM_EXE} -s frag -o "${romfs_dir}/fill_aa_fsh.dksh" "${SHADER_BASE}/fill_aa_fsh.glsl" TIMEOUT 5)
        execute_process(COMMAND ${NX_UAM_EXE} -s frag -o "${romfs_dir}/fill_fsh.dksh" "${SHADER_BASE}/fill_fsh.glsl" TIMEOUT 5)
    endif ()
endfunction()
