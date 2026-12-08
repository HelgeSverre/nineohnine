# The recipes are bash scripts. On Windows, run `just` from the MSYS2
# MinGW-w64 shell or from Git Bash, with gcc, cmake and ninja of MinGW-w64
# on the PATH (see the README).
set shell := ["bash", "-eu", "-o", "pipefail", "-c"]
set windows-shell := ["bash", "-eu", "-o", "pipefail", "-c"]

# The file ending of a program.
exe := if os_family() == "windows" { ".exe" } else { "" }
# DPF needs MinGW-w64 on Windows. `-static` puts the compiler runtime into
# each plugin, so a plugin needs no extra DLL.
toolchain := if os_family() == "windows" { "-DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++ -DCMAKE_EXE_LINKER_FLAGS=-static -DCMAKE_SHARED_LINKER_FLAGS=-static -DCMAKE_MODULE_LINKER_FLAGS=-static" } else { "" }

build_dir := env_var_or_default("NINEOHNINE_BUILD_DIR", "build")
build_type := env_var_or_default("NINEOHNINE_BUILD_TYPE", "Release")
output_dir := env_var_or_default("NINEOHNINE_OUTPUT_DIR", "output")

default:
    @just --list

# Configure the project. The first run downloads the pinned DPF revision.
configure:
    cmake -S . -B {{build_dir}} -G Ninja {{toolchain}} \
        -DCMAKE_BUILD_TYPE={{build_type}} \
        -DNINEOHNINE_BUILD_PLUGIN=ON \
        -DNINEOHNINE_OUTPUT_DIR={{quote(justfile_directory() / output_dir)}}

# Build everything. The finished VST3, CLAP and LV2 bundles, and on macOS the Audio Unit, go to `output/`.
build: configure
    cmake --build {{build_dir}}

# Delete everything that a build creates: the build directory and `output/`.
clean:
    rm -rf {{quote(build_dir)}} {{quote(output_dir)}}

# Build and run all tests.
test: build
    ctest --test-dir {{build_dir}} --output-on-failure

# Build and open the standalone editor. It plays a built-in test signal.
ui: configure
    cmake --build {{build_dir}} --target NineOhNinePreview-jack
    exec {{quote(build_dir)}}/bin/NineOhNinePreview{{exe}}

# Write a full-resolution PNG of every editor state to `dest` (see tools/screenshots.sh).
screenshots dest="docs/screenshots": configure
    tools/screenshots.sh {{quote(build_dir)}} {{quote(dest)}}

# macOS: move the editor window between displays and write a PNG after each move (see tools/display_test.sh).
display-test dest="" positions="400,300;4200,300;400,300;4200,300": configure
    tools/display_test.sh {{quote(build_dir)}} {{ if dest == "" { "\"$(mktemp -d)\"" } else { quote(dest) } }} {{quote(positions)}}

