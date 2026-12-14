# Friend engine build

This repository is **stock ReHLDS** (upstream `8305936`) plus two changes:
the server port is forced to **27015** at compile time, and the engine requires
a license key before it stays running (see below).

There is no multithreaded movement, no experimental cvars and none of the
changes from the main project. The source is the official ReHLDS tree.

## What is forced

- UDP bind port in `NET_OpenIP()` (see `rehlds/engine/forced_port.h`)
- the `ip_hostport`, `hostport` and `port` cvars are rewritten to 27015
- the Steam game port in `CSteam3Server::Activate()`
- the launcher's `-port` argument is ignored

Expected console lines:

```
NET: server port forced to 27015 (...)
Steam: game server port forced to 27015
```

## License key gate

After the server is active, the engine waits 15 seconds, prints
`ENGINE LICENSE REQUIRED`, and gives you 60 seconds to enter a key in the
server console:

```
engine_key "RHLDS-YYYYMMDD-XXXXXXXX-XXXXXXXXXXXXXXXX"
```

- Correct key: unlocks for 7 days and writes `<server root>/engine_key.dat.lic`.
- Wrong key: prints the wrong-key/shutdown message and the process exits.
- No key within 60 seconds: shuts down with `need key`.

The license file is kept in the server root, not in `cstrike/`, and has a double
extension so the engine's download path cannot serve it. Used key ids are
recorded in `<server root>/engine_key_used.dat.lic`. After 7 days the license
file is deleted and a new key is required.

To repeat the first-run test, delete both files above.

Keys are generated with `tools/gen_engine_key.py`:

```
python tools/gen_engine_key.py --days 30 --secret-file engine_key_secret.txt
```

The 64-hex secret is never committed. The official CI build gets it from the
`ENGINE_KEY_SECRET` repository secret and injects it at build time. This gate is
deterrence only: someone can still run the official ReHLDS engine instead.

## Build

GitHub Actions workflow: `.github/workflows/Lixuc32-dev.yml`
(Debian 11, 32-bit, old glibc ABI).

Artifact name: `friend-rehlds-linux32`

Upload `engine_i486.so` to the server's engine directory. `hlds_linux` and the
other engine libraries are included in the artifact if a full install is
needed.

The workflow fails on purpose if any multithreaded engine symbol
(`sv_mt_pmove`, `sv_mt_mapload`, ...) is found in the binary.
