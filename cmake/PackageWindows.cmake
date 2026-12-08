# Stages a standalone portable Windows x64 release folder into out/package/SculptForge/.
# Expected variables passed via -D:
#   SCULPTFORGE_EXE
#   WINDEPLOYQT_EXECUTABLE
#   SOURCE_DIR
#   QT_ROOT_DIR
#   STAGE_DIR

if(NOT EXISTS "${SCULPTFORGE_EXE}")
    message(FATAL_ERROR "Release executable not found: ${SCULPTFORGE_EXE}")
endif()

if(NOT EXISTS "${WINDEPLOYQT_EXECUTABLE}")
    message(FATAL_ERROR "windeployqt.exe not found: ${WINDEPLOYQT_EXECUTABLE}")
endif()

file(REMOVE_RECURSE "${STAGE_DIR}")
file(MAKE_DIRECTORY "${STAGE_DIR}")

file(COPY "${SCULPTFORGE_EXE}" DESTINATION "${STAGE_DIR}")

execute_process(
    COMMAND "${WINDEPLOYQT_EXECUTABLE}"
        --release
        --no-translations
        --no-opengl-sw
        --no-system-d3d-compiler
        --no-compiler-runtime
        "${STAGE_DIR}/SculptForge.exe"
    RESULT_VARIABLE _deploy_rc
)
if(NOT _deploy_rc EQUAL 0)
    message(FATAL_ERROR "windeployqt failed with exit code ${_deploy_rc}")
endif()

# Copy README and Qt LGPLv3 / third-party license notices.
file(COPY "${SOURCE_DIR}/README.md" DESTINATION "${STAGE_DIR}")

set(_licenses_out "${STAGE_DIR}/licenses/Qt")
file(MAKE_DIRECTORY "${_licenses_out}")
if(EXISTS "${QT_ROOT_DIR}/Licenses")
    file(GLOB _qt_license_files "${QT_ROOT_DIR}/Licenses/*")
    foreach(_lic IN LISTS _qt_license_files)
        if(NOT IS_DIRECTORY "${_lic}")
            file(COPY "${_lic}" DESTINATION "${_licenses_out}")
        endif()
    endforeach()
endif()

file(WRITE "${STAGE_DIR}/licenses/NOTICE.txt"
"SculptForge dynamically links against Qt 6 under the GNU Lesser General Public License v3 (LGPLv3).\n"
"Qt license texts are included in licenses/Qt/. You may replace the dynamically linked Qt libraries\n"
"with compatible versions built from source in accordance with LGPLv3.\n"
)

# Bundle the official Microsoft Visual C++ Redistributable x64 installer if available.
file(GLOB _vcredist_x64 "${QT_ROOT_DIR}/vcredist/*x64*.exe")
if(_vcredist_x64)
    list(GET _vcredist_x64 0 _vcredist_exe)
    file(MAKE_DIRECTORY "${STAGE_DIR}/prerequisites")
    file(COPY "${_vcredist_exe}" DESTINATION "${STAGE_DIR}/prerequisites")
endif()

message(STATUS "Staged portable SculptForge release in: ${STAGE_DIR}")
