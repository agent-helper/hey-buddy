#include <cassert>
#include "../src/pet/buddy.h"

int main() {
    assert(buddySnapshotAnimation("idle") == PetState::Idle);
    assert(buddySnapshotAnimation("running") == PetState::Busy);
    assert(buddySnapshotAnimation("waiting_approval") == PetState::Attention);
    assert(buddySnapshotAnimation("waiting_question") == PetState::Attention);
    assert(buddySnapshotAnimation("completed") == PetState::Celebrate);
    assert(buddySnapshotAnimation("unknown") == PetState::Sleep);

    assert(!buddySnapshotWakesScreen(PetState::Idle, false));
    assert(!buddySnapshotWakesScreen(PetState::Idle, true));
    assert(!buddySnapshotWakesScreen(PetState::Busy, false));
    assert(buddySnapshotWakesScreen(PetState::Busy, true));
    assert(buddySnapshotWakesScreen(PetState::Attention, false));
    assert(buddySnapshotWakesScreen(PetState::Celebrate, false));
}
