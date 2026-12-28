#include <StarfieldDualSense/WwiseRemoteVoMirrorGate.h>
#include <StarfieldDualSense/RemoteVoOutputPolicy.h>
#include <iostream>

int main()
{
    using namespace sds;
    int failures = 0;
    const auto check = [&](bool ok, const char* name) {
        std::cout << (ok ? "PASS " : "FAIL ") << name << '\n';
        if (!ok) ++failures;
    };
    RemoteVoMirrorCandidate c{};
    c.externalCookie = 0x24DB9834u;
    c.externalCount = 1;
    c.codecId = 4;
    c.hasFilePath = true;
    c.filePathLength = 48;
    c.originalPlayingId = 136;
    for (auto event : {0x59747D8Au, 0xED8BE7E7u}) {
        c.eventId = event;
        check(qualifiesShipChatterCandidate(c) && !qualifiesRemoteCommsVoCandidate(c),
              "ship chatter requires its own flight gate");
        auto bad = c;
        bad.dialogueMenuActive = true;
        check(!qualifiesShipChatterCandidate(bad), "dialogue rejected");
        bad = c; bad.externalCount = 2;
        check(!qualifiesShipChatterCandidate(bad), "multi-source rejected");
        bad = c; bad.codecId = 1;
        check(!qualifiesShipChatterCandidate(bad), "unexpected codec rejected");
        bad = c; bad.originalPlayingId = 0;
        check(!qualifiesShipChatterCandidate(bad), "failed native post rejected");
        bad = c; bad.hasFilePath = false;
        check(!qualifiesShipChatterCandidate(bad), "pathless post rejected");
        bad = c; bad.hasMemory = true;
        check(!qualifiesShipChatterCandidate(bad), "memory source rejected");
        bad = c; bad.externalCookie = 0;
        check(!qualifiesShipChatterCandidate(bad), "foreign cookie rejected");
    }
    for (auto id : {kRemoteCommsVoEventId, kRemoteCommsDialogueVoEventId, kDataslateVoEventId}) {
        c.eventId = id;
        check(qualifiesRemoteCommsVoCandidate(c) && !qualifiesShipChatterCandidate(c),
              "legacy radio, dialogue and slate IDs bypass the new gate");
    }
    for (auto id : {kFaceToFaceVoEventId, 0u, 0x59747D8Bu}) {
        c.eventId = id;
        check(!qualifiesShipChatterCandidate(c) && !qualifiesRemoteCommsVoCandidate(c),
              "face-to-face and unknown dialogue left alone");
    }
    bool gated = true;
    for (unsigned i=0; i<64; ++i)
        gated &= shipChatterAllowed(i&1, i&2, i&4, i&8, i&16, i&32) == (i==3);
    check(gated, "all 64 flight states admit only valid open flight");
    using A = RemoteVoOriginalOutputAction;
    for (bool accepted : {false, true}) {
        for (auto playingId : {0u, 136u}) {
            check((decideRemoteVoOriginalOutput(SpeakerOutputMode::ControllerOnly, accepted, playingId) ==
                A::StopOriginal) == (accepted && playingId != 0), "exclusive stops only after success");
            check(decideRemoteVoOriginalOutput(SpeakerOutputMode::Both, accepted, playingId) != A::StopOriginal,
                "Both always preserves the native voice");
        }
    }
    return failures ? 1 : 0;
}