# Run a strict compiler warning pass over the headers. It writes no file.
warnings:
    #!/usr/bin/env bash
    set -euo pipefail
    # The compiler of the system: clang where there is one, else g++.
    compiler="${CXX:-$(command -v clang++ || command -v g++)}"
    for test in tests/*_test.cpp; do
        "$compiler" -std=c++17 -Wall -Wextra -Wpedantic -Werror -fsyntax-only \
            -I plugin -I dsp -I tests "$test"
    done

# Install the plugin bundles from `output/` into the plugin folders of the current user (macOS, Linux, Windows).
install: build
    #!/usr/bin/env bash
    set -euo pipefail
    # format, folder: the folders that hosts search for each format.
    case "$(uname -s)" in
        Darwin)
            folders=(
                "vst3:$HOME/Library/Audio/Plug-Ins/VST3"
                "clap:$HOME/Library/Audio/Plug-Ins/CLAP"
                "component:$HOME/Library/Audio/Plug-Ins/Components"
                "lv2:$HOME/Library/Audio/Plug-Ins/LV2"
            ) ;;
        Linux)
            folders=(
                "vst3:$HOME/.vst3"
                "clap:$HOME/.clap"
                "lv2:$HOME/.lv2"
            ) ;;
        MINGW*|MSYS*|CYGWIN*)
            # A user can write to these folders without administrator rights.
            common="$(cygpath -u "$LOCALAPPDATA")/Programs/Common"
            folders=(
                "vst3:$common/VST3"
                "clap:$common/CLAP"
                "lv2:$(cygpath -u "$APPDATA")/LV2"
            ) ;;
        *)
            echo "install: unknown system $(uname -s)" >&2
            exit 1 ;;
    esac
    found=0
    for entry in "${folders[@]}"; do
        format="${entry%%:*}"
        folder="${entry#*:}"
        for bundle in {{quote(output_dir)}}/*."$format"; do
            [ -e "$bundle" ] || continue
            mkdir -p "$folder"
            target="$folder/$(basename "$bundle")"
            rm -rf "$target"
            cp -R "$bundle" "$target"
            echo "$target"
            found=1
        done
    done
    [ "$found" = 1 ] || { echo "install: no bundles in {{output_dir}}" >&2; exit 1; }

# Remove the plugin bundles that `install` copied.
uninstall:
    #!/usr/bin/env bash
    set -euo pipefail
    case "$(uname -s)" in
        Darwin)
            targets=(
                "$HOME/Library/Audio/Plug-Ins/VST3/NineOhNine.vst3"
                "$HOME/Library/Audio/Plug-Ins/CLAP/NineOhNine.clap"
                "$HOME/Library/Audio/Plug-Ins/Components/NineOhNine.component"
                "$HOME/Library/Audio/Plug-Ins/LV2/NineOhNine.lv2"
            ) ;;
        Linux)
            targets=(
                "$HOME/.vst3/NineOhNine.vst3"
                "$HOME/.clap/NineOhNine.clap"
                "$HOME/.lv2/NineOhNine.lv2"
            ) ;;
        MINGW*|MSYS*|CYGWIN*)
            common="$(cygpath -u "$LOCALAPPDATA")/Programs/Common"
            targets=(
                "$common/VST3/NineOhNine.vst3"
                "$common/CLAP/NineOhNine.clap"
                "$(cygpath -u "$APPDATA")/LV2/NineOhNine.lv2"
            ) ;;
        *)
            echo "uninstall: unknown system $(uname -s)" >&2
            exit 1 ;;
    esac
    for target in "${targets[@]}"; do
        [ -e "$target" ] || continue
        rm -rf "$target"
        echo "removed $target"
    done

# Validate the LV2 bundle and, on macOS, install the plugin and validate the Audio Unit with auval.
validate: build
    #!/usr/bin/env bash
    set -euo pipefail
    if command -v lv2_validate >/dev/null 2>&1; then
        lv2_validate tools/lv2_dpf_extensions.ttl {{quote(output_dir)}}/NineOhNine.lv2/*.ttl
    else
        echo "lv2_validate not found: skipped (install lv2 and sord)"
    fi
    if [ "$(uname -s)" = Darwin ]; then
        just install
        # A new component is visible only after the registry starts again.
        killall -9 AudioComponentRegistrar 2>/dev/null || true
        sleep 3
        auval -v aumu N9o9 Hlgs
    fi

# Run pluginval at strictness 10 on the VST3 and, on macOS, the Audio Unit, and clap-validator on the CLAP bundle. Tools that are not installed are skipped.
validate-hosts: install
    #!/usr/bin/env bash
    set -euo pipefail
    pluginval="$(command -v pluginval || true)"
    if [ -z "$pluginval" ] && [ -x /Applications/pluginval.app/Contents/MacOS/pluginval ]; then
        pluginval=/Applications/pluginval.app/Contents/MacOS/pluginval
    fi
    if [ -n "$pluginval" ]; then
        "$pluginval" --strictness-level 10 --validate-in-process \
            --validate {{quote(output_dir)}}/NineOhNine.vst3 | tail -1
        if [ "$(uname -s)" = Darwin ]; then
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

# macOS: sign the bundles in `output/` with a Developer ID identity and the hardened runtime.
sign identity:
    #!/usr/bin/env bash
    set -euo pipefail
    [ "$(uname)" = Darwin ] || { echo "sign is macOS only"; exit 1; }
    cd {{quote(output_dir)}}
    # LV2 has plain libraries. The other formats are bundles.
    for item in NineOhNine.lv2/*.dylib NineOhNine.vst3 NineOhNine.clap NineOhNine.component; do
        [ -e "$item" ] || continue
        codesign --force --timestamp --options runtime --sign {{quote(identity)}} "$item"
        codesign --verify --strict "$item"
        echo "signed $item"
    done

# macOS: send the signed bundles to the Apple notary service and staple the tickets. `profile` is a keychain profile from `xcrun notarytool store-credentials`.
notarize profile:
    #!/usr/bin/env bash
    set -euo pipefail
    [ "$(uname)" = Darwin ] || { echo "notarize is macOS only"; exit 1; }
    cd {{quote(output_dir)}}
    archive="$(mktemp -d)/NineOhNine-macOS.zip"
    zip -qry "$archive" NineOhNine.vst3 NineOhNine.clap NineOhNine.component NineOhNine.lv2
    xcrun notarytool submit "$archive" --keychain-profile {{quote(profile)}} --wait
    # A ticket can be stapled to a bundle, not to a plain library.
    for bundle in NineOhNine.vst3 NineOhNine.clap NineOhNine.component; do
        xcrun stapler staple "$bundle"
    done
