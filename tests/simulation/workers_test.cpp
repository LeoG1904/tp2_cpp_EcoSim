#include <catch2/catch_all.hpp>

import std;
import ecosim.simulation;
import ecosim.workers;
import ecosim.rabbit;

using namespace ecosim;

namespace {
    // Compte les passages sur chaque element, et les paquets recus.
    struct Visits {
        std::vector<std::atomic<int>> seen;
        std::mutex mutex;
        std::vector<std::pair<std::size_t, std::size_t>> packets;
        std::set<std::thread::id> threads;

        explicit Visits(const std::size_t count) : seen(count) {}

        PacketTask Task() {
            return [this](const std::size_t first, const std::size_t last) {
                for (std::size_t i = first; i < last; ++i) ++seen[i];
                const std::lock_guard lock{mutex};
                packets.emplace_back(first, last);
                threads.insert(std::this_thread::get_id());
            };
        }

        bool AllOnce() const {
            return std::ranges::all_of(seen, [](const std::atomic<int>& times) { return times == 1; });
        }
    };

    // Tout ce qui distingue deux parties, animal par animal.
    bool Same(const SimulationSnapshot& a, const SimulationSnapshot& b) {
        if (a.generation != b.generation || a.animals.size() != b.animals.size()) return false;
        for (std::size_t i = 0; i < a.animals.size(); ++i) {
            const AnimalSnapshot& x = a.animals[i];
            const AnimalSnapshot& y = b.animals[i];
            if (x.id != y.id || x.kind != y.kind || x.age != y.age || x.energy != y.energy || x.sex != y.sex
                || x.hydration != y.hydration || x.genes != y.genes || x.path != y.path
                || x.parentId != y.parentId) {
                return false;
            }
        }
        for (int y = 0; y < a.world.GetHeight(); ++y) {
            for (int x = 0; x < a.world.GetWidth(); ++x) {
                if (a.world.GetCell({x, y}).GetVegetation() != b.world.GetCell({x, y}).GetVegetation()) return false;
            }
        }
        return true;
    }
}

TEST_CASE("Chaque element est traite une seule fois, par paquets", "[workers]") {
    WorkerPool pool{4};
    REQUIRE(pool.Size() == 4);
    constexpr std::size_t Packet{500};
    for (const std::size_t count : {1u, 499u, 500u, 501u, 1000u, 1001u, 5432u}) {
        Visits visits{count};
        const std::size_t solicited = pool.Run(count, Packet, visits.Task());
        const std::size_t packets = (count + Packet - 1) / Packet;
        CAPTURE(count);
        REQUIRE(visits.AllOnce());
        REQUIRE(visits.packets.size() == packets);
        // Un thread par paquet au plus, dans la limite du groupe et du thread appelant.
        REQUIRE(solicited == std::min<std::size_t>(packets, pool.Size() + 1));
        REQUIRE(visits.threads.size() <= solicited);
        for (const auto& [first, last] : visits.packets) {
            REQUIRE(first % Packet == 0);
            REQUIRE(last - first <= Packet);
        }
    }
}

TEST_CASE("Les paquets se repartissent entre plusieurs threads", "[workers]") {
    WorkerPool pool{3};
    // Chaque paquet attend qu'un autre thread soit arrive : un seul thread ne suffirait pas.
    std::barrier meet{4};
    std::mutex mutex;
    std::set<std::thread::id> threads;
    pool.Run(4, 1, [&](std::size_t, std::size_t) {
        meet.arrive_and_wait();
        const std::lock_guard lock{mutex};
        threads.insert(std::this_thread::get_id());
    });
    REQUIRE(threads.size() == 4);
    REQUIRE(threads.contains(std::this_thread::get_id()));
}

TEST_CASE("Le groupe se reutilise des milliers de fois", "[workers]") {
    WorkerPool pool{6};
    std::atomic<long long> sum{0};
    for (int run = 0; run < 3000; ++run) {
        pool.Run(64, 7, [&sum](const std::size_t first, const std::size_t last) {
            for (std::size_t i = first; i < last; ++i) sum += static_cast<long long>(i);
        });
    }
    REQUIRE(sum == 3000LL * (63 * 64 / 2));
}

TEST_CASE("Sans worker, sans element ou avec un paquet vide", "[workers]") {
    WorkerPool alone{0};
    Visits visits{10};
    alone.Run(10, 3, visits.Task());
    REQUIRE(visits.AllOnce());
    REQUIRE(visits.threads == std::set{std::this_thread::get_id()});
    alone.Run(0, 3, [](std::size_t, std::size_t) { FAIL("aucun element"); });
    REQUIRE_THROWS_AS(alone.Run(5, 0, visits.Task()), std::invalid_argument);
    REQUIRE(WorkerPool::RecommendedWorkers() >= 1);
}

