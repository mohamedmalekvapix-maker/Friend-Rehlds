#include "precompiled.h"
#include "engine_key.h"
#include "engine_key_crypto.h"
#include "engine_key_secret.h"
#include "host_cmd.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define ENGINE_KEY_FILE "engine_key.dat.lic"
#define ENGINE_KEY_USED_FILE "engine_key_used.dat.lic"
#define ENGINE_KEY_LIFETIME (7 * 24 * 60 * 60)
#define ENGINE_KEY_START_DELAY 15.0
#define ENGINE_KEY_GRACE 60.0
#define ENGINE_KEY_MAX 64

namespace
{

enum EngineKeyState
{
	EK_IDLE = 0,
	EK_WAIT_START,
	EK_WAIT_KEY,
	EK_LICENSED
};

EngineKeyState s_state = EK_IDLE;
bool s_shuttingDown = false;
double s_startTime = 0.0;
double s_deadline = 0.0;
time_t s_activated = 0;
int s_expiry = 0;
char s_key[ENGINE_KEY_MAX] = { 0 };
char s_id[9] = { 0 };

void EngineKey_Path(char *out, size_t outSize, const char *name)
{
	// Keep the license out of the cstrike/valve search path so clients cannot
	// download it. The double extension also makes IsSafeFileToDownload reject
	// it if the root ever ends up in the search path.
	const char *base = GetBaseDirectory();
	if (base && base[0])
	{
		Q_snprintf(out, outSize, "%s/%s", base, name);
		return;
	}

	const char *dir = com_gamedir[0] ? com_gamedir : ".";
	Q_snprintf(out, outSize, "%s/%s", dir, name);
}

void EngineKey_Trim(char *s)
{
	size_t len = strlen(s);
	while (len > 0)
	{
		char c = s[len - 1];
		if (c != '\n' && c != '\r' && c != ' ' && c != '\t')
			break;
		s[--len] = '\0';
	}

	char *start = s;
	while (*start == ' ' || *start == '\t')
		start++;

	if (start != s)
		memmove(s, start, strlen(start) + 1);
}

void EngineKey_Upper(char *s)
{
	for (; *s; s++)
	{
		if (*s >= 'a' && *s <= 'z')
			*s = (char)(*s - 'a' + 'A');
	}
}

int EngineKey_Today(void)
{
	time_t now = time(NULL);
	struct tm *t = gmtime(&now);
	if (!t)
		return 0;
	return (t->tm_year + 1900) * 10000 + (t->tm_mon + 1) * 100 + t->tm_mday;
}

bool EngineKey_KeyIdInUsed(const char *id)
{
	char path[MAX_PATH];
	EngineKey_Path(path, sizeof(path), ENGINE_KEY_USED_FILE);

	FILE *f = fopen(path, "rb");
	if (!f)
		return false;

	char line[128];
	bool found = false;
	while (fgets(line, sizeof(line), f))
	{
		EngineKey_Trim(line);
		EngineKey_Upper(line);
		if (strcmp(line, id) == 0)
		{
			found = true;
			break;
		}
	}
	fclose(f);
	return found;
}

void EngineKey_MarkUsed(const char *id)
{
	if (EngineKey_KeyIdInUsed(id))
		return;

	char path[MAX_PATH];
	EngineKey_Path(path, sizeof(path), ENGINE_KEY_USED_FILE);

	FILE *f = fopen(path, "ab");
	if (!f)
		return;

	fprintf(f, "%s\n", id);
	fclose(f);
}

bool EngineKey_SaveLicense(const char *key, time_t activated)
{
	char path[MAX_PATH];
	EngineKey_Path(path, sizeof(path), ENGINE_KEY_FILE);

	FILE *f = fopen(path, "wb");
	if (!f)
		return false;

	fprintf(f, "%s\n%ld\n", key, (long)activated);
	fclose(f);
	return true;
}

void EngineKey_RemoveLicense(void)
{
	char path[MAX_PATH];
	EngineKey_Path(path, sizeof(path), ENGINE_KEY_FILE);
	remove(path);

	s_activated = 0;
	s_expiry = 0;
	s_key[0] = '\0';
	s_id[0] = '\0';
}

bool EngineKey_LicenseStillValid(void)
{
	if (s_activated <= 0)
		return false;

	time_t now = time(NULL);
	if (now < s_activated)
		return false;
	if (now - s_activated >= ENGINE_KEY_LIFETIME)
		return false;
	if (s_expiry <= 0 || EngineKey_Today() > s_expiry)
		return false;

	return true;
}

bool EngineKey_LoadLicense(void)
{
	char path[MAX_PATH];
	EngineKey_Path(path, sizeof(path), ENGINE_KEY_FILE);

	FILE *f = fopen(path, "rb");
	if (!f)
		return false;

	char key[ENGINE_KEY_MAX];
	char timebuf[64];
	if (!fgets(key, sizeof(key), f) || !fgets(timebuf, sizeof(timebuf), f))
	{
		fclose(f);
		remove(path);
		return false;
	}
	fclose(f);

	EngineKey_Trim(key);
	EngineKey_Trim(timebuf);

	char id[9];
	int expiry = 0;
	if (!EngineKey_Verify(key, ENGINE_KEY_SECRET_BYTES, sizeof(ENGINE_KEY_SECRET_BYTES),
		EngineKey_Today(), id, sizeof(id), &expiry))
	{
		remove(path);
		return false;
	}

	time_t activated = (time_t)atol(timebuf);
	time_t now = time(NULL);
	if (activated <= 0 || now < activated || now - activated >= ENGINE_KEY_LIFETIME)
	{
		remove(path);
		return false;
	}

	EngineKey_Upper(id);
	Q_strncpy(s_key, key, sizeof(s_key) - 1);
	s_key[sizeof(s_key) - 1] = '\0';
	Q_strncpy(s_id, id, sizeof(s_id) - 1);
	s_id[sizeof(s_id) - 1] = '\0';
	s_activated = activated;
	s_expiry = expiry;
	s_state = EK_LICENSED;

	long daysLeft = (long)((ENGINE_KEY_LIFETIME - (now - activated)) / (24 * 60 * 60));
	if (daysLeft < 0)
		daysLeft = 0;
	Con_Printf("Engine key loaded. %ld day(s) left.\n", daysLeft);
	return true;
}

void EngineKey_Prompt(void)
{
	s_state = EK_WAIT_KEY;
	s_deadline = Sys_FloatTime() + ENGINE_KEY_GRACE;

	Con_Printf("\n");
	Con_Printf("============================================================\n");
	Con_Printf("  ENGINE LICENSE REQUIRED\n");
	Con_Printf("  Type in the server console:\n");
	Con_Printf("      engine_key \"RHLDS-YYYYMMDD-XXXXXXXX-XXXXXXXXXXXXXXXX\"\n");
	Con_Printf("  You have 60 seconds, then the server shuts down.\n");
	Con_Printf("============================================================\n\n");
}

void EngineKey_Shutdown(const char *reason)
{
	if (s_shuttingDown)
		return;

	s_shuttingDown = true;
	Con_Printf("%s\n", reason);
	// Same as Host_Quit_f: without this, Host_Frame overwrites giActive with
	// the current state and the server would keep running.
	g_iQuitCommandIssued = 1;
	Host_ShutdownServer(FALSE);
	Sys_Quit();
}

} // namespace

