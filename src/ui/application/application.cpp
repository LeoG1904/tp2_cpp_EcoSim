/**
 * @file
 * @brief Enchaînement des actions et du temps à chaque image ; le calcul est confié au thread.
 */
module ecosim.application;

import std;

namespace ecosim {
    Application::Application(InputSource& input, View& view, const int mapWidth, const int mapHeight,
                             const std::uint32_t seed, BenchmarkHistory* history)
        : history{history}, input{input}, view{view}, mapWidth{mapWidth}, mapHeight{mapHeight}, seeds{seed},
          settings{DefaultSettings(mapWidth, mapHeight)} {}

    std::shared_ptr<const SimulationSnapshot> Application::CurrentSimulation() const {
        return runner ? runner->State().snapshot : nullptr;
    }
    void Application::WaitForSimulation() const {
        if (runner) runner->Wait();
    }
    const SimulationClock& Application::Clock() const noexcept { return clock; }
    const SimulationSettings& Application::Settings() const noexcept { return settings; }
    const std::string& Application::Notice() const noexcept { return notice; }
    const Benchmark* Application::CurrentBenchmark() const noexcept { return benchmark ? &*benchmark : nullptr; }

    void Application::Start() {
        benchmark.reset();
        Launch([this] { return CreateSimulation(); });
        ResetPlayback();
    }

    void Application::StartBenchmark(const int generations) {
        benchmark = Benchmark{settings, static_cast<std::uint32_t>(seeds()), std::max(1, generations)};
        LaunchBenchmarkRun();
    }

    void Application::LaunchBenchmarkRun() {
        const SimulationSettings run = benchmark->PhaseSettings();
        const std::uint32_t seed = benchmark->seed;
        Launch([&run, seed] { return CreateRandomSimulation(run.mapWidth, run.mapHeight, run, seed); });
        ResetPlayback();
        clock.SetSpeed(BenchmarkSpeed);
        if (!runner) benchmark.reset();
    }

    void Application::FollowBenchmark() {
        if (!benchmark || benchmark->phase == BenchmarkPhase::Finished) return;
        // L'état est lu avant les mesures : un thread libre ne les complète plus ensuite.
        const RunnerState state = runner->State();
        benchmark->Record(runner->Samples(), *state.snapshot);
        if (state.busy || !benchmark->IsRunOver(*state.snapshot)) return;
        benchmark->EndRun(state.snapshot);
        if (benchmark->phase == BenchmarkPhase::Finished) {
            due = 0;
            clock.SetPaused(true);
            // Le bilan est gardé pour le retrouver après avoir quitté l'écran du test, et au prochain lancement.
            if (history) {
                history->Add(MakeRecord(*benchmark, std::chrono::duration_cast<std::chrono::seconds>(
                                                        std::chrono::system_clock::now().time_since_epoch()).count()));
                if (const auto saved = history->Save(); !saved) {
                    notice = std::format("Le bilan du test n'a pas été enregistré : {}.", DescribeError(saved.error()));
                }
            }
            input.ShowBenchmarkResults();
        } else {
            LaunchBenchmarkRun();
        }
    }

    void Application::Launch(const std::function<Simulation()>& create) {
        const std::string tooLarge{"Carte trop grande pour la mémoire de cet ordinateur : réduisez sa taille."};
        // L'ancienne simulation est libérée d'abord : sa mémoire peut servir à la nouvelle.
        runner.reset();
        try {
            runner = std::make_unique<SimulationRunner>(create());
            notice.clear();
        } catch (const std::bad_alloc&) {
            notice = tooLarge;
        } catch (const std::length_error&) {
            notice = tooLarge;
        }
    }

    void Application::Abandon() {
        runner.reset();
        benchmark.reset();
        ResetPlayback();
        notice = "Le calcul a échoué, sans doute faute de mémoire : réduisez la taille de la carte.";
    }

    bool Application::RunFrame(const double elapsedSeconds) {
        // La photo est gardée le temps de la lecture : sa carte reste valable.
        const std::shared_ptr<const SimulationSnapshot> shown = CurrentSimulation();
        const FrameInput frame = input.Read(!runner, clock.IsPaused(), settings,
                                            shown ? &shown->world : nullptr);
        if (frame.action == UiAction::Quit) return false;
        // Avancées avant l'action : un pouvoir lancé à cette image se dessine à son début.
        // La confirmation de sortie les fige, comme la simulation : aucun pouvoir n'agit derrière elle.
        if (!frame.exitDialogOpen) AdvanceEffects(elapsedSeconds);
        Apply(frame);
        if (runner && runner->State().failed) Abandon();
        if (!runner) {
            view.DrawHome(settings, notice);
            return true;
        }
        if (!benchmark || benchmark->phase != BenchmarkPhase::Finished) {
            Advance(frame, elapsedSeconds, runner->State());
            Dispatch();
        }
        FollowBenchmark();
        // La partie suivante du test a pu manquer de mémoire.
        if (!runner) {
            view.DrawHome(settings, notice);
            return true;
        }
        // La photo et l'activité sont lues ensemble : le dessin reste cohérent.
        const RunnerState state = runner->State();
        // En attendant la suite, les animaux restent au bout du trajet connu au lieu de le rejouer.
        const double progress = state.busy || due > 0 ? 1.0 : clock.Progress();
        view.DrawSimulation(*state.snapshot, {clock.Speed(), clock.IsPaused(), progress,
                                              state.timing, state.threadsUsed, state.threadsAvailable,
                                              CurrentBenchmark(), effects, effectTime});
        return true;
    }

