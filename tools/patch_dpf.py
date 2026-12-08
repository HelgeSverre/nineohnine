#!/usr/bin/env python3
"""Patch the macOS AU and Pugl wrappers, the CLAP wrapper and RtAudio of DPF.

1. DistrhoPluginAU.cpp: support asymmetric I/O (e.g., 4-in/2-out stereo +
   sidechain). In DPF 4238e1c7, fAudioBufferList has max(numInputs, numOutputs)
   buffers and auRender() asserts ioData->mNumberBuffers equals that count,
   causing AudioUnitRender to fail with kAudio_ParamError (-50).
2. dgl/src/pugl-upstream/src/mac.m and mac_gl.m:
   - Implement acceptsFirstMouse: on PuglWrapperView and PuglOpenGLView so
     click-and-drag works on the first click when switching from another window.
   - Implement viewDidChangeBackingProperties on PuglWrapperView and use
     viewScreen(puglview) in dispatchExpose: so moving a window between 1x HD
     and 2x Retina displays immediately re-syncs pixel dimensions and scale.
   - In puglRealize, size the views of a new top-level window with the scale
     factor of the screen that the window opens on. The original code calls
     convertRectFromBacking: on a view that is not in a window yet. With a
     Retina display and a 1x display connected, that call can use the scale
     of the other display. The view then has half the size of its window, and
     the editor shows only one quarter of its picture.
   - In puglSetWindowSize, give the draw view the size of the wrapper view.
     The original code calls convertRectFromBacking: on the draw view. Right
     after the window moves to a display with another scale, that call can
     still use the old scale. The draw view then has twice or half the size
     of its window, and the editor shows a quarter of its picture or fills a
     quarter of its window.
   - Implement viewDidChangeBackingProperties on PuglOpenGLView and update
     the OpenGL context there. Without it, the drawable sometimes keeps the
     pixel size of the old display after a move, with the same two faults.
3. DistrhoPluginCLAP.cpp: report a new latency only inside activate(). CLAP
   allows clap_host_latency::changed only there. DPF 4238e1c7 calls it from
   deactivate(), from on_main_thread() and from a parameter flush of an
   inactive plugin, and clap-validator fails those calls. With the patch, a
   change while the plugin is active asks the host for a restart, as before,
   and the next activate() reports the new value.
4. jackbridge/rtaudio/RtAudio.cpp (the standalone program on macOS):
   RtApiCore::stopStream() waits for the audio callback with
   pthread_cond_wait() on a mutex that it did not lock, and without a time
   limit. The program then sometimes does not quit, and never quits when the
   output device has gone. With the patch the mutex is locked and the wait
   ends after 0.5 s.
5. DistrhoPluginCLAP.cpp: load a state that the host gives in small parts.
   When a read ends in the middle of a string, stateLoad() of DPF 4238e1c7
   tests the byte after the data for the end of the string. That byte is
   from an earlier read or is not set. The keys and values are then cut,
   and the parameters keep their old values (clap-validator test
   state-buffered-streams).
"""

import pathlib
import sys


def apply_replacements(
    path: pathlib.Path, marker: str, replacements: list[tuple[str, str]]
) -> None:
    text = path.read_text(encoding="utf-8")
    if marker in text:
        return
    for old, new in replacements:
        if old not in text:
            raise RuntimeError(
                f"Expected snippet not found in {path}; DPF version may have changed."
            )
        text = text.replace(old, new, 1)
    path.write_text(text, encoding="utf-8")


