#include <cassert>
#include "../src/text_receiver.h"

int main() {
    BuddyFrameReceiver frame;
    for (int i = 0; i < 4096; ++i) assert(frame.feed('x') == frame.Pending);
    assert(frame.feed('\n') == frame.Complete);
    frame.reset();
    for (int i = 0; i < 4097; ++i) frame.feed('x');
    assert(frame.feed('\n') == frame.Rejected);
    frame.reset();
    assert(frame.feed('{') == frame.Pending);
    frame.reset();
    assert(frame.feed('\n') == frame.Rejected);
}
