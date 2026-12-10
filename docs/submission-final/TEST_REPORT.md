# Test report · December 10, 2026

Baseline clean checkout `291632d955e923e78d92f92f1a32c705245d0bdb`. Candidate branch `hackathon/alarm-integrity` (run `git rev-parse HEAD` for the exact revision). Cloud Linux x86-64 kernel 6.18.64, GCC 14.2.0, Python 3.12.14, pytest 9.2.0, Node 24.22.3, Chromium 156.0.8078.79. Python test requirements were installed into a temporary virtual environment.

| Check | Baseline | Candidate |
|---|---|---|
| C unit checks | 156, zero failures | 168, zero failures |
| Synthetic pytest tests | 45 passed | 45 passed |
| Existing dashboard JS | 11 passed | 11 passed |
| QNX syntax-only stub check | Incomplete, missing `sys/procmgr.h` stand-in | Pass including both clock example programs |
| IPv4 loopback integration | No dedicated test | Pass, 2,006 datagrams |
| Alarm Integrity Lab | Absent | Pass, 8/8, 96/96 and 192/192 decisions checked. The reconnect model reported 64 overwritten in the double burst |
| Chromium interaction and mobile | Not run | Pass, scenario switching, reconnect/slow reader, 64-gap disclosure, link recovery, mobile overflow check at 390 px, play/pause, JSON fetch, and bedside transitions to historic and back during frozen and hanging HTTP |
| GCC `-fanalyzer` | Not run | Portable targets and UDP integration built with no diagnostics |
| ASan, UBSan and float-cast overflow | Not run | 168 C checks and UDP loopback passed. Sanitized replay passed the three fixtures |
| Bounded parser mutation | Not run | 50,000 inputs at seed 4242 with ASan/UBSan, 18,218 NMEA parses and 8,442 vital samples, no reported failure |
| Native QNX build and functionality | Historical results are documented separately | Blocked. `make qnx` exits when `qcc` cannot be found. This environment has no licensed SDK, QNX guest image, QEMU executable or KVM device. No native results for this candidate |
| Codelab walkthrough | Historical source and guide exist | Stand-in syntax check passed. Revised tutorial not run on a clean QNX guest |

## Commands

```sh
python3 -m pip install -r requirements-dev.txt
make test check-qnx-syntax
make integrity-lab
make HOST_OUT=out/analyzer OPT='-O0 -g -fanalyzer' host out/analyzer/test_udp
UBSAN_OPTIONS=halt_on_error=1 make HOST_OUT=out/sanitize \
  OPT='-O1 -g -fsanitize=address,undefined,float-cast-overflow -fno-sanitize-recover=all -fno-omit-frame-pointer -fno-pie -no-pie' \
  test-unit test-udp fuzz-smoke integrity-lab
```

The UDP integration needs host permissions to open IPv4 loopback sockets. The Cloud shell sandbox denied that by default, so the loopback tests were run through the approved execution path. The syntax check uses local stand-ins and exercises compiler syntax/types only. See [fault injection](FAULT_INJECTION_REPORT.md) and [existing guest results](../QNX_RUN.md).

For the optional Chromium check, install Playwright in a local test environment and make the `playwright` module available to Node. Start the Lab on port 8765 and run `python3 tests/web/fake_vigild.py --port 8099` in a separate terminal. Run `node tests/web/browser-smoke.cjs`. Set `CHROMIUM` to a system Chromium path when using it instead of the Playwright browser. `VIGIL_LAB_URL` and `VIGIL_FAKE_URL` can override the default endpoint URLs.
