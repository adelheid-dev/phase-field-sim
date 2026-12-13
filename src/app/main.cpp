#include "pfs/core/Integrator.hpp"
#include "pfs/core/PhaseField.hpp"
#include "pfs/sim/SimulationEngine.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {

struct Options {
    std::size_t particles{600};
    std::size_t steps{2000};
    std::size_t trail{240};
    std::size_t recordEvery{1};
    double dt{0.01};
    std::uint64_t seed{42};
    std::string integrator{"rk4"};
    std::string out{"trails.csv"};
    std::string snapshots{};       // vazio = desativado
    std::size_t snapshotEvery{50};
};

void printUsage(std::string_view exe) {
    std::cout
        << "Uso: " << exe << " [opcoes]\n\n"
        << "  --particles N        numero de particulas          (padrao 600)\n"
        << "  --steps N            numero de passos              (padrao 2000)\n"
        << "  --dt X               passo de tempo                (padrao 0.01)\n"
        << "  --trail N            pontos por trilha             (padrao 240)\n"
        << "  --record-every N     grava trilha a cada N passos  (padrao 1)\n"
        << "  --integrator NOME    rk4 | euler                   (padrao rk4)\n"
        << "  --seed N             semente do gerador aleatorio  (padrao 42)\n"
        << "  --out ARQ            CSV das trilhas               (padrao trails.csv)\n"
        << "  --snapshots ARQ      CSV de snapshots (opcional)\n"
        << "  --snapshot-every N   intervalo dos snapshots       (padrao 50)\n"
        << "  -h, --help           mostra esta ajuda\n";
}

/// Inteiro nao negativo, so digitos decimais. std::stoull sozinho aceita espacos e
/// sinal: " -1" virava 18446744073709551615 (volta do unsigned).
std::size_t parseSize(std::string_view flag, const std::string& v) {
    const auto invalid = [&] {
        return std::invalid_argument("Valor inteiro invalido para " + std::string(flag) + ": '" + v + "'");
    };
    if (v.empty() || !std::all_of(v.begin(), v.end(), [](unsigned char c) { return std::isdigit(c) != 0; })) {
        throw invalid();
    }
    try {
        return static_cast<std::size_t>(std::stoull(v));
    } catch (const std::out_of_range&) {
        throw invalid();
    }
}

double parseDouble(std::string_view flag, const std::string& v) {
    try {
        std::size_t pos = 0;
        const double x = std::stod(v, &pos);
        // std::stod aceita "inf" e "nan"; nenhum parametro do simulador admite isso.
        if (pos != v.size() || !std::isfinite(x)) {
            throw std::invalid_argument("");
        }
        return x;
    } catch (const std::exception&) {
        throw std::invalid_argument("Valor real invalido para " + std::string(flag) + ": '" + v + "'");
    }
}

/// Retorna false se --help foi pedido.
bool parseArgs(int argc, char** argv, Options& o) {
    for (int i = 1; i < argc; ++i) {
        const std::string_view arg = argv[i];
        if (arg == "-h" || arg == "--help") {
            printUsage(argv[0]);
            return false;
        }
        if (i + 1 >= argc) {
            throw std::invalid_argument("Opcao sem valor ou desconhecida: " + std::string(arg));
        }
        const std::string value = argv[++i];

        if (arg == "--particles")          o.particles = parseSize(arg, value);
        else if (arg == "--steps")         o.steps = parseSize(arg, value);
        else if (arg == "--dt")            o.dt = parseDouble(arg, value);
        else if (arg == "--trail")         o.trail = parseSize(arg, value);
        else if (arg == "--record-every")  o.recordEvery = parseSize(arg, value);
        else if (arg == "--integrator")    o.integrator = value;
        else if (arg == "--seed")          o.seed = static_cast<std::uint64_t>(parseSize(arg, value));
        else if (arg == "--out")           o.out = value;
        else if (arg == "--snapshots")     o.snapshots = value;
        else if (arg == "--snapshot-every") o.snapshotEvery = parseSize(arg, value);
        else throw std::invalid_argument("Opcao desconhecida: " + std::string(arg));
    }
    if (o.snapshotEvery == 0) {
        throw std::invalid_argument("--snapshot-every deve ser >= 1");
    }
    return true;
}

} // namespace

