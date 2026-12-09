# Builds the SculptForge Windows x64 Inno Setup installer and emits update-manifest.json with SHA-256.
# Expected variables passed via -D:
#   ISCC_EXECUTABLE
#   SOURCE_DIR
#   STAGE_DIR
#   OUTPUT_DIR
#   APP_VERSION

if(NOT EXISTS "${ISCC_EXECUTABLE}")
    message(FATAL_ERROR "Inno Setup compiler (ISCC.exe) not found: ${ISCC_EXECUTABLE}")
endif()

if(NOT EXISTS "${STAGE_DIR}/SculptForge.exe")
    message(FATAL_ERROR "Staged portable release not found in ${STAGE_DIR}. Run package_windows first.")
endif()

file(MAKE_DIRECTORY "${OUTPUT_DIR}")

set(_iss_file "${SOURCE_DIR}/installer/SculptForge.iss")
set(_icon_file "${SOURCE_DIR}/resources/sculptforge.ico")

execute_process(
    COMMAND "${ISCC_EXECUTABLE}"
        "/DAppVersion=${APP_VERSION}"
        "/DStageDir=${STAGE_DIR}"
        "/DOutputDir=${OUTPUT_DIR}"
        "/DIconFile=${_icon_file}"
        "${_iss_file}"
    RESULT_VARIABLE _iscc_rc
)
if(NOT _iscc_rc EQUAL 0)
    message(FATAL_ERROR "ISCC failed with exit code ${_iscc_rc}")
endif()

set(_installer_name "SculptForge-Setup-${APP_VERSION}-x64.exe")
set(_installer_path "${OUTPUT_DIR}/${_installer_name}")
if(NOT EXISTS "${_installer_path}")
    message(FATAL_ERROR "Expected installer output not found: ${_installer_path}")
endif()

file(SHA256 "${_installer_path}" _installer_sha256)
string(TIMESTAMP _published_date "%Y-%m-%d" UTC)

set(_manifest_path "${OUTPUT_DIR}/update-manifest.json")
file(WRITE "${_manifest_path}"
"{\n"
"  \"version\": \"${APP_VERSION}\",\n"
"  \"installerUrl\": \"${_installer_name}\",\n"
"  \"sha256\": \"${_installer_sha256}\",\n"
"  \"publishedAt\": \"${_published_date}\",\n"
"  \"releaseNotes\": \"SculptForge ${APP_VERSION} Windows x64 release with DirectX 12 sculpting, dynamic radial brush menu, stylus tools, and live updater.\",\n"
"  \"installerArgs\": [\"/SP-\", \"/SILENT\", \"/CLOSEAPPLICATIONS\", \"/RESTARTAPPLICATIONS\"]\n"
"}\n"
)

message(STATUS "Built Windows installer: ${_installer_path}")
message(STATUS "Installer SHA-256: ${_installer_sha256}")
message(STATUS "Generated update manifest: ${_manifest_path}")
