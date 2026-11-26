#include "timelinecliprules.h"
#include <cstdlib>
#include <iostream>
#include <limits>
#include <string>

using namespace TimelineClipRules;
static int checks = 0;
static void check(bool ok, const char *label)
{
    ++checks;
    if (!ok) { std::cerr << "FAIL: " << label << '\n'; std::exit(1); }
}

int main()
{
    check(validate({5000,30000,0,30000}) == Error::None,"example 5s + 30s");
    check(formatTimecode(35000) == "00:00:35.000","example end");
    check(validate({-1,1000,0,1000}) == Error::NegativeStart,"negative start");
    check(validate({0,0,0,1000}) == Error::InvalidDuration,"zero length");
    check(validate({0,-1,0,1000}) == Error::InvalidDuration,"negative length");
    check(validate({0,1,0,1}) == Error::None,"1 ms clip");
    check(validate({0,250,0,250}) == Error::None,"sub-500 ms source");
    check(validate({0,1001,0,1000}) == Error::SourceLimit,"source tail bound");
    check(validate({3000,500,500,1000}) == Error::None,"remaining trimmed source");
    check(validate({3000,501,500,1000}) == Error::SourceLimit,"trimmed source limit");
    check(validate({0,1,1000,1000}) == Error::SourceLimit,"source in at end");
    check(validate({0,1,-1,1000}) == Error::InvalidSource,"negative source in");
    check(validate({0,1,0,-1}) == Error::InvalidSource,"negative metadata");
    check(validate({1000,5000,0,0}) == Error::None,"unknown source fallback");
    check(validate({MaxTimeMs-1,1,0,0}) == Error::None,"last valid millisecond");
    check(validate({MaxTimeMs,1,0,0}) == Error::TimelineLimit,"end overflow timeline");
    check(validate({0,MaxTimeMs,0,0}) == Error::None,"full timeline duration");
    check(validate({0,MaxTimeMs+1,0,0}) == Error::TimelineLimit,"length over limit");
    check(validate({std::numeric_limits<Time>::max(),1,0,0}) == Error::TimelineLimit,"int64 start overflow");
    check(validate({1,std::numeric_limits<Time>::max(),0,0}) == Error::TimelineLimit,"int64 duration overflow");
    check(validate({0,1,std::numeric_limits<Time>::max(),1}) == Error::SourceLimit,"source overflow guard");
    check(validate({0,1000},{{1000,1000}}) == Error::None,"touching next clip allowed");
    check(validate({1000,1000},{{0,1000}}) == Error::None,"touching previous clip allowed");
    check(validate({0,1001},{{1000,1000}}) == Error::Overlap,"one ms collision");
    check(validate({999,1000},{{0,1000}}) == Error::Overlap,"one ms collision before");
    check(validate({500,100},{{0,1000}}) == Error::Overlap,"inside neighbour");
    check(validate({0,2000},{{500,100}}) == Error::Overlap,"contains neighbour");
    check(validate({0,1000},{{0,1000}}) == Error::Overlap,"identical clips");
    check(validate({1000,1000},{{0,1000},{2000,1000}}) == Error::None,"fit exact gap");
    check(validate({0,1000},{{-1,1000},{0,0},{MaxTimeMs,2}}) == Error::None,"invalid legacy neighbours ignored");
    check(sameContentRange({0,30000,2000,40000},{5000,30000,2000,40000}),"moving preserves content");
    check(!sameContentRange({0,30000,2000,40000},{0,29000,3000,40000}),"left trim changes source content");
    check(sameTiming({1,2,3,9},{1,2,3,9}),"no-op timing");
    check(!sameTiming({1,2,3,9},{2,2,3,9}),"actual move timing");
    const Time roundTrips[] = {0,1,9,999,1000,59999,60000,3599999,3600000,35000,MaxTimeMs};
    for (Time value : roundTrips) {
        Time parsed = -1;
        check(parseTimecode(formatTimecode(value),parsed) && parsed == value,"timecode round trip");
    }
    Time value = -1;
    check(parseTimecode("0:00:00.001",value) && value == 1,"single digit hours");
    check(parseTimecode("012:00:00.000",value) && value == MaxTimeMs,"three digit hours");
    const std::string invalid[] = {"", "-1:00:00.000", "00:60:00.000", "00:00:60.000",
        "00:00:00", "00:00:00.00", "00:00:00.0000", "00:00:00,000", "00:00:00.xxx",
        "00:00:00.000 ", " 00:00:00.000", "13:00:00.000", "12:00:00.001",
        "999:00:00.000", "0000:00:00.000", "1e2:00:00.000", "::", "00:00:0.000"};
    for (const auto &text : invalid) {
        value = 12345;
        check(!parseTimecode(text,value),"invalid timecode rejected");
        check(value == 12345,"failed parse leaves output intact");
    }
    // Exhaustive boundary/property checks on a one-second neighbourhood.
    for (Time start = 0; start < 2000; ++start) {
        const bool overlaps = start < 1500 && start+100 > 500;
        check((validate({start,100},{{500,1000}}) == Error::Overlap) == overlaps,
              "half-open interval property");
    }
    std::cout << "PASS: " << checks << " validation/timecode checks\n";
}
