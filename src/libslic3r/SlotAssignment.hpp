#pragma once

// Kobra Slicer: which printer head each file colour goes to when a job is sent.
//
// Jason, 20/12/2026: "that is 3 wasted starts on this one so far". The send dialog matched every colour to its
// nearest-coloured loaded head on its own, so a lime silk (#6CFD02) and a plain green (#008000) both landed on the
// green head (#43A047) and the silk head (#43CA88) got nothing: every tool change between them did nothing and a
// 3:1 blend printed as one colour. Here the heads are handed out together: each colour gets its own head while
// there are heads to go round, and among those choices the colours are matched as closely as possible overall.

#include <algorithm>
#include <iterator>
#include <limits>
#include <map>
#include <vector>

namespace Slic3r {

// cost[f][s]: how far colour f is from head s (any non-negative measure, smaller is closer), or a negative number
// when head s cannot take colour f at all (wrong material, nothing loaded).
// Returns, for each colour, the index of its head, or -1 when no head can take it.
// Every colour that can have a head of its own gets one; the total cost of the colours that do is the lowest
// possible. A colour left over (more colours than heads) goes on its closest head, shared.
inline std::vector<int> assign_unique_slots(const std::vector<std::vector<long long>> &cost)
{
    const size_t n_fil = cost.size();
    size_t       n_slot = 0;
    for (const auto &row : cost)
        n_slot = std::max(n_slot, row.size());

    std::vector<int> result(n_fil, -1);
    if (n_fil == 0 || n_slot == 0)
        return result;
    // The search below walks every set of used heads; printers here have 4 heads (the IFS too).
    if (n_slot > 16)
        n_slot = 16;

    auto allowed = [&](size_t f, size_t s) { return s < cost[f].size() && cost[f][s] >= 0; };

    // best[mask] after colour f: (heads given out, total cost) for the colours 0..f, using exactly the heads in mask.
    struct Score { int count = -1; long long total = 0; };
    auto better = [](const Score &a, const Score &b) {
        return a.count > b.count || (a.count == b.count && a.total < b.total);
    };
    const size_t        n_mask = size_t(1) << n_slot;
    std::vector<Score>  best(n_mask), next(n_mask);
    // choice[f][mask]: head picked for colour f to reach mask (-1 = none), to walk the answer back.
    std::vector<std::vector<int>> choice(n_fil, std::vector<int>(n_mask, -2));
    best[0] = { 0, 0 };
    for (size_t f = 0; f < n_fil; ++f) {
        std::fill(next.begin(), next.end(), Score{});
        for (size_t mask = 0; mask < n_mask; ++mask) {
            if (best[mask].count < 0)
                continue;
            // colour f gets no head of its own
            if (better(best[mask], next[mask])) { next[mask] = best[mask]; choice[f][mask] = -1; }
            for (size_t s = 0; s < n_slot; ++s) {
                if ((mask >> s) & 1 || !allowed(f, s))
                    continue;
                const size_t m2 = mask | (size_t(1) << s);
                const Score  sc { best[mask].count + 1, best[mask].total + cost[f][s] };
                if (better(sc, next[m2])) { next[m2] = sc; choice[f][m2] = int(s); }
            }
        }
        best.swap(next);
    }

    size_t end = 0;
    for (size_t mask = 1; mask < n_mask; ++mask)
        if (better(best[mask], best[end])) end = mask;
    for (size_t f = n_fil; f-- > 0;) {
        const int s = choice[f][end];
        if (s >= 0) {
            result[f] = s;
            end &= ~(size_t(1) << s);
        }
    }

    // Left over: more colours than heads, so this one has to share. Closest head it can go on.
    for (size_t f = 0; f < n_fil; ++f) {
        if (result[f] >= 0)
            continue;
        long long bd = std::numeric_limits<long long>::max();
        for (size_t s = 0; s < cost[f].size(); ++s)
            if (cost[f][s] >= 0 && cost[f][s] < bd) { bd = cost[f][s]; result[f] = int(s); }
    }
    return result;
}

// Heads given to more than one colour: head index -> the colours (indices) on it. Empty when every colour has its
// own head. Colours with no head (-1) are not counted.
inline std::map<int, std::vector<int>> shared_slots(const std::vector<int> &assignment)
{
    std::map<int, std::vector<int>> by_slot;
    for (size_t f = 0; f < assignment.size(); ++f)
        if (assignment[f] >= 0)
            by_slot[assignment[f]].push_back(int(f));
    for (auto it = by_slot.begin(); it != by_slot.end();)
        it = it->second.size() > 1 ? std::next(it) : by_slot.erase(it);
    return by_slot;
}

} // namespace Slic3r