int main(int argc, char** argv) {
    try {
        Options opt;
        if (!parseArgs(argc, argv, opt)) {
            return EXIT_SUCCESS;
        }

        // ---- campo de fase -------------------------------------------------
        pfs::CirculatingFieldParams fieldParams;   // valores padrao documentados no header
        auto field = std::make_unique<pfs::CirculatingPhaseField>(fieldParams);

        // ---- motor ---------------------------------------------------------
        pfs::SimulationConfig cfg;
        cfg.numParticles = opt.particles;
        cfg.trailLength = opt.trail;
        cfg.recordEvery = opt.recordEvery;
        cfg.dt = opt.dt;
        cfg.seed = opt.seed;

        pfs::SimulationEngine engine(std::move(field), pfs::makeIntegrator(opt.integrator), cfg);

        std::cout << "phase-field-sim\n"
                  << "  particulas : " << cfg.numParticles << '\n'
                  << "  passos     : " << opt.steps << "  (dt = " << cfg.dt
                  << ", T = " << static_cast<double>(opt.steps) * cfg.dt << ")\n"
                  << "  trilha     : " << cfg.trailLength << " pontos\n"
                  << "  integrador : " << engine.integrator().name()
                  << " (ordem " << engine.integrator().order() << ")\n";

        std::ofstream snapStream;
        if (!opt.snapshots.empty()) {
            const std::filesystem::path snapPath(opt.snapshots);
            if (snapPath.has_parent_path()) {
                std::filesystem::create_directories(snapPath.parent_path());
            }
            snapStream.open(snapPath, std::ios::out | std::ios::trunc);
            if (!snapStream) {
                throw std::runtime_error("Nao foi possivel abrir '" + opt.snapshots + "'");
            }
            snapStream << std::setprecision(8);
            pfs::SimulationEngine::writeSnapshotHeader(snapStream);
            engine.appendSnapshot(snapStream);
        }

        const auto t0 = std::chrono::steady_clock::now();
        const std::size_t progressEvery = opt.steps >= 10 ? opt.steps / 10 : 1;

        engine.run(opt.steps, [&](std::size_t step) {
            if (snapStream.is_open() && step % opt.snapshotEvery == 0) {
                engine.appendSnapshot(snapStream);
            }
            if (step % progressEvery == 0) {
                const auto s = engine.statistics();
                std::cout << "  passo " << std::setw(7) << step
                          << "  t = " << std::fixed << std::setprecision(3) << engine.time()
                          << "  |v|medio = " << s.meanSpeed
                          << "  <n> = " << s.meanDensity
                          << "  reinicios = " << s.respawns << '\n'
                          << std::defaultfloat;
            }
        });

        const auto t1 = std::chrono::steady_clock::now();
        const double seconds = std::chrono::duration<double>(t1 - t0).count();

        engine.exportTrailsCsv(opt.out);
        if (snapStream.is_open()) {
            snapStream.flush();
            if (!snapStream) {
                throw std::runtime_error("Falha ao escrever '" + opt.snapshots + "'");
            }
        }

        const auto stats = engine.statistics();
        std::cout << std::setprecision(4) << "Concluido em " << seconds << " s";
        if (seconds > 0.0 && opt.steps > 0) {
            std::cout << " ("
                      << static_cast<double>(opt.steps) * static_cast<double>(cfg.numParticles) / seconds / 1e6
                      << " M particulas-passo/s)";
        }
        std::cout << '\n'
                  << "  |v| medio = " << stats.meanSpeed << ", |v| max = " << stats.maxSpeed
                  << ", reinicios = " << stats.respawns << '\n'
                  << "Trilhas exportadas para: " << opt.out << '\n';
        if (stats.nonFiniteResets > 0) {
            std::cerr << "Aviso: " << stats.nonFiniteResets
                      << " reinicios por posicao NaN/inf (integracao instavel; reduza --dt)\n";
        }
        if (!opt.snapshots.empty()) {
            std::cout << "Snapshots exportados para: " << opt.snapshots << '\n';
        }
        return EXIT_SUCCESS;
    } catch (const std::exception& e) {
        std::cerr << "Erro: " << e.what() << '\n';
        return EXIT_FAILURE;
    }
}
