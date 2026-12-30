#include <catch2/catch_all.hpp>

#include <array>

#include "libslic3r/SlotAssignment.hpp"

using namespace Slic3r;

namespace {
using RGB = std::array<int, 3>;
long long dist2(const RGB &a, const RGB &b)
{
    long long d = 0;
    for (int i = 0; i < 3; ++i) d += (long long)(a[i] - b[i]) * (a[i] - b[i]);
    return d;
}
std::vector<std::vector<long long>> cost_of(const std::vector<RGB> &colours, const std::vector<RGB> &heads)
{
    std::vector<std::vector<long long>> cost;
    for (const RGB &c : colours) {
        cost.emplace_back();
        for (const RGB &h : heads) cost.back().push_back(dist2(c, h));
    }
    return cost;
}
// The send dialog's old rule: every colour to its nearest head, on its own.
std::vector<int> nearest_each(const std::vector<std::vector<long long>> &cost)
{
    std::vector<int> out;
    for (const auto &row : cost) {
        int best = -1;
        for (size_t s = 0; s < row.size(); ++s)
            if (row[s] >= 0 && (best < 0 || row[s] < row[best])) best = int(s);
        out.push_back(best);
    }
    return out;
}
} // namespace

// Jason, 20/12/2026, the trophy: "it only printed 3 no tool changes". The file's colours and the heads loaded on the
// printer at the time (AFC lanes e0..e3).
TEST_CASE("Slot assignment: two greens go to two heads", "[SlotAssignment]")
{
    const std::vector<RGB> colours = { {0xFF, 0xFF, 0x00}, {0x6C, 0xFD, 0x02}, {0x00, 0x80, 0x00}, {0x00, 0x00, 0x00} };
    const std::vector<RGB> heads   = { {0xFF, 0xEB, 0x3B}, {0x43, 0xCA, 0x88}, {0x43, 0xA0, 0x47}, {0x1A, 0x1A, 0x1A} };
    const auto cost = cost_of(colours, heads);

    // What the dialog sent: SET_MAP LANE=e2 MAP=T1 and SET_MAP LANE=e2 MAP=T2.
    const std::vector<int> old_rule = nearest_each(cost);
    REQUIRE(old_rule == std::vector<int>{ 0, 2, 2, 3 });
    REQUIRE(shared_slots(old_rule).size() == 1);

    const std::vector<int> got = assign_unique_slots(cost);
    REQUIRE(got == std::vector<int>{ 0, 1, 2, 3 });
    REQUIRE(shared_slots(got).empty());
}

TEST_CASE("Slot assignment: a head that cannot take a colour is never picked", "[SlotAssignment]")
{
    // colour 0 only fits head 1 (material), colour 1 fits both and is closer to head 1
    const std::vector<std::vector<long long>> cost = { { -1, 50 }, { 100, 10 } };
    REQUIRE(assign_unique_slots(cost) == std::vector<int>{ 1, 0 });

    const std::vector<std::vector<long long>> none = { { -1, -1 } };
    REQUIRE(assign_unique_slots(none) == std::vector<int>{ -1 });
}

TEST_CASE("Slot assignment: more colours than heads share the closest head and say so", "[SlotAssignment]")
{
    const std::vector<std::vector<long long>> cost = { { 0, 90 }, { 90, 0 }, { 10, 80 } };
    const std::vector<int> got = assign_unique_slots(cost);
    REQUIRE(got == std::vector<int>{ 0, 1, 0 });
    const auto shared = shared_slots(got);
    REQUIRE(shared.size() == 1);
    REQUIRE(shared.at(0) == std::vector<int>{ 0, 2 });
}

TEST_CASE("Slot assignment: matches the best overall, not first come", "[SlotAssignment]")
{
    // greedy in order would give colour 0 head 0 (cost 1) and leave colour 1 on head 1 (cost 100): 101.
    // Swapped costs 2 + 3 = 5.
    const std::vector<std::vector<long long>> cost = { { 1, 2 }, { 3, 100 } };
    REQUIRE(assign_unique_slots(cost) == std::vector<int>{ 1, 0 });
}