TEST_CASE("Une erreur dans un paquet remonte au thread appelant, et le groupe reste utilisable", "[workers]") {
    WorkerPool pool{4};
    const auto failing = [](const std::size_t first, std::size_t) {
        if (first == 30) throw std::runtime_error{"paquet en echec"};
    };
    for (int i = 0; i < 20; ++i) REQUIRE_THROWS_AS(pool.Run(100, 10, failing), std::runtime_error);
    Visits visits{100};
    pool.Run(100, 10, visits.Task());
    REQUIRE(visits.AllOnce());
}

TEST_CASE("La taille des paquets s'adapte au travail, sans descendre sous le minimum", "[workers]") {
    // Peu d'animaux : des paquets au minimum, donc peu de threads.
    REQUIRE(PacketSize(1, 24) == MinAnimalsPerPacket);
    REQUIRE(PacketSize(400, 24) == MinAnimalsPerPacket);
    // Beaucoup : quelques paquets par thread, jamais plus que vise.
    for (const std::size_t threads : {1u, 2u, 8u, 24u}) {
        for (const std::size_t count : {101u, 3000u, 9601u, 12000u, 50000u, 1000001u}) {
            const std::size_t size = PacketSize(count, threads);
            const std::size_t packets = (count + size - 1) / size;
            CAPTURE(threads, count, size);
            REQUIRE(size >= MinAnimalsPerPacket);
            REQUIRE(packets <= threads * PacketsPerThread);
            if (size > MinAnimalsPerPacket) REQUIRE(packets > threads * PacketsPerThread / 2);
        }
    }
    REQUIRE(PacketSize(1000, 0) == PacketSize(1000, 1));
}

TEST_CASE("Peu de travail ne sollicite que les threads utiles", "[workers]") {
    WorkerPool pool{8};
    const auto solicited = [&pool](const std::size_t count) {
        Visits visits{count};
        const std::size_t threads = RunInPackets(&pool, count, visits.Task());
        CAPTURE(count);
        REQUIRE(visits.AllOnce());
        REQUIRE(visits.threads.size() <= std::max<std::size_t>(1, threads));
        if (count <= MinAnimalsPerPacket && count > 0) {
            REQUIRE(visits.threads == std::set{std::this_thread::get_id()});
        }
        return threads;
    };
    REQUIRE(solicited(0) == 0);
    REQUIRE(solicited(MinAnimalsPerPacket) == 1);
    REQUIRE(solicited(MinAnimalsPerPacket + 1) == 2);
    REQUIRE(solicited(4 * MinAnimalsPerPacket) == 4);
    REQUIRE(solicited(100 * MinAnimalsPerPacket) == pool.Size() + 1);
    Visits unpooled{2000};
    REQUIRE(RunInPackets(nullptr, 2000, unpooled.Task()) == 1);
    REQUIRE(unpooled.AllOnce());
    REQUIRE(unpooled.packets.size() == 1);
}

TEST_CASE("Alterner petits et grands travaux ne perd ni paquet ni reveil", "[workers]") {
    WorkerPool pool{12};
    for (int run = 0; run < 4000; ++run) {
        const std::size_t count = 1 + (run * 37) % 97;
        std::vector<int> seen(count, 0);
        // Des paquets d'un element, de zero a douze workers sollicites selon la taille.
        pool.Run(count, 1 + run % 13, [&seen](const std::size_t first, const std::size_t last) {
            for (std::size_t i = first; i < last; ++i) ++seen[i];
        });
        REQUIRE(std::ranges::all_of(seen, [](const int times) { return times == 1; }));
    }
}

