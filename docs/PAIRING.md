# Pair once on a trusted LAN — v0.16.1

Install the matching APPX and use the Python helpers from the same package.
This update changes authentication, not compute kernels.

First use (or after clearing the pairing):

    python3 transformer_benchmark.py --bind 192.168.0.79 --pair

Enter Mac IPv4 and the current eight-digit code on Xbox, select Run Transformer
operators, and complete the session. Both devices retain one pairing record.
Subsequent sessions:

    python3 transformer_benchmark.py

The Xbox restores the last successfully connected private IPv4. Leave the
code box empty and select the benchmark button. All bundled LAN helpers
accept optional --bind and --pair; the same pairing works across modes.
The Python consolegrid.connect API also accepts bind=None, repair=False.

If the Mac IP changes, use the new --bind with --pair and enter the new address
and code on Xbox. To remove the Xbox record, select Forget saved pairing.
On Mac, remove ~/.consolegrid/pairing-v2.json or re-enroll using --pair.
The Mac file is user-private (0600) in a private directory (0700).
Xbox stores its record in app-local settings; this is not a hardware vault.
Reinstallation or deletion of app data may remove it.

The initial passcode and 256-bit enrollment key are transmitted in clear on
the trusted private LAN; subsequent sessions use mutual HMAC-SHA256 with
fresh 32-byte nonces and mode binding. This prevents simple replay of saved
proofs, but never encrypts traffic or authenticates individual payloads.
Do not use this on untrusted Wi-Fi, expose the port to the internet, or send
sensitive inputs. An observer or active attacker during initial enrollment
can steal the key. An authenticated peer can only use the bounded benchmark
protocol selected manually on the console. No background service or remote
app activation; the Xbox app must be in the foreground and user must click
the button for each run. Keep old package versions and their helpers together.

Windows compilation and Xbox runtime compatibility must be verified separately.
