#ifndef TIMELINECLIPRULES_H
#define TIMELINECLIPRULES_H

#include <cstdint>
#include <algorithm>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

// No Qt dependency: the same validation is used by the UI, mouse edits and tests.
namespace TimelineClipRules {
using Time = std::int64_t;
// Safe even at the existing maximum zoom (240 px/s), below QWidget's size limit.
constexpr Time MaxTimeMs = 12LL * 60 * 60 * 1000;
constexpr Time MinDurationMs = 1;

struct Range {
    Time start = 0;
    Time duration = 0;
    Time sourceIn = 0;
    Time sourceDuration = 0; // 0 = metadata unavailable, not an unlimited known source.
};

enum class Error {
    None, NegativeStart, InvalidDuration, TimelineLimit,
    InvalidSource, SourceLimit, Overlap
};

inline bool sameTiming(const Range &a, const Range &b)
{
    return a.start == b.start && a.duration == b.duration &&
           a.sourceIn == b.sourceIn && a.sourceDuration == b.sourceDuration;
}

inline Error validate(const Range &r, const std::vector<Range> &neighbours = {})
{
    if (r.start < 0) return Error::NegativeStart;
    if (r.duration < MinDurationMs) return Error::InvalidDuration;
    // Subtraction first: never overflow when adding user-provided values.
    if (r.start > MaxTimeMs || r.duration > MaxTimeMs - r.start)
        return Error::TimelineLimit;
    if (r.sourceIn < 0 || r.sourceDuration < 0) return Error::InvalidSource;
    if (r.sourceDuration > 0 &&
        (r.sourceIn > r.sourceDuration ||
         r.duration > r.sourceDuration - r.sourceIn))
        return Error::SourceLimit;
    const Time end = r.start + r.duration;
    for (const Range &other : neighbours) {
        // Defensive for legacy model data. Ranges are [start, end): touching is OK.
        if (other.start < 0 || other.duration <= 0 || other.start > MaxTimeMs ||
            other.duration > MaxTimeMs - other.start)
            continue;
        if (r.start < other.start + other.duration && other.start < end)
            return Error::Overlap;
    }
    return Error::None;
}

// Split preserves the exact source in-point for media with known metadata.
inline bool split(const Range &original, Time at, Range &left, Range &right)
{
    if (validate(original)!=Error::None || at<=original.start ||
        at>=original.start+original.duration) return false;
    Range a=original,b=original;
    a.duration=at-original.start;
    b.start=at; b.duration=original.duration-a.duration;
    if (b.sourceDuration>0) b.sourceIn+=a.duration;
    if (validate(a)!=Error::None || validate(b)!=Error::None) return false;
    left=a; right=b; return true;
}
// Find the earliest non-overlapping placement at or after the requested start.
inline bool firstFreeStart(Time from, Time length, std::vector<Range> occupied, Time &out)
{
    if (from<0 || from>MaxTimeMs || length<1 || length>MaxTimeMs-from) return false;
    std::sort(occupied.begin(),occupied.end(),[](const Range &a,const Range &b){return a.start<b.start;});
    Time candidate=from;
    for (const auto &r : occupied) {
        if (validate(r)!=Error::None) return false;
        if (r.start+r.duration<=candidate) continue;
        if (length<=r.start-candidate) break;
        candidate=r.start+r.duration;
        if (length>MaxTimeMs-candidate) return false;
    }
    out=candidate; return true;
}
inline const char *errorText(Error error)
{
    switch (error) {
    case Error::None: return "";
    case Error::NegativeStart: return "Start cannot be negative.";
    case Error::InvalidDuration: return "Duration must be at least 1 millisecond.";
    case Error::TimelineLimit: return "The clip must end within the 12-hour timeline limit.";
    case Error::InvalidSource: return "The source timing metadata is invalid.";
    case Error::SourceLimit: return "Duration exceeds the remaining source media after Source In.";
    case Error::Overlap: return "This range overlaps another clip on the same track.";
    }
    return "Invalid clip timing.";
}

inline std::string formatTimecode(Time value)
{
    if (value < 0) value = 0;
    std::ostringstream out;
    out << std::setfill('0') << std::setw(2) << value / 3600000 << ':'
        << std::setw(2) << (value / 60000) % 60 << ':'
        << std::setw(2) << (value / 1000) % 60 << '.'
        << std::setw(3) << value % 1000;
    return out.str();
}

// Parse HH:MM:SS.mmm (1..3 hour digits), never floating point or QTime wraparound.
inline bool parseTimecode(const std::string &text, Time &out)
{
    const std::size_t colon = text.find(':');
    if (colon < 1 || colon > 3 || text.size() != colon + 10 ||
        text[colon + 3] != ':' || text[colon + 6] != '.') return false;
    Time hour = 0;
    for (std::size_t i = 0; i < colon; ++i) {
        if (text[i] < '0' || text[i] > '9') return false;
        hour = hour * 10 + (text[i] - '0');
    }
    const std::size_t positions[] = {colon+1, colon+2, colon+4, colon+5,
                                     colon+7, colon+8, colon+9};
    for (std::size_t p : positions)
        if (text[p] < '0' || text[p] > '9') return false;
    const Time minute = (text[colon+1]-'0')*10 + text[colon+2]-'0';
    const Time second = (text[colon+4]-'0')*10 + text[colon+5]-'0';
    const Time millis = (text[colon+7]-'0')*100 + (text[colon+8]-'0')*10 + text[colon+9]-'0';
    if (minute > 59 || second > 59) return false;
    const Time value = hour*3600000 + minute*60000 + second*1000 + millis;
    if (value > MaxTimeMs) return false;
    out = value;
    return true;
}

inline bool sameContentRange(const Range &before, const Range &after)
{
    return before.sourceIn == after.sourceIn && before.duration == after.duration;
}
} // namespace TimelineClipRules
#endif
