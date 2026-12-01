// Public key of the Turemin firmware releases (#47, 2026-11-24): ECDSA P-256. The release workflow signs the SHA-256 of
// turemin.bin with the private key (GitHub secret FIRMWARE_SIGNING_KEY; an offline copy with the maintainer), version.json carries the
// signature ("sig", base64 DER), the updater refuses images without a valid one. Changing the key = devices with the old
// key can no longer update by themselves (they need one release signed with the old key that brings the new one).
#pragma once
static const char FW_SIGNING_PUBKEY[] =
    "-----BEGIN PUBLIC KEY-----\n"
    "MFkwEwYHKoZIzj0CAQYIKoZIzj0DAQcDQgAEFZIYHK521D554xTN2AZYI1Yt3p6/\n"
    "zghYNINm40JELM1QY7Kn04l95aLhBQCcP6zJkIUBhXlnkQ2eX6lAvI/+Xw==\n"
    "-----END PUBLIC KEY-----\n";
// self-test ("update keytest"): this text, signed with the private key, must verify on the device
static const char FW_SIGNING_TEST_MSG[] = "turemin-firmware-signature-selftest";
static const char FW_SIGNING_TEST_SIG[] =
    "MEUCIQDu1ZWX/GKABhqh9NES7e7Fx+dlSUhXg6ID1qC7EpBZoAIgWO2BQjcVb6PvPJtI6zGsIrhryyWoRG27qqqpV8uNZZ8=";
