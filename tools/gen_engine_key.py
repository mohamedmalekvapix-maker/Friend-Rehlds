#!/usr/bin/env python3
"""Generate a ReHLDS friend-engine license key.

The signing secret is NOT in this repository. Provide it with --secret,
--secret-file, or the ENGINE_KEY_SECRET environment variable (64 hex chars).

Examples:
    python3 tools/gen_engine_key.py --days 30
    python3 tools/gen_engine_key.py --expires 20270101
"""

import argparse
import datetime
import hashlib
import hmac
import os
import secrets
import sys


def read_secret(args):
    if args.secret:
        return args.secret.strip()
    if args.secret_file:
        with open(args.secret_file, "r", encoding="ascii") as fh:
            return fh.read().strip()
    return os.environ.get("ENGINE_KEY_SECRET", "").strip()


def main():
    parser = argparse.ArgumentParser(description="Generate a ReHLDS engine key")
    parser.add_argument("--days", type=int, default=30,
                        help="days until the key expires (default: 30)")
    parser.add_argument("--expires", metavar="YYYYMMDD",
                        help="explicit expiry date (overrides --days)")
    parser.add_argument("--secret", help="64 hex characters")
    parser.add_argument("--secret-file", help="file containing 64 hex characters")
    args = parser.parse_args()

    secret_hex = read_secret(args)
    if len(secret_hex) != 64:
        sys.exit("secret must be exactly 64 hex characters")
    try:
        secret = bytes.fromhex(secret_hex)
    except ValueError:
        sys.exit("secret is not valid hex")

    if args.expires:
        expiry = args.expires
        try:
            datetime.datetime.strptime(expiry, "%Y%m%d")
        except ValueError:
            sys.exit("--expires must be YYYYMMDD")
    else:
        today = datetime.datetime.now(datetime.timezone.utc).date()
        expiry = (today + datetime.timedelta(days=args.days)).strftime("%Y%m%d")

    key_id = secrets.token_hex(4).upper()
    payload = "%s-%s" % (expiry, key_id)
    sig = hmac.new(secret, payload.encode("ascii"), hashlib.sha256).hexdigest()[:16].upper()
    print("RHLDS-%s-%s-%s" % (expiry, key_id, sig))


if __name__ == "__main__":
    main()
