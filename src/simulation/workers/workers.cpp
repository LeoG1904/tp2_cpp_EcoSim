/**
 * @file
 * @brief Distribution des paquets entre les workers.
 */
module ecosim.workers;

import std;

namespace ecosim {
    WorkerPool::WorkerPool(const std::size_t workers) {
        threads.reserve(workers);
        for (std::size_t i = 0; i < workers; ++i) {
            threads.emplace_back([this](std::stop_token stop) { Work(std::move(stop)); });
        }
    }

    WorkerPool::~WorkerPool() {
        // Tous sont prévenus avant que le premier soit attendu.
        for (std::jthread& thread : threads) thread.request_stop();
        threads.clear();
    }

    std::size_t WorkerPool::RecommendedWorkers() {
        const std::size_t cores = std::thread::hardware_concurrency();
        return cores > 3 ? cores - 2 : 1;
    }

    std::size_t WorkerPool::Size() const noexcept { return threads.size(); }

    std::size_t WorkerPool::Run(const std::size_t count, const std::size_t packet, const PacketTask& task) {
        if (packet == 0) throw std::invalid_argument{"Un paquet contient au moins un élément"};
        if (count == 0) return 0;
        // Le thread appelant prend un paquet : il suffit d'un worker par paquet restant.
        const std::size_t helpers = std::min(threads.size(), (count - 1) / packet);
        {
            const std::lock_guard lock{mutex};
            current = &task;
            total = count;
            packetSize = packet;
            nextElement = 0;
            failure = nullptr;
            openPlaces = helpers;
        }
        for (std::size_t i = 0; i < helpers; ++i) wake.notify_one();
        TakePackets();
        std::unique_lock lock{mutex};
        // Tous les paquets sont pris : un worker pas encore réveillé n'a plus rien à faire, on ne l'attend pas.
        openPlaces = 0;
        // Ceux qui ont rejoint le travail doivent l'avoir quitté : task n'existe plus après le retour.
        done.wait(lock, [this] { return working == 0; });
        current = nullptr;
        if (failure) std::rethrow_exception(std::exchange(failure, nullptr));
        return helpers + 1;
    }

    void WorkerPool::Work(const std::stop_token stop) {
        std::unique_lock lock{mutex};
        while (wake.wait(lock, stop, [this] { return openPlaces > 0; })) {
            --openPlaces;
            ++working;
            lock.unlock();
            TakePackets();
            lock.lock();
            if (--working == 0) done.notify_all();
        }
    }

    void WorkerPool::TakePackets() {
        // Le travail est fixé pour toute la durée de Run : seul le compteur est partagé en écriture.
        for (std::size_t first = nextElement.fetch_add(packetSize); first < total;
             first = nextElement.fetch_add(packetSize)) {
            try {
                (*current)(first, std::min(total, first + packetSize));
            } catch (...) {
                // Une exception qui sortirait d'un thread fermerait l'application.
                const std::lock_guard lock{mutex};
                if (!failure) failure = std::current_exception();
            }
        }
    }

    std::size_t PacketSize(const std::size_t count, const std::size_t threads) {
        const std::size_t wanted = std::max<std::size_t>(1, threads) * PacketsPerThread;
        // Division arrondie vers le haut : le nombre visé de paquets n'est pas dépassé.
        return std::max(MinAnimalsPerPacket, count / wanted + (count % wanted != 0 ? 1 : 0));
    }

    PacketPlan PlanPackets(const WorkerPool* workers, const std::size_t count) {
        if (!workers || count <= MinAnimalsPerPacket) return {std::max<std::size_t>(count, 1), count == 0 ? std::size_t{0} : std::size_t{1}};
        const std::size_t size = PacketSize(count, workers->Size() + 1);
        return {size, count / size + (count % size != 0 ? 1 : 0)};
    }

    std::size_t RunInPackets(WorkerPool* workers, const std::size_t count, const PacketTask& task) {
        const PacketPlan plan = PlanPackets(workers, count);
        if (plan.count == 0) return 0;
        if (plan.count > 1) return workers->Run(count, plan.size, task);
        task(0, count);
        return 1;
    }
}
