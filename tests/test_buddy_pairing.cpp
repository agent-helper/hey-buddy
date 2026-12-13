#include "../src/buddy_pairing.h"
#include <cassert>

int main() {
    BuddyPairing pairing;
    uint64_t savedPeer = 0;
    const auto save = [&](uint64_t peer) {
        savedPeer = peer;
        return true;
    };
    assert(pairing.authenticate(1, save));
    assert(pairing.accepts(1));
    assert(!pairing.accepts(2));
    pairing.begin(100);
    assert(pairing.remainingMs(100) == 60000);
    assert(pairing.remainingMs(60099) == 1);
    assert(pairing.remainingMs(60100) == 0);
    assert(!pairing.authenticate(1, save));
    assert(!pairing.authenticate(2, [](uint64_t) { return false; }));
    assert(pairing.open());
    assert(!pairing.expire(60099));
    assert(pairing.expire(60100));
    assert(pairing.accepts(1));
    pairing.begin(61000);
    assert(pairing.authenticate(2, save));
    assert(!pairing.open());
    assert(!pairing.accepts(1));
    pairing.begin(62000);
    BuddyPairing restarted;
    restarted.load(savedPeer);
    assert(!restarted.open());
    assert(restarted.accepts(2));
    assert(!restarted.accepts(1));
    assert(pairing.cancel());
    assert(!pairing.cancel());
    assert(pairing.remainingMs(62001) == 0);
    assert(pairing.accepts(2));
    assert(!pairing.authenticate(1, save));
    pairing.begin(63000);
    assert(pairing.authenticate(1, save));

    // Forgetting is scoped to the current, authenticated computer. Failed
    // storage updates must leave the current computer selected.
    assert(!pairing.forget(2, [] { assert(false); return true; }));
    assert(!pairing.forget(1, [] { return false; }));
    assert(!pairing.accepts(2));
    assert(pairing.forget(1, [&] { return save(0); }));
    assert(savedPeer == 0);
    assert(pairing.accepts(2));
    assert(!pairing.forget(0, [] { assert(false); return true; }));
}