void EngineKey_Init(void)
{
	Cmd_AddCommand("engine_key", EngineKey_Command_f);
}

void EngineKey_OnServerStart(void)
{
	if (s_shuttingDown)
		return;

	if (s_state == EK_LICENSED)
	{
		if (EngineKey_LicenseStillValid())
			return;

		EngineKey_RemoveLicense();
		Con_Printf("Engine key expired. A new key is required.\n");
		EngineKey_Prompt();
		return;
	}

	if (s_state == EK_WAIT_KEY || s_state == EK_WAIT_START)
		return;

	if (EngineKey_LoadLicense())
		return;

	s_state = EK_WAIT_START;
	s_startTime = Sys_FloatTime();
}

bool EngineKey_Frame(void)
{
	if (s_shuttingDown)
		return false;

	double now = Sys_FloatTime();

	switch (s_state)
	{
	case EK_WAIT_START:
		if (now - s_startTime >= ENGINE_KEY_START_DELAY)
			EngineKey_Prompt();
		break;

	case EK_WAIT_KEY:
		if (now >= s_deadline)
		{
			EngineKey_Shutdown("No key entered. Server shutdown: need key. Get a key from the dev.");
			return false;
		}
		break;

	case EK_LICENSED:
		if (!EngineKey_LicenseStillValid())
		{
			EngineKey_RemoveLicense();
			Con_Printf("Engine key expired. A new key is required.\n");
			EngineKey_Prompt();
		}
		break;

	default:
		break;
	}

	return true;
}

void EngineKey_Command_f(void)
{
	if (Cmd_Argc() < 2)
	{
		Con_Printf("Usage: engine_key \"RHLDS-YYYYMMDD-XXXXXXXX-XXXXXXXXXXXXXXXX\"\n");
		return;
	}

	const char *rawKey = Cmd_Argv(1);
	char key[ENGINE_KEY_MAX];
	Q_strncpy(key, rawKey, sizeof(key) - 1);
	key[sizeof(key) - 1] = '\0';
	EngineKey_Upper(key);

	char id[9];
	int expiry = 0;

	if (!EngineKey_Verify(key, ENGINE_KEY_SECRET_BYTES, sizeof(ENGINE_KEY_SECRET_BYTES),
		EngineKey_Today(), id, sizeof(id), &expiry))
	{
		EngineKey_Shutdown("Wrong key. Server shutdown. Get key from the dev.");
		return;
	}

	EngineKey_Upper(id);

	if (s_state == EK_LICENSED && strcmp(s_id, id) == 0)
	{
		Con_Printf("This key is already active.\n");
		return;
	}

	if (EngineKey_KeyIdInUsed(id))
	{
		EngineKey_Shutdown("Wrong key (already used). Server shutdown. Get key from the dev.");
		return;
	}

	time_t now = time(NULL);
	if (!EngineKey_SaveLicense(key, now))
	{
		Con_Printf("Could not save the engine key. Check write permissions.\n");
		return;
	}

	EngineKey_MarkUsed(id);

	Q_strncpy(s_key, key, sizeof(s_key) - 1);
	s_key[sizeof(s_key) - 1] = '\0';
	Q_strncpy(s_id, id, sizeof(s_id) - 1);
	s_id[sizeof(s_id) - 1] = '\0';
	s_activated = now;
	s_expiry = expiry;
	s_state = EK_LICENSED;

	Con_Printf("Correct key. Engine unlocked for 7 days.\n");
}
