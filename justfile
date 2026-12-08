# The recipes work on macOS, Linux and Windows. A recipe that runs on all
# three uses only `cmake` and `ctest` commands, so it does not depend on the
# shell. A recipe for one system has a `[macos]`, `[linux]`, `[unix]` or
# `[windows]` attribute, and `just --list` shows it only on that system.
#
# Windows needs no Unix shell: the recipes run in PowerShell.

set shell := ["bash", "-eu", "-o", "pipefail", "-c"]
set windows-shell := ["powershell.exe", "-NoLogo", "-NoProfile", "-Command"]

build_dir := env("NINEOHNINE_BUILD_DIR", "build")
build_type := env("NINEOHNINE_BUILD_TYPE", "Release")
output_dir := env("NINEOHNINE_OUTPUT_DIR", "output")
# More CMake arguments for `configure`, for example -DNINEOHNINE_BUILD_STANDALONE=OFF.
# On Windows, put an argument that contains a period in single quotes:
# PowerShell splits an unquoted argument that starts with `-` at the period.
cmake_flags := env("NINEOHNINE_CMAKE_FLAGS", "")

# CMake reads a backslash in a path as an escape character.
root := replace(justfile_directory(), "\\", "/")
output_path := root / output_dir

# DPF needs GL/glext.h, which the Windows SDK of Visual Studio does not have.
# MinGW-w64 has it and is the Windows toolchain that DPF supports. `-static`
# links the compiler runtime into each plugin, so a plugin needs no extra DLL.
platform_flags := if os() == "windows" { "-DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++ -DCMAKE_EXE_LINKER_FLAGS=-static -DCMAKE_SHARED_LINKER_FLAGS=-static -DCMAKE_MODULE_LINKER_FLAGS=-static" } else { "" }

default:
    @just --list

# Configure the project. The first run downloads the pinned DPF revision.
configure:
    cmake -S . -B {{quote(build_dir)}} -G Ninja {{quote("-DCMAKE_BUILD_TYPE=" + build_type)}} -DNINEOHNINE_BUILD_PLUGIN=ON {{quote("-DNINEOHNINE_OUTPUT_DIR=" + output_path)}} {{platform_flags}} {{cmake_flags}}

# Build everything. The finished plugin bundles go to `output/`.
build: configure
    cmake --build {{quote(build_dir)}}

# Delete everything that a build creates: the build directory and `output/`.
clean:
    cmake -E rm -rf {{quote(build_dir)}} {{quote(output_dir)}}

# Build and run all tests.
test: build
    ctest --test-dir {{quote(build_dir)}} --output-on-failure

# Run a strict compiler warning pass over the headers. It writes no file.
warnings:
    cmake -P tools/warnings.cmake

# Copy the bundles from `output/` to the plugin folders of the current user (see tools/install.cmake).
install: build
    cmake {{quote("-DOUTPUT_DIR=" + output_path)}} -P tools/install.cmake

# Build and open the standalone editor. Its sequencer runs.
[unix]
ui: configure
    cmake --build {{quote(build_dir)}} --target NineOhNinePreview-jack
    exec {{quote(build_dir / "bin" / "NineOhNinePreview")}}

# Build and open the standalone editor. Its sequencer runs.
[windows]
ui: configure
    cmake --build {{quote(build_dir)}} --target NineOhNinePreview-jack
    & {{quote(build_dir / "bin" / "NineOhNinePreview.exe")}}

# Write a full-resolution PNG of every editor state to `dest` (see tools/screenshots.sh).
[unix]
screenshots dest="docs/screenshots": configure
    tools/screenshots.sh {{quote(build_dir)}} {{quote(dest)}}

# Move the editor window between displays and write a PNG after each move (see tools/display_test.sh).
[macos]
display-test dest="" positions="400,300;4200,300;400,300;4200,300": configure
    tools/display_test.sh {{quote(build_dir)}} {{ if dest == "" { "\"$(mktemp -d)\"" } else { quote(dest) } }} {{quote(positions)}}

# Validate the LV2 bundle with lv2_validate.
[linux]
validate: build _validate-lv2

# Validate the LV2 bundle with lv2_validate, then install the plugin and validate the Audio Unit with auval.
[macos]
validate: install _validate-lv2
    # A new component is visible only after the registry starts again.
    killall -9 AudioComponentRegistrar 2>/dev/null || true
    sleep 3
    auval -v aumu N9o9 Hlgs

[unix]
_validate-lv2:
    command -v lv2_validate >/dev/null 2>&1 || { echo "lv2_validate is required; install lv2 and sord." >&2; exit 1; }
    lv2_validate tools/lv2_dpf_extensions.ttl {{quote(output_dir)}}/NineOhNine.lv2/*.ttl

# Run pluginval at strictness 10 on the VST3 (and the Audio Unit on macOS), and clap-validator on the CLAP. Tools that are not installed are skipped.
[unix]
validate-hosts: install
    #!/usr/bin/env bash
    set -euo pipefail
    pluginval="$(command -v pluginval || true)"
    [ -n "$pluginval" ] || pluginval=/Applications/pluginval.app/Contents/MacOS/pluginval
    if [ -x "$pluginval" ]; then
        "$pluginval" --strictness-level 10 --validate-in-process \
            --validate {{quote(output_dir)}}/NineOhNine.vst3 | tail -1
        if [ "$(uname)" = Darwin ]; then
            "$pluginval" --strictness-level 10 --validate-in-process \
                --validate "$HOME/Library/Audio/Plug-Ins/Components/NineOhNine.component" | tail -1
        fi
    else
        echo "pluginval not found: skipped (github.com/Tracktion/pluginval)"
    fi
    if command -v clap-validator >/dev/null 2>&1; then
        clap-validator validate --only-failed {{quote(output_dir)}}/NineOhNine.clap | tail -1
    else
        echo "clap-validator not found: skipped (github.com/free-audio/clap-validator)"
    fi

# Sign the bundles in `output/` with a Developer ID identity and the hardened runtime.
[macos]
sign identity:
    #!/usr/bin/env bash
    set -euo pipefail
    cd {{quote(output_dir)}}
    # LV2 has plain libraries. The other formats are bundles.
    for item in NineOhNine.lv2/*.dylib NineOhNine.vst3 NineOhNine.clap NineOhNine.component; do
        [ -e "$item" ] || continue
        codesign --force --timestamp --options runtime --sign {{quote(identity)}} "$item"
        codesign --verify --strict "$item"
        echo "signed $item"
    done

# Send the signed bundles to the Apple notary service and staple the tickets. `profile` is a keychain profile from `xcrun notarytool store-credentials`.
[macos]
notarize profile:
    #!/usr/bin/env bash
    set -euo pipefail
    cd {{quote(output_dir)}}
    archive="$(mktemp -d)/NineOhNine-macOS.zip"
    zip -qry "$archive" NineOhNine.vst3 NineOhNine.clap NineOhNine.component NineOhNine.lv2
    xcrun notarytool submit "$archive" --keychain-profile {{quote(profile)}} --wait
    # A ticket can be stapled to a bundle, not to a plain library.
    for bundle in NineOhNine.vst3 NineOhNine.clap NineOhNine.component; do
        xcrun stapler staple "$bundle"
    done
