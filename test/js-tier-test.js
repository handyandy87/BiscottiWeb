// The js-tier page's kernels and runner in macOS's jsc, after kernels.js and run.js: one timed call
// each, every checksum matching, and the lines in the shape the Test Client's js-tier module reads.
var lines = [];
jsTierRun(jsTierKernels, 1, function () { return Date.now(); }, function (line) { lines.push(line); }, function (f) { f(); },
    function (results) {
        var failed = 0;
        function check(ok, what) { if (!ok) { print("js-tier-test: failed: " + what); failed++; } }
        check(lines[0] === "[js-tier] start v1 runs=1 kernels=" + jsTierKernels.length, "start line " + lines[0]);
        check(results.length === jsTierKernels.length, "one result a kernel");
        for (var i = 0; i < results.length; i++) {
            check(results[i].ok, results[i].name + " checksum");
            check(/^\[js-tier\] result [a-z-]+ \d+ ops\/s best \d+\.\d ms median \d+\.\d ms check ok$/.test(lines[i + 1]), "line " + lines[i + 1]);
        }
        check(/^\[js-tier\] done \d+ kernels, 0 mismatches, total \d+\.\d ms$/.test(lines[lines.length - 1]), "done line " + lines[lines.length - 1]);
        if (failed)
            throw new Error("js-tier-test: " + failed + " failed");
        print("js-tier-test: all passed");
    });
