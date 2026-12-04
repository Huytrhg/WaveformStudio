#ifndef WFSPROJECTRULES_H
#define WFSPROJECTRULES_H

#include "timelinecliprules.h"
#include "timelineviewpolicy.h"
#include "timelineanimation.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <set>
#include <map>
#include <utility>
#include <string>
#include <vector>

// Storage-neutral project data. No QWidget, player, decoder, or filesystem access.
namespace WfsProject {
using Time = TimelineClipRules::Time;
constexpr Time MaxTime = TimelineClipRules::MaxTimeMs;
constexpr std::size_t MaxTracks = 256, MaxClips = 10000, MaxMedia = 10000;
constexpr int SchemaVersion = 1; // Legacy Timeline + Media format.
constexpr int EffectSchemaVersion = 2;
constexpr int TrackSchemaVersion = 3;
constexpr int AudioSchemaVersion = 4;
constexpr int EffectClipSchemaVersion = 5;
constexpr int AnimationSchemaVersion = 6;
constexpr int LinkedMediaSchemaVersion = 7;
constexpr int AnchoredAnimationSchemaVersion = 8;
struct Clip {
    std::uint64_t id = 0;
    std::string name, path, color;
    TimelineClipRules::Range timing;
    Time fadeIn=0, fadeOut=0;
    bool audioDetached=false;
    std::string effectType, effectJson;
    WfsAnimation::Settings animation;
    std::uint64_t linkedId=0;
};
struct Track {
    std::string name, color;
    bool locked = false, visible = true, enabled = true;
    std::vector<Clip> clips;
    std::string kind; // Empty only for legacy v1/v2 tracks.
    int volume=100;
    bool solo=false;
};
struct Timeline {
    std::vector<Track> tracks;
    Time duration = 60000, playhead = 0;
    double zoom = 48;
    std::uint64_t selectedId = 0;
    int scrollX = 0, scrollY = 0;
};
struct Media { std::string name, path, kind = "Video"; Time duration = 0; int hasAudio=-1; };
struct Document {
    Timeline timeline;
    std::vector<Media> media;
    std::string previewPath;
    Time previewPosition = 0;
    // Compact validated JSON object; empty means a legacy v1 document.
    std::string effectsJson;
};
inline std::string effectTrackKind(const std::string &type)
{
    if(type=="Spectrum")return "Spectrum";
    if(type=="Bokeh" || type=="RainGlass" || type=="Glow" || type=="AudioZoom" ||
        type=="AudioShake" || type=="ExposurePulse" || type=="Particles")return "Overlay";
    return {};
}
inline bool validTrackKind(const std::string &kind)
{
    return kind=="Video" || kind=="Audio" || kind=="Spectrum" || kind=="Overlay";
}
inline std::string inferTrackKind(const std::string &name)
{
    std::string lower=name;
    for (char &c : lower) if (c>='A' && c<='Z') c=char(c-'A'+'a');
    if (lower.rfind("audio",0)==0) return "Audio";
    if (lower.rfind("spectrum",0)==0) return "Spectrum";
    if (lower.rfind("overlay",0)==0) return "Overlay";
    return "Video"; // Legacy custom track names have no other type metadata.
}
inline std::string effectiveTrackKind(const Track &track)
{
    return track.kind.empty()?inferTrackKind(track.name):track.kind;
}
inline bool validText(const std::string &s, bool empty = false)
{
    return (empty || !s.empty()) && s.size() <= 32768 && s.find('\0') == std::string::npos;
}
inline bool validColor(const std::string &s)
{
    return (s.size() == 7 || s.size() == 9) && s[0] == '#' &&
        std::all_of(s.begin()+1, s.end(), [](unsigned char c) {
            return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
        });
}
inline bool validate(const Document &doc, std::string *error = nullptr)
{
    const auto fail = [error](const char *text) { if (error) *error = text; return false; };
    if (error) error->clear();
    const auto &t = doc.timeline;
    if (t.tracks.empty() || t.tracks.size() > MaxTracks || doc.media.size() > MaxMedia)
        return fail("Invalid project size (1-256 tracks, up to 10000 media assets).");
    if (t.duration < 0 || t.duration > MaxTime || t.playhead < 0 || t.playhead > t.duration ||
        !WfsTimelineView::validZoom(t.zoom) ||
        t.scrollX < 0 || t.scrollX > 16777215 || t.scrollY < 0 || t.scrollY > 16777215)
        return fail("Invalid Timeline duration, Playhead, zoom or scroll position.");
    if (!validText(doc.previewPath, true) || doc.previewPosition < 0 || doc.previewPosition > MaxTime)
        return fail("Invalid Preview source or position.");
    std::set<std::uint64_t> ids;
    std::map<std::uint64_t,std::pair<const Clip*,std::string>> links;
    std::size_t count = 0;
    for (const auto &track : t.tracks) {
        if (!validText(track.name) || !validColor(track.color) || (!track.kind.empty() && !validTrackKind(track.kind)))
            return fail("Invalid track name, color or type.");
        if (track.volume<0 || track.volume>200) return fail("Invalid track volume.");
        if (track.clips.size() > MaxClips - count) return fail("Project exceeds 10000 clips.");
        count += track.clips.size();
        std::vector<TimelineClipRules::Range> sorted;
        sorted.reserve(track.clips.size());
        for (const auto &clip : track.clips) {
            if (!clip.id || clip.id > std::uint64_t((std::numeric_limits<std::int64_t>::max)()) || !ids.insert(clip.id).second)
                return fail("Clip IDs must be unique, nonzero, and leave room for a new ID.");
            if (!validText(clip.name) || !validText(clip.path, true) || !validColor(clip.color))
                return fail("Invalid clip name, path or color.");
            if(clip.effectType.empty()!=clip.effectJson.empty() ||
                (!clip.effectType.empty() && (effectTrackKind(clip.effectType)!=effectiveTrackKind(track) ||
                 !clip.path.empty() || clip.timing.sourceDuration!=0 || clip.timing.sourceIn!=0 ||
                 clip.effectJson.size()>1024*1024 || clip.effectJson.find('\0')!=std::string::npos)))
                return fail("Invalid effect clip type, track or properties.");
            const auto &animation=clip.animation;
            const bool video=effectiveTrackKind(track)=="Video" && !clip.path.empty();
            if(!animation.empty()){
                if((!video && clip.effectType.empty()) || animation.curves.size()>128 ||
                    animation.fadeIn<0 || animation.fadeOut<0 || animation.fadeIn>MaxTime ||
                    animation.fadeOut>MaxTime || animation.transition<0 || animation.transition>1 ||
                    (!video && (animation.fadeIn || animation.fadeOut || animation.transition)))
                    return fail("Invalid clip animation settings.");
                for(const auto &curve:animation.curves){
                    const auto *spec=WfsAnimation::videoSpec(curve.first);
                    if(!validText(curve.first) || (video && !spec) ||
                       (!video && spec) || !WfsAnimation::validCurve(curve.second,
                            spec?spec->minimum:0,spec?spec->maximum:200,animation.anchored))
                        return fail("Invalid animation curve.");
                }
            }
            if (clip.fadeIn<0 || clip.fadeOut<0 || clip.fadeIn>MaxTime || clip.fadeOut>MaxTime)
                return fail("Invalid audio fade duration.");
            const auto result = TimelineClipRules::validate(clip.timing);
            if (result != TimelineClipRules::Error::None) return fail(TimelineClipRules::errorText(result));
            if (clip.timing.sourceIn > MaxTime || clip.timing.sourceDuration > MaxTime ||
                (clip.timing.sourceDuration == 0 && clip.timing.sourceIn != 0))
                return fail("Invalid or unsupported source timing metadata.");
            if (clip.timing.start + clip.timing.duration > t.duration)
                return fail("A clip ends beyond the saved Timeline duration.");
            if(clip.linkedId)links.emplace(clip.id,std::make_pair(&clip,effectiveTrackKind(track)));
            sorted.push_back(clip.timing);
        }
        // O(n log n), not quadratic, even for an untrusted file with many clips.
        std::sort(sorted.begin(), sorted.end(), [](const auto &a, const auto &b) { return a.start < b.start; });
        for (std::size_t i = 1; i < sorted.size(); ++i)
            if (sorted[i].start < sorted[i-1].start + sorted[i-1].duration)
                return fail("Saved clips overlap on the same track.");
    }
    for(const auto &entry:links){
        const auto &a=*entry.second.first;const auto it=links.find(a.linkedId);
        if(it==links.end() || a.id==a.linkedId)return fail("Missing linked media partner.");
        const auto &b=*it->second.first;
        const auto &kind=entry.second.second;
        if(b.linkedId!=a.id || a.path.empty() || a.path!=b.path ||
            !a.effectType.empty() || !b.effectType.empty() ||
            a.timing.start!=b.timing.start || a.timing.duration!=b.timing.duration ||
            a.timing.sourceIn!=b.timing.sourceIn || a.timing.sourceDuration!=b.timing.sourceDuration ||
            a.timing.sourceDuration<=0 ||
            !((kind=="Video" && it->second.second=="Audio" && a.audioDetached && !b.audioDetached) ||
              (kind=="Audio" && it->second.second=="Video" && !a.audioDetached && b.audioDetached)))
            return fail("Invalid linked Video/Audio pair.");
    }
    if (t.selectedId && ids.count(t.selectedId) == 0) return fail("Selected clip ID does not exist.");
    std::set<std::string> mediaPaths;
    for (const auto &media : doc.media) {
        if (!validText(media.name) || !validText(media.path) ||
            (media.kind != "Video" && media.kind != "Audio") || media.duration < 0 || media.duration > MaxTime ||
            media.hasAudio < -1 || media.hasAudio > 1)
            return fail("Invalid Media asset or duration.");
        if (!mediaPaths.insert(media.path).second) return fail("Duplicate Media source path.");
    }
    // Clips intentionally retain their sources after Remove from Project Media.
    return true;
}
inline Document emptyDocument()
{
    Document doc;
    const char *names[] = {"Video 1", "Audio 1", "Spectrum 1", "Overlay 1"};
    const char *colors[] = {"#ff345b78", "#ff386b55", "#ff59478a", "#ff805a35"};
    for (int i = 0; i < 4; ++i) {
        Track t; t.name = names[i]; t.color = colors[i]; doc.timeline.tracks.push_back(t);
    }
    return doc;
}
} // namespace WfsProject
#endif
