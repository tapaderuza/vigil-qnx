# Codelab · From a POSIX read to secure QNX timer notifications

Build a QNX 8.0 service that exposes a kernel-driven clock at `/dev/clock/now`. Then build a client that blocks on its own channel and reads the device when the server delivers a secure event.

**Prerequisites:** basic C, Git, an x86-64 Ubuntu 24.04 host or Ubuntu under WSL2, an individual myQNX account, QNX SDP 8.0 and an x86-64 QNX 8.0 guest with administrative access. Use a disposable VM. Allow about an hour plus downloads.

## 1. Install the SDK and boot a guest

Request the free non-commercial licence through [QNX Everywhere](https://qnx.software/en/developers/get-started/qnx-everywhere). Wait for the licence to appear in myQNX, then download QNX Software Center, sign in, activate the licence and install the QNX SDP 8.0 baseline and QEMU quick-start package. The commands below assume an SDK in `~/qnx800`. Use the actual path installed by Software Center.

On Windows, start by installing Ubuntu from PowerShell with `wsl --install -d Ubuntu-24.04`. The remaining host commands run in Ubuntu.

```sh
sudo apt update
sudo apt install git make qemu-system-x86 qemu-utils openssh-client
source ~/qnx800/qnxsdp-env.sh
command -v qcc mkqnximage qemu-system-x86_64
mkdir -p ~/qnx-clock-vm
cd ~/qnx-clock-vm
mkqnximage --type=qemu --arch=x86_64 --build
mkqnximage --run=-h
mkqnximage --getip
```

Open an independent host terminal for the build. Use the IP printed above if the guest is reachable directly. If bridge networking is unavailable, stop the first VM and use this repository's `scripts/run-qemu.sh ~/qnx-clock-vm` with QEMU user-mode networking. That route uses host port 2222 for guest SSH and supplies a serial console. Set up SSH in the guest following your image's documentation, confirm the host key independently and use your guest credentials. Keep this VM local. [QNX virtual target documentation](https://www.qnx.com/developers/docs/8.0/).

## 2. Build the two programs

On the host:

```sh
git clone https://github.com/tapaderuza/vigil-qnx.git
cd vigil-qnx
source ~/qnx800/qnxsdp-env.sh
make qnx-clock QNX_ARCH=x86_64
```

To see the individual steps:

```sh
qcc -Vgcc_ntox86_64 -std=gnu11 -Wall -Wextra -Werror -o /tmp/clock-rm examples/clock/clock-rm.c
qcc -Vgcc_ntox86_64 -std=gnu11 -Wall -Wextra -Werror -o /tmp/clock-watch examples/clock/clock-watch.c
```

Copy the binaries built by Make using one network route:

```sh
scp -P 2222 out/qnx-x86_64/clock-{rm,watch} root@127.0.0.1:/tmp/
# Direct access instead: scp out/qnx-x86_64/clock-{rm,watch} root@GUEST_IP:/tmp/
ssh -p 2222 root@127.0.0.1
```

## 3. Follow one tick through the code

1. **Register a file.** In [clock-rm.c](../examples/clock/clock-rm.c), `resmgr_attach` claims `/dev/clock/now`. The dispatch thread runs `io_read` after `iofunc_read_verify`. Each open provides one complete short record and then EOF. A short buffer receives `EMSGSIZE`. `resmgr_msgwrite` copies the stack buffer while it is still valid. An atomic counter is shared across the two threads. [Resource manager guide](https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.resmgr/topic/bookset.html).
2. **Register a name and a timer.** `name_attach` publishes `clock` for direct messaging. `ConnectAttach` creates a side-channel connection to the server's own channel. `timer_create(CLOCK_MONOTONIC, …)` and `timer_settime` request a periodic pulse. `MsgReceive` returns zero for a pulse and a positive receive ID for a synchronous message.
3. **Register a secure event.** In [clock-watch.c](../examples/clock/clock-watch.c) the client creates its own channel, calls `MsgRegisterEvent` with the server connection, then uses `MsgSend` to transmit the handle. The server validates the message size, accepts one subscriber and answers with `MsgReply`. The shared protocol is in [clock_ipc.h](../examples/clock/clock_ipc.h). [MsgRegisterEvent](https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/m/msgregisterevent.html).
4. **Notify and read.** On each timer pulse, the server increments the atomic counter and calls `MsgDeliverEvent` with the saved receive ID and event. The client wakes, verifies the pulse code and opens and reads the current value. The tick payload comes from the resource manager. A notification can observe a later counter if the client is delayed. [MsgDeliverEvent](https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/m/msgdeliverevent.html).
5. **Release resources.** The server handles disconnect pulses and releases server connections. SIGTERM requests shutdown. The manager's receive timeout lets its thread observe the stop flag before freeing the dispatch context, detaching the device and closing the named channel. The bounded client closes its connection and channel on exit.

## 4. Run the functional checks on QNX

```sh
uname -a
chmod +x /tmp/clock-rm /tmp/clock-watch
/tmp/clock-rm &
clock_pid=$!
# Wait until the server prints its ready line.
cat /dev/clock/now
/tmp/clock-watch -n 3 > /tmp/clock-check.txt
test "$(grep -c '^woken by pulse: tick ' /tmp/clock-check.txt)" -eq 3
cat /tmp/clock-check.txt
/tmp/clock-watch -n 1
kill -TERM "$clock_pid"
wait "$clock_pid"
test ! -e /dev/clock/now
```

Expect one `tick N` line from `cat`, three records from the bounded subscriber, one record from a newly connected subscriber and a clean exit. Tick values depend on when you start the client. To test the active subscription limit, start an unbounded watcher in one terminal and a second watcher in another. The second exits with `EBUSY`. End the first and try again. On a clean run, capture the guest version, build command and functional terminal output. The current example has passed host syntax checks using stand-in declarations. The revised QNX walkthrough and its captures are pending a licensed guest.

## Troubleshooting

| Symptom | Check |
|---|---|
| `qcc: command not found` | Activate the licence, install SDP 8.0 and source the actual `qnxsdp-env.sh` in the current terminal. |
| QEMU cannot use KVM | Check `/dev/kvm`. The repository launcher uses software emulation when KVM is unavailable. |
| SCP times out | Verify guest SSH is enabled. Check guest IP or the forwarded port and confirm the host key. |
| `Exec format error` | The target binaries use `gcc_ntox86_64`. Run them inside the x86-64 guest. |
| `name_attach` or `resmgr_attach` fails | Check guest privileges, a stale running copy and the VM's path-space policy. |
| Subscriber times out | Verify the server remains alive, the register/send steps succeeded and the client accepted the expected pulse. |

## Final exercise

Add a fixed-size `CLOCK_MSG_GET_TICK` with a reply carrying the atomic counter. Preserve the existing resource manager and event registration. Check exact request size before reading the message, then assert that the returned tick is nondecreasing. Try a short request and check for `EBADMSG`. As a stretch exercise, add a second subscriber slot with independent disconnect handling.
