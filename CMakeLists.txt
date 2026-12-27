cmake_minimum_required(VERSION 3.28)

project(SculptForge
    VERSION 0.1.1
    DESCRIPTION "Standalone Windows desktop 3D sculpting application"
    LANGUAGES CXX
)

if(WIN32)
    enable_language(RC)
    configure_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/resources/SculptForge.rc.in"
        "${CMAKE_CURRENT_BINARY_DIR}/SculptForge.rc"
        @ONLY
    )
    set(SCULPTFORGE_WINDOWS_ICON_RESOURCE "${CMAKE_CURRENT_BINARY_DIR}/SculptForge.rc")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(CTest)

add_library(SculptForgeCore STATIC
    src/core/Vec3.hpp
    src/core/Version.hpp
    src/core/Transform.hpp
    src/core/SceneSettings.hpp
    src/core/Mesh.hpp
    src/core/Mesh.cpp
    src/core/MeshTopology.hpp
    src/core/MeshTopology.cpp
    src/core/MeshPicker.hpp
    src/core/MeshPicker.cpp
    src/core/Subdivision.hpp
    src/core/Subdivision.cpp
    src/core/Remesh.hpp
    src/core/Remesh.cpp
    src/core/UvUnwrap.hpp
    src/core/UvUnwrap.cpp
    src/core/UVStudio.hpp
    src/core/UVStudio.cpp
    src/core/Primitives.hpp
    src/core/Primitives.cpp
    src/core/FiberGen.hpp
    src/core/FiberGen.cpp
    src/core/PoseRig.hpp
    src/core/PoseRig.cpp
    src/core/CommandRegistry.hpp
    src/core/CommandRegistry.cpp
    src/core/SelectionSets.hpp
    src/core/SelectionSets.cpp
    src/core/SculptLayer.hpp
    src/core/SubTool.hpp
    src/core/SubTool.cpp
    src/core/Alpha.hpp
    src/core/Alpha.cpp
    src/core/AlphaLibrary.hpp
    src/core/AlphaLibrary.cpp
    src/core/Brush.hpp
    src/core/Brush.cpp
    src/core/UndoHistory.hpp
    src/core/UndoHistory.cpp
    src/core/Document.hpp
    src/core/Document.cpp
)

target_include_directories(SculptForgeCore
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)

if(MSVC)
    target_compile_options(SculptForgeCore PRIVATE
        /W4
        /permissive-
        /utf-8
        /Zc:__cplusplus
    )
endif()

add_library(SculptForgeIO STATIC
    src/io/IoResult.hpp
    src/io/ObjIO.hpp
    src/io/ObjIO.cpp
    src/io/StlIO.hpp
    src/io/StlIO.cpp
    src/io/PlyIO.hpp
    src/io/PlyIO.cpp
    src/io/UsdIO.hpp
    src/io/UsdIO.cpp
    src/io/FbxAsciiIO.hpp
    src/io/FbxAsciiIO.cpp
    src/io/ReviewPackage.hpp
    src/io/ReviewPackage.cpp
    src/io/SforgeProjectIO.hpp
    src/io/SforgeProjectIO.cpp
)

target_link_libraries(SculptForgeIO PUBLIC SculptForgeCore)

if(MSVC)
    target_compile_options(SculptForgeIO PRIVATE
        /W4
        /permissive-
        /utf-8
        /Zc:__cplusplus
    )
endif()

