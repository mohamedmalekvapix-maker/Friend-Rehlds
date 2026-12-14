#pragma once

#include <stddef.h>

// SHA-256 of a byte buffer.
void EngineKey_Sha256(const unsigned char *data, size_t len, unsigned char out[32]);

// HMAC-SHA256.
void EngineKey_HmacSha256(const unsigned char *key, size_t keyLen,
	const unsigned char *data, size_t len, unsigned char out[32]);

// Decode a hex string (2 * outLen characters) into bytes.
// Returns false on invalid hex.
bool EngineKey_HexDecode(const char *hex, unsigned char *out, size_t outLen);

// Verify a license key of the form:
//     RHLDS-YYYYMMDD-XXXXXXXX-XXXXXXXXXXXXXXXX
//
// secret is the raw HMAC key (32 bytes for the official builds). today is the
// current UTC date as YYYYMMDD. The key is valid when the signature matches
// the secret and the expiry date is today or later. On success, outId receives
// the 8-character key id (plus NUL) and outExpiry receives the YYYYMMDD expiry
// date.
//
// This function does not check the used-key list; that is engine state.
bool EngineKey_Verify(const char *key, const unsigned char *secret, size_t secretLen,
	int today, char *outId, size_t outIdSize, int *outExpiry);
