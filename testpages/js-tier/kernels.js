// The js-tier kernels: small fixed pieces of work in the style of SunSpider, each one kind of
// thing an interpreter does. ES5 only, so every tier and the stock browser run them. Each returns a
// checksum the page compares with the one in `sum`, so a tier that computes wrong shows as a
// mismatch, not just as a time. `ops` is how many of the kernel's own steps one call does, for the
// ops per second.
var jsTierKernels = [
    {
        name: "int-loop", ops: 200000, sum: -1391517344,
        run: function () {
            var a = 0, i;
            for (i = 0; i < 200000; i++)
                a = (a + (i ^ (i >> 3))) | 0;
            return a;
        }
    },
    {
        name: "calls", ops: 21891, sum: 6765,
        run: function () {
            function fib(n) { return n < 2 ? n : fib(n - 1) + fib(n - 2); }
            return fib(20);
        }
    },
    {
        name: "properties", ops: 50000, sum: 600000,
        run: function () {
            var points = [], i, total = 0;
            for (i = 0; i < 100; i++)
                points.push({ x: i, y: 100 - i, z: 0 });
            for (i = 0; i < 50000; i++) {
                var p = points[i % 100];
                p.z = p.x + p.y;
                total += p.z >> 3;
            }
            return total;
        }
    },
    {
        name: "array-sieve", ops: 50000, sum: 5133,
        run: function () {
            var n = 50000, flags = new Array(n + 1), count = 0, i, k;
            for (i = 2; i <= n; i++)
                flags[i] = true;
            for (i = 2; i <= n; i++) {
                if (flags[i]) {
                    for (k = i + i; k <= n; k += i)
                        flags[k] = false;
                    count++;
                }
            }
            return count;
        }
    },
    {
        name: "float-math", ops: 40000, sum: 16139,
        run: function () {
            var inside = 0, y, x, s = 200;
            for (y = 0; y < s; y++) {
                for (x = 0; x < s; x++) {
                    var cr = 2.4 * x / s - 1.8, ci = 2.4 * y / s - 1.2, zr = 0, zi = 0, k;
                    for (k = 0; k < 8 && zr * zr + zi * zi < 4; k++) {
                        var t = zr * zr - zi * zi + cr;
                        zi = 2 * zr * zi + ci;
                        zr = t;
                    }
                    if (k === 8)
                        inside++;
                }
            }
            return inside;
        }
    },
    {
        name: "strings", ops: 20000, sum: 2189963,
        run: function () {
            var parts = [], i, text, total = 0;
            for (i = 0; i < 20000; i++)
                parts.push(String.fromCharCode(97 + i % 26));
            text = parts.join("");
            for (i = 0; i < text.length; i++)
                total += text.charCodeAt(i);
            return total + text.indexOf("xyz");
        }
    },
    {
        name: "closures", ops: 20000, sum: 400000000,
        run: function () {
            var adders = [], i, total = 0;
            for (i = 0; i < 20000; i++)
                adders.push((function (k) { return function (v) { return v + k; }; })(i));
            for (i = 0; i < adders.length; i++)
                total += adders[i](i + 1);
            return total;
        }
    },
    {
        name: "typed-array", ops: 100000, sum: 676885888,
        run: function () {
            var a = new Int32Array(1000), b = new Uint16Array(1000), total = 0, i;
            for (i = 0; i < 100000; i++) {
                a[i % 1000] = (a[i % 1000] + i * 7) | 0;
                b[i % 1000] = (b[i % 1000] + i) & 0xffff;
            }
            for (i = 0; i < 1000; i++)
                total = (total + a[i] + b[i]) | 0;
            return total;
        }
    },
    {
        name: "regexp", ops: 5000, sum: 6000,
        run: function () {
            var words = ["alpha-12", "beta_3", "gamma77", "delta-x9", "epsilon"], re = /^[a-z]+[-_]?\d+$/, hits = 0, i;
            for (i = 0; i < 5000; i++) {
                if (re.test(words[i % 5]))
                    hits++;
                if (words[i % 5].replace(/[aeiou]/g, "").length > 4)
                    hits++;
            }
            return hits;
        }
    }
];
