#ifndef WFS_TIMELINE_EXPORT_LOOKAHEAD_H
#define WFS_TIMELINE_EXPORT_LOOKAHEAD_H
#include <utility>

namespace WfsExportLookahead {
// One segment, two buffers. A reader returns true ONLY for a complete
// frame, false ONLY for clean EOF, and throws for partial/error/cancel.
// No borrowed image may survive a subsequent read or swap.
template<class Buffer>
class Slots {
public:
    const Buffer &lastGood()const{return lastGood_;}
    bool hasGood()const{return hasGood_;}
    bool pending()const{return pending_;}
    bool eof()const{return eof_;}
    // A prefetched successor belongs to exactly the next scheduled frame.
    template<class Read> bool advance(Read &&read){
        fresh_=false;
        if(pending_){pending_=false;fresh_=true;return true;}
        if(eof_)return false;
        if(!receive(read)){eof_=true;return false;}
        fresh_=true;return true;
    }
    // The current frame becomes disposable ONLY after a complete successor
    // replaces lastGood_. At clean EOF keep the original current frame
    // pristine for this output and all following held outputs. Never read
    // past the scheduled segment boundary. Failed/partial reads never swap.
    template<class Read> Buffer *retireCurrent(bool anotherScheduled,Read &&read){
        if(!anotherScheduled||!fresh_||pending_||eof_||!hasGood_)return nullptr;
        fresh_=false;
        if(!receive(read)){eof_=true;return nullptr;}
        pending_=true;return &scratch_;
    }
    // Existing native/CFR tail recovery after initial clean EOF. Recovered
    // data remains read-only; it is never marked fresh or disposable.
    template<class Read> bool recover(Read &&read){
        if(!eof_||pending_||fresh_)return false;
        return receive(read);
    }
private:
    template<class Read> bool receive(Read &read){
        if(!read(scratch_))return false;
        using std::swap;swap(lastGood_,scratch_);hasGood_=true;return true;
    }
    Buffer lastGood_,scratch_;
    bool hasGood_=false,pending_=false,eof_=false,fresh_=false;
};
} // namespace WfsExportLookahead
#endif