if(BUILD_TESTING)
    add_executable(core_tests tests/core_tests.cpp)
    target_link_libraries(core_tests PRIVATE SculptForgeCore)
    if(MSVC)
        target_compile_options(core_tests PRIVATE /W4 /permissive- /utf-8 /Zc:__cplusplus)
    endif()
    add_test(NAME core_tests COMMAND core_tests)

    add_executable(brush_tests tests/brush_tests.cpp)
    target_link_libraries(brush_tests PRIVATE SculptForgeCore)
    if(MSVC)
        target_compile_options(brush_tests PRIVATE /W4 /permissive- /utf-8 /Zc:__cplusplus)
    endif()
    add_test(NAME brush_tests COMMAND brush_tests)

    add_executable(io_tests tests/io_tests.cpp)
    target_link_libraries(io_tests PRIVATE SculptForgeIO)
    if(MSVC)
        target_compile_options(io_tests PRIVATE /W4 /permissive- /utf-8 /Zc:__cplusplus)
    endif()
    add_test(NAME io_tests COMMAND io_tests)

    add_executable(subtool_tests tests/subtool_tests.cpp)
    target_link_libraries(subtool_tests PRIVATE SculptForgeCore)
    if(MSVC)
        target_compile_options(subtool_tests PRIVATE /W4 /permissive- /utf-8 /Zc:__cplusplus)
    endif()
    add_test(NAME subtool_tests COMMAND subtool_tests)

    add_executable(mask_paint_tests tests/mask_paint_tests.cpp)
    target_link_libraries(mask_paint_tests PRIVATE SculptForgeCore)
    if(MSVC)
        target_compile_options(mask_paint_tests PRIVATE /W4 /permissive- /utf-8 /Zc:__cplusplus)
    endif()
    add_test(NAME mask_paint_tests COMMAND mask_paint_tests)

    add_executable(brush_v2_tests tests/brush_v2_tests.cpp)
    target_link_libraries(brush_v2_tests PRIVATE SculptForgeCore)
    if(MSVC)
        target_compile_options(brush_v2_tests PRIVATE /W4 /permissive- /utf-8 /Zc:__cplusplus)
    endif()
    add_test(NAME brush_v2_tests COMMAND brush_v2_tests)

    add_executable(subdivision_tests tests/subdivision_tests.cpp)
    target_link_libraries(subdivision_tests PRIVATE SculptForgeCore)
    if(MSVC)
        target_compile_options(subdivision_tests PRIVATE /W4 /permissive- /utf-8 /Zc:__cplusplus)
    endif()
    add_test(NAME subdivision_tests COMMAND subdivision_tests)

    add_executable(layer_tests tests/layer_tests.cpp)
    target_link_libraries(layer_tests PRIVATE SculptForgeCore)
    if(MSVC)
        target_compile_options(layer_tests PRIVATE /W4 /permissive- /utf-8 /Zc:__cplusplus)
    endif()
    add_test(NAME layer_tests COMMAND layer_tests)

    add_executable(io_v2_tests tests/io_v2_tests.cpp)
    target_link_libraries(io_v2_tests PRIVATE SculptForgeIO)
    if(MSVC)
        target_compile_options(io_v2_tests PRIVATE /W4 /permissive- /utf-8 /Zc:__cplusplus)
    endif()
    add_test(NAME io_v2_tests COMMAND io_v2_tests)

    add_executable(remesh_tests tests/remesh_tests.cpp)
    target_link_libraries(remesh_tests PRIVATE SculptForgeCore)
    if(MSVC)
        target_compile_options(remesh_tests PRIVATE /W4 /permissive- /utf-8 /Zc:__cplusplus)
    endif()
    add_test(NAME remesh_tests COMMAND remesh_tests)

    add_executable(uv_bake_tests tests/uv_bake_tests.cpp)
    target_link_libraries(uv_bake_tests PRIVATE SculptForgeIO)
    if(MSVC)
        target_compile_options(uv_bake_tests PRIVATE /W4 /permissive- /utf-8 /Zc:__cplusplus)
    endif()
    add_test(NAME uv_bake_tests COMMAND uv_bake_tests)

    add_executable(scene_settings_tests tests/scene_settings_tests.cpp)
    target_link_libraries(scene_settings_tests PRIVATE SculptForgeCore)
    if(MSVC)
        target_compile_options(scene_settings_tests PRIVATE /W4 /permissive- /utf-8 /Zc:__cplusplus)
    endif()
    add_test(NAME scene_settings_tests COMMAND scene_settings_tests)

    add_executable(exchange_v3_tests tests/exchange_v3_tests.cpp)
    target_link_libraries(exchange_v3_tests PRIVATE SculptForgeIO)
    if(MSVC)
        target_compile_options(exchange_v3_tests PRIVATE /W4 /permissive- /utf-8 /Zc:__cplusplus)
    endif()
    add_test(NAME exchange_v3_tests COMMAND exchange_v3_tests)

    add_executable(primitives_curve_tests tests/primitives_curve_tests.cpp)
    target_link_libraries(primitives_curve_tests PRIVATE SculptForgeCore)
    if(MSVC)
        target_compile_options(primitives_curve_tests PRIVATE /W4 /permissive- /utf-8 /Zc:__cplusplus)
    endif()
    add_test(NAME primitives_curve_tests COMMAND primitives_curve_tests)

    add_executable(fiber_tests tests/fiber_tests.cpp)
    target_link_libraries(fiber_tests PRIVATE SculptForgeCore)
    if(MSVC)
        target_compile_options(fiber_tests PRIVATE /W4 /permissive- /utf-8 /Zc:__cplusplus)
    endif()
    add_test(NAME fiber_tests COMMAND fiber_tests)

    add_executable(pose_timeline_tests tests/pose_timeline_tests.cpp)
    target_link_libraries(pose_timeline_tests PRIVATE SculptForgeCore)
    if(MSVC)
        target_compile_options(pose_timeline_tests PRIVATE /W4 /permissive- /utf-8 /Zc:__cplusplus)
    endif()
    add_test(NAME pose_timeline_tests COMMAND pose_timeline_tests)

    add_executable(command_script_tests tests/command_script_tests.cpp)
    target_link_libraries(command_script_tests PRIVATE SculptForgeCore)
    if(MSVC)
        target_compile_options(command_script_tests PRIVATE /W4 /permissive- /utf-8 /Zc:__cplusplus)
    endif()
    add_test(NAME command_script_tests COMMAND command_script_tests)

    add_executable(parity_v5_tests tests/parity_v5_tests.cpp)
    target_link_libraries(parity_v5_tests PRIVATE SculptForgeCore)
    if(MSVC)
        target_compile_options(parity_v5_tests PRIVATE /W4 /permissive- /utf-8 /Zc:__cplusplus)
    endif()
    add_test(NAME parity_v5_tests COMMAND parity_v5_tests)

    add_executable(update_tests tests/update_tests.cpp)
    target_link_libraries(update_tests PRIVATE SculptForgeCore)
    if(MSVC)
        target_compile_options(update_tests PRIVATE /W4 /permissive- /utf-8 /Zc:__cplusplus)
    endif()
    add_test(NAME update_tests COMMAND update_tests)