def patch_au(dpf_root: pathlib.Path) -> None:
    path = dpf_root / "distrho/src/DistrhoPluginAU.cpp"
    apply_replacements(
        path,
        "// nineohnine-au-asymmetric-io",
        [
            (
                """           #if DISTRHO_PLUGIN_NUM_INPUTS + DISTRHO_PLUGIN_NUM_OUTPUTS != 0
            DISTRHO_SAFE_ASSERT_UINT_RETURN(ioData->mNumberBuffers == fAudioBufferList->mNumberBuffers,
                                            ioData->mNumberBuffers, kAudio_ParamError);
           #else
            DISTRHO_SAFE_ASSERT_UINT_RETURN(ioData->mNumberBuffers == 0, ioData->mNumberBuffers, kAudio_ParamError);
           #endif""",
                """           #if DISTRHO_PLUGIN_NUM_OUTPUTS != 0
            // nineohnine-au-asymmetric-io
            #ifdef DISTRHO_PLUGIN_EXTRA_IO
            const uint32_t expectedOutputBuffers = fNumOutputs;
            #else
            constexpr const uint32_t expectedOutputBuffers = DISTRHO_PLUGIN_NUM_OUTPUTS;
            #endif
            DISTRHO_SAFE_ASSERT_UINT_RETURN(ioData->mNumberBuffers == expectedOutputBuffers,
                                            ioData->mNumberBuffers, kAudio_ParamError);
           #else
            DISTRHO_SAFE_ASSERT_UINT_RETURN(ioData->mNumberBuffers == 0, ioData->mNumberBuffers, kAudio_ParamError);
           #endif""",
            ),
            (
                """        else if (fInputRenderCallback.inputProc != nullptr)
        {
            bool adjustDataByteSize, usingHostBuffer = true;
            UInt32 prevDataByteSize;

            for (uint16_t i = 0; i < ioData->mNumberBuffers; ++i)
            {
                if (ioData->mBuffers[i].mData == nullptr)
                {
                    usingHostBuffer = false;
                    ioData->mBuffers[i].mData = fAudioBufferList->mBuffers[i].mData;
                }
            }

            if (! usingHostBuffer)
            {
                prevDataByteSize = fAudioBufferList->mBuffers[0].mDataByteSize;
                adjustDataByteSize = prevDataByteSize != sizeof(float) * inFramesToProcess;

                if (adjustDataByteSize)
                {
                    for (uint16_t i = 0; i < ioData->mNumberBuffers; ++i)
                        fAudioBufferList->mBuffers[i].mDataByteSize = sizeof(float) * inFramesToProcess;
                }
            }
            else
            {
                adjustDataByteSize = false;
            }

            AudioUnitRenderActionFlags rActionFlags = 0;
            AudioBufferList* const rData = usingHostBuffer ? ioData : fAudioBufferList;
            const OSStatus err = fInputRenderCallback.inputProc(fInputRenderCallback.inputProcRefCon,
                                                                &rActionFlags,
                                                                inTimeStamp,
                                                                inBusNumber,
                                                                inFramesToProcess,
                                                                rData);

            if (err != noErr)
            {
                if (adjustDataByteSize)
                {
                    for (uint16_t i = 0; i < ioData->mNumberBuffers; ++i)
                        fAudioBufferList->mBuffers[i].mDataByteSize = prevDataByteSize;
                }

                setLastRenderError(err);
                return err;
            }""",
                """        else if (fInputRenderCallback.inputProc != nullptr)
        {
            bool adjustDataByteSize, usingHostBuffer = (numInputs == ioData->mNumberBuffers);
            UInt32 prevDataByteSize = 0;
            const UInt32 prevNumberBuffers = fAudioBufferList->mNumberBuffers;

            for (uint16_t i = 0; i < ioData->mNumberBuffers; ++i)
            {
                if (ioData->mBuffers[i].mData == nullptr)
                {
                    usingHostBuffer = false;
                    ioData->mBuffers[i].mData = fAudioBufferList->mBuffers[i].mData;
                }
            }

            if (! usingHostBuffer)
            {
                prevDataByteSize = fAudioBufferList->mBuffers[0].mDataByteSize;
                adjustDataByteSize = prevDataByteSize != sizeof(float) * inFramesToProcess;

                if (adjustDataByteSize)
                {
                    for (uint16_t i = 0; i < numInputs; ++i)
                        fAudioBufferList->mBuffers[i].mDataByteSize = sizeof(float) * inFramesToProcess;
                }
                fAudioBufferList->mNumberBuffers = numInputs;
            }
            else
            {
                adjustDataByteSize = false;
            }

            AudioUnitRenderActionFlags rActionFlags = 0;
            AudioBufferList* const rData = usingHostBuffer ? ioData : fAudioBufferList;
            const OSStatus err = fInputRenderCallback.inputProc(fInputRenderCallback.inputProcRefCon,
                                                                &rActionFlags,
                                                                inTimeStamp,
                                                                inBusNumber,
                                                                inFramesToProcess,
                                                                rData);
            fAudioBufferList->mNumberBuffers = prevNumberBuffers;

            if (err != noErr)
            {
                if (adjustDataByteSize)
                {
                    for (uint16_t i = 0; i < numInputs; ++i)
                        fAudioBufferList->mBuffers[i].mDataByteSize = prevDataByteSize;
                }

                setLastRenderError(err);
                return err;
            }""",
            ),
            (
                """           #if DISTRHO_PLUGIN_NUM_INPUTS != 0
            for (uint16_t i = 0; i < numInputs; ++i)
            {
                if (ioData->mBuffers[i].mData == nullptr)
                {
                    ioData->mBuffers[i].mData = fAudioBufferList->mBuffers[i].mData;
                    std::memset(ioData->mBuffers[i].mData, 0, sizeof(float) * inFramesToProcess);
                }

                inputs[i] = static_cast<const float*>(ioData->mBuffers[i].mData);
            }
           #endif""",
                """           #if DISTRHO_PLUGIN_NUM_INPUTS != 0
            for (uint16_t i = 0; i < numInputs; ++i)
            {
                if (i < ioData->mNumberBuffers && ioData->mBuffers[i].mData != nullptr)
                {
                    inputs[i] = static_cast<const float*>(ioData->mBuffers[i].mData);
                }
                else
                {
                    std::memset(fAudioBufferList->mBuffers[i].mData, 0, sizeof(float) * inFramesToProcess);
                    if (i < ioData->mNumberBuffers)
                        ioData->mBuffers[i].mData = fAudioBufferList->mBuffers[i].mData;
                    inputs[i] = static_cast<const float*>(fAudioBufferList->mBuffers[i].mData);
                }
            }
           #endif""",
            ),
        ],
    )


