#pragma once

// Friend engine: fixed public port.
//
// This build is stock ReHLDS plus exactly one change: the UDP bind port, the
// port cvars and the Steam game port are forced to 27015. No experimental,
// multithreaded or other engine modifications are included.
//
// The launcher's -port argument and any port cvar are ignored so the server
// always binds 27015, the same port Steam is told to advertise.
#define SV_FORCED_PORT 27015
