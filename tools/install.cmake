# Copy the plugin bundles from the output directory to the plugin folders of
# the current user.
#
#   cmake -DOUTPUT_DIR=<directory> -P tools/install.cmake
#
# `just install` calls this script. It needs no administrator rights: every
# destination is inside the home directory of the user.
#
# | System  | VST3                               | CLAP                               | LV2                          | Audio Unit                            |
# | macOS   | ~/Library/Audio/Plug-Ins/VST3      | ~/Library/Audio/Plug-Ins/CLAP      | ~/Library/Audio/Plug-Ins/LV2 | ~/Library/Audio/Plug-Ins/Components   |
# | Linux   | ~/.vst3                            | ~/.clap                            | ~/.lv2                       |                                       |
# | Windows | %LOCALAPPDATA%\Programs\Common\VST3 | %LOCALAPPDATA%\Programs\Common\CLAP | %APPDATA%\LV2                |                                       |
cmake_minimum_required(VERSION 3.15)

if(NOT OUTPUT_DIR)
    message(FATAL_ERROR "install: pass -DOUTPUT_DIR=<directory with the bundles>")
endif()
get_filename_component(OUTPUT_DIR "${OUTPUT_DIR}" ABSOLUTE)

# Copy every `*.<extension>` item in OUTPUT_DIR to `destination`. An item is
# a bundle directory or, for CLAP on Linux and Windows, one file.
function(install_all extension destination)
    file(GLOB items "${OUTPUT_DIR}/*.${extension}")
    foreach(item IN LISTS items)
        get_filename_component(name "${item}" NAME)
        file(MAKE_DIRECTORY "${destination}")
        file(REMOVE_RECURSE "${destination}/${name}")
        # COPY keeps the permissions and the symbolic links of a bundle.
        file(COPY "${item}" DESTINATION "${destination}")
        message("${destination}/${name}")
    endforeach()
endfunction()

if(CMAKE_HOST_APPLE)
    set(plugins "$ENV{HOME}/Library/Audio/Plug-Ins")
    install_all(vst3 "${plugins}/VST3")
    install_all(clap "${plugins}/CLAP")
    install_all(component "${plugins}/Components")
    install_all(lv2 "${plugins}/LV2")
elseif(CMAKE_HOST_WIN32)
    file(TO_CMAKE_PATH "$ENV{LOCALAPPDATA}" local)
    file(TO_CMAKE_PATH "$ENV{APPDATA}" roaming)
    if(NOT local OR NOT roaming)
        message(FATAL_ERROR "install: LOCALAPPDATA and APPDATA must be set")
    endif()
    install_all(vst3 "${local}/Programs/Common/VST3")
    install_all(clap "${local}/Programs/Common/CLAP")
    install_all(lv2 "${roaming}/LV2")
else()
    install_all(vst3 "$ENV{HOME}/.vst3")
    install_all(clap "$ENV{HOME}/.clap")
    install_all(lv2 "$ENV{HOME}/.lv2")
endif()