def patch_mac_views(dpf_root: pathlib.Path) -> None:
    mac_m = dpf_root / "dgl/src/pugl-upstream/src/mac.m"
    apply_replacements(
        mac_m,
        "// nineohnine-mac-multidisplay",
        [
            (
                """- (void)dispatchExpose:(NSRect)rect
{
  const double scaleFactor = [[NSScreen mainScreen] backingScaleFactor];""",
                """- (void)dispatchExpose:(NSRect)rect
{
  // nineohnine-mac-multidisplay
  const double scaleFactor = [viewScreen(puglview) backingScaleFactor];""",
            ),
            (
                """- (BOOL)acceptsFirstResponder
{
  return YES;
}

- (void)setReshaped
{
  reshaped = true;
}""",
                """- (BOOL)acceptsFirstResponder
{
  return YES;
}

- (BOOL)acceptsFirstMouse:(NSEvent*)event
{
  (void)event;
  return YES;
}

- (void)viewDidChangeBackingProperties
{
  [super viewDidChangeBackingProperties];
  reshaped = true;
  if (puglview && puglview->impl && puglview->impl->window) {
    [puglview->impl->window dispatchCurrentConfiguration];
  } else if (puglview) {
    dispatchCurrentChildViewConfiguration(puglview);
  }
  [self setNeedsDisplay:YES];
}

- (void)setReshaped
{
  reshaped = true;
}""",
            ),
        ],
    )

    apply_replacements(
        mac_m,
        "// nineohnine-mac-realize-size",
        [
            (
                """    const NSRect sizePx = {{0, 0}, {framePx.size.width, framePx.size.height}};
    const NSRect sizePt = [impl->drawView convertRectFromBacking:sizePx];
    [impl->wrapperView setFrame:sizePt];""",
                """    // nineohnine-mac-realize-size
    const NSRect sizePt = {{0, 0}, {framePt.size.width, framePt.size.height}};
    [impl->wrapperView setFrame:sizePt];""",
            ),
        ],
    )

    apply_replacements(
        mac_m,
        "// nineohnine-mac-resize-size",
        [
            (
                """  const NSRect drawPx = NSMakeRect(0, 0, width, height);
  const NSRect drawPt = [impl->drawView convertRectFromBacking:drawPx];
  [impl->drawView setFrameSize:drawPt.size];""",
                """  // nineohnine-mac-resize-size
  [impl->drawView setFrameSize:frameSizePt];""",
            ),
        ],
    )

    mac_gl_m = dpf_root / "dgl/src/pugl-upstream/src/mac_gl.m"
    apply_replacements(
        mac_gl_m,
        "// nineohnine-mac-first-mouse",
        [
            (
                """- (void)reshape
{
  PuglWrapperView* wrapper = (PuglWrapperView*)[self superview];""",
                """- (BOOL)acceptsFirstMouse:(NSEvent*)event
{
  // nineohnine-mac-first-mouse
  (void)event;
  return YES;
}

- (void)reshape
{
  PuglWrapperView* wrapper = (PuglWrapperView*)[self superview];""",
            ),
        ],
    )
    apply_replacements(
        mac_gl_m,
        "// nineohnine-mac-gl-backing",
        [
            (
                """- (void)reshape
{
  PuglWrapperView* wrapper = (PuglWrapperView*)[self superview];""",
                """- (void)viewDidChangeBackingProperties
{
  // nineohnine-mac-gl-backing
  [super viewDidChangeBackingProperties];
  [[self openGLContext] update];
  [self reshape];
  [self setNeedsDisplay:YES];
}

- (void)reshape
{
  PuglWrapperView* wrapper = (PuglWrapperView*)[self superview];""",
            ),
        ],
    )


