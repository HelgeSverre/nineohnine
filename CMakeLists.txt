cmake_minimum_required(VERSION 3.15)
project(nineohnine VERSION 0.2.0 LANGUAGES C CXX)

# The finished plugin bundles are copied here after each build. The build
# directory keeps the intermediate files, the tests and the tools.
set(NINEOHNINE_OUTPUT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/output" CACHE PATH
    "Directory that receives the finished VST3, CLAP, LV2 and Audio Unit bundles")

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(NINEOHNINE_BUILD_PLUGIN "Build the DPF plugin bundles" ON)
# The standalone programs are development tools: the plugin as a program, the
# preview for `just ui`, and the capture build for `just screenshots`. They
# need an audio backend on the build machine. A release build turns them off.
option(NINEOHNINE_BUILD_STANDALONE "Build the standalone, preview and capture programs" ON)
set(NINEOHNINE_DPF_DIR "" CACHE PATH "Existing DPF source tree; empty fetches the pinned revision")

if(NINEOHNINE_BUILD_PLUGIN)
    find_package(Python3 COMPONENTS Interpreter REQUIRED)

    if(NINEOHNINE_DPF_DIR)
        if(NOT EXISTS "${NINEOHNINE_DPF_DIR}/CMakeLists.txt")
            message(FATAL_ERROR "NINEOHNINE_DPF_DIR does not contain a DPF source tree")
        endif()
        add_subdirectory("${NINEOHNINE_DPF_DIR}" "${CMAKE_BINARY_DIR}/_deps/dpf-build")
    else()
        include(FetchContent)
        FetchContent_Declare(
            dpf
            GIT_REPOSITORY https://github.com/DISTRHO/DPF.git
            GIT_TAG 4238e1c7f0351bbe488d79f0899c540543ac7583
            GIT_PROGRESS TRUE
        )
        set(FETCHCONTENT_UPDATES_DISCONNECTED ON)
        FetchContent_MakeAvailable(dpf)
        # The patches are text replacements. The macOS ones change files
        # that other platforms do not compile.
        execute_process(
            COMMAND "${Python3_EXECUTABLE}"
                    "${CMAKE_CURRENT_SOURCE_DIR}/tools/patch_dpf.py"
                    "${DPF_ROOT_DIR}"
            RESULT_VARIABLE _patch_dpf_result
        )
        if(NOT _patch_dpf_result EQUAL 0)
            message(FATAL_ERROR "Failed to patch the DPF sources")
        endif()
    endif()

    # The pinned DPF CMake helper passes false options as generator-expression
    # strings, which makes CMake treat them as true during configuration. Create
    # the native UI target first so unused file-browser and WebView code is not
    # compiled into the plugin.
    dpf__add_dgl_opengl(TRUE FALSE FALSE)

    # On macOS, DGL's pugl.mm defines Objective-C classes whose names include
    # DISTRHO_MACOS_NAMESPACE_TIME (defaulting to __apple_build_version__).
    # Another DPF plugin in the same host, built with the same compiler, would
    # define the same class names. Compile pugl.mm with a prefix of this
    # plugin.
    if(APPLE)
        get_target_property(_dgl_sources dgl-opengl SOURCES)
        list(REMOVE_ITEM _dgl_sources "${DPF_ROOT_DIR}/dgl/src/pugl.mm")
        set_target_properties(dgl-opengl PROPERTIES SOURCES "${_dgl_sources}")

        dpf__add_static_library(dgl-pugl-nineohnine STATIC
            "${DPF_ROOT_DIR}/dgl/src/pugl.mm")
        target_include_directories(dgl-pugl-nineohnine PRIVATE
            "${DPF_ROOT_DIR}/dgl"
            "${DPF_ROOT_DIR}/dgl/src/pugl-upstream/include"
            "${OPENGL_INCLUDE_DIR}")
        target_compile_definitions(dgl-pugl-nineohnine PRIVATE
            "GL_SILENCE_DEPRECATION"
            "DISTRHO_MACOS_NAMESPACE_TIME=NineOhNine")
        target_link_libraries(dgl-pugl-nineohnine PRIVATE
            dgl-opengl-definitions
            dgl-system-libs
            "${OPENGL_gl_LIBRARY}")
    endif()

    set(NINEOHNINE_UI_RESOURCE_DIR "${CMAKE_BINARY_DIR}/generated/nineohnine-ui")
    set(NINEOHNINE_UI_RESOURCE_CPP
        "${NINEOHNINE_UI_RESOURCE_DIR}/NineOhNineUIResources.cpp")
    set(NINEOHNINE_UI_RESOURCE_HPP
        "${NINEOHNINE_UI_RESOURCE_DIR}/NineOhNineUIResources.hpp")
    add_custom_command(
        OUTPUT "${NINEOHNINE_UI_RESOURCE_CPP}" "${NINEOHNINE_UI_RESOURCE_HPP}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${NINEOHNINE_UI_RESOURCE_DIR}"
        COMMAND "${Python3_EXECUTABLE}"
                "${DPF_ROOT_DIR}/utils/res2c.py"
                NineOhNineUIResources
                "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/runtime"
                "${NINEOHNINE_UI_RESOURCE_DIR}"
        DEPENDS
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/runtime/ui-regular.ttf"
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/runtime/ui-bold.ttf"
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/runtime/wordmark.ttf"
            "${DPF_ROOT_DIR}/utils/res2c.py"
        VERBATIM
    )

    # One DPF plugin target with the sources and settings of NineOhNine.
    function(nineohnine_add_plugin name)
        dpf_add_plugin("${name}"
            TARGETS ${ARGN}
            FORCE_NATIVE_AUDIO_FALLBACK
            UI_TYPE opengl
            FILES_DSP
                plugin/NineOhNinePlugin.cpp
            FILES_UI
                plugin/NineOhNineUI.cpp
                "${NINEOHNINE_UI_RESOURCE_CPP}"
        )
        # DPF requires PUBLIC usage requirements so they reach every format target.
        target_include_directories("${name}" PUBLIC
            "${CMAKE_CURRENT_SOURCE_DIR}/plugin"
            "${CMAKE_CURRENT_SOURCE_DIR}/dsp"
            "${NINEOHNINE_UI_RESOURCE_DIR}"
        )
        if(APPLE)
            target_link_libraries("${name}-ui" PUBLIC dgl-pugl-nineohnine)
            # The drag of a MIDI file and the save dialog.
            target_sources("${name}-ui" PRIVATE plugin/ui/FileDrag.mm)
        endif()
    endfunction()

    # VST3, CLAP and LV2 have the stereo output and one output for each
    # voice.
    nineohnine_add_plugin(NineOhNine vst3 clap lv2)

    # The Audio Unit has the stereo output only: the Audio Unit wrapper of
    # DPF gives a host one output bus. It is a second plugin target with
    # NINEOHNINE_STEREO_ONLY, and it is copied to the output directory as
    # NineOhNine.component. The preview programs are stereo too: a sound
    # card has no place for the voice outputs.
    if(APPLE)
        nineohnine_add_plugin(NineOhNineStereo au)
        target_compile_definitions(NineOhNineStereo PUBLIC
            NINEOHNINE_STEREO_ONLY=1)
    endif()

    if(NINEOHNINE_BUILD_STANDALONE)
        # Audible native preview for `just ui`. It plays a built-in test
        # signal. The released formats never compile the signal generator.
        nineohnine_add_plugin(NineOhNinePreview jack)
        target_compile_definitions(NineOhNinePreview PUBLIC
            NINEOHNINE_STEREO_ONLY=1)
        target_compile_definitions(NineOhNinePreview-dsp PRIVATE NINEOHNINE_PREVIEW=1)

        # Screenshot build for `just screenshots`. The UI writes each of its
        # states to an image file and quits. The target is silent.
        nineohnine_add_plugin(NineOhNineCapture jack)
        target_compile_definitions(NineOhNineCapture PUBLIC
            NINEOHNINE_STEREO_ONLY=1)
        target_compile_definitions(NineOhNineCapture-dsp PRIVATE
            NINEOHNINE_PREVIEW=1 NINEOHNINE_PREVIEW_SILENT=1)
        target_compile_definitions(NineOhNineCapture-ui PRIVATE
            NINEOHNINE_UI_CAPTURE=1)
    endif()

    if(APPLE)
        find_program(NINEOHNINE_PLUTIL_EXECUTABLE plutil)
        find_program(NINEOHNINE_CODESIGN_EXECUTABLE codesign)
        if(NOT NINEOHNINE_PLUTIL_EXECUTABLE OR NOT NINEOHNINE_CODESIGN_EXECUTABLE)
            message(FATAL_ERROR "The macOS plugin build requires plutil and codesign")
        endif()
    endif()

    # Finish one plugin format after its link step and copy the result to
    # NINEOHNINE_OUTPUT_DIR. `format` is vst3, clap or au.
    #
    # On macOS every format is a bundle directory, and the bundle gets an
    # ad-hoc signature before the copy. DPF adds broad network and file access
    # to every generated Audio Unit plist. This plugin uses neither, so the
    # declaration is removed before signing. On other systems a VST3 is a
    # directory and a CLAP is one file.
    function(nineohnine_finish_format name format)
        set(target "${name}-${format}")
        if(NOT TARGET "${target}")
            return()
        endif()
        if(format STREQUAL "au")
            set(extension "component")
        else()
            set(extension "${format}")
        endif()
        set(built "${CMAKE_BINARY_DIR}/bin/${name}.${extension}")
        set(finished "${NINEOHNINE_OUTPUT_DIR}/NineOhNine.${extension}")

        if(APPLE)
            if(format STREQUAL "au")
                add_custom_command(TARGET "${target}" POST_BUILD
                    COMMAND "${NINEOHNINE_PLUTIL_EXECUTABLE}" -remove
                            AudioComponents.0.resourceUsage
                            "${built}/Contents/Info.plist"
                    VERBATIM
                )
            endif()
            add_custom_command(TARGET "${target}" POST_BUILD
                COMMAND "${NINEOHNINE_CODESIGN_EXECUTABLE}" --force --deep
                        --sign - --timestamp=none "${built}"
                VERBATIM
            )
        endif()

        if(APPLE OR format STREQUAL "vst3")
            add_custom_command(TARGET "${target}" POST_BUILD
                COMMAND "${CMAKE_COMMAND}" -E rm -rf "${finished}"
                COMMAND "${CMAKE_COMMAND}" -E copy_directory
                        "${built}" "${finished}"
                VERBATIM
            )
        else()
            add_custom_command(TARGET "${target}" POST_BUILD
                COMMAND "${CMAKE_COMMAND}" -E make_directory
                        "${NINEOHNINE_OUTPUT_DIR}"
                COMMAND "${CMAKE_COMMAND}" -E copy
                        "$<TARGET_FILE:${target}>" "${NINEOHNINE_OUTPUT_DIR}"
                VERBATIM
            )
        endif()
    endfunction()

    # An LV2 bundle is a directory with two binaries, the DSP module and the
    # UI module, and the Turtle files that DPF generates after the DSP module
    # links. Copy the directory when both modules are complete. The binaries
    # are plain shared libraries, so the bundle needs no signature of its own.
    function(nineohnine_finish_lv2 name)
        if(NOT TARGET "${name}-lv2")
            return()
        endif()
        set(modules "${name}-lv2")
        if(TARGET "${name}-lv2-ui")
            list(APPEND modules "${name}-lv2-ui")
        endif()
        add_custom_target("${name}-lv2-output" ALL
            COMMAND "${CMAKE_COMMAND}" -E rm -rf
                    "${NINEOHNINE_OUTPUT_DIR}/${name}.lv2"
            COMMAND "${CMAKE_COMMAND}" -E copy_directory
                    "${CMAKE_BINARY_DIR}/bin/${name}.lv2"
                    "${NINEOHNINE_OUTPUT_DIR}/${name}.lv2"
            DEPENDS ${modules}
            COMMENT "Copy ${name}.lv2 to the output directory"
            VERBATIM
        )
    endfunction()

    foreach(format vst3 clap)
        nineohnine_finish_format(NineOhNine "${format}")
    endforeach()
    nineohnine_finish_format(NineOhNineStereo au)
    nineohnine_finish_lv2(NineOhNine)
endif()

include(CTest)
if(BUILD_TESTING)
    # One test program per area. None of them needs DPF.
    foreach(area bass_drum snare_drum tom rim_shot hand_clap hi_hat cymbal
                 factory_patterns pattern sequencer parameter mixer effects midi_file
                 ui_model)
        add_executable("nineohnine-${area}-test" "tests/${area}_test.cpp")
        target_include_directories("nineohnine-${area}-test" PRIVATE plugin dsp tests)
        add_test(NAME "nineohnine-${area}" COMMAND "nineohnine-${area}-test")
    endforeach()
endif()
