# OPT-2.1a read-only seek diagnostics after rollback still stalls

Base: 2af474ebfccfc79c4afde571c42e24b4e9889e52
Status: diagnostics only, awaiting Windows validation; not OPT-2 acceptance.

User: even with rollback and Clean Rebuild, entering Timeline Preview shows Loading Timeline Clip; paused seek may remain in Loading, or flicker frame and return to Loading.

Add read-only, throttled WFS-SEEK traces in TimelinePlayback: requested Play/Pause and seek, Waiting entry, target position, media status, actual player position, seek issuance, valid QVideoSink frame PTS/end timestamps during Waiting, readiness acceptance and failure. Print no private source paths. No frame pixel mapping or conversion. Disconnect observer when leaving Timeline Preview.

No behavioral change to QMediaPlayer seek, audio, GPU Preview, export, TCP hotfix or project serialization. Runtime overlay contains only timelineplayback.cpp and timelineplayback.h. No CMake change.

Qt SDK unavailable here; exact Git blob match and static checks only. The purpose is to distinguish missing media readiness, a seek never issued, a position that never approaches the target, and possible missing frame callback. The QVideoSink trace depends on videoSink existing at Timeline activation.

Windows check: backup source, install two runtime files, Clean/Rebuild Release, launch via Qt Creator, enter Timeline Preview, pause then seek 0 and 8 seconds, and copy 30-60 relevant WFS-SEEK lines from Application Output. Do not screen-record. This is not a runtime fix; await diagnostic results before changing seek behavior.