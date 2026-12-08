#pragma once

// Gives a file to the system: as a drag from the editor window, and through
// a save dialog. macOS only. On other systems the functions return false
// and the editor shows the two controls as not available.

#include <cstddef>
#include <cstdint>

namespace nineohnine::ui {

#if defined(__APPLE__)
inline constexpr bool kFileDragAvailable = true;

// Writes `size` bytes to a temporary file with the name `name` and starts
// a drag of that file from the view `nativeView`. Call it while the system
// handles a mouse press or a mouse drag in that view.
bool dragFile(std::uintptr_t nativeView, const char* name,
              const std::uint8_t* data, std::size_t size);

// Opens a save dialog on the window of `nativeView` and writes the bytes
// to the file that the user selects. `name` is the proposed file name.
bool saveFile(std::uintptr_t nativeView, const char* name,
              const std::uint8_t* data, std::size_t size);
#else
inline constexpr bool kFileDragAvailable = false;

inline bool dragFile(std::uintptr_t, const char*, const std::uint8_t*,
                     std::size_t) {
    return false;
}
inline bool saveFile(std::uintptr_t, const char*, const std::uint8_t*,
                     std::size_t) {
    return false;
}
#endif

} // namespace nineohnine::ui
