# ConsoleGrid 0.3.0 preview: test LAN

The 0.2.0 LAN echo was validated on one retail Xbox Series X. Repeat the test if needed on the 0.3.0 preview. No direct cable is needed. Use a trusted private router, with Mac and Xbox on the same local network; avoid guest isolation and do not forward ports. This is a fixed synthetic echo test, not remote execution or inference. The pairing code travels unencrypted; do not use on public or untrusted Wi-Fi. No account credentials are needed.

1. On Mac, open System Settings > Wi-Fi > Details > TCP/IP and note the private IPv4 of the Mac (not the Xbox). Ensure Python 3 is available: `python3 --version`.
2. From the extracted artifact directory, run `python3 lan_probe.py --bind YOUR_MAC_IPV4` (replace the placeholder with your actual IP). The helper binds only that interface on TCP 38421, listens for one connection for at most 180 seconds, and prints an eight-digit one-time code.
3. If macOS asks about incoming connections, allow Python for this test on your own trusted network. Do not disable your firewall or open router ports.
4. Launch ConsoleGrid 0.3.0 preview on Xbox, enter the Mac IP and code, and choose Run LAN test. Keep the application foreground. No password for the Device Portal is required.
5. The Xbox reports median round-trip latency of 10 64-byte echoes and median aggregate bidirectional transfer rate of three 1 MiB echoes. The timing includes application/socket overhead; it is not raw Wi-Fi link capacity or unidirectional throughput. All bytes must match. A 40-second watchdog closes the socket; the Mac limits the session to 30 seconds. The helper exits after one connection, successful or not. Restart for another code.
6. Send the benchmark and LAN reports, not the pairing code. LAN report: LocalState/lan-report.txt (save is best effort).

The Xbox is the TCP client and only speaks a fixed protocol: CGN1 + 8 decimal digits, OKAY, then 10 x 64-byte and 3 x 1 MiB deterministic byte-pattern echoes. The Mac does not accept commands or arbitrary workload sizes. The code only gates a single session; there is no encryption, production authentication or remote GPU service yet.

UWP reference: https://learn.microsoft.com/en-us/windows/uwp/networking/sockets
