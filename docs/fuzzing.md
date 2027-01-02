# Fuzzing

`make fuzz` builds the libFuzzer harnesses in `tests/fuzz` with clang, coverage
instrumentation, AddressSanitizer and UBSan, and runs each one for `FUZZ_TIME`
seconds (default 10; `make ci-fuzz` is the CI job). `mk/fuzz.mk` describes the
variables. The harnesses are `fuzz-raster`, `fuzz-text` and `fuzz-frame`; the
frame harness is built twice, with the validation define of the test profiles
(`fuzz-frame`) and without it (`fuzz-frame-rel`).

Seeds live in `tests/fuzz/corpus/<name>` and are never written by a run. A
run grows its own corpus in `.build/fuzz/corpus/<binary>`. A crash input is
saved in `.build/fuzz/crash`; keep it out of the tree and turn it into a
named regression test.

## Release run

Before a release, run every harness for 10 minutes:

    make fuzz FUZZ_TIME=600

Last run: clang 18.1.8, 64-core Linux host, one process per harness, nothing
found (no crash, no hang, no sanitizer report).

| harness         | executions | exec/s | coverage (start -> end) | features (start -> end) | corpus (start -> end) |
|-----------------|-----------:|-------:|------------------------:|------------------------:|----------------------:|
| fuzz-raster     |  1,137,215 |  1,892 |               545 -> 548 |            2837 -> 2998 |             460 -> 601 |
| fuzz-text       |  7,769,361 | 12,927 |             1143 -> 1144 |            6238 -> 6399 |             523 -> 626 |
| fuzz-frame      |  9,710,619 | 16,157 |             1358 -> 1424 |            8023 -> 9080 |             515 -> 997 |
| fuzz-frame-rel  |  9,789,429 | 16,288 |             1310 -> 1456 |            7696 -> 8807 |             511 -> 1015 |

"Start" is the state after the seed corpus loads. Raster and text reach a
plateau within the first minutes (they gain a few edges); the frame harnesses
keep finding coverage for the whole run, most of it in the widget code.