TEST_CASE("Avancer en meme temps donne le meme resultat qu'un par un", "[workers]") {
    World world{20, 20};
    for (int y = 0; y < 20; ++y) world.GetCell({10, y}).SetElevation(y % 3);
    const auto herd = [] {
        std::vector<std::unique_ptr<Rabbit>> animals;
        for (int i = 0; i < 600; ++i) {
            animals.push_back(std::make_unique<Rabbit>(i + 1, Position{i % 20, i / 20 % 20}, 50));
        }
        return animals;
    };
    const auto steering = [](const std::size_t i, const int tick) {
        return Steering{static_cast<double>(i) * 0.7 + tick, 1.0};
    };
    auto together = herd();
    auto oneByOne = herd();
    WorkerPool pool{8};
    for (int tick = 0; tick < TicksPerGeneration; ++tick) {
        pool.Run(together.size(), 16, [&](const std::size_t first, const std::size_t last) {
            for (std::size_t i = first; i < last; ++i) together[i]->Advance(world, steering(i, tick), tick);
        });
        for (std::size_t i = 0; i < oneByOne.size(); ++i) oneByOne[i]->Advance(world, steering(i, tick), tick);
    }
    for (std::size_t i = 0; i < together.size(); ++i) {
        CAPTURE(i);
        REQUIRE(together[i]->GetPath() == oneByOne[i]->GetPath());
        REQUIRE(together[i]->GetHeading() == oneByOne[i]->GetHeading());
    }
}

TEST_CASE("La graine d'une decision depend de la partie, de l'animal et du moment", "[workers]") {
    REQUIRE(DecisionSeed(1, 2, 3, 4) == DecisionSeed(1, 2, 3, 4));
    std::set<std::uint32_t> seeds;
    for (std::uint32_t game = 1; game <= 3; ++game) {
        for (std::uint64_t animal = 1; animal <= 100; ++animal) {
            for (int generation = 0; generation < 10; ++generation) {
                for (int tick = 0; tick < TicksPerGeneration; ++tick) {
                    seeds.insert(DecisionSeed(game, animal, generation, tick));
                }
            }
        }
    }
    // Des collisions restent possibles sur 32 bits, mais doivent etre rarissimes.
    REQUIRE(seeds.size() >= 3 * 100 * 10 * TicksPerGeneration - 3);
}

TEST_CASE("Avec ou sans workers, la partie est identique", "[workers]") {
    for (const std::uint32_t seed : {1u, 2u}) {
        SimulationSettings with = DefaultSettings(70, 45);
        SimulationSettings without = with;
        without.workersEnabled = false;
        Simulation parallel = CreateRandomSimulation(70, 45, with, seed);
        Simulation single = CreateRandomSimulation(70, 45, without, seed);
        std::size_t most = 0;
        for (int generation = 1; generation <= 40; ++generation) {
            parallel.Step();
            single.Step();
            most = std::max(most, parallel.Animals().size());
            CAPTURE(seed, generation);
            REQUIRE(Same(parallel.Snapshot(), single.Snapshot()));
        }
        // La comparaison n'a de sens que si plusieurs paquets ont vraiment ete distribues.
        REQUIRE(most > 10 * MinAnimalsPerPacket);
        REQUIRE(parallel.ThreadsUsed() > 1);
        REQUIRE(parallel.ThreadsUsed() <= parallel.WorkerCount() + 1);
        REQUIRE(single.ThreadsUsed() == 1);
        REQUIRE(parallel.WorkerCount() == WorkerPool::RecommendedWorkers());
        REQUIRE(single.WorkerCount() == 0);
    }
}

TEST_CASE("Une petite partie ne cree aucun thread", "[workers]") {
    Simulation simulation = CreateRandomSimulation(20, 14, DefaultSettings(20, 14), 3);
    REQUIRE(simulation.ThreadsUsed() == 0);
    simulation.Step();
    REQUIRE(simulation.Animals().size() <= MinAnimalsPerPacket);
    REQUIRE(simulation.WorkerCount() == 0);
    REQUIRE(simulation.ThreadsUsed() == 1);
}

TEST_CASE("Les threads sollicites suivent la population", "[workers]") {
    // Des lapins ajoutes un a un sur une meme case, sans mort possible en une generation.
    SimulationSettings settings;
    settings.thirstEnabled = false;
    World world{30, 30};
    Simulation simulation{std::move(world), std::mt19937{7}, settings};
    const auto fill = [&simulation](const std::size_t animals) {
        std::size_t present = simulation.Animals().size();
        for (; present < animals; ++present) {
            simulation.AddAnimal(AnimalKind::Rabbit,
                                 {static_cast<int>(present % 30), static_cast<int>(present / 30 % 30)});
        }
    };
    fill(3 * MinAnimalsPerPacket);
    simulation.Step();
    const std::size_t few = simulation.ThreadsUsed();
    REQUIRE(few == std::min<std::size_t>(3, WorkerPool::RecommendedWorkers() + 1));
    fill(8 * MinAnimalsPerPacket);
    simulation.Step();
    REQUIRE(simulation.ThreadsUsed() >= few);
    REQUIRE(simulation.ThreadsUsed() == std::min<std::size_t>(8, WorkerPool::RecommendedWorkers() + 1));
}