endif()

find_package(Qt6 6.12 REQUIRED COMPONENTS Widgets Network)
qt_standard_project_setup()

if(BUILD_TESTING)
    target_sources(update_tests PRIVATE src/app/UpdateManager.cpp src/app/UpdateManager.hpp)
    set_target_properties(update_tests PROPERTIES AUTOMOC ON)
    target_link_libraries(update_tests PRIVATE Qt6::Network)
    set_tests_properties(update_tests PROPERTIES
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
endif()

# Build-time HLSL shader compilation (prefer DXC SM 6.0, fallback to FXC SM 5.1)
set(SCULPTFORGE_SHADER_SRC "${CMAKE_CURRENT_SOURCE_DIR}/src/viewport/shaders/mesh.hlsl")
set(SCULPTFORGE_SHADER_GEN_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated_shaders")
file(MAKE_DIRECTORY "${SCULPTFORGE_SHADER_GEN_DIR}")

find_program(DXC_EXECUTABLE
    NAMES dxc
    HINTS
        "C:/Program Files (x86)/Windows Kits/10/bin/10.0.26100.0/x64"
        "$ENV{WindowsSdkDir}bin/$ENV{WindowsSDKVersion}x64"
)
find_program(FXC_EXECUTABLE
    NAMES fxc
    HINTS
        "C:/Program Files (x86)/Windows Kits/10/bin/10.0.26100.0/x64"
        "$ENV{WindowsSdkDir}bin/$ENV{WindowsSDKVersion}x64"
)

if(NOT DXC_EXECUTABLE AND NOT FXC_EXECUTABLE)
    message(FATAL_ERROR "Neither dxc.exe nor fxc.exe was found in the Windows SDK.")
endif()

function(sculptforge_compile_shader ENTRY PROFILE VAR_NAME OUT_HEADER)
    if(DXC_EXECUTABLE)
        add_custom_command(
            OUTPUT "${OUT_HEADER}"
            COMMAND "${DXC_EXECUTABLE}"
                -nologo
                -T "${PROFILE}_6_0"
                -E "${ENTRY}"
                -Vn "${VAR_NAME}"
                -Fh "${OUT_HEADER}"
                "${SCULPTFORGE_SHADER_SRC}"
            DEPENDS "${SCULPTFORGE_SHADER_SRC}"
            COMMENT "Compiling HLSL ${ENTRY} (${PROFILE}_6_0) via DXC"
        )
    else()
        add_custom_command(
            OUTPUT "${OUT_HEADER}"
            COMMAND "${FXC_EXECUTABLE}"
                /nologo
                /T "${PROFILE}_5_1"
                /E "${ENTRY}"
                /Vn "${VAR_NAME}"
                /Fh "${OUT_HEADER}"
                "${SCULPTFORGE_SHADER_SRC}"
            DEPENDS "${SCULPTFORGE_SHADER_SRC}"
            COMMENT "Compiling HLSL ${ENTRY} (${PROFILE}_5_1) via FXC"
        )
    endif()
endfunction()

set(SCULPTFORGE_SHADER_HEADERS
    "${SCULPTFORGE_SHADER_GEN_DIR}/mesh_vs.h"
    "${SCULPTFORGE_SHADER_GEN_DIR}/mesh_ps.h"
    "${SCULPTFORGE_SHADER_GEN_DIR}/line_vs.h"
    "${SCULPTFORGE_SHADER_GEN_DIR}/line_ps.h"
)
sculptforge_compile_shader(VSMesh vs g_meshVs "${SCULPTFORGE_SHADER_GEN_DIR}/mesh_vs.h")
sculptforge_compile_shader(PSMesh ps g_meshPs "${SCULPTFORGE_SHADER_GEN_DIR}/mesh_ps.h")
sculptforge_compile_shader(VSLine vs g_lineVs "${SCULPTFORGE_SHADER_GEN_DIR}/line_vs.h")
sculptforge_compile_shader(PSLine ps g_linePs "${SCULPTFORGE_SHADER_GEN_DIR}/line_ps.h")

qt_add_executable(SculptForge
    WIN32
    ${SCULPTFORGE_WINDOWS_ICON_RESOURCE}
    src/main.cpp
    src/app/StudioTheme.hpp
    src/app/UserPreferences.hpp
    src/app/BrushIcons.hpp
    src/app/BrushIcons.cpp
    src/app/RadialBrushMenu.hpp
    src/app/RadialBrushMenu.cpp
    src/app/AutosaveManager.hpp
    src/app/AutosaveManager.cpp
    src/app/UpdateManager.hpp
    src/app/UpdateManager.cpp
    src/app/UpdateDialog.hpp
    src/app/UpdateDialog.cpp
    src/app/ParityWorkflows.hpp
    src/app/ParityWorkflows.cpp
    src/app/PoseRigWorkflow.hpp
    src/app/PoseRigWorkflow.cpp
    src/app/MainWindow.hpp
    src/app/MainWindow.cpp
    src/viewport/Camera.hpp
    src/viewport/Camera.cpp
    src/viewport/IRenderer.hpp
    src/viewport/D3D12Renderer.hpp
    src/viewport/D3D12Renderer.cpp
    src/viewport/ViewportWindow.hpp
    src/viewport/ViewportWindow.cpp
    src/viewport/StrokeInput.hpp
    src/viewport/StrokeInput.cpp
    ${SCULPTFORGE_SHADER_HEADERS}
)

set_source_files_properties(src/main.cpp PROPERTIES
    COMPILE_DEFINITIONS "SCULPTFORGE_VERSION=\"${PROJECT_VERSION}\"")

qt_add_resources(SculptForge "sculptforge_app_icon"
    PREFIX "/icons"
    FILES resources/sculptforge_icon.png
)

qt_add_resources(SculptForge "sculptforge_mannequins"
    PREFIX "/mannequins"
    BASE resources/mannequins
    FILES resources/mannequins/male.obj resources/mannequins/female.obj
)

target_include_directories(SculptForge
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${SCULPTFORGE_SHADER_GEN_DIR}
)

target_link_libraries(SculptForge
    PRIVATE
        SculptForgeCore
        SculptForgeIO
        Qt6::Widgets
        Qt6::Network
        d3d12
        dxgi
)

if(MSVC)
    target_compile_options(SculptForge PRIVATE
        /W4
        /permissive-
        /utf-8
        /Zc:__cplusplus
    )
    set_target_properties(SculptForge PROPERTIES
        VS_DEBUGGER_ENVIRONMENT "PATH=$<TARGET_FILE_DIR:Qt6::Core>;%PATH%"
    )
endif()

if(WIN32)
    find_program(WINDEPLOYQT_EXECUTABLE
        NAMES windeployqt
        HINTS "${CMAKE_PREFIX_PATH}/bin" "${Qt6_DIR}/../../../bin"
    )
    if(WINDEPLOYQT_EXECUTABLE)
        add_custom_command(TARGET SculptForge POST_BUILD
            COMMAND "${WINDEPLOYQT_EXECUTABLE}"
                "$<IF:$<CONFIG:Debug>,--debug,--release>"
                --no-translations
                --no-opengl-sw
                --no-system-d3d-compiler
                --no-compiler-runtime
                "$<TARGET_FILE:SculptForge>"
            COMMENT "Deploying Qt runtime for $<CONFIG>"
        )

        get_filename_component(QT_ROOT_DIR "${CMAKE_PREFIX_PATH}/../.." ABSOLUTE)
        add_custom_target(package_windows
            COMMAND "${CMAKE_COMMAND}"
                "-DSCULPTFORGE_EXE=$<TARGET_FILE:SculptForge>"
                "-DWINDEPLOYQT_EXECUTABLE=${WINDEPLOYQT_EXECUTABLE}"
                "-DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}"
                "-DQT_ROOT_DIR=${QT_ROOT_DIR}"
                "-DSTAGE_DIR=${CMAKE_CURRENT_SOURCE_DIR}/out/package/SculptForge"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/PackageWindows.cmake"
            DEPENDS SculptForge
            COMMENT "Staging portable Windows release folder in out/package/SculptForge"
        )

        find_program(ISCC_EXECUTABLE
            NAMES ISCC iscc
            HINTS
                "$ENV{LOCALAPPDATA}/Programs/InnoSetup7"
                "$ENV{LOCALAPPDATA}/Programs/Inno Setup 6"
                "$ENV{LOCALAPPDATA}/OutlawForgeBuildTools/InnoSetup6"
                "C:/Program Files (x86)/Inno Setup 6"
                "C:/Program Files/Inno Setup 6"
        )
        if(ISCC_EXECUTABLE)
            add_custom_target(installer_windows
                COMMAND "${CMAKE_COMMAND}"
                    "-DISCC_EXECUTABLE=${ISCC_EXECUTABLE}"
                    "-DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}"
                    "-DSTAGE_DIR=${CMAKE_CURRENT_SOURCE_DIR}/out/package/SculptForge"
                    "-DOUTPUT_DIR=${CMAKE_CURRENT_SOURCE_DIR}/out/installer"
                    "-DAPP_VERSION=${PROJECT_VERSION}"
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/BuildInstallerWindows.cmake"
                DEPENDS package_windows
                COMMENT "Building Windows x64 installer and update manifest in out/installer"
            )
        endif()
    endif()
endif()
