#ifndef WFS_TIMELINE_EXPORT_ENDURANCE_H
#define WFS_TIMELINE_EXPORT_ENDURANCE_H
#include <atomic>
namespace WfsExportEndurance {
// One linearization point: cancellation and permission to publish are
// mutually exclusive. No lock is held over filesystem I/O. A late cancel
// cannot be reported as accepted once the atomic replacement begins.
enum class State { Working, CancelRequested, Committing, Finished };
class CancelGate {
public:
    State state() const noexcept {return state_.load();}
    bool load() const noexcept {return state()==State::CancelRequested;}
    bool request() noexcept {
        auto expected=State::Working;
        return state_.compare_exchange_strong(expected,State::CancelRequested);
    }
    bool beginCommit() noexcept {
        auto expected=State::Working;
        return state_.compare_exchange_strong(expected,State::Committing);
    }
    State finish() noexcept {return state_.exchange(State::Finished);}
private:
    std::atomic<State> state_{State::Working};
};
}
#endif
