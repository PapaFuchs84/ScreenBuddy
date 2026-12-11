// © 2026 FuchsLabs
// Misst die Kosten eines Spielerkennungs-Durchlaufs (Discovery::poll): Prozessliste, Pfade, Abgleich mit der Bibliothek.
// Nur lesend, startet kein Spiel. Aufruf: fl-game-bench [Durchläufe]
#include "game_detect.h"
#include "util.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <algorithm>

int main(int argc, char** argv) {
    const int runs = argc > 1 ? std::max(2, std::atoi(argv[1])) : 40;
    fl::game::Discovery discovery;
    std::vector<double> ms;
    double first = 0;
    for (int i = 0; i < runs; ++i) {
        const auto t0 = std::chrono::steady_clock::now();
        discovery.poll(std::nullopt, fl::mono());
        const double dt = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        if (i == 0) first = dt; else ms.push_back(dt);
    }
    std::sort(ms.begin(), ms.end());
    double sum = 0;
    for (double v : ms) sum += v;
    std::printf("first (incl. library scan) %.1f ms | later polls: mean %.2f ms, median %.2f ms, p95 %.2f ms (n=%zu)\n",
                first, sum / ms.size(), ms[ms.size() / 2], ms[size_t(ms.size() * 0.95)], ms.size());
    return 0;
}
