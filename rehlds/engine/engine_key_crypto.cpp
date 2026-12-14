#include "engine_key_crypto.h"

#include <string.h>

typedef unsigned char ek_u8;
typedef unsigned int ek_u32;
typedef unsigned long long ek_u64;

namespace
{

const ek_u32 EK_SHA256_K[64] =
{
	0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
	0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
	0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
	0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
	0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
	0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
	0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
	0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2
};

inline ek_u32 EK_Rotr(ek_u32 x, int n)
{
	return (x >> n) | (x << (32 - n));
}

struct EkSha256Ctx
{
	ek_u32 h[8];
	ek_u64 bits;
	ek_u8 buf[64];
	size_t len;
};

void EkSha256Init(EkSha256Ctx *ctx)
{
	ctx->h[0] = 0x6a09e667;
	ctx->h[1] = 0xbb67ae85;
	ctx->h[2] = 0x3c6ef372;
	ctx->h[3] = 0xa54ff53a;
	ctx->h[4] = 0x510e527f;
	ctx->h[5] = 0x9b05688c;
	ctx->h[6] = 0x1f83d9ab;
	ctx->h[7] = 0x5be0cd19;
	ctx->bits = 0;
	ctx->len = 0;
}

void EkSha256Transform(EkSha256Ctx *ctx, const ek_u8 *data)
{
	ek_u32 w[64];
	ek_u32 a, b, c, d, e, f, g, h;

	for (int i = 0; i < 16; i++)
	{
		w[i] = ((ek_u32)data[i * 4] << 24)
			| ((ek_u32)data[i * 4 + 1] << 16)
			| ((ek_u32)data[i * 4 + 2] << 8)
			| (ek_u32)data[i * 4 + 3];
	}

	for (int i = 16; i < 64; i++)
	{
		ek_u32 s0 = EK_Rotr(w[i - 15], 7) ^ EK_Rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
		ek_u32 s1 = EK_Rotr(w[i - 2], 17) ^ EK_Rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
		w[i] = w[i - 16] + s0 + w[i - 7] + s1;
	}

	a = ctx->h[0];
	b = ctx->h[1];
	c = ctx->h[2];
	d = ctx->h[3];
	e = ctx->h[4];
	f = ctx->h[5];
	g = ctx->h[6];
	h = ctx->h[7];

	for (int i = 0; i < 64; i++)
	{
		ek_u32 s1 = EK_Rotr(e, 6) ^ EK_Rotr(e, 11) ^ EK_Rotr(e, 25);
		ek_u32 ch = (e & f) ^ ((~e) & g);
		ek_u32 temp1 = h + s1 + ch + EK_SHA256_K[i] + w[i];
		ek_u32 s0 = EK_Rotr(a, 2) ^ EK_Rotr(a, 13) ^ EK_Rotr(a, 22);
		ek_u32 maj = (a & b) ^ (a & c) ^ (b & c);
		ek_u32 temp2 = s0 + maj;

		h = g;
		g = f;
		f = e;
		e = d + temp1;
		d = c;
		c = b;
		b = a;
		a = temp1 + temp2;
	}

	ctx->h[0] += a;
	ctx->h[1] += b;
	ctx->h[2] += c;
	ctx->h[3] += d;
	ctx->h[4] += e;
	ctx->h[5] += f;
	ctx->h[6] += g;
	ctx->h[7] += h;
}

void EkSha256Update(EkSha256Ctx *ctx, const ek_u8 *data, size_t len)
{
	ctx->bits += (ek_u64)len * 8;

	while (len > 0)
	{
		size_t take = 64 - ctx->len;
		if (take > len)
			take = len;

		memcpy(ctx->buf + ctx->len, data, take);
		ctx->len += take;
		data += take;
		len -= take;

		if (ctx->len == 64)
		{
			EkSha256Transform(ctx, ctx->buf);
			ctx->len = 0;
		}
	}
}

void EkSha256Final(EkSha256Ctx *ctx, ek_u8 out[32])
{
	ek_u64 bits = ctx->bits;
	ek_u8 pad[72];
	size_t padLen = (ctx->len < 56) ? (56 - ctx->len) : (120 - ctx->len);

	memset(pad, 0, sizeof(pad));
	pad[0] = 0x80;
	for (int i = 0; i < 8; i++)
		pad[padLen + i] = (ek_u8)(bits >> (56 - i * 8));

	EkSha256Update(ctx, pad, padLen + 8);

	for (int i = 0; i < 8; i++)
	{
		out[i * 4] = (ek_u8)(ctx->h[i] >> 24);
		out[i * 4 + 1] = (ek_u8)(ctx->h[i] >> 16);
		out[i * 4 + 2] = (ek_u8)(ctx->h[i] >> 8);
		out[i * 4 + 3] = (ek_u8)(ctx->h[i]);
	}
}

int EkHexVal(char c)
{
	if (c >= '0' && c <= '9')
		return c - '0';
	if (c >= 'a' && c <= 'f')
		return c - 'a' + 10;
	if (c >= 'A' && c <= 'F')
		return c - 'A' + 10;
	return -1;
}

bool EkIsDigits(const char *s, int count)
{
	for (int i = 0; i < count; i++)
	{
		if (s[i] < '0' || s[i] > '9')
			return false;
	}
	return true;
}

bool EkIsHex(const char *s, int count)
{
	for (int i = 0; i < count; i++)
	{
		if (EkHexVal(s[i]) < 0)
			return false;
	}
	return true;
}

int EkParseDate(const char *s)
{
	return (s[0] - '0') * 10000000
		+ (s[1] - '0') * 1000000
		+ (s[2] - '0') * 100000
		+ (s[3] - '0') * 10000
		+ (s[4] - '0') * 1000
		+ (s[5] - '0') * 100
		+ (s[6] - '0') * 10
		+ (s[7] - '0');
}

} // namespace

