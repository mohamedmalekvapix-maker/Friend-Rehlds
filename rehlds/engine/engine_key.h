#pragma once

// Engine license key check.
//
// The key is entered in the server console:
//     engine_key "RHLDS-YYYYMMDD-XXXXXXXX-XXXXXXXXXXXXXXXX"
//
// A valid key unlocks the engine for 7 days. After that the license file is
// removed and a new key is required.

void EngineKey_Init(void);
void EngineKey_OnServerStart(void);
bool EngineKey_Frame(void);
void EngineKey_Command_f(void);
