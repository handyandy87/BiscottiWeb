// Runs the js-tier kernels: one call each to warm up, then `runs` timed calls, and logs one
// "[js-tier] result" line per kernel with its ops per second from the best call, the best and
// median times and whether the checksum matched, then a "[js-tier] done" line. The engine's own
// "js tiers:" line in the same log says which interpreter and JITs ran. `now` gives milliseconds,
// `log` takes a line, `later` runs a function after the page gets to draw, `done` gets the results.
function jsTierRun(kernels, runs, now, log, later, done) {
    var results = [], index = 0, mismatches = 0, total = 0;
    log("[js-tier] start v1 runs=" + runs + " kernels=" + kernels.length);
    function fixed(ms) { return (Math.round(ms * 10) / 10).toFixed(1); }
    function next() {
        if (index === kernels.length) {
            log("[js-tier] done " + kernels.length + " kernels, " + mismatches + " mismatches, total " + fixed(total) + " ms");
            done(results);
            return;
        }
        var kernel = kernels[index++], times = [], ok = kernel.run() === kernel.sum, i, start, value;
        for (i = 0; i < runs; i++) {
            start = now();
            value = kernel.run();
            times.push(now() - start);
            if (value !== kernel.sum)
                ok = false;
        }
        times.sort(function (a, b) { return a - b; });
        var best = times[0], median = times[Math.floor(times.length / 2)];
        var opsPerSecond = Math.round(kernel.ops / (Math.max(best, 0.1) / 1000));
        if (!ok)
            mismatches++;
        total += best;
        results.push({ name: kernel.name, opsPerSecond: opsPerSecond, best: best, median: median, ok: ok });
        log("[js-tier] result " + kernel.name + " " + opsPerSecond + " ops/s best " + fixed(best) + " ms median "
            + fixed(median) + " ms check " + (ok ? "ok" : "MISMATCH"));
        later(next);
    }
    next();
}
