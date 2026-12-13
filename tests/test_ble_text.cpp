#include <cassert>
#include <cstring>
#include "../src/text_receiver.h"
int main() {
    TextReceiver r;
    assert(r.feed('H') == TextReceiver::Pending);
    assert(r.feed('i') == TextReceiver::Pending);
    assert(r.feed('\n') == TextReceiver::Complete);
    assert(std::strcmp(r.text(), "Hi") == 0);
    r.reset();
    for (unsigned i=0; i<TextReceiver::Capacity; ++i) r.feed('x');
    assert(r.feed('\n') == TextReceiver::Rejected);
    r.reset();
    r.feed('a'); r.reset(); r.feed('b');
    assert(r.feed('\n') == TextReceiver::Complete);
    assert(std::strcmp(r.text(), "b") == 0);
    r.reset();
    const char* chinese = u8"你好，Buddy！";
    for (const char* p = chinese; *p; ++p) assert(r.feed(*p) == TextReceiver::Pending);
    assert(r.feed('\n') == TextReceiver::Complete);
    assert(std::strcmp(r.text(), chinese) == 0);
    r.reset();
    for (unsigned i=0; i<TextReceiver::Capacity-1; ++i) r.feed('x');
    assert(r.feed('\n') == TextReceiver::Complete);
    r.reset(); assert(r.feed('\n') == TextReceiver::Rejected);
}
