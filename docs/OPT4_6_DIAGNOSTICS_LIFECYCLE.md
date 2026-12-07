# OPT-4.6 — Diagnostics Lifecycle Cleanup

Baseline: 3276855d3b0ec2af12f41ef46b7be35c03873ecd (OPT-4.5 runtime).
The reported 35-minute Debug endurance and Release regression on 2026-12-07
passed functional acceptance; the Release run still showed post-join heartbeats
and two closed QProcess read warnings.

## Scope

- Stop the progress dialog timer on future completion and on the synchronous
  join path; destroy the progress dialog before presenting any result dialog.
- Suppress heartbeats once the cancellation gate reaches Finished.
- WFS-OPT4.1 exportRunning now describes the Timeline Export worker (launch to
  GUI join), while exportDialogActive describes the existing modal export
  session guard. Existing playback, proxy, project and input blockers still
  use the original guard for the entire session.
- WFS-OPT4.6 adds worker-active and result-dialog-open/closed markers with
  runId, elapsedMs and exportRunning. Existing OPT-4.5 markers remain.
- Guard PCM decoder stdout/stderr reads and exporter stderr drains with
  isReadable(), preserving buffered reads after process termination. Startup
  TimelineAudio::reset() before its first decode is a confirmed code path
  capable of producing the pair of warnings; exact origin of historical log
  warnings was not instrumented.
- No changes to rendering, encoding, audio pump, proxy, cancellation gate,
  temporary workspace, output verification or publication policy.

## Acceptance on Windows (Release)

D1. Cold start, open project, New/Open, normal exit: no
    QIODevice::read (QProcess): device not open. Import audio and video and
    confirm waveform/cache preparation and playback still work.
D2. Cancel settings/file picker before launch: no worker-active event,
    exportRunning stays false; exportDialogActive returns to false.
D3. Export a 1–3 minute 1080p30 QSV timeline with Spectrum and Bokeh.
    Leave the success result dialog open >=35 s (at least three old heartbeat
    periods). Expect no heartbeat after worker-joined; result-dialog-open
    has exportRunning=false; WFS-OPT4.1 samples show exportRunning=false,
    exportDialogActive=true while the dialog is open. Close it, wait >=10 s,
    and expect result-dialog-closed and both flags false.
D4. Cancel at 20–40%, leave result open >=15 s; same lifecycle invariants.
    Retry without restarting; output playable. Verify old destination hash
    unchanged after cancelling an overwrite.
D5. Test a rejected destination or controlled export failure without risking
    source media; no stale worker activity or heartbeats; retry works.
D6. Playback/Seek/Scrub after closing result, 3–5 minutes; no regression.
    Copy entire Application Output and a successful Benchmark Export.

Worker-joined must precede result-dialog-open; result-dialog-closed must
match runId. No heartbeat for that run may follow worker-joined. A heartbeat
sample taken just before worker completion may race the worker's terminal
log, but the GUI join stops/destroys the timer deterministically.

## Automated checks

Existing tests/exportio/test_export_process now checks unopened, failed-start,
normal and nonzero child exit, and closed QProcess reads; it verifies buffered
stdout/stderr survive termination and closed-device warnings are absent.
Run the existing export process and cancellation/publication tests as usual.
Windows Qt build and runtime acceptance are still required.
