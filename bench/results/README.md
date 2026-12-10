# Chunked SAX throughput

## Acceptance runs

kJSON exceeded YAJL on every one of the 18 workload and chunk-schedule pairs in each of two fresh processes on the reference CPU. The closest result was numbers at 16 KiB in run 2 (1.233×). The largest was plain strings at 64 bytes in run 1 (4.970×). The table rounds throughput in MiB/s and the ratio for display. The pass criterion was applied to the full-precision ratios. [Run 1 CSV](reference-run-1.csv) · [Run 2 CSV](reference-run-2.csv)

| Workload | Chunk bytes | Run 1 kJSON | Run 1 YAJL | Ratio | Run 2 kJSON | Run 2 YAJL | Ratio |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| small-record | 16 | 126.6 | 84.1 | 1.506× | 125.2 | 86.1 | 1.454× |
| small-record | variable | 125.8 | 76.4 | 1.648× | 123.8 | 85.2 | 1.454× |
| mixed-records | 64 | 169.2 | 132.8 | 1.274× | 170.2 | 138.0 | 1.234× |
| mixed-records | 1024 | 194.4 | 149.3 | 1.302× | 195.7 | 155.1 | 1.261× |
| mixed-records | 16384 | 194.4 | 146.1 | 1.331× | 196.1 | 154.1 | 1.272× |
| mixed-records | variable | 193.8 | 147.9 | 1.311× | 194.9 | 152.3 | 1.280× |
| numbers | 64 | 207.2 | 163.6 | 1.266× | 206.0 | 166.1 | 1.240× |
| numbers | 1024 | 238.7 | 188.1 | 1.269× | 236.4 | 190.9 | 1.238× |
| numbers | 16384 | 244.1 | 191.3 | 1.276× | 237.5 | 192.6 | 1.233× |
| numbers | variable | 240.6 | 190.4 | 1.264× | 235.9 | 188.5 | 1.251× |
| plain-strings | 64 | 1,583.3 | 318.6 | 4.970× | 1,572.5 | 317.6 | 4.951× |
| plain-strings | 1024 | 4,013.1 | 1,299.4 | 3.089× | 4,227.8 | 1,327.4 | 3.185× |
| plain-strings | 16384 | 6,462.6 | 1,826.3 | 3.539× | 6,070.5 | 1,700.8 | 3.569× |
| plain-strings | variable | 4,934.6 | 1,300.4 | 3.795× | 4,842.2 | 1,297.1 | 3.733× |
| escaped-strings | 64 | 249.2 | 155.8 | 1.599× | 247.9 | 155.1 | 1.599× |
| escaped-strings | 1024 | 296.7 | 191.6 | 1.548× | 302.6 | 195.0 | 1.552× |
| escaped-strings | 16384 | 304.6 | 199.2 | 1.529× | 305.0 | 195.0 | 1.564× |
| escaped-strings | variable | 304.8 | 197.8 | 1.541× | 302.7 | 196.4 | 1.541× |

## Reference environment and method

Intel Xeon D-2146NT (Skylake-D), x86-64 Linux, Ubuntu 26.04.1. All timed processes used logical CPU 2. kJSON 0.1.0 was built as a shared library with GCC 15.2.0, C99, `-O3 -DNDEBUG -fPIC` and Ragel 6.10. The default build uses Ragel `-G2` and SSE2, which the x86-64 ABI guarantees. YAJL is the Ubuntu 2.1.0-5.1 shared library. Both parsers validate strict JSON. YAJL decodes string escapes and kJSON supplies their raw source spelling.

Each process warms both libraries and alternates their order over eight timed rounds. Each library processes at least 8 MiB per round per row. Times include allocation, callbacks, every feed, explicit completion and destruction. A preflight checks delivery before the last feed, and each round verifies counts and status. The 54-byte record uses fixed 16-byte and variable chunks. The four approximately 256 KiB arrays use 64-byte, 1 KiB, 16 KiB and variable chunks. The variable sequence is 7, 31, 5, 113, 509, 4093 bytes, restarted per document and truncated at EOF. CSV rates are median MiB/s. Ratios divide the two medians and retain round-trip precision.

## Tuning measurements

The first validating scalar build used the same grammar for the table and direct-goto backends. Switching to direct gotos increased the mixed-record ratio at 16 KiB from 0.45× to 0.89×. Direct delivery of complete tokens and a 64-byte in-handle buffer for short split tokens raised it to 0.97×. Bounded string scanning and the complete-integer path raised it to 1.20× in the tuning run. All 18 rows for each stage are available. [Table baseline](scalar-t1.csv) · [Direct-goto baseline](scalar-g2.csv) · [Direct delivery](direct-g2.csv) · [Tuned build](auto.csv)

