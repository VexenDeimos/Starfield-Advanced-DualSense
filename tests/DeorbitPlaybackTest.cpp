#include <StarfieldDualSense/WwiseSharedPlayback.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace {
    namespace w = sds::sharedPlayback;
    constexpr std::uintptr_t base = 0x140000000;
    constexpr auto play = base + 0xF1C21D;
    constexpr auto stop = base + 0xF1C4AB;
    constexpr auto target = base + 0x3000000;
    constexpr auto island = base - 0x10000;
    constexpr auto other = base - 0x20000;
    constexpr auto textSize = target - play + 16;

    void check(bool ok, const char* name)
    {
        if (!ok) {
            std::fprintf(stderr, "FAIL  %s\n", name);
            std::exit(1);
        }
    }

    struct Fixture {
        std::vector<std::uint8_t> code = std::vector<std::uint8_t>(stop - play + 5, 0x90);
        unsigned reads{}, writes{}, allocations{};
        bool unreadable{}, failWrite{}, replaceDuringSetup{};
        std::uintptr_t destination{ island };

        void set(std::uintptr_t address, std::uintptr_t to)
        {
            const auto bytes = sds::buildRel32CallPatch(address, to).value();
            std::copy(bytes.begin(), bytes.end(), code.data() + (address - play));
        }
        Fixture() { set(play, target); set(stop, target); }
        bool install(std::uintptr_t rva = w::play, std::uintptr_t begin = play, std::size_t size = textSize)
        {
            return w::installNative(base, begin, size, target, rva,
                [&](auto address, auto& bytes) {
                    ++reads;
                    if (unreadable || (address != play && address != stop)) return false;
                    std::copy_n(code.data() + (address - play), bytes.size(), bytes.begin());
                    return true;
                },
                [&]() {
                    ++allocations;
                    if (replaceDuringSetup) set(play, other);
                    return destination;
                },
                [&](auto address, const auto& bytes) {
                    ++writes;
                    if (failWrite) return false;
                    std::copy(bytes.begin(), bytes.end(), code.data() + (address - play));
                    return true;
                });
        }
        auto scan(std::uintptr_t to) const { return sds::findDirectRel32CallsToTarget(play, code, to); }
    };
}

int main()
{
    Fixture vanilla;
    check(vanilla.scan(target).size() == 2, "v1.0.1 baseline");
    Fixture late;
    late.set(play, other);
    const auto found = late.scan(target);
    check(found.size() == 1 && found.front().instructionAddress == stop, "reproduce stop-only late scan");
    check(!late.install() && late.writes == 0 && late.allocations == 0, "leave a previous wrapper intact");

    Fixture shared;
    check(shared.install() && shared.writes == 1, "install playback before data load");
    check(shared.scan(target).size() == 1 && shared.scan(island).size() == 1, "keep stop native until normal startup");
    check(!shared.install() && shared.writes == 1, "never double-install");
    const auto saved = shared.scan(island).front().targetAddress;
    shared.set(play, other); // A cooperating mod saves the active call and forwards to it.
    shared.destination = island + 32;
    check(shared.install(w::stop), "attach stop later");
    check(shared.scan(other).size() == 1 && shared.scan(other).front().instructionAddress == play,
        "normal startup must not replace the wrapper");
    check(saved == island && shared.scan(island + 32).front().instructionAddress == stop, "distinct routes");
    check(w::sourceRva(w::play, base, other + 5) == w::play, "preserve playback identity through wrapper");
    check(w::sourceRva(w::stop, base, other + 5) == w::stop, "preserve stop identity");
    check(w::sourceRva(0, base, play + 5) == w::play && w::sourceRva(0, base, stop + 5) == w::stop,
        "legacy direct callers");
    check(w::sourceRva(0, base, 0) == 0, "invalid return address");
    for (const auto opcode : { 0xE9, 0xFF, 0x90, 0xCC }) {
        Fixture f;
        f.code[0] = static_cast<std::uint8_t>(opcode);
        check(!f.install() && !f.writes && !f.allocations, "non-call left alone");
    }
    Fixture raced;
    raced.replaceDuringSetup = true;
    check(!raced.install() && raced.writes == 0 && raced.scan(other).size() == 1, "recheck before write");
    Fixture bounds;
    check(!bounds.install(w::play, play + 1) && !bounds.install(w::play, play, 4) &&
        !bounds.install(w::play + 1) && !bounds.reads, "bounded to known sites in code");
    Fixture fail;
    fail.unreadable = true;
    check(!fail.install() && !fail.writes, "failed read");
    fail.unreadable = false;
    fail.destination = 0;
    check(!fail.install() && !fail.writes, "allocation unavailable");
    fail.destination = play + 0x90000000ULL;
    check(!fail.install() && !fail.writes, "out of rel32 range");
    fail.destination = island;
    fail.failWrite = true;
    check(!fail.install() && fail.scan(target).size() == 2, "failed write");
    std::puts("PASS  SAD Deorbit playback site selection, wrapper preservation and fallback");
}
