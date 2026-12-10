# Judge quickstart · five minutes with host prerequisites installed

**0–1 min.** Read the architecture and QNX mechanism table. [Judging evidence](JUDGING_EVIDENCE.md).

**1–2 min.** In a clone with GCC, Make, Python and Node, install `requirements-dev.txt` and run:

```sh
make test integrity-lab
python3 -m http.server 8765 --bind 127.0.0.1 --directory out/alarm-lab
```

**2–4 min.** Open <http://127.0.0.1:8765/>. Select **Disconnected reader and history rollover**, choose **Reconnect at end**, then move the slider to the end. Verify 192 engine transitions, 128 received, 64 overwritten, no duplicate deliveries. Switch to **Every five simulated seconds** to see a reader that keeps up. In **Link loss and source restart**, move through expiry, offline and recovery. Select **Download the scenario evidence** to inspect the trace.

**4–5 min.** Locate the [native daemon](../../src/qnx/vigild.c), the [secure-event subscriber](../../tools/vigil_watch.c) and the [historical QNX guest evidence](../QNX_RUN.md). Read the [codelab](../CODELAB.md) for a clean QNX 8.0 setup. The browser replay proves application decisions and portable history semantics.

## Native qualification with an existing licensed guest

On an x86-64 host with QNX SDP 8.0 sourced, build with `make qnx qnx-clock QNX_ARCH=x86_64` using `qcc -Vgcc_ntox86_64`. Boot a dedicated x86-64 QNX 8.0 QEMU guest. The standard launcher forwards SSH 2222, UDP 10120 and HTTP 8080 to local host ports. Copy `vigild`, `vigil-ctl`, `vigil-watch` and `test_core` from `out/qnx-x86_64` to `/tmp` using your guest SSH key. Inside the guest run:

```sh
uname -a
/tmp/test_core
/tmp/vigild -f &
cat /dev/vigil/stats
```

With a fresh daemon, no other sources/subscribers and UDP forwarded, run from the host:

```sh
python3 tools/qnx_watch_smoke.py --target root@127.0.0.1
```

The native check takes about 140 seconds of synthetic input. Its assertions cover two active watchers and the retained suffix returned to a reconnected watcher. It produces only application counts. This check is awaiting native execution on the revised candidate. Use the [test report](TEST_REPORT.md) for recorded results.
