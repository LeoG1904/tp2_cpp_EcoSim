#include <catch2/catch_all.hpp>

import std;
import ecosim.workers;

using namespace ecosim;

namespace {
    // Compte les passages sur chaque élément, et les paquets reçus.
    struct Passes {
        std::vector<std::atomic<int>> seen;
        std::mutex mutex;
        std::vector<std::pair<std::size_t, std::size_t>> packets;

        explicit Passes(const std::size_t count) : seen(count) {}

        PacketTask Task() {
            return [this](const std::size_t first, const std::size_t last) {
                for (std::size_t i = first; i < last; ++i) ++seen[i];
                const std::lock_guard lock{mutex};
                packets.emplace_back(first, last);
            };
        }

        bool AllOnce() const {
            return std::ranges::all_of(seen, [](const std::atomic<int>& times) { return times == 1; });
        }
    };
}

TEST_CASE("Le plan de paquets annonce ceux que RunInPackets exécute", "[workers]") {
    WorkerPool pool{4};
    for (const std::size_t count : {0u, 1u, 64u, 65u, 500u, 5432u}) {
        for (WorkerPool* workers : {static_cast<WorkerPool*>(nullptr), &pool}) {
            const PacketPlan plan = PlanPackets(workers, count);
            Passes passes{count};
            RunInPackets(workers, count, passes.Task());
            CAPTURE(count, workers != nullptr);
            REQUIRE(passes.AllOnce());
            REQUIRE(passes.packets.size() == plan.count);
            // Chaque paquet commence à un multiple de la taille annoncée : son rang est first / size.
            std::set<std::size_t> ranks;
            for (const auto& [first, last] : passes.packets) {
                REQUIRE(first % plan.size == 0);
                REQUIRE(last - first <= plan.size);
                ranks.insert(first / plan.size);
            }
            REQUIRE(ranks.size() == plan.count);
            if (plan.count > 0) REQUIRE(*ranks.rbegin() == plan.count - 1);
        }
    }
    // Sans groupe, ou jusqu'à MinAnimalsPerPacket éléments, un seul paquet : le thread appelant travaille seul.
    REQUIRE(PlanPackets(&pool, MinAnimalsPerPacket).count == 1);
    REQUIRE(PlanPackets(nullptr, 100000).count == 1);
    REQUIRE(PlanPackets(&pool, 0).count == 0);
}

TEST_CASE("Le tri stable en paquets donne celui de std::stable_sort", "[workers]") {
    struct Item {
        int key;
        std::size_t order;
    };
    // Peu de clés différentes : beaucoup d'égalités, dont l'ordre d'origine doit être gardé.
    const auto less = [](const Item& a, const Item& b) { return a.key < b.key; };
    const auto same = [](const Item& a, const Item& b) { return a.key == b.key && a.order == b.order; };
    std::mt19937 rng{42};
    for (const std::size_t count : {0u, 1u, 100u, 8191u, 8192u, 20000u, 100000u}) {
        std::vector<Item> items(count);
        for (std::size_t i = 0; i < count; ++i) items[i] = {static_cast<int>(rng() % 50), i};
        std::vector<Item> expected = items;
        std::stable_sort(expected.begin(), expected.end(), less);
        for (const std::size_t helpers : {0u, 1u, 3u, 8u}) {
            WorkerPool pool{helpers};
            std::vector<Item> sorted = items;
            StableSortInPackets(&pool, sorted, less);
            CAPTURE(count, helpers);
            REQUIRE(std::ranges::equal(sorted, expected, same));
        }
        std::vector<Item> alone = items;
        StableSortInPackets(nullptr, alone, less);
        CAPTURE(count);
        REQUIRE(std::ranges::equal(alone, expected, same));
    }
}
