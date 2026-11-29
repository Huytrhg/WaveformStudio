# B4.3.3 CPU H.264 export: bounded raw-video transport

## Status and exact base

This is a candidate hotfix for `Huytrhg/WaveformStudio`, branch
`feature/b4.3.3-gaussian-glow-filled`, commit:

    1b6ccf1b1bb37b60346335de52263823c7622dbf

No GitHub branch, commit, issue or pull request was created or modified.
This ZIP is an overlay, NOT the complete project and NOT a Windows executable.
The two original files were read from GitHub at the commit above and their Git
blob SHA-1 values were verified byte-for-byte before editing:

| File | Original Git blob SHA-1 |
|---|---|
| CMakeLists.txt | 59cb55876b4dbbf4e86893d5b0eaf44ee37ff7bc |
| timelineexport.cpp | 59fccfaffe50dc7be5c982fac8f397b426560a51 |

The Linux FFmpeg/TCP protocol checks passed, including an exact SHA-256 match
for 855 RGBA frames at 1920x1080 (7,091,712,000 bytes). The adjacent C++ tests and
the full Qt/Windows application have NOT been compiled or run in this environment:
the Qt 6 development SDK is absent. The original source video and an Intel QSV
hardware environment are also unavailable. This is not a claim that the user's
Windows failure has already been reproduced and fixed by an end-to-end test.

## Install

Back up the working project. For a clean copy of the base commit, copy these
three files from the overlay into the project root:

- CMakeLists.txt (replace)
- timelineexport.cpp (replace)
- timelineexportprocess.h (new)

Do not replace a newer or locally edited exporter blindly. In a Git checkout,
prefer applying the supplied patch after `git apply --check` succeeds.
The optional tests go under `tests/exportio`; the other files are documentation.

In Qt Creator, use the existing Windows kit, run CMake again and rebuild Release.
The added dependency is Qt6::Network, provided by the Qt base installation.
Re-run windeployqt when packaging, including Qt6Network.dll; do not distribute
only a rebuilt EXE with an outdated collection of DLLs.

The export details should contain:

    Decoder transport: bounded loopback TCP (256 KiB Qt read buffer)
    Qt runtime: <actual runtime version>

## Evidence and diagnosis

The original Process::readFrame already accumulated chunks and applied a
60-second idle timeout. Merely adding another chunk loop or increasing timeout
would not address the following independent issue.

The repository's build workflow specifies Qt 6.8.3. In that Qt version's
Windows QProcessPrivate::bytesAvailableInChannel(), the asynchronous pipe
reader's byte count is narrowed to a 32-bit DWORD. Its underlying pipe reader
starts with no read-buffer limit. A decoder running far ahead of a slower
consumer can therefore build a multi-GiB raw-video backlog. A 32-bit wrap can
cause loss of buffered data when the process is reaped.

The reported values have a striking numerical match, under the assumptions
that the fitted raw frames are 1920x1080 RGBA and all four held frames are at
this source's tail:

    bytes/frame = 1920 * 1080 * 4 = 8,294,400
    decoded frames = 855 - 4 = 851
    decoded bytes = 7,058,534,400
    decoded bytes - 2^32 = 2,763,567,104
                         = 333 * 8,294,400 + 1,531,904

This predicts a partial frame at index 333, exactly where the screenshot fails.
It is strong evidence, not a substitute for confirming the user's actual Qt
runtime, source dimensions and decoder byte counters. A successful QSV run can
be consistent with less decoder backlog, but does not itself prove the cause.

Source references (versions are pinned):

    https://github.com/Huytrhg/WaveformStudio/blob/1b6ccf1b1bb37b60346335de52263823c7622dbf/timelineexport.cpp
    https://github.com/Huytrhg/WaveformStudio/blob/1b6ccf1b1bb37b60346335de52263823c7622dbf/.github/workflows/windows-qt-build.yml
    https://github.com/qt/qtbase/blob/v6.8.3/src/corelib/io/qprocess_win.cpp
    https://github.com/qt/qtbase/blob/v6.8.3/src/corelib/io/qwindowspipereader.cpp

## Changes

Raw video no longer passes through QProcess stdout. Each video decoder receives
a local `tcp://127.0.0.1:<OS-assigned-port>` output endpoint. A QTcpSocket with a
256 KiB Qt read-buffer limit applies transport backpressure when composing or
encoding is slower than decoding. QProcess still launches, supervises and
cancels FFmpeg and receives its stderr. No external network interface is bound,
no internet service is contacted, and no raw-video disk cache is created.

The 256 KiB figure is ONLY the Qt socket read-buffer limit. It is NOT a claim
that the application, image frames, operating-system socket buffers, FFmpeg or
encoder use only 256 KiB of memory.

Frames are accumulated exactly; short reads are normal. A clean child exit is
not treated as immediate stream EOF: remaining socket bytes must be consumed.
Clean EOF still requires a successful child exit. Partial frames, socket errors
and no-progress timeouts remain fatal, with byte counts and process diagnostics.
The code does not silently pad corrupt frames or increase the held-frame limit.

CPU/QSV encoder command lines, quality options, audio mixing, timeline frame
scheduling, tail-recovery policy, rendering, Cancel's shared atomic flag, MP4
validation and safe final-file replacement retain their original behavior.
Both encoder modes use the bounded decoder transport. No speedup is promised.

The implementation is in a separate header to allow standalone regression
tests. It uses Qt public APIs and requires an FFmpeg build with TCP support.
Connection failures are reported explicitly; there is no silent fallback to
the old unbounded stdout transport.

## Tests supplied

Actual C++ helper tests, in a Qt 6.5+ development shell:

    cmake -S tests/exportio -B build-exportio -DCMAKE_PREFIX_PATH="C:/Qt/6.8.3/msvc2022_64"
    cmake --build build-exportio --config Release
    ctest --test-dir build-exportio -C Release --output-on-failure

These cover fragmented frames, buffered data after process exit, empty EOF,
true partial EOF, failed decoder/stderr propagation, no-progress timeout,
cancellation before connection and mid-frame, and invalid frame size. When
FFmpeg is found, CTest also compares actual raw output with a reference stream.

Optional stress test of the actual C++ implementation:

    build-exportio/Release/test_export_process.exe --large C:/ffmpeg/bin/ffmpeg.exe

Independent FFmpeg/TCP protocol tests (these WERE run here):

    python tests/exportio/verify_transport.py --long

The Python checks are not presented as C++/Qt test results. See
`TEST_RESULTS_CPU_H264.txt` for the observed results and build limitation.

## Windows acceptance check still required

Repeat both CPU H.264 cases from the original report on the same timeline and
source; verify a complete 855-frame output, the expected duration and matching
audio/effect timing. Recheck QSV and Cancel. Held frames are not hard-coded to
four: they continue to follow the existing source-tail rules. Also verify the
source-end trim/recovery case, since it launches short additional decoders.

If an error remains, the new message records bytes received/expected, complete
frames, total raw bytes, Qt version, process status and FFmpeg stderr. Preserve
that complete error rather than only its first line.
