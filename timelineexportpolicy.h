#ifndef WFS_TIMELINE_EXPORT_POLICY_H
#define WFS_TIMELINE_EXPORT_POLICY_H

namespace WfsExportPolicy {
// These defaults apply to every new Timeline Export Settings dialog and
// worker options. Renderer/transport optimizations remain opt-in.
inline constexpr bool DefaultGpuProbe=false;
inline constexpr bool DefaultOptimizedBars=false;
inline constexpr bool DefaultFittedBackground=true;
inline constexpr bool DefaultDisposableFrame=false;

enum class Gate { NotRequested, CanvasAnalysis, OptimizedBars, RowCopyOverride, Ready };
// Preserve the isolation of diagnostic/experimental modes. Both fitted
// and disposable preflights compare against the Reference Bars renderer.
constexpr Gate gate(bool requested,bool canvasAnalysis,bool optimizedBars,bool contiguousCopy){
    if(!requested)return Gate::NotRequested;
    if(canvasAnalysis)return Gate::CanvasAnalysis;
    if(optimizedBars)return Gate::OptimizedBars;
    if(!contiguousCopy)return Gate::RowCopyOverride;
    return Gate::Ready;
}
constexpr bool enabled(Gate gate,bool parityPassed){return gate==Gate::Ready && parityPassed;}
constexpr const char *status(Gate gate){
    switch(gate){
    case Gate::NotRequested:return "not-run";
    case Gate::CanvasAnalysis:return "reference-canvas-analysis-enabled";
    case Gate::OptimizedBars:return "reference-optimized-bars-enabled";
    case Gate::RowCopyOverride:return "reference-row-copy-override";
    case Gate::Ready:return "ready";
    }
    return "unknown-gate";
}
} // namespace WfsExportPolicy
#endif