| Shared library | .text bytes | .rodata bytes |
| --- | ---: | ---: |
| Validating scalar, Ragel -T1 | 8,413 | 14,832 |
| Same grammar, Ragel -G2 | 13,965 | 13,744 |
| Tuned -G2, byte DFA | 15,709 | 13,744 |
| Tuned -G2, portable words | 17,853 | 14,000 |
| Tuned -G2, SSE2 | 17,869 | 14,000 |

The portable scanner uses bounded, unaligned 8-byte loads and a byte tail. The x86-64 build scans 16 bytes at a time. Both return to the same grammar for escapes, control and high-bit bytes. Across the 1 KiB chunk sweep, 512-byte plain strings reached 233, 1,921 and 4,013 MiB/s with the byte DFA, portable words and SSE2 respectively. With one escape every eight payload bytes those rates were 264, 251 and 352 MiB/s. Dense escapes can favor the byte DFA over portable words. Scale and escape density vary independently in the sweep. [String sweep](string-sweep.csv) · [Byte DFA matrix](byte.csv) · [Portable matrix](portable.csv) · [SSE2 matrix](auto.csv)

On the 54-byte record, whole-document and four-feed kJSON times were about 413 and 510 ns (fixed) or 499 ns (variable) in the initial direct-goto build. The tuned build took 303 ns whole and 406 or 427 ns chunked. Dividing each chunked-minus-whole difference by three extra buffer boundaries gives 32/29 ns initially and 35/41 ns after tuning. This estimate includes begin/finish, spill and resume, and measurement variation. Reusing one kJSON parser with reset before each whole record reached 177 MiB/s. [Initial whole-document timing](scalar-g2-whole.csv) · [Tuned whole-document timing](whole.csv) · [Separate reset/reuse timing](reset.csv)

At a configured depth of 32, both short-record schedules now use one parser allocation per document. They copy 9 and 8 payload bytes respectively. For arrays of 512-byte values, measured peak parser allocations stayed at 800 bytes as input grew from 263,681 to 4,218,881 bytes. The 64-byte inline buffer adds 64 bytes to the handle and saves one allocation per schedule. An 8,192-byte split root number needed 8,480 bytes with a value callback and 288 bytes with no token subscription. Allocation measurements include the configured nesting stack and scratch capacity, exclude caller input and allocator metadata, and count explicit copies separately from any internal realloc movement. [Before](storage-before.csv) · [After](storage-after.csv)

## Reproduction

Build the optional benchmark as described in the project README. Use separate build directories with `-DKJSON_STRING_SCAN=scalar`, `portable` or `auto` and `-DKJSON_RAGEL_BACKEND=T1` or `G2` to compare modes. The intermediate tuning baselines above were collected before the final scanner and integer changes.

```sh
taskset -c 2 ./build_bench/bin/kjson_bench_yajl > run-1.csv
taskset -c 2 ./build_bench/bin/kjson_bench_yajl > run-2.csv
taskset -c 2 ./build_bench/bin/kjson_bench_yajl --strings 512 8 1024
taskset -c 2 ./build_bench/bin/kjson_bench_yajl all whole
taskset -c 2 ./build_bench/bin/kjson_bench_yajl --reuse
```

The string sweep takes raw payload length, spacing between two-byte escapes (0 for plain strings), and chunk schedule. To reproduce parser memory measurements separately from timings on the reference platform, build the allocation probe in a temporary directory.

```sh
cc -O3 -std=c99 -Iinclude -Isrc -U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=0 \
   -Dmalloc=meter_malloc -Drealloc=meter_realloc -Dfree=meter_free -Dmemcpy=meter_copy \
   -DKJSON_SCAN_MODE=0 -c src/kjson.c -o /tmp/kjson-meter.o
cc -O3 -std=c99 -Iinclude bench/profile_storage.c /tmp/kjson-meter.o -o /tmp/kjson-profile
/tmp/kjson-profile
```

## Compatibility checks

On x86-64 Linux (GCC and G++ 15.2.0), all seven test suites passed with the selected G2/SSE2 build, G2/portable words and T1/scalar. Each also passed 95 accepted and 188 rejected strict JSON fixtures from JSONTestSuite at `1ef36fa` and 57 accepted JSON5 fixtures from json5-tests at `ceb24d4`. Stream tests cover reused, unaligned buffers at every two-part split and in one-byte feeds, exact and excess limits, both quote styles, raw callbacks, absolute offsets, reset and independent parsers.

The C client linked against `582763a` loaded each installed replacement library and produced the original trace. The same source rebuilt against each candidate also passed. The original header, public type layouts, enum values and four original exports matched. Both README examples compiled and printed the expected values. C and C++ clients used the installed streaming header. File and stdin CLI runs matched the baseline, the standalone static build passed, and each shared library's only ELF runtime dependency was libc. To repeat the Linux binary and source compatibility checks with two installed prefixes, run `test/compat/check.sh /path/to/baseline /path/to/candidate`.
