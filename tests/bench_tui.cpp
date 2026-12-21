// Benchmark für US-007 (TUI-Performance):
//  1) Bulk-Scrollback-Durchsatz (20 MB farbiger Text durch Vt + O(1) Ring-Buffer)
//  2) 120x30 TUI-Redraw-Latenz (500 Frames mit SGR-Farben + DECSET 2026)
#include "vt/vt.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <string>
#include <vector>

int main() {
    using Clock = std::chrono::steady_clock;

    // --- 1) Bulk-Scrollback-Durchsatz (20 MB) ---
    {
        std::string chunk;
        chunk.reserve(1024 * 64);
        for (int i = 0; i < 600; ++i) {
            chunk += "\x1B[32m2026-12-21\x1B[0m \x1B[36m[INFO]\x1B[0m "
                     "winterm::vt::bench line ";
            chunk += std::to_string(i);
            chunk += " abcdefghijklmnopqrstuvwxyz 0123456789\r\n";
        }
        const size_t target_bytes = 20ull * 1024ull * 1024ull;
        const size_t iters = std::max<size_t>(1, target_bytes / chunk.size());

        winterm::vt::Vt vt(120, 30, winterm::vt::Options{1000});
        const auto t0 = Clock::now();
        size_t total_bytes = 0;
        for (size_t i = 0; i < iters; ++i) {
            vt.feed(chunk);
            total_bytes += chunk.size();
        }
        const auto t1 = Clock::now();
        const double sec = std::chrono::duration<double>(t1 - t0).count();
        const double mb = static_cast<double>(total_bytes) / (1024.0 * 1024.0);
        std::printf("bench_scrollback: %.2f MB in %.1f ms (%.1f MB/s)\n",
                    mb, sec * 1000.0, mb / sec);
    }

    // --- 2) 120x30 TUI-Redraw (500 Frames, DECSET 2026) ---
    {
        std::string frame;
        frame.reserve(16384);
        frame += "\x1B[?2026h\x1B[H";
        for (int r = 0; r < 30; ++r) {
            frame += "\x1B[" + std::to_string(r + 1) + ";1H";
            frame += (r % 2 == 0) ? "\x1B[44;97m" : "\x1B[40;37m";
            frame += "  item_";
            if (r < 10) frame += '0';
            frame += std::to_string(r);
            frame += "   | 120x30 TUI panel row content benchmark — status OK          \x1B[0m";
        }
        frame += "\x1B[?2026l";

        winterm::vt::Vt vt(120, 30, winterm::vt::Options{1000});
        constexpr int kFrames = 500;
        std::vector<double> us;
        us.reserve(kFrames);

        const auto t_start = Clock::now();
        for (int f = 0; f < kFrames; ++f) {
            const auto f0 = Clock::now();
            vt.feed(frame);
            vt.grid().clear_dirty();
            const auto f1 = Clock::now();
            us.push_back(std::chrono::duration<double, std::micro>(f1 - f0).count());
        }
        const auto t_end = Clock::now();
        std::sort(us.begin(), us.end());
        const double total_sec = std::chrono::duration<double>(t_end - t_start).count();
        const double p50 = us[kFrames * 50 / 100];
        const double p95 = us[kFrames * 95 / 100];
        const double p99 = us[kFrames * 99 / 100];
        std::printf("bench_tui_redraw: %d frames (120x30) in %.1f ms (%.0f FPS) | p50=%.1f us p95=%.1f us p99=%.1f us\n",
                    kFrames, total_sec * 1000.0, kFrames / total_sec, p50, p95, p99);
    }

    return 0;
}