def patch_clap_latency(dpf_root: pathlib.Path) -> None:
    path = dpf_root / "distrho/src/DistrhoPluginCLAP.cpp"
    apply_replacements(
        path,
        "// nineohnine-clap-latency",
        [
            (
                """        fPlugin.activate();
    }

    void deactivate()
    {
        fPlugin.deactivate();
       #if DISTRHO_PLUGIN_WANT_LATENCY
        checkForLatencyChanges(false, true);
        reportLatencyChangeIfNeeded();
       #endif
    }""",
                """        fPlugin.activate();
       #if DISTRHO_PLUGIN_WANT_LATENCY
        // nineohnine-clap-latency
        if (fLastKnownLatency != fPlugin.getLatency())
        {
            fLastKnownLatency = fPlugin.getLatency();
            fLatencyChanged = true;
        }
        if (fLatencyChanged && fHostExtensions.latency != nullptr)
            fHostExtensions.latency->changed(fHost);
        fLatencyChanged = false;
       #endif
    }

    void deactivate()
    {
        fPlugin.deactivate();
    }""",
            ),
            (
                """    void onMainThread()
    {
       #if DISTRHO_PLUGIN_WANT_LATENCY
        reportLatencyChangeIfNeeded();
       #endif
    }""",
                """    void onMainThread()
    {
    }""",
            ),
            (
                """            // if this is main-thread we can report latency change directly
            if (fromMainThread || (fHostExtensions.threadCheck != nullptr && fHostExtensions.threadCheck->is_main_thread(fHost)))
            {
                fLatencyChanged = false;
                fHostExtensions.latency->changed(fHost);
            }
            // otherwise we need to request a main-thread callback
            else
            {
                fLatencyChanged = true;
                fHost->request_callback(fHost);
            }""",
                """            // The next activate() reports the change.
            (void)fromMainThread;
            fLatencyChanged = true;""",
            ),
        ],
    )


def patch_rtaudio_stop(dpf_root: pathlib.Path) -> None:
    path = dpf_root / "distrho/src/jackbridge/rtaudio/RtAudio.cpp"
    apply_replacements(
        path,
        "// nineohnine-rtaudio-stop",
        [
            (
                """    if ( handle->drainCounter == 0 ) {
      handle->drainCounter = 2;
      pthread_cond_wait( &handle->condition, &stream_.mutex ); // block until signaled
    }

#if defined( MAC_OS_X_VERSION_10_5 ) && ( MAC_OS_X_VERSION_MIN_REQUIRED >= MAC_OS_X_VERSION_10_5 )
    result = AudioDeviceStop( handle->id[0], handle->procId[0] );""",
                """    if ( handle->drainCounter == 0 ) {
      // nineohnine-rtaudio-stop
      handle->drainCounter = 2;
      struct timespec deadline;
      clock_gettime( CLOCK_REALTIME, &deadline );
      deadline.tv_nsec += 500000000L;
      if ( deadline.tv_nsec >= 1000000000L ) {
        deadline.tv_sec += 1;
        deadline.tv_nsec -= 1000000000L;
      }
      pthread_mutex_lock( &stream_.mutex );
      pthread_cond_timedwait( &handle->condition, &stream_.mutex, &deadline );
      pthread_mutex_unlock( &stream_.mutex );
    }

#if defined( MAC_OS_X_VERSION_10_5 ) && ( MAC_OS_X_VERSION_MIN_REQUIRED >= MAC_OS_X_VERSION_10_5 )
    result = AudioDeviceStop( handle->id[0], handle->procId[0] );""",
            ),
        ],
    )


def patch_clap_state_load(dpf_root: pathlib.Path) -> None:
    path = dpf_root / "distrho/src/DistrhoPluginCLAP.cpp"
    apply_replacements(
        path,
        "// nineohnine-clap-state-load",
        [
            (
                """                // restore read character
                buffer[read] = orig;

                // if buffer offset points to null, we found the end of a string, lets check
                if (buffer[i] == '\\0')""",
                """                // restore read character
                buffer[read] = orig;

                // nineohnine-clap-state-load
                // The string continues in the next read: the byte after
                // the data is not part of the stream.
                if (i >= read)
                    break;

                // if buffer offset points to null, we found the end of a string, lets check
                if (buffer[i] == '\\0')""",
            ),
        ],
    )


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit("Usage: patch_dpf.py <path/to/dpf-root>")
    root = pathlib.Path(sys.argv[1])
    patch_au(root)
    patch_mac_views(root)
    patch_clap_latency(root)
    patch_rtaudio_stop(root)
    patch_clap_state_load(root)
