# Friend engine build

This repository is **stock ReHLDS** (upstream `8305936`) plus exactly one
change: the server port is forced to **27015** at compile time.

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

## Build

GitHub Actions workflow: `.github/workflows/Lixuc32-dev.yml`
(Debian 11, 32-bit, old glibc ABI).

Artifact name: `friend-rehlds-linux32`

Upload `engine_i486.so` to the server's engine directory. `hlds_linux` and the
other engine libraries are included in the artifact if a full install is
needed.

The workflow fails on purpose if any multithreaded engine symbol
(`sv_mt_pmove`, `sv_mt_mapload`, ...) is found in the binary.
