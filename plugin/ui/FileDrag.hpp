#pragma once

// What the editor needs from the system: a file as a drag from the editor
// window and through a save dialog, and the size of the display. macOS only. On other systems the functions return false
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

// The usable size, in points, of the display that shows the window of
// `nativeView`: without the menu bar and the Dock. False when it is not
// known.
bool displaySize(std::uintptr_t nativeView, float& width, float& height);
#else
inline constexpr bool kFileDragAvailable = false;

inline bool displaySize(std::uintptr_t, float&, float&) { return false; }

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
