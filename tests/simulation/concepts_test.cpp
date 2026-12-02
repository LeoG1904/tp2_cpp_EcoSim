#include <catch2/catch_all.hpp>

import std;
import ecosim.simulation;
import ecosim.workers;

using namespace ecosim;

namespace {
    /// Un type qu'on ne peut pas construire sans argument.
    struct NeedsArgument {
        explicit NeedsArgument(int) {}
    };

    /// Vrai si StableSortInPackets accepte ce comparateur pour des éléments de type T.
    template <typename T, typename Less>
    concept CanSortWith = requires(WorkerPool* workers, std::vector<T>& items, Less less) {
        StableSortInPackets(workers, items, less);
    };

    /// Vrai si PerSpecies accepte ce type de valeur.
    template <typename T>
    concept CanBePerSpecies = requires { typename PerSpecies<T>; };

    static_assert(CanSortWith<int, std::less<int>>);
    static_assert(CanSortWith<Position, bool (*)(const Position&, const Position&)>);
    // Un comparateur qui ne compare pas deux éléments est refusé à la compilation, avec un message sur la contrainte.
    static_assert(!CanSortWith<int, int>);
    static_assert(!CanSortWith<int, bool (*)(int)>);

    static_assert(CanBePerSpecies<int>);
    static_assert(CanBePerSpecies<SpeciesSettings>);
    static_assert(!CanBePerSpecies<NeedsArgument>);
}

TEST_CASE("Les contraintes des modèles sont vérifiées à la compilation", "[concepts]") {
    // Les vérifications sont des static_assert ci-dessus : ce cas ne sert qu'à les compter dans la suite de tests.
    PerSpecies<int> values;
    values[AnimalKind::Fox] = 4;
    REQUIRE(values[AnimalKind::Fox] == 4);
    REQUIRE(values[AnimalKind::Deer] == 0);
}
