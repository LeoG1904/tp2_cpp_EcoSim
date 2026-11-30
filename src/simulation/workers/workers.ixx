/**
 * @file
 * @brief Des threads permanents qui se partagent un travail découpé en paquets.
 */
export module ecosim.workers;

import std;

export namespace ecosim {
    /// @brief Plus petit paquet d'animaux : en dessous, coordonner les threads coûterait plus qu'ils ne rapportent.
    ///
    /// Jusqu'à ce nombre, tout tient dans un seul paquet : le thread appelant travaille seul.
    /// @ingroup moteur
    inline constexpr std::size_t MinAnimalsPerPacket{64};
    /// @brief Nombre de paquets visé par thread : avec plusieurs chacun, un thread tombé sur une foule en prend moins que les autres.
    /// @ingroup moteur
    inline constexpr std::size_t PacketsPerThread{4};

    /// @brief La taille des paquets adaptée au travail : environ PacketsPerThread paquets par thread, sans descendre sous MinAnimalsPerPacket.
    /// @param count Nombre d'éléments à traiter.
    /// @param threads Nombre de threads disponibles, thread appelant compris ; 0 est lu comme 1.
    /// @ingroup moteur
    std::size_t PacketSize(std::size_t count, std::size_t threads);

    /// @brief Le travail sur un paquet : les éléments de rang first inclus à last exclu.
    /// @ingroup moteur
    using PacketTask = std::function<void(std::size_t first, std::size_t last)>;

    /// @brief Un groupe de threads créés une seule fois, qui attendent du travail.
    ///
    /// Chaque worker prend un paquet, le traite, puis prend le suivant : un worker rapide en fait davantage. Le thread qui appelle Run travaille lui aussi, et ne repart que lorsque tout est fini.
    /// Seuls les workers utiles sont réveillés : un de moins que de paquets. Les autres continuent de dormir.
    /// Pendant un Run, les paquets ne doivent modifier aucune donnée partagée : chacun n'écrit que ses propres résultats.
    /// @ingroup moteur
    class WorkerPool {
    public:
        /// @brief Crée les threads.
        /// @param workers Nombre de threads en plus du thread appelant ; 0 est permis.
        explicit WorkerPool(std::size_t workers);
        /// @brief Arrête les threads et attend leur fin.
        ~WorkerPool();
        WorkerPool(const WorkerPool&) = delete;
        WorkerPool& operator=(const WorkerPool&) = delete;

        /// @brief Le nombre de workers adapté à cet ordinateur : ses cœurs, moins deux pour le thread de calcul et l'affichage, au moins un.
        static std::size_t RecommendedWorkers();
        /// @brief Nombre de threads du groupe, sans le thread appelant.
        std::size_t Size() const;

        /// @brief Fait traiter count éléments par paquets, et attend la fin.
        ///
        /// Un seul thread à la fois doit appeler Run.
        /// @param count Nombre d'éléments ; 0 ne fait rien.
        /// @param packet Taille d'un paquet, au moins 1 ; le dernier peut être plus petit.
        /// @param task Travail d'un paquet.
        /// @throws La première exception levée par un paquet, une fois tous les threads arrêtés.
        /// @throws std::invalid_argument si la taille de paquet est nulle.
        /// @return Le nombre de threads sollicités, thread appelant compris : au plus un par paquet ; 0 sans élément.
        std::size_t Run(std::size_t count, std::size_t packet, const PacketTask& task);

    private:
        /// @brief La boucle d'un worker : attendre un travail, prendre des paquets, signaler la fin.
        void Work(std::stop_token stop);
        /// @brief Prend et traite des paquets jusqu'au dernier ; garde la première exception.
        void TakePackets();

        /// @brief Protège le travail en cours et les compteurs.
        std::mutex mutex;
        /// @brief Réveille un worker quand une place s'offre sur le travail en cours.
        std::condition_variable_any wake;
        /// @brief Signale à Run que tous les workers ont fini.
        std::condition_variable done;
        /// @brief Travail en cours (référence non possédée) ; valable pendant Run seulement.
        const PacketTask* current{nullptr};
        /// @brief Nombre d'éléments du travail en cours.
        std::size_t total{0};
        /// @brief Taille d'un paquet du travail en cours.
        std::size_t packetSize{1};
        /// @brief Rang du premier élément pas encore pris.
        std::atomic<std::size_t> nextElement{0};
        /// @brief Places encore libres sur le travail en cours : un worker en prend une pour le rejoindre.
        std::size_t openPlaces{0};
        /// @brief Workers qui ont rejoint le travail en cours et ne l'ont pas fini.
        std::size_t working{0};
        /// @brief Première exception levée pendant le travail en cours.
        std::exception_ptr failure;
        /// @brief Les threads. Déclarés en dernier : arrêtés avant la destruction de ce qu'ils utilisent.
        std::vector<std::jthread> threads;
    };

    /// @brief Traite count éléments, avec les workers s'ils sont donnés et qu'il y a plus d'un paquet, sinon sur le thread appelant.
    ///
    /// La taille des paquets suit PacketSize.
    /// @param workers Groupe à utiliser, ou nullptr.
    /// @param count Nombre d'éléments.
    /// @param task Travail d'un paquet.
    /// @return Le nombre de threads sollicités, thread appelant compris ; 0 sans élément.
    /// @ingroup moteur
    std::size_t RunInPackets(WorkerPool* workers, std::size_t count, const PacketTask& task);
}
