# Native tests

Run from the repository root with PlatformIO and a host C++ compiler.

to run the test from command line in Linux, once to setup:
```bash
export PATH="$HOME/.platformio/penv/bin:$PATH"
```
Run test
```bash
pio test -e ahoytest
```
Run test with JSON output
```text
pio test -d src -e ahoytest -v --json-output-path test_results.json
python -X utf8 scripts/test_summary.py
```

## Coverage with GCC

Build the instrumented environment and run the tests.

```text
pio run -d src -e ahoytest_coverage -t clean
pio test -d src -e ahoytest_coverage -v
```

After the run, change to `src` so gcov can resolve source paths. Use the gcov
version that matches the GCC used by PlatformIO.

```text
cd src
gcov -b -c -n .pio/build/ahoytest_coverage/test/plugin_sources.gcno .pio/build/ahoytest_coverage/test/test_powermeter.gcno .pio/build/ahoytest_coverage/test/test_zeroexport.gcno
```
