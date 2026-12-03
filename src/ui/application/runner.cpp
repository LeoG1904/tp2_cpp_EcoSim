/**
 * @file
 * @brief Boucle du thread de calcul et publication des photos.
 */
module ecosim.runner;

import std;

namespace ecosim {
    SimulationRunner::SimulationRunner(Simulation source)
        : simulation{std::move(source)},
          latest{std::make_shared<const SimulationSnapshot>(simulation.Snapshot())},
          worker{[this](std::stop_token stop) { Work(std::move(stop)); }} {}

    void SimulationRunner::Request(const int steps) {
        if (steps <= 0) return;
        {
            const std::lock_guard lock{mutex};
            if (failed) return;
            requested += steps;
            busy = true;
        }
        wake.notify_one();
    }

    void SimulationRunner::Add(const AnimalKind kind, const Position cell) { Enqueue({kind, cell}); }

    void SimulationRunner::Invoke(const GodPower power, const Position cell) { Enqueue({power, cell}); }

    void SimulationRunner::Enqueue(const Intervention intervention) {
        {
            const std::lock_guard lock{mutex};
            if (failed) return;
            interventions.push_back(intervention);
            intervening = true;
        }
        wake.notify_one();
    }

    RunnerState SimulationRunner::State() const {
        const std::lock_guard lock{mutex};
        return {latest, busy, failed, publishedTiming, publishedUsed, publishedAvailable};
    }

    std::vector<StepSample> SimulationRunner::Samples() const {
        const std::lock_guard lock{mutex};
        return publishedSamples;
    }

    void SimulationRunner::Wait() const {
        std::unique_lock lock{mutex};
        idle.wait(lock, [this] { return !busy && !intervening; });
    }

    void SimulationRunner::Work(const std::stop_token stop) {
        std::unique_lock lock{mutex};
        while (wake.wait(lock, stop, [this] { return requested > 0 || !interventions.empty(); })) {
            const int steps = std::exchange(requested, 0);
            const std::vector<Intervention> requests = std::exchange(interventions, {});
            lock.unlock();
            bool succeeded = true;
            try {
                if (!requests.empty()) Intervene(requests);
                Compute(steps, stop);
            } catch (const std::exception&) {
                // Une exception qui sortirait du thread fermerait l'application.
                succeeded = false;
            }
            lock.lock();
            failed = failed || !succeeded;
            if (failed) {
                requested = 0;
                interventions.clear();
            }
            busy = requested > 0;
            intervening = !interventions.empty();
            if (!busy && !intervening) idle.notify_all();
        }
        // À l'arrêt, personne ne doit rester bloqué dans Wait.
        busy = false;
        intervening = false;
        idle.notify_all();
    }

    void SimulationRunner::Intervene(const std::span<const Intervention> requests) {
        for (const Intervention& request : requests) {
            const World& world = simulation.Map();
            if (!world.IsInside(request.cell)) continue;
            if (const auto* power = std::get_if<GodPower>(&request.action)) {
                simulation.Invoke(*power, request.cell);
            } else if (world.At(request.cell).IsAccessible()) {
                simulation.AddAnimal(std::get<AnimalKind>(request.action), request.cell);
            }
        }
        Publish();
    }

    void SimulationRunner::Compute(const int steps, const std::stop_token& stop) {
        using Clock = std::chrono::steady_clock;
        const auto start = Clock::now();
        auto published = start;
        bool unpublished = false;
        for (int i = 0; i < steps && !simulation.IsFinished() && !stop.stop_requested(); ++i) {
            const auto before = Clock::now();
            simulation.Step();
            unpublished = true;
            const auto now = Clock::now();
            measured.lastMs = std::chrono::duration<double, std::milli>(now - before).count();
            measured.totalMs += measured.lastMs;
            ++measured.steps;
            pending.push_back({measured.lastMs, simulation.ThreadsUsed()});
            if (std::chrono::duration<double>(now - start).count() > MaxSecondsPerRequest) break;
            if (std::chrono::duration<double>(now - published).count() > SecondsBetweenSnapshots) {
                Publish();
                published = now;
                unpublished = false;
            }
        }
        // Inutile de copier quand la fenêtre se ferme.
        if (unpublished && !stop.stop_requested()) Publish();
    }

    void SimulationRunner::Publish() {
        // La copie se fait hors du verrou : seul l'échange des pointeurs le prend.
        auto snapshot = std::make_shared<const SimulationSnapshot>(simulation.Snapshot());
        const std::lock_guard lock{mutex};
        latest.swap(snapshot);
        publishedTiming = measured;
        publishedSamples.insert(publishedSamples.end(), pending.begin(), pending.end());
        pending.clear();
        publishedUsed = simulation.ThreadsUsed();
        publishedAvailable = simulation.WorkerCount() + 1;
    }
}