    void Application::Apply(const FrameInput& frame) {
        const UiAction action = frame.action;
        if (action == UiAction::StartBenchmark) {
            StartBenchmark(frame.benchmarkGenerations);
        } else if (benchmark && action != UiAction::ReturnHome && action != UiAction::StartOrRestart
                   && action != UiAction::ResetSettings) {
            // Pause, vitesse, ajouts et pouvoirs sont ignorés : ils fausseraient la comparaison.
        } else if (action == UiAction::AddAnimal) {
            // Permis même après la fin : un ajout relance une simulation sans animal.
            if (runner && frame.placement) runner->Add(frame.placement->kind, frame.placement->cell);
        } else if (action == UiAction::CastPower) {
            // Le monde ne change qu'au moment de l'impact (AdvanceEffects).
            if (runner && frame.cast) effects.push_back({frame.cast->power, frame.cast->cell, ++effectCount});
        } else if (action == UiAction::ResetSettings) {
            settings = DefaultSettings(mapWidth, mapHeight);
            notice.clear();
        } else if (action == UiAction::ReturnHome) {
            runner.reset();
            benchmark.reset();
            ResetPlayback();
        } else if (action == UiAction::StartOrRestart) {
            Start();
        } else if (runner && !runner->State().snapshot->IsFinished()) {
            if (action == UiAction::TogglePause) {
                clock.SetPaused(!clock.IsPaused());
                animatingStep = false;
                // La pause oublie le retard ; la génération déjà commencée se termine.
                due = 0;
            }
            if (action == UiAction::CycleSpeed) clock.CycleSpeed();
            if (action == UiAction::NextGeneration && clock.IsPaused()) {
                due = 1;
                clock.SetProgress(0.0);
                animatingStep = true;
            }
        }
    }

    void Application::ResetPlayback() {
        clock = SimulationClock{};
        animatingStep = false;
        due = 0;
        effects.clear();
    }

    void Application::AdvanceEffects(const double elapsedSeconds) {
        const double step = std::clamp(elapsedSeconds, 0.0, MaxEffectStep);
        effectTime += step;
        for (PowerEffect& effect : effects) {
            if (runner && !effect.applied && effect.age + step >= ImpactTimeOf(effect.power)) {
                runner->Invoke(effect.power, effect.cell);
                effect.applied = true;
            }
        }
        AgeEffects(effects, step);
    }

    // La simulation continue pendant la consultation des courbes.
    void Application::Advance(const FrameInput& frame, const double elapsedSeconds,
                              const RunnerState& state) {
        if (frame.speed && !frame.exitDialogOpen && !benchmark) clock.SetSpeed(*frame.speed);
        if (frame.action != UiAction::None || frame.exitDialogOpen) return;
        if (state.snapshot->IsFinished()) {
            due = 0;
            return;
        }
        if (animatingStep && clock.IsPaused() && !state.busy && due == 0) {
            // L'horloge garde la position atteinte : la reprise ne fait pas reculer les animaux.
            clock.SetProgress(clock.Progress() + elapsedSeconds * ManualStepsPerSecond);
            animatingStep = clock.Progress() < 1.0;
        }
        due += clock.Advance(elapsedSeconds);
        // Pendant un calcul, au plus une génération attend : le retard ne s'accumule pas.
        if (state.busy) due = std::min(due, 1);
    }

    void Application::Dispatch() {
        if (due == 0) return;
        // L'activité et la génération sont lues ensemble.
        const RunnerState state = runner->State();
        if (state.busy) return;
        if (benchmark) due = std::min(due, std::max(0, benchmark->generations - state.snapshot->generation));
        if (due > 0) runner->Request(std::exchange(due, 0));
    }

    Simulation Application::CreateSimulation() {
        const bool compare = lastSettings && lastSettings->workersEnabled != settings.workersEnabled
                             && SameScenario(*lastSettings, settings);
        if (!compare) lastSeed = static_cast<std::uint32_t>(seeds());
        lastSettings = settings;
        return CreateRandomSimulation(settings.mapWidth, settings.mapHeight, settings, lastSeed);
    }
}