void EngineKey_Sha256(const unsigned char *data, size_t len, unsigned char out[32])
{
	EkSha256Ctx ctx;
	EkSha256Init(&ctx);
	EkSha256Update(&ctx, data, len);
	EkSha256Final(&ctx, out);
}

void EngineKey_HmacSha256(const unsigned char *key, size_t keyLen,
	const unsigned char *data, size_t len, unsigned char out[32])
{
	ek_u8 k[64];
	ek_u8 ipad[64];
	ek_u8 opad[64];
	ek_u8 inner[32];
	EkSha256Ctx ctx;

	memset(k, 0, sizeof(k));
	if (keyLen > sizeof(k))
		EngineKey_Sha256(key, keyLen, k);
	else
		memcpy(k, key, keyLen);

	for (int i = 0; i < 64; i++)
	{
		ipad[i] = (ek_u8)(k[i] ^ 0x36);
		opad[i] = (ek_u8)(k[i] ^ 0x5c);
	}

	EkSha256Init(&ctx);
	EkSha256Update(&ctx, ipad, sizeof(ipad));
	EkSha256Update(&ctx, data, len);
	EkSha256Final(&ctx, inner);

	EkSha256Init(&ctx);
	EkSha256Update(&ctx, opad, sizeof(opad));
	EkSha256Update(&ctx, inner, sizeof(inner));
	EkSha256Final(&ctx, out);
}

bool EngineKey_HexDecode(const char *hex, unsigned char *out, size_t outLen)
{
	for (size_t i = 0; i < outLen; i++)
	{
		int hi = EkHexVal(hex[i * 2]);
		int lo = EkHexVal(hex[i * 2 + 1]);
		if (hi < 0 || lo < 0)
			return false;
		out[i] = (unsigned char)((hi << 4) | lo);
	}
	return true;
}

bool EngineKey_Verify(const char *key, const unsigned char *secret, size_t secretLen,
	int today, char *outId, size_t outIdSize, int *outExpiry)
{
	if (!key || !secret || secretLen == 0 || today <= 0)
		return false;

	if (strlen(key) != 40)
		return false;

	if (strncmp(key, "RHLDS-", 6) != 0)
		return false;

	const char *date = key + 6;
	const char *id = key + 15;
	const char *sig = key + 24;

	if (key[14] != '-' || key[23] != '-')
		return false;
	if (!EkIsDigits(date, 8) || !EkIsHex(id, 8) || !EkIsHex(sig, 16))
		return false;

	int expiry = EkParseDate(date);
	if (today > expiry)
		return false;

	char payload[18];
	memcpy(payload, date, 8);
	payload[8] = '-';
	memcpy(payload + 9, id, 8);
	payload[17] = '\0';

	unsigned char mac[32];
	EngineKey_HmacSha256(secret, secretLen, (const unsigned char *)payload, 17, mac);

	unsigned char want[8];
	if (!EngineKey_HexDecode(sig, want, sizeof(want)))
		return false;

	unsigned char diff = 0;
	for (int i = 0; i < 8; i++)
		diff |= (unsigned char)(mac[i] ^ want[i]);

	if (diff != 0)
		return false;

	if (outId && outIdSize > 0)
	{
		size_t n = (outIdSize < 9) ? outIdSize : 9;
		memcpy(outId, id, n - 1);
		outId[n - 1] = '\0';
	}

	if (outExpiry)
		*outExpiry = expiry;

	return true;
}
